//===================================================================
// @file    eeprom.cpp
// @author  Rick Lewis
// @version V1.0
// @date    2025-06-10 (refresh for TTF DSFF)
// @brief   Drivers for simulated EEPROM (in FLASH) and FRU EEPROM.
//
// This file implements EEPROM-related functionality for the OCP NIC 3.0
// DSFF Thermal Test Fixture (TTF). It supports both simulated EEPROM
// stored in on-board flash and physical FRU EEPROMs accessed via I2C.
//
// Features:
//  - Simulated EEPROM read/write using the FlashAsEEPROM_SAMD library
//  - FRU EEPROM parsing, including support for:
//      - Common Header
//      - Board Info Area
//      - Type-Length-Value (TLV) field extraction
//      - 6-bit ASCII decoding as per IPMI FRU spec Appendix B
//  - CLI command support to display or dump EEPROM contents
//  - Validation and debug support for EEPROM data regions
//
// The FRU EEPROMs may exhibit encoding variations across vendor cards,
// and special handling is included for invalid or malformed encodings.
//
// NOTE: Product and Multirecord areas are not currently supported.
//===================================================================

#include <Arduino.h>
#include "main.hpp"
#include <Wire.h>
#include "FlashAsEEPROM_SAMD.h"
#include <time.h>
#include "eeprom.hpp"
#include "cli.hpp"
#include "commands.hpp"

// uncomment line below to enable hex dumps of EEPROM regions
//#define EEPROM_DEBUG 1

extern const uint16_t   static_pin_count;
extern char             *tokens[];					// CLI token stack
extern uint8_t          currentSlot;                // cardinal numbering 1 or 2

static char             outBfr[OUTBFR_SIZE];
const uint32_t          EEPROM_signature = 0xDE110C04;

// FRU EEPROM known addresses
// NOTE: these DO NOT match Table 67
uint8_t                 eepromAddresses[] = {0x50, 0x52, 0x54, 0x56};
uint8_t                 eepromAddrCount = (sizeof(eepromAddresses) / sizeof(eepromAddresses[0]));

// epoch time (secs) of 1/1/1996 00:00
const uint32_t          jan1996 = 820454400;                                

// FLASH/EEPROM Data buffer
EEPROM_data_t           EEPROMData;

// FRU EEPROM stuff
common_hdr_t            commonHeader;
board_hdr_t             boardHeader;
prod_hdr_t              prodHeader;
eeprom_desc_t           EEPROMDescriptor;

/**
 * @brief 6-bit ASCII character set as defined by IPMI FRU Specification (Appendix B).
 *
 * This table maps 6-bit values (0x00 through 0x3F) to ASCII characters for use in
 * FRU fields marked as Type 2 (6-bit ASCII encoded). Each character is encoded using
 * only 6 bits, allowing 4 characters to be packed into 3 bytes.
 *
 * The encoding order and character set are fixed and do not include lowercase letters.
 * Characters outside this set must not be used in 6-bit encoded fields.
 *
 * Index ranges and their corresponding characters:
 *   0x00 - 0x0F :  ' ' (space) through '/' (0x20 to 0x2F)
 *   0x10 - 0x1F :  '0' through '?' (0x30 to 0x3F)
 *   0x20 - 0x2F :  '@' through 'O' (0x40 to 0x4F)
 *   0x30 - 0x3F :  'P' through '_' (0x50 to 0x5F)
 *
 * @warning This mapping must be used for decoding and validating 6-bit ASCII FRU fields.
 * 
 * @ref		https://www.intel.com/content/dam/www/public/us/en/documents/specification-updates/ipmi-platform-mgt-fru-info-storage-def-v1-0-rev-1-3-spec-update.pdf
 */
const char sixBitASCII[65] =
//      characters                        index         description
//  --------------------               -----------  -------------------
    " !\"#$%&'()*+,-./" 			// 0x00 - 0x0F (space to /) [note: string is 1 longer due to escape \ on quote]
    "0123456789:;<=>?" 				// 0x10 - 0x1F (0 to question mark)
    "@ABCDEFGHIJKLMNO"				// 0x20 - 0x2F (@ to Oh)
	"PQRSTUVWXYZ[\\]^_";			// 0x30 - 0x3F (P to underscore) [note: string is 1 longer due to escape \ on backslash]

//===================================================================
//                      EEPROM/NVM Stuff
//===================================================================

#define MAX_I2C_WRITE     16        // safe size, could be larger?
#define EEPROM_MAX_LEN    256

// temporary read buffer for FRU EEPROM
byte              EEPROMBuffer[EEPROM_MAX_LEN];

/**
  * @name   readEEPROM
  * @brief  read FRU EEPROM
  * @param  i2cAddr 
  * @param  eeaddress 
  * @param  dest pointer to write data to
  * @param  length in bytes to read
  * @retval None
  */
void readEEPROM(uint8_t i2cAddr, uint32_t eeaddress, uint8_t *dest, uint16_t length)
{
  if ( length > EEPROM_MAX_LEN )
    length = EEPROM_MAX_LEN;

  Wire.beginTransmission(i2cAddr);

  Wire.write((int)(eeaddress >> 8));      // MSB
  Wire.write((int)(eeaddress & 0xFF));    // LSB
  Wire.endTransmission();

  Wire.requestFrom(i2cAddr, length);

  while ( Wire.available() && length-- > 0 ) 
  {
      *dest++  = Wire.read();
  }
}

/**
  * @name   writeEEPROMPage
  * @brief  write page of data to FRU EEPROM
  * @param  None
  * @retval None
  * @note   NOT TESTED!
  */
void writeEEPROMPage(uint8_t i2cAddr, long eeAddress, byte *buffer)
{

  Wire.beginTransmission(i2cAddr);

  Wire.write((int)(eeAddress >> 8));        // MSB
  Wire.write((int)(eeAddress & 0xFF));      // LSB

  // Write bytes to EEPROM
  for (byte x = 0 ; x < MAX_I2C_WRITE ; x++)
    Wire.write(buffer[x]);                //Write the data

  Wire.endTransmission();                 //Send stop condition
}

/**
  * @name   unpack6bitASCII
  * @brief  unpack into 8-bit ASCII
  * @param  s pointer to write unpacked  data to
  * @param  field_length
  * @param  bytes pointer to packed data
  * @retval None
  */
void unpack6bitASCII(char *s, uint8_t field_length, uint8_t *bytes)
{
    uint8_t         val_6bit;
    uint16_t        byte_offset = 0; // Renamed for clarity: this refers to the offset in the 'bytes' array.
    uint8_t         chars_processed = 0;
	char			c;

    // Loop until all 'field_length' 6-bit characters are processed.
    // Each iteration processes a block of 3 bytes to get 4 characters.
    while (chars_processed < field_length)
    {
        // Character 1: Bits 5-0 of current byte (bytes[byte_offset])
        val_6bit = bytes[byte_offset];
		val_6bit &= 0x3F;
        c = sixBitASCII[val_6bit];
		*s++ = c;
        chars_processed++;
        if (chars_processed >= field_length) break; // Break if we've processed all required characters

        // Character 2: Bits 7-6 of current byte (bytes[byte_offset])
        //              AND Bits 3-0 of next byte (bytes[byte_offset + 1])
        val_6bit = ((bytes[byte_offset] >> 6) & 0x03) | ((bytes[byte_offset + 1] & 0x0F) << 2);
        c = sixBitASCII[val_6bit];
		*s++ = c;
        chars_processed++;
        if (chars_processed >= field_length) break;

        // Character 3: Bits 7-4 of next byte (bytes[byte_offset + 1])
        //              AND Bits 1-0 of third byte (bytes[byte_offset + 2])
        val_6bit = ((bytes[byte_offset + 1] >> 4) & 0x0F) | ((bytes[byte_offset + 2] & 0x03) << 4);
        c = sixBitASCII[val_6bit];
		*s++ = c;
        chars_processed++;
        if (chars_processed >= field_length) break;

        // Character 4: Bits 7-2 of third byte (bytes[byte_offset + 2])
        val_6bit = (bytes[byte_offset + 2] >> 2) & 0x3F;
        c = sixBitASCII[val_6bit];
		*s++ = c;
        chars_processed++;
        // No need to break here, as the loop condition will be checked next.

        // Advance to the next block of 3 bytes for the next 4 characters
        byte_offset += 3;
    }

    *s = 0; // Null-terminate the string
}

/**
 * @name    extractField
 * @brief   Extracts and decodes a single TLV field from EEPROM buffer.
 *
 * This function interprets the field type and length from the FRU-formatted
 * EEPROM data (starting at the provided offset) and decodes the field
 * into a null-terminated string. Supported field types include:
 *   - Type 1: BCD plus (per IPMI 13.1)
 *   - Type 2: 6-bit ASCII encoded
 *   - Type 3: Standard 8-bit ASCII
 *
 * The function attempts to detect malformed fields or corrupted TLV headers.
 * It reports any anomalies via the output buffer as human-readable errors.
 *
 * @param[out] t              Pointer to char buffer to store decoded string
 * @param[in]  field_offset   Offset into EEPROMBuffer where the TLV field begins
 * @return     Updated offset to next field, or 0xFFFF if end-of-fields marker (0xC1) was hit.
 *
 * @note Relies on global EEPROMBuffer[] for data source.
 * @note On error or unknown type, descriptive error messages are written to `t`.
 */
uint16_t extractField(char *t, uint16_t field_offset)
{
    uint8_t             field_type = GET_TYPE(EEPROMBuffer[field_offset]);
    uint16_t            field_length = GET_LENGTH(EEPROMBuffer[field_offset]);
    uint8_t             temp;

	if (EEPROMBuffer[field_offset] == 0xC1)
    	return FRU_INVALID_NEXT;  // End-of-fields marker hit

    field_offset++;

	if (field_type > 3 || field_type == 0) 
	{
		strcpy(t, "[ERROR: Invalid or reserved field type]");
		return field_offset + 1;
	}

    if ( field_type == 3 )
    {
        // 8-bit ASCII
        strncpy(t, (char *) &EEPROMBuffer[field_offset], field_length);
        t[field_length] = 0;
    }
	else if (field_type == 2)
	{
		// Check whether at least 1 byte looks like valid printable ASCII (false positive)
		bool maybe_raw_ascii = false;
		for (uint8_t i = 0; i < field_length; i++) {
			uint8_t b = EEPROMBuffer[field_offset + i];
			if (b >= 0x20 && b <= 0x7E) {
				maybe_raw_ascii = true;
				break;
			}
		}

		unpack6bitASCII(t, field_length, &EEPROMBuffer[field_offset]);

		// check if the decoded ASCII looks like proper ASCII (8-bit)
		bool decoded_looks_ascii = true;
		for (uint8_t i = 0; t[i]; i++) {
			if ((unsigned char)t[i] < 0x20 || (unsigned char)t[i] > 0x7E) {
				decoded_looks_ascii = false;
				break;
			}
		}

		// Trigger error if:
		//  - Raw bytes *look like* they're not 6-bit encoded (i.e., include printable ASCII or TLV header)
		//  - And decoded data is still "printable"
		if (maybe_raw_ascii && decoded_looks_ascii) {
			strcpy(t, "[INVALID: 6BIT+ASCII or INV TLV]");
			return field_offset + field_length;
		}

		// Even if not raw ASCII, but unpacked version is nonsense, flag it optionally
		if (!decoded_looks_ascii) {
			strcpy(t, "[ERROR: 6-bit decoding failed]");
			return field_offset + field_length;
		}
	}
	else if ( field_type == 1 )
    {
        // BCD plus per 13.1 in platform mgt spec 
        // TODO - untested, haven't seen this type of data in test boards
        while ( field_length-- > 0 )
        {
            temp = EEPROMBuffer[field_offset] >> 4;
            if ( temp >= 0 && temp <= 9 )
                *t++ = temp | '0';
            else if ( temp == 0xA )
                *t++ = ' ';
            else if ( temp == 0xB )
                *t++ = '-';
            else if ( temp == 0xC )
                *t++ = '.';
            else
                *t++ = '?';
            temp = EEPROMBuffer[field_offset] & 0xF;
            if ( temp >= 0 && temp <= 9 )
                *t++ = temp | '0';
            else if ( temp == 0xA )
                *t++ = ' ';
            else if ( temp == 0xB )
                *t++ = '-';
            else if ( temp == 0xC )
                *t++ = '.';
            else
                *t++ = '?';

            field_offset++;
        }
    }
    else
    {
        // binary or unspecified
        strcpy(t, "[ERROR: Binary or unspecified format]");
        while ( field_length-- > 0 )
        {
            sprintf(t++, "%02X", EEPROMBuffer[field_offset++]);
        }
    }

	// look ahead at the next possible TLV header if there is still valid data 
	// in the board area buffer.  note: will fail if invalid data
	if ( (field_length + field_offset) < EEPROMDescriptor.board_area_length )
	{
		uint8_t next = EEPROMBuffer[field_offset + field_length];

#ifdef EEPROM_DEBUG
		sprintf(outBfr, "Next TLV header byte is 0x%02X at offset %u", next, field_offset + field_length);
		terminalOut(outBfr);
#endif

		if ((next & 0xC0) == 0xC0 && next != 0xC1) 
		{
			// Looks like the start of a TLV header (0xC0–0xCF), but not the end-of-fields marker
			// That's expected, so do nothing here — just info/debug if needed
		} 
		else if (next != 0x00 && next != 0xC1) 
		{
			// Unexpected byte — not TLV, not padding, not end marker
			strcpy(t, "[ERROR: Unexpected byte, structure corrupted]");
			return FRU_INVALID_NEXT;
		}
	}

    // adjust field offset for caller past field just processed
    return(field_offset + field_length);
}

/**
 * @brief Detects the format of a FRU (Field Replaceable Unit) Board Info Area.
 *
 * This function inspects a raw EEPROM buffer representing the Board Info Area
 * of a FRU and attempts to determine whether it conforms to the standard IPMI 
 * format or a Dell-specific variant. Detection is based on format version and 
 * manufacturer TLV encoding.
 *
 * @param eepromBoardArea Pointer to the EEPROM buffer containing the Board Info Area.
 * @param len             Length of the EEPROM buffer.
 *
 * @return fru_format_t   Enum indicating the detected FRU format:
 *                        - FRU_FORMAT_DELL for Dell-specific FRU structure
 *                        - FRU_FORMAT_IPMI for standard IPMI format
 *                        - FRU_FORMAT_UNKNOWN if format cannot be identified
 *                        - FRU_INV_ARG if input arguments are invalid
 */
static fru_format_t detect_fru_format(const uint8_t *eepromBoardArea, size_t len) 
{
    if (!eepromBoardArea || len < 8) 
        return FRU_INV_ARG;

    uint8_t 		formatVers = eepromBoardArea[0];
	uint8_t 		mfg_typeLen = eepromBoardArea[6];
	const uint8_t 	*mfg_val = &eepromBoardArea[7];

	// NOTE: The packed "DELL" does not conform to IPMI spec
	if (formatVers == FRU_FORMAT_VERSION_EXPECTED && 
		mfg_typeLen == DELL_BOARD_MANUFACTURER_TL &&
		mfg_val[0] == 0x64 && mfg_val[1] == 0xC9 && mfg_val[2] == 0xB2) 
	{
		return FRU_FORMAT_DELL;
	}

    if ((formatVers & 0x0F) != FRU_FORMAT_VERSION_EXPECTED)
        return FRU_FORMAT_UNKNOWN;

    return FRU_FORMAT_IPMI;
}

void trimTrailingSpaces(char *s) 
{
	int i = strlen(s) - 1;
	while (i >= 0 && s[i] == ' ') {
		s[i--] = '\0';
	}
}

/**
 * @name	eepromCmd
 * @brief  	Handle 'eeprom' CLI command for FRU EEPROM operations.
 *
 * Supports the following subcommands:
 *   - `eeprom show` : Reads and displays the FRU EEPROM fields including
 *     common header and board area fields (Manufacturer, Product Name, etc).
 *   - `eeprom dump <offset> <length>` : Dumps raw EEPROM content from a given offset.
 *
 * The function also handles slot-based I2C address selection, validates card presence,
 * and parses various EEPROM structures according to the IPMI FRU specification.
 *
 * @param arg Number of arguments passed to the command (from CLI).
 * @return 0 on success, 1 on error (invalid command or hardware issue).
 *
 * @note Assumes EEPROM contents conform (at least loosely) to FRU spec.
 *       Malformed fields are reported with helpful diagnostic output.
 * @todo Refactor to reduce this function's length
 */
int eepromCmd(int arg)
{
    uint16_t          eepromAddr = 0;
    uint8_t           eepromI2CAddr = 0x52;             // default, address selected based on currentSlot
    static char       tempStr[256];
    uint16_t          field_offset;
    uint32_t          deltaTime;
    time_t            t;

    if ( isCardPresent(currentSlot) == false )
    {
        sprintf(outBfr, "NIC card is not present in selected slot %u; cannot query FRU EEPROM", currentSlot);
        SHOW();
        return(1);
    }

    // select the EEPROM address from the table, first validating the slot
    // number to avoid segfault
    if ( currentSlot > 0 && currentSlot < 3 )
    {
        eepromI2CAddr = eepromAddresses[currentSlot - 1];
    }

    if ( arg == 1 )
    {
        if ( strcmp(tokens[1], "show") != 0 )
        {
            terminalOut( "Invalid subcommand, use 'show' to display FRU EEPROM contents.");
            return(1);
        }
    }
    else if ( arg == 3 )
    {
        if ( strcmp(tokens[1], "dump") == 0 )
        {
            // 'eeprom dump <offset> <length>' command dumps FRU EEPROM at offset for length bytes
            uint16_t        offset = atoi(tokens[2]);
            uint16_t        length = atoi(tokens[3]);

            if ( offset > MAX_EEPROM_ADDR )
            {
                sprintf(outBfr, "offset of %d exceeds FRU EEPROM capacity, use a smaller number", offset);
                SHOW();
                return(1);
            }

            if ( length > (16 * 20) )
            {
                sprintf(outBfr, "length of %d exceeds maximum, use a smaller number", length);
                SHOW();
                return(1);
            }

			readEEPROM(eepromI2CAddr, 0, EEPROMBuffer, 1);
			if ( EEPROMBuffer[0] != 1 )
			{
				sprintf(outBfr, "Unable to locate FRU EEPROM at expected SMB address 0x%02X on slot %u", eepromI2CAddr, currentSlot);
				SHOW();
				return(0);
			}

            readEEPROM(eepromI2CAddr, offset, EEPROMBuffer, length);
            dumpMem(EEPROMBuffer, length);
            return(0);
        }
        else
        {
            sprintf(outBfr, "Invalid eeprom subcommand '%s'", tokens[1]);
            SHOW();
            return(1);
        }
    }
    else
    {
        showCommandHelp(tokens[0]);
        return(1);
    }

	// get here means we are doing the show command

    // the first byte in the EEPROM should be a 1 which is the format version
    readEEPROM(eepromI2CAddr, 0, EEPROMBuffer, 1);
    if ( EEPROMBuffer[0] != 1 )
    {
        sprintf(outBfr, "Unable to locate FRU EEPROM at expected SMB address 0x%02X on slot %u", eepromI2CAddr, currentSlot);
        SHOW();
        return(0);
    }

    sprintf(outBfr, "FRU EEPROM found at SMB address 0x%02x in slot %u", eepromI2CAddr, currentSlot);
    SHOW();

    // read common header
    readEEPROM(eepromI2CAddr, eepromAddr, (byte *) &commonHeader, sizeof(common_hdr_t));

#ifdef EEPROM_DEBUG
	terminalOut("Common header:\n");
    dumpMem((unsigned char *) &commonHeader, sizeof(common_hdr_t));
#endif
    terminalOut( "--- COMMON HEADER DATA");
    sprintf(outBfr, "Format version:  %d", commonHeader.format_vers & 0xF);
    SHOW();

    // all area offsets in common area are x8 bytes
    EEPROMDescriptor.internal_area_offset_actual = commonHeader.internal_area_offset * 8;
    EEPROMDescriptor.chassis_area_offset_actual = commonHeader.chassis_area_offset * 8;
    EEPROMDescriptor.board_area_offset_actual = commonHeader.board_area_offset * 8;
    EEPROMDescriptor.product_area_offset_actual = commonHeader.product_area_offset * 8;
    EEPROMDescriptor.multirecord_area_offset_actual = commonHeader.multirecord_area_offset * 8;

    sprintf(outBfr, "Int Use Area:    %d",  EEPROMDescriptor.internal_area_offset_actual);
    SHOW();

    sprintf(outBfr, "Chassis Area:    %d", EEPROMDescriptor.chassis_area_offset_actual);
    SHOW();

    sprintf(outBfr, "Board Area:      %d", EEPROMDescriptor.board_area_offset_actual);
    SHOW();

    sprintf(outBfr, "Product Area:    %d (not supported)", EEPROMDescriptor.product_area_offset_actual);
    SHOW();

    sprintf(outBfr, "MRecord Area:    %d (not supported)", EEPROMDescriptor.multirecord_area_offset_actual);
    SHOW();

    // read first 7 bytes of board info area "header" to determine length
    eepromAddr = EEPROMDescriptor.board_area_offset_actual;
    readEEPROM(eepromI2CAddr, eepromAddr, (byte *) &boardHeader, sizeof(board_hdr_t));
#ifdef EEPROM_DEBUG
	terminalOut("Board header:\n");
    dumpMem((uint8_t *) &boardHeader, sizeof(board_hdr_t));
#endif
    EEPROMDescriptor.board_area_length = boardHeader.board_area_length * 8;

    terminalOut( "--- BOARD AREA DATA");
    sprintf(outBfr, "Language Code:   %02X", boardHeader.language);
    SHOW();

    // format manufacturing date/time
    deltaTime = boardHeader.mfg_time[2] << 16 | boardHeader.mfg_time[1] << 8 | boardHeader.mfg_time[0];
    deltaTime *= 60;            // time in EEPROM is in minutes, convert to seconds
    deltaTime += jan1996;       // convert to epoch since 1/1/1970
    t = deltaTime;
    strcpy(tempStr, asctime(gmtime(&t)));
    tempStr[strcspn(tempStr, "\n")] = 0;
    sprintf(outBfr, "Mfg Date/Time:   %s", tempStr);
    SHOW();

    sprintf(outBfr, "Bd Area Length:  %d", EEPROMDescriptor.board_area_length);
    SHOW();

	// Read the entire board area, starting at the offset
	eepromAddr = EEPROMDescriptor.board_area_offset_actual;
	readEEPROM(eepromI2CAddr, eepromAddr, EEPROMBuffer, EEPROMDescriptor.board_area_length);

	fru_format_t fru_fmt = detect_fru_format(EEPROMBuffer, EEPROMDescriptor.board_area_length);
	const char		*s = "Unknown or invalid";

	switch (fru_fmt) 
	{
		case FRU_FORMAT_DELL: 
			s = "Dell-specific";
			break;
		case FRU_FORMAT_IPMI: 
			s = "Generic IPMI"; 
			break;
		default:
			break;
	}

	sprintf(outBfr, "FRU Format:      %s", s);
	SHOW();

#ifdef EEPROM_DEBUG
	terminalOut("Board area:\n");
    dumpMem((unsigned char *) EEPROMBuffer, EEPROMDescriptor.board_area_length);
#endif

	if (fru_fmt == FRU_FORMAT_DELL)
	{
		// this is packed which we partially used to detect DELL encoded FRU
		terminalOut("Manufacturer:    DELL (decoded)");

		strncpy(tempStr, (char *) &EEPROMBuffer[0x000B], 32);  // Board Product Name
		tempStr[32] = '\0';
		trimTrailingSpaces(tempStr); 
		sprintf(outBfr, "Product Name:    %s", tempStr);
		SHOW();

		strncpy(tempStr, (char *) &EEPROMBuffer[0x002C], 14);  // Serial Number
		tempStr[14] = '\0';
		sprintf(outBfr, "Serial Number:   %s", tempStr);
		SHOW();

		strncpy(tempStr, (char *) &EEPROMBuffer[0x003B], 9);   // Part Number
		tempStr[9] = '\0';
		sprintf(outBfr, "Part Number:     %s", tempStr);
		SHOW();

		sprintf(outBfr, "FRU File ID:     0x%02X", EEPROMBuffer[0x0045]);
		SHOW();

		// Check for ESN TLV header (oxD2 = ASCII, len=18) no other format
		// is supported because this is how it is shown in Dell internal
		// spec 5.4 Board Area tables
		if (EEPROMBuffer[0x0046] == 0xD2) 
		{
			strncpy(tempStr, (char *) &EEPROMBuffer[0x0047], 18);
			tempStr[18] = '\0';
			sprintf(outBfr, "ESN:             %s", tempStr);
		}
		else
		{
			sprintf(outBfr, "ESN:             [Not present]");
		}

		// display one of the ESN options
		SHOW();
	}
	else
	{
		field_offset = 6;
		field_offset = extractField(tempStr, field_offset);
		if (field_offset == FRU_INVALID_NEXT) 
		{
			sprintf(outBfr, "ERROR: premature EOF found in FRU at offset %u", field_offset);
			SHOW();
			return 1;
		}

		sprintf(outBfr, "Manufacturer:    %s", tempStr);
		SHOW();

		// extract the next field: product name
		field_offset = extractField(tempStr, field_offset);
		if (field_offset == FRU_INVALID_NEXT) 
		{
			sprintf(outBfr, "ERROR: premature EOF found in FRU at offset %u", field_offset);
			SHOW();
			return 1;
		}
		sprintf(outBfr, "Product Name:    %s", tempStr);
		SHOW();

		// extract the next field: serial number
		field_offset = extractField(tempStr, field_offset);
		if (field_offset == FRU_INVALID_NEXT) 
		{
			sprintf(outBfr, "ERROR: premature EOF found in FRU at offset %u", field_offset);
			SHOW();
			return 1;
		}
		sprintf(outBfr, "Serial Number:   %s", tempStr);
		SHOW();

		// extract the next field: part #
		field_offset = extractField(tempStr, field_offset);
		if (field_offset == FRU_INVALID_NEXT )
		{
			sprintf(outBfr, "ERROR: premature EOF found in FRU at offset %u", field_offset);
			SHOW();
			return 1;
		}
		sprintf(outBfr, "Part Number:     %s", tempStr);
		SHOW();

		// FRU File ID
		field_offset = extractField(tempStr, field_offset);
		if (field_offset == FRU_INVALID_NEXT) 
		{
			sprintf(outBfr, "ERROR: premature EOF found in FRU at offset %u", field_offset);
			SHOW();
			return 1;
		}
		sprintf(outBfr, "FRU File ID:     %s", tempStr);
		SHOW();
	}

    return(0);
}

/**
 * @name    EEPROM_Save
 * @brief   Writes the current EEPROMData structure to simulated EEPROM (FLASH).
 *
 * This function serializes the EEPROMData structure byte-by-byte and writes
 * it to non-volatile storage using the FlashAsEEPROM library.
 *
 * @note    Must be followed by a commit to persist data.
 */
void EEPROM_Save(void)
{
    uint8_t         *p = (uint8_t *) &EEPROMData;
    uint16_t        eepromAddr = 0;

    for ( int i = 0; i < (int) sizeof(EEPROM_data_t); i++ )
    {
        EEPROM.write(eepromAddr++, *p++);
    }
    
    EEPROM.commit();
}

/**
 * @name    EEPROM_Read
 * @brief   Loads EEPROMData structure from simulated EEPROM (FLASH).
 *
 * This function reads the simulated EEPROM contents into EEPROMData,
 * restoring saved configuration or operational state.
 */
void EEPROM_Read(void)
{
    uint8_t         *p = (uint8_t *) &EEPROMData;
    uint16_t        eepromAddr = 0;

    for ( int i = 0; i < (int) sizeof(EEPROM_data_t); i++ )
    {
        *p++ = EEPROM.read(eepromAddr++);
    }
}

/**
 * @name    EEPROM_Defaults
 * @brief   Initializes EEPROMData structure with factory defaults.
 *
 * This function sets default values for key EEPROM fields such as signature,
 * status delay, and power sequence delay. Use this if no valid EEPROM data is found.
 *
 * @note    Additional fields may need to be set manually or added later.
 */
void EEPROM_Defaults(void)
{
    EEPROMData.sig = EEPROM_signature;
    EEPROMData.status_delay_secs = 3;
    EEPROMData.pwr_seq_delay_msec = 250;

    // TODO add other fields
}

void EEPROM_Dump(void)
{
    terminalOut( "FLASH Contents:");
    sprintf(outBfr, "Signature:                            %08X", (unsigned int) EEPROMData.sig);
    terminalOut(outBfr);
    sprintf(outBfr, "sdelay - status refresh delay (secs): %d", EEPROMData.status_delay_secs);
    SHOW();
    sprintf(outBfr, "pdelay - power delay (msec):          %d", EEPROMData.pwr_seq_delay_msec);
    SHOW();
}

/**
 * @name    EEPROM_InitLocal
 * @brief   Initializes EEPROMData from storage or resets to defaults if signature mismatch.
 *
 * Reads the simulated EEPROM and checks for a valid signature. If the signature is missing
 * or incorrect, default settings are applied and stored. Returns whether recovery was needed.
 *
 * @retval  true    EEPROM was invalid; defaults loaded and written
 * @retval  false   EEPROM data was valid and loaded successfully
 *
 * @note    This only applies to simulated EEPROM (FLASH), not external FRU EEPROM.
 */
bool EEPROM_InitLocal(void)
{
    bool          rc = false;

    EEPROM_Read();

    if ( EEPROMData.sig != EEPROM_signature )
    {
      // EEPROM failed: either never been used, or real failure
      // initialize the signature and settings
 
      EEPROM_Defaults();

      // save EEPROM data on the device
      EEPROM_Save();

      rc = true;
      terminalOut( "FLASH storage validation FAILED, FLASH defaults loaded");
    }
    else
    {
      terminalOut( "FLASH storage validated OK");
    }

    return(rc);

} // EEPROM_InitLocal()




