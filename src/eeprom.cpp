//===================================================================
// eeprom.cpp 
// Drivers for simulated EEPROM (in FLASH) and FRU EEPROM.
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
extern char             *tokens[];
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

const char sixBitASCII[65] =
    " !\"#$%&'()*+,-./" 			// 0x20 - 0x2F (space to slash)
    "0123456789:;<=>?" 				// 0x30 - 0x3F (0 to question mark)
    "@ABCDEFGHIJKLMNOPQRSTUVWXYZ" 	// 0x40 - 0x5A (@ to Z)
    "[\\]^_"; 						// 0x5B - 0x5F ([ to underscore)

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

// --------------------------------------------
// writeEEPROMPage() - write a 'page' to the
// FRU EEPROM. NOTE: Not in use, here in case.
// NOTE: Not tested! Should work, hahah.
// --------------------------------------------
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

// --------------------------------------------
// unpack6bitASCII()
// --------------------------------------------
/**
  * @name   unpack6bitASCII
  * @brief  unpack into 8-bit ASCII
  * @param  s pointer to write unpacked  data to
  * @param  field_length
  * @param  bytes pointer to packed data
  * @retval None
  */

 #if 0
 // this appears to be wrong see issue #33
void unpack6bitASCII(char *s, uint8_t field_length, uint8_t *bytes)
{
    uint8_t         temp;
    uint16_t        field_offset = 0;

    while ( field_length > 0 )
    {
        temp = bytes[field_offset] & 0x3F;
        *s++ = sixBitASCII[temp];

        temp = bytes[field_offset + 1] << 2 | (bytes[field_offset] >> 6);
        *s++ = sixBitASCII[temp];

        temp = (bytes[field_offset + 1] >> 4) | (bytes[field_offset + 2] & 3);
        *s++ = sixBitASCII[temp];

        *s++ = sixBitASCII[bytes[field_offset + 2] >> 2];

        field_length -= 3;
        field_offset += 3;
    }

    *s = 0;
}
#else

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
        // Character 0: Bits 5-0 of current byte (bytes[byte_offset])
        val_6bit = bytes[byte_offset];
		val_6bit &= 0x3F;
        c = sixBitASCII[val_6bit];
		*s++ = c;
        chars_processed++;
        if (chars_processed >= field_length) break; // Break if we've processed all required characters

        // Character 1: Bits 7-6 of current byte (bytes[byte_offset])
        //              AND Bits 3-0 of next byte (bytes[byte_offset + 1])
        val_6bit = ((bytes[byte_offset] >> 6) & 0x03) | ((bytes[byte_offset + 1] & 0x0F) << 2);
        c = sixBitASCII[val_6bit];
		*s++ = c;
        chars_processed++;
        if (chars_processed >= field_length) break;

        // Character 2: Bits 7-4 of next byte (bytes[byte_offset + 1])
        //              AND Bits 1-0 of third byte (bytes[byte_offset + 2])
        val_6bit = ((bytes[byte_offset + 1] >> 4) & 0x0F) | ((bytes[byte_offset + 2] & 0x03) << 4);
        c = sixBitASCII[val_6bit];
		*s++ = c;
        chars_processed++;
        if (chars_processed >= field_length) break;

        // Character 3: Bits 7-2 of third byte (bytes[byte_offset + 2])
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
#endif

// --------------------------------------------
// extractField() - extract next field in an
// EEPROM area
//
// Uses data in EEPROMBuffer at field_offset
// which is the type/length byte of the first
// field, then extracts/decodes the data into
// the char field pointed to by t.
// --------------------------------------------
uint16_t extractField(char *t, uint16_t field_offset)
{
    uint8_t             field_type = GET_TYPE(EEPROMBuffer[field_offset]);
    uint16_t            field_length = GET_LENGTH(EEPROMBuffer[field_offset]);
    uint8_t             temp;

	if (EEPROMBuffer[field_offset] == 0xC1)
    	return 0xFFFF;  // End-of-fields marker hit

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

	uint8_t next = EEPROMBuffer[field_offset + field_length];
	if ((next & 0xC0) == 0xC0 && next != 0xC1) {
		// Looks like the start of a TLV header (0xC0–0xCF), but not the end-of-fields marker
		// That's expected, so do nothing here — just info/debug if needed
	} else if (next != 0x00 && next != 0xC1) {
		// Unexpected byte — not TLV, not padding, not end marker
		strcpy(t, "[ERROR: Unexpected byte, structure corrupted]");
		return field_offset + field_length;
	}

    // adjust field offset for caller past field just processed
    return(field_offset + field_length);
}

// --------------------------------------------
// eepromCmd() - 'eeprom' command works on FRU
// EEPROM only; simulated EEPROM is called 
// FLASH to user and accessible in xdebug cmd
// --------------------------------------------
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
        terminalOut(outBfr);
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

#ifdef EEPROM_DEBUG
	terminalOut("Board area:\n");
    dumpMem((unsigned char *) EEPROMBuffer, EEPROMDescriptor.board_area_length);
#endif

	field_offset = extractField(tempStr, 6);
	if (field_offset == 0xFFFF) return 0;

	sprintf(outBfr, "Manufacturer:    %s", tempStr);
	SHOW();

    // extract the next field: product name
    field_offset = extractField(tempStr, field_offset);
	if (field_offset == 0xFFFF) return 0;
    sprintf(outBfr, "Product Name:    %s", tempStr);
    SHOW();

    // extract the next field: serial number
    field_offset = extractField(tempStr, field_offset);
	if (field_offset == 0xFFFF) return 0;
    sprintf(outBfr, "Serial Number:   %s", tempStr);
    SHOW();

    // extract the next field: part #
    field_offset = extractField(tempStr, field_offset);
	if (field_offset == 0xFFFF) return 0;
    sprintf(outBfr, "Part Number:     %s", tempStr);
    SHOW();

    // FRU File ID
    field_offset = extractField(tempStr, field_offset);
	if (field_offset == 0xFFFF) return 0;
    sprintf(outBfr, "FRU File ID:     %s", tempStr);
    SHOW();

    // NOTE: Custom product info area fields are NOT processed
    // nor is the check for the 0xC1 terminator checked

#if 0
// See GitHub TTF (SFF) Issue #4 (Need a decision on FRU EEPROM 'other areas'
    // read the product area header
    eepromAddr = EEPROMDescriptor.product_area_offset_actual;
    readEEPROM(eepromI2CAddr, eepromAddr, (uint8_t *) &prodHeader, sizeof(prod_hdr_t));
    eepromAddr += sizeof(prod_hdr_t);
    dumpMem((uint8_t *) &prodHeader, sizeof(prod_hdr_t));

    terminalOut("--- PRODUCT AREA DATA");
    sprintf(outBfr, "Format version %d", prodHeader.format_vers & 0xF);
    SHOW();

    sprintf(outBfr, "Language Code: %02X", prodHeader.language);
    SHOW();

    uint16_t        length = prodHeader.prod_area_length * 8;
    sprintf(outBfr, "Prod Area Size:%d", length);
    SHOW();

    readEEPROM(eepromI2CAddr, eepromAddr, EEPROMBuffer, length);
    dumpMem(EEPROMBuffer, length);
#endif // 0

    return(0);
}

// --------------------------------------------
// EEPROM_Save() - write EEPROM structure to
// the simulated EEPROM
// --------------------------------------------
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

// --------------------------------------------
// EEPROM_Read() - Read struct from simulated
// EEPROM
// --------------------------------------------
void EEPROM_Read(void)
{
    uint8_t         *p = (uint8_t *) &EEPROMData;
    uint16_t        eepromAddr = 0;

    for ( int i = 0; i < (int) sizeof(EEPROM_data_t); i++ )
    {
        *p++ = EEPROM.read(eepromAddr++);
    }
}

// --------------------------------------------
// EEPROM_Defaults() - Set defaults in struct
// --------------------------------------------
void EEPROM_Defaults(void)
{
    EEPROMData.sig = EEPROM_signature;
    EEPROMData.status_delay_secs = 3;
    EEPROMData.pwr_seq_delay_msec = 250;

    // TODO add other fields
}

// --------------------------------------------
// EEPROM_InitLocal() - Initialize EEPROM & Data
//
// Returns false if no error, else true
// NOTE: For simulated EEPROM, not FRU EEPROM
// --------------------------------------------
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




