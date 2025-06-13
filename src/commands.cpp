//===================================================================
// commands.cpp
//
// Functions specific to an OCP project - these are the command
// functions called by the CLI.  Also contains pin definitions that
// are used by the pins, read and write commands. See also main.hpp
// for the actual Arduino pin numbering that aligns with variants.cpp
// README.md in platformio folder of repo has details about this file.
//===================================================================
#include "main.hpp"
#include "eeprom.hpp"
#include "commands.hpp"
#include <math.h>
#include <Wire.h>
#include <limits.h>

extern char                 *tokens[];
extern EEPROM_data_t        EEPROMData;
extern volatile uint32_t    scanClockPulseCounter;
extern volatile bool        enableScanClk;
extern volatile uint32_t    scanShiftRegister_0;
extern uint8_t              currentI2C_Bus;
extern uint8_t              currentSlot;

void debug_scan(void);

// Pin defs used for 1) pin init and 2) copied into volatile status structure
// to maintain state of inputs pins that get written 3) pin names for display purposes

// The pin #define (eg 'TEMP_WARN') is defined in main.hpp and is the index into the
// pin configuration table g_APinDescription[] in src/variant.cpp in Arduino style.

// NOTE: The order of the entries in this table is the order they are displayed by the
// 'pins' command. There is no other signficance to the order.  The first entry in a
// pair is the left column while the second entry is the right column.
//
// NOTE: 'row' in comments below is relative to the start row of the displayed data
// approx. row 4 - not to be confused with full-screen status command layout.
// ------------------------------------------------------------------------------------
 const pin_mgt_t     staticPins[] = 
 {

// row 1
  {                TEMP_WARN, INPUT,         ACT_HI, "TEMP_WARN"},
  {              MAIN_PWR_EN, OUTPUT,        ACT_HI, "MAIN_EN"},

// row 2
  {                TEMP_CRIT, INPUT,         ACT_HI, "TEMP_CRIT"},
  {               AUX_PWR_EN, OUTPUT,        ACT_HI, "AUX_EN"},

// row 3
  {               FAN_ON_AUX, INPUT,         ACT_HI, "FAN_ON_AUX"},
  {            MAIN_EN_OCP2, OUTPUT,         ACT_HI, "MAIN_EN_OCP2"},

// row 4
  {              ATX_PWR_OK, INPUT,          ACT_HI, "ATX_PWR_OK"},
  {             AUX_EN_OCP2, OUTPUT,         ACT_HI, "AUX_EN_OCP2"},

// row 5
  {               PRSNTB0_N, INPUT,          ACT_LO, "PRSNTB0_N"},
  {          PRSNTB0_OCP2_N, INPUT,          ACT_LO, "PRSNTB0_OCP2_N"},

// row 6
  {               PRSNTB1_N, INPUT,          ACT_LO, "PRSNTB1_N"},
  {          PRSNTB1_OCP2_N, INPUT,          ACT_LO, "PRSNTB1_OCP2_N"},

// row 7
  {               PRSNTB2_N, INPUT,          ACT_LO, "PRSNTB2_N"},
  {          PRSNTB2_OCP2_N, INPUT,          ACT_LO, "PRSNTB2_OCP2_N"},

// row 8
  {               PRSNTB3_N, INPUT,          ACT_LO, "PRSNTB3_N"},
  {          PRSNTB3_OCP2_N, INPUT,          ACT_LO, "PRSNTB3_OCP2_N"},

// row 9
  {               BRD_VER_0, INPUT,          ACT_HI, "BRD_VER_0"},
  {               BRD_VER_1, INPUT,          ACT_HI, "BRD_VER_1"},

// row 10
  {                 WAKE_N, INPUT,           ACT_LO, "WAKE_N"},
  {          HEARTBEAT_LED, OUTPUT,          ACT_HI, "HEARTBEAT_LED"}, 

// row 11
  {               PWRBRK_N, INPUT,           ACT_LO, "PWRBRK_N"},
  {          PWRBRK_OCP2_N, INPUT,           ACT_LO, "PWRBRK_OCP2_N"},    

// row 12 PCIE reset signals (outputs)
  {                PERST0_N, INPUT,          ACT_LO, "PERST0_N"},
  {           PERST4_OCP2_N, INPUT,          ACT_LO, "PERST4_OCP2_N"},

// row 13
{                NCSI_RST_N, INPUT,          ACT_LO, "NCSI_RST_N"},
{           NCSI_RST_OCP2_N, INPUT,          ACT_LO, "NCSI_RST_OCP2_N"},

// row 14
  {       NIC_PWR_GOOD_OCP1, INPUT,          ACT_HI, "NIC_PWR_GOOD_OCP1"},
  {       NIC_PWR_GOOD_OCP2, INPUT,          ACT_HI, "NIC_PWR_GOOD_OCP2"},

// scan chain pins, not really useful in display, but easiest way to configure is here
// NOTE: They will NOT be displayed per filter in pinsCmd() that avoids "SCAN_" signal names

    // slot 1
    {           OCP_SCAN_LD_N, OUTPUT,         ACT_LO, "SCAN_LD_N"},
    {        OCP_SCAN_DATA_IN, INPUT,          ACT_HI, "SCAN_DATA_IN"},      // "in" from NIC 3.0 card (baseboard perspective)

    {            OCP_SCAN_CLK, OUTPUT,         ACT_LO, "SCAN_CLK"},
    {       OCP_SCAN_DATA_OUT, OUTPUT,         ACT_HI, "SCAN_DATA_OUT"},     // "out" to NIC 3.0 card

    // slot 2
    {          SCAN_LD_OCP2_N, OUTPUT,         ACT_LO, "SCAN_LD_OCP2_N"},
    {           SCAN_IN_OCP_2, INPUT,          ACT_HI, "SCAN_DATA_IN_OCP_2"},      // "in" from NIC 3.0 card (baseboard perspective)

    {          SCAN_CLK_OCP_2, OUTPUT,         ACT_LO, "SCAN_CLK_OCP_2"},
    {           SCAN_OUT_OCP2, OUTPUT,         ACT_HI, "SCAN_DATA_OUT_OCP2"},     // "out" to NIC 3.0 card
};

uint16_t      static_pin_count = sizeof(staticPins) / sizeof(pin_mgt_t);

typedef struct {
    uint8_t     bitNo;
    char        bitName[20];
	uint8_t		value;
} scan_data_t;

// NOTE: This table is processed aligning with bits 31..0
// as the scan shift register is processed left to right
scan_data_t     scanBitData[] = {
    // Byte 0
    {7, "0.7 FAN_ON_AUX", 0},
    {6, "0.6 TEMP_CRIT_N", 0},
    {5, "0.5 TEMP_WARN_N", 0},
    {4, "0.4 WAKE_N", 0},
    {3, "0.3 PRSNTB[3]_P#", 0},
    {2, "0.2 PRSNTB[2]_P#", 0},
    {1, "0.1 PRSNTB[1]_P#", 0},
    {0, "0.0 PRSNTB[0]_P#", 0},

    // Byte 1
    {15, "1.7 LINK_SPDB_P2#", 0},
    {14, "1.6 LINK_SPDA_P2#", 0},
    {13, "1.5 ACT_P1#", 0},
    {12, "1.4 LINK_SPDB_P1#", 0},
    {11, "1.3 LINK_SPDA_P1#", 0},
    {10, "1.2 ACT_PO#", 0},
    {9, "1.1 LINK_SPDB_PO#", 0},
    {8, "1.0 LINK_SPDA_PO#", 0},

    // Byte 2
    {23, "2.7 LINK_SPDA_P5#", 0},
    {22, "2.6 ACT_P4#", 0},
    {21, "2.5 LINK_SPDB_P4#", 0},
    {20, "2.4 LINK_SPDA_P4#", 0},
    {19, "2.3 ACT_P3#", 0},
    {18, "2.2 LINK_SPDB_P3#", 0},
    {17, "2.1 LINK_SPDA_P3#", 0},
    {16, "2.0 ACT_P2#", 0},

    // Byte 3
    {31, "3.7 ACT_P7#"},
    {30, "3.6 LINK_SPDB_P7#", 0},
    {29, "3.5 LINK_SPDA_P7#", 0},
    {28, "3.4 ACT_P6#", 0},
    {27, "3.3 LINK_SPDB_P6#", 0},
    {26, "3.2 LINK_SPDA_P6#", 0},
    {25, "3.1 ACT_P5#", 0},
    {24, "3.0 LINK_SPDB_P5#", 0},
};

static char             outBfr[OUTBFR_SIZE];
uint8_t                 pinStates[PINS_COUNT] = {0};

// Prototypes
void timers_scanChainCapture(void);
void writePin(uint8_t pinNo, uint8_t value);
void readAllPins(void);

/**
  * @name   configureIOPins
  * @brief  configure all I/O pins
  * @param  None
  * @retval None
  */
void configureIOPins(void)
{
  pin_size_t        pinNo;

  for ( int i = 0; i < static_pin_count; i++ )
  {
      pinNo = staticPins[i].pinNo;
      pinMode(pinNo, staticPins[i].pinFunc);

      if ( staticPins[i].pinFunc == OUTPUT )
      {
          // increase drive strength on output pins
          // see ttf/variants.cpp for the data in g_APinDescription[]
          // NOTE: this will source 7mA, sink 10mA
          PORT->Group[g_APinDescription[pinNo].ulPort].PINCFG[g_APinDescription[pinNo].ulPin].bit.DRVSTR = 1;

          // deassert pin
          writePin(pinNo, (staticPins[i].activeState == ACT_LO) ? 1 : 0);
      }
  }
}

//===================================================================
//                    READ, WRITE COMMANDS
//===================================================================

/**
  * @name   readPin
  * @brief  wrapper to digitalRead via pinStates[]
  * @param  pinNo   Arduino pin # to read
  * @retval bool    pin state
  */
bool readPin(uint8_t pinNo)
{
    uint8_t         index = getPinIndex(pinNo);

    // if requested pin is an input, read that pin; else the
    // latest value written will be in pinStates[]
    if ( staticPins[index].pinFunc == INPUT )
        pinStates[index] = digitalRead((pin_size_t) pinNo);

    return(pinStates[index]);
}

/**
  * @name   writePin
  * @brief  wrapper to digitalWrite via pinStates[]
  * @param  pinNo = Arduino pin #
  * @param  value = value to write 0 or 1
  * @retval None
  */
void writePin(uint8_t pinNo, uint8_t value)
{
    value = (value == 0) ? 0 : 1;           // force value to boolean
    digitalWrite(pinNo, value);
    pinStates[getPinIndex(pinNo)] = value;
}

/**
  * @name   readCmd
  * @brief  read an I/O pin
  * @param  arg not used
  * @param  tokens[1] = Arduino pin #
  * @retval 0=OK 1=pin # not found
  * @note   displays pin info
  */
int readCmd(int arg)
{
    uint8_t       pinNo = atoi(tokens[1]);
    uint8_t       index = getPinIndex(pinNo);

    if ( isCardPresent(currentSlot) == false )
    {
        sprintf(outBfr, "NIC card in slot %u is not present; cannot read an I/O pin", currentSlot);
        terminalOut(outBfr);
        return(1);
    }

    if ( pinNo > PINS_COUNT )
    {
        terminalOut( "Invalid pin number; please use Arduino numbering");
        return(1);
    }

    (void) readPin(pinNo);
    sprintf(outBfr, "%s Pin %d slot %u (%s) = %d", (staticPins[index].pinFunc == INPUT) ? "Input" : "Output", 
            pinNo, currentSlot, getPinName(pinNo), pinStates[index]);
    terminalOut(outBfr);
    return(0);
}

/**
  * @name   writeCmd
  * @brief  write a pin with 0 or 1
  * @param  arg 1 Arduino pin #
  * @param  arg 2 value to write
  * @retval None
  */
int writeCmd(int argCnt)
{
    uint8_t     pinNo = atoi(tokens[1]);
    uint8_t     value = atoi(tokens[2]);
    uint8_t     index = getPinIndex(pinNo);

    if ( isCardPresent(currentSlot) == false )
    {
        sprintf(outBfr, "NIC card not present in selected slot %u; no power info available", currentSlot);
        terminalOut(outBfr);
        return(1);
    }

    if ( pinNo > PINS_COUNT || index == -1 )
    {
        terminalOut( "Invalid pin number; use 'pins' command for help.");
        return(1);
    }    

    if ( staticPins[index].pinFunc == INPUT )
    {
        terminalOut( "Cannot write to an input pin! Use 'pins' command for help.");
        return(1);
    }  

    if ( value != 0 && value != 1 )
    {
        terminalOut( "Invalid pin value; please enter either 0 or 1");
        return(1);
    }

    writePin(pinNo, value);

    sprintf(outBfr, "Wrote %d to pin # %d slot %u (%s)", value, pinNo, currentSlot, (char *) getPinName(pinNo));
    terminalOut(outBfr);
    return(0);
}

/**
  * @name   getPinChar
  * @brief  get symbol that defines I/O pin direction
  * @param  None
  * @retval 0
  */
char getPinChar(int index)
{
    if ( staticPins[index].pinFunc == INPUT )
        return('<');
    else if ( staticPins[index].pinFunc == OUTPUT )
        return('>');
    else
        return('=');
}

/**
  * @name   pinCmd
  * @brief  display I/O pins
  * @param  argCnt = CLI arg count
  * @retval None
  */
int pinCmd(int arg)
{
    int         count = static_pin_count;
    int         index = 0;
    uint8_t     line_count = 1;
    uint8_t     present_1 = isCardPresent(1);
    uint8_t     present_2 = isCardPresent(2);
    uint8_t     powered_1 = isCardPowered(1);
    uint8_t     powered_2 = isCardPowered(2);

    if ( present_1 == false && present_2 == false )
    {
        terminalOut( "No card detected in either OCP slot; no pin info available");
        return(1);
    }

    // at least one card is present
    terminalOut( " ");
    if ( present_1 == false )
        terminalOut( "Card in slot 1 not present, card signals are invalid");
    else if ( powered_1 == false )
        terminalOut( "Card in slot 1 not powered, some signals may be invalid");
    else
        terminalOut( "Card in slot 1 present and powered");

    if ( present_2 == false )
        terminalOut( "Card in slot 2 not present, card signals are invalid");
    else if ( powered_2 == false )
        terminalOut( "Card in slot 2 not powered, some signals may be invalid");
    else
        terminalOut( "Card in slot 2 present and powered");


    terminalOut( " ");

    terminalOut( " #           Pin Name   D/S         #        Pin Name      D/S ");
    terminalOut( "--------------------------------------------------------------- ");

	readAllPins();
	
    while ( count > 0 )
    {
        // don't show scan chain pins, meaningless in pin display context
        if ( strncmp(staticPins[index].name, "SCAN_", 4) == 0 )
        {
            count--;
            index++;
            continue;
        }

      if ( count == 1 )
      {
          sprintf(outBfr, "%2d %20s %c %d ", staticPins[index].pinNo, staticPins[index].name,
                  getPinChar(index), readPin(staticPins[index].pinNo));
          SHOW();
          break;
      }
      else
      {
          sprintf(outBfr, "%2d %20s %c %d        %2d %20s %c %d ", 
                  staticPins[index].pinNo, staticPins[index].name, 
                  getPinChar(index), readPin(staticPins[index].pinNo),
                  staticPins[index+1].pinNo, staticPins[index+1].name, 
                  getPinChar(index+1), readPin(staticPins[index+1].pinNo));
          SHOW();
          count -= 2;
          index += 2;
      }

      // insert a blank line after every group of 4 to make screen easier to read
      if ( ++line_count > 4 )
      {
        terminalOut("\r\n");
        line_count = 1;
      }
    }

    terminalOut( "\r\n    D/S = Direction/State; < input, > output; _N = active low");
    return(0);
}

//===================================================================
//                         Status Display Screen
//===================================================================

/**
  * @name   padBuffer
  * @brief  pad outBfr with spaces 
  * @param  pos = position to start padding at in 'outBfr'
  * @retval None
  */
 char *padBuffer(int pos)
 {
    int         leftLen = strlen(outBfr);
    int         padLen = pos - leftLen;
    char        *s;

    s = &outBfr[leftLen];
    memset((void *) s, ' ', padLen);
    s += padLen;
    return(s);
 }

/**
  * @name   readAllPins
  * @brief  read all I/O pins into pinStates[]
  * @param  None
  * @retval None
  */
void readAllPins(void)
{
    for ( int i = 0; i < static_pin_count; i++ )
    {
        (void) readPin(staticPins[i].pinNo);
    }
}

#define STATUS_ROW_1		3

/**
  * @name   statusCmd
  * @brief  display status screen
  * @param  argCnt = number of CLI arguments
  * @retval None
  */
int statusCmd(int arg)
{
    uint16_t        count = EEPROMData.status_delay_secs;
    bool            oneShot = (count == 0) ? true : false;
	bool			slot1 = isCardPresent(1);
	bool			slot2 = isCardPresent(2);
	uint8_t			row = STATUS_ROW_1;

    if ( slot1 == false && slot2 == false )
    {
        sprintf(outBfr, "NIC card snot present; no power info available", currentSlot);
        terminalOut(outBfr);
        return(1);
    }

    while ( 1 )
    {
        readAllPins();

        CLR_SCREEN();
        CURSOR(1, 30);
        displayLine((char *) "TTF DSFF Status Display");

		row = STATUS_ROW_1;

		// LEFT COL
		// --------------------------------------------------------------
        CURSOR(row++,1);
        sprintf(outBfr, "TEMP WARN           %d", readPin(TEMP_WARN));
        displayLine(outBfr);

		CURSOR(row++,1);
        sprintf(outBfr, "TEMP CRIT           %u", readPin(TEMP_CRIT));
        displayLine(outBfr);

        CURSOR(row++,1);
        sprintf(outBfr, "FAN ON AUX          %u", readPin(FAN_ON_AUX));
        displayLine(outBfr);

        CURSOR(row++,1);
		sprintf(outBfr, "NCSI_RST_N          %d", readPin(NCSI_RST_N));
        displayLine(outBfr);

        CURSOR(row++,1);
		sprintf(outBfr, "NCSI_RST_OCP2_N     %d", readPin(NCSI_RST_OCP2_N));
        displayLine(outBfr);

        CURSOR(row++,1);
        sprintf(outBfr, "AUX_EN              %d", readPin(AUX_PWR_EN));
        displayLine(outBfr); 

        CURSOR(row++,1);
        sprintf(outBfr, "MAIN_EN             %d", readPin(MAIN_PWR_EN));
        displayLine(outBfr); 

        CURSOR(row++,1);
        sprintf(outBfr, "AUX_EN_OCP2         %d", readPin(AUX_EN_OCP2));
        displayLine(outBfr);  

        CURSOR(row++,1);
        sprintf(outBfr, "MAIN_EN_OCP2        %d", readPin(MAIN_EN_OCP2));
        displayLine(outBfr);

		CURSOR(row++, 1);
        sprintf(outBfr, "NIC_PWR_GOOD_OCP1   %d", readPin(NIC_PWR_GOOD_OCP1));
        displayLine(outBfr);

		// RIGHT COL
		// --------------------------------------------------------------
		row = STATUS_ROW_1;

        CURSOR(row++,56);
        sprintf(outBfr, "PRSNTB1 [3:0]  %u%u%u%u %s", readPin(PRSNTB3_N), readPin(PRSNTB2_N), 
                readPin(PRSNTB1_N), readPin(PRSNTB0_N), isCardPresent(1) ? "CARD" : "VOID");
        displayLine(outBfr);

        CURSOR(row++,56);
        sprintf(outBfr, "PRSNTB2 [3:0]  %u%u%u%u %s", readPin(PRSNTB3_OCP2_N), readPin(PRSNTB2_OCP2_N), 
                readPin(PRSNTB1_OCP2_N), readPin(PRSNTB0_OCP2_N), isCardPresent(2) ? "CARD" : "VOID");
        displayLine(outBfr);

        CURSOR(row++,56);
        sprintf(outBfr, "ATX_PWR_OK          %u", readPin(ATX_PWR_OK));
        displayLine(outBfr);

        CURSOR(row++,56);
        sprintf(outBfr, "BRD VERS [1:0]      %u%u", readPin(BRD_VER_1), readPin(BRD_VER_0));
        displayLine(outBfr);

        CURSOR(row++,56);
        sprintf(outBfr, "PWRBRK_N            %d", readPin(PWRBRK_N));
        displayLine(outBfr);

        CURSOR(row++,56);
        sprintf(outBfr, "PWRBRK_OCP2_N       %u", readPin(PWRBRK_OCP2_N));
        displayLine(outBfr);

        CURSOR(row++,56);
        sprintf(outBfr, "WAKE_N              %d", readPin(WAKE_N));
        displayLine(outBfr);

        CURSOR(row++,56);
        sprintf(outBfr, "PERST0_N            %d", readPin(PERST0_N));
        displayLine(outBfr);

        CURSOR(row++, 56);
		if ( slot2 )
			sprintf(outBfr, "PERST4_OCP2_N       %d", readPin(PERST4_OCP2_N));
		else
        	sprintf(outBfr, "PERST4_OCP2_N       %c", '?');
        displayLine(outBfr);

		CURSOR(row++,56);
		if ( slot2 )
			sprintf(outBfr, "NIC_PWR_GOOD_OCP2   %d", readPin(NIC_PWR_GOOD_OCP2));
		else
        	sprintf(outBfr, "NIC_PWR_GOOD_OCP2   %c", '?');
        displayLine(outBfr);

		// if sdelay is 0 exit now
        if ( oneShot )
        {
            CURSOR(++row,1);
            terminalOut("\r\nStatus delay 0, set sdelay to nonzero for this screen to loop.");
            return(0);
        }

        CURSOR(24, 24);
        displayLine((char *) "Hit any key to exit this display");

		// 1 sec loop checking for user key press - executed sdelay times
        while ( count-- > 0 )
        {
            if ( SerialUSB.available() )
            {
                // flush any user input and exit
                (void) SerialUSB.read();

                while ( SerialUSB.available() )
                {
                    (void) SerialUSB.read();
                }

// v1.1.1 leave data on screen upon exit
//                CLR_SCREEN();
                return(0);
            }

            delay(1000);
        }

		// refresh the 1 sec loop counter
        count = EEPROMData.status_delay_secs;
    }

    return(0);

} // statusCmd()


/**
  * @name   getPinName
  * @brief  get name of pin
  * @param  Arduino pin number
  * @retval pointer to name or 'unknown' if not found
  */
const char *getPinName(int pinNo)
{
    for ( int i = 0; i < static_pin_count; i++ )
    {
        if ( pinNo == staticPins[i].pinNo )
            return(staticPins[i].name);
    }

    return("Unknown");
}

/**
  * @name   getPinIndex
  * @brief  get index into static/dynamic pin arrays
  * @param  Arduino pin number
  * @retval None
  */
int8_t getPinIndex(uint8_t pinNo)
{
    for ( int i = 0; i < static_pin_count; i++ )
    {
        if ( staticPins[i].pinNo == pinNo )
            return(i);
    }

    return(-1);
}

/**
  * @name   set_help
  * @brief  help for set command
  * @param  None
  * @retval None
  */
void set_help(void)
{
    terminalOut( "\nFLASH (Simulated EEPROM) Parameters are:");
    sprintf(outBfr, "  sdelay - status display delay in seconds; current: %u max: %u", EEPROMData.status_delay_secs, SDELAY_MAX);
    SHOW();
    sprintf(outBfr, "  pdelay - power up sequence delay in milliseconds; current: %u max: %u", EEPROMData.pwr_seq_delay_msec, PDELAY_MAX);
	SHOW();

    terminalOut( "\n'set <parameter> <value>' sets a parameter from list above to <value>");
    terminalOut( "  value must be an integer");

    // TODO add more set command help here
}

/**
 * @brief Validates that a string represents a valid unsigned integer 
 *        within the specified maximum value.
 *
 * This function checks that the input string is non-null, contains only 
 * digit characters ('0'–'9'), and converts cleanly to an unsigned integer
 * without exceeding the given max_value. Leading zeros are allowed.
 *
 * @param input       Pointer to null-terminated input string (e.g., tokens[n])
 * @param max_value   Maximum allowed unsigned integer value
 * @param out_value   Pointer to store the validated result if successful
 *
 * @return true       If the input is a valid unsigned integer ≤ max_value
 * @return false      If input is null, contains non-digit characters,
 *                    fails conversion, or exceeds max_value
 * @note			  Only supports integers; both settings have a max of 120 (2 min)
 */
bool validate_unsigned_input(const char *input, unsigned int max_value, unsigned int *out_value)
{
    if (!input || !*input)
        return false;

    // Verify all characters are digits
    for (const char *p = input; *p; ++p)
    {
        if (!isdigit((unsigned char)*p))
            return false;
    }

    // Convert to unsigned long
    char *endptr = NULL;
    unsigned long val = strtoul(input, &endptr, 10);

    // Sanity check conversion
    if (*endptr != '\0' || val > max_value || val > UINT_MAX)
        return false;

    *out_value = (unsigned int) val;
    return true;
}

/**
  * @name   setCmd
  * @brief  Set a parameter (seeing) in FLASH
  * @param  arg 1 = parameter name
  * @param  arg 2 = value to set
  * @retval 0
  * @note   no args shows help w/current values
  * @note   simulated EEPROM is called FLASH to the user
  * @note   only integers are supported
  */
int setCmd(int argCnt)
{
    char          *parameter = tokens[1];
    const char	  *valueEntered = tokens[2];
    unsigned int  iValue;
    bool          isDirty = false;

    if ( argCnt == 0 )
    {
		EEPROM_Dump();
        set_help();
        return(0);
    }
    else if ( argCnt != 2 )
    {
        set_help();
        return(0);
    }

    if ( strcmp(parameter, "sdelay") == 0 )
    {
        if ( validate_unsigned_input(valueEntered, SDELAY_MAX, &iValue) == false )
		{
			sprintf(outBfr, "Invalid entry for 'sdelay' max value is %u", SDELAY_MAX);
			SHOW();
			return(1);
		}

        if (EEPROMData.status_delay_secs != iValue )
        {
          isDirty = true;
          EEPROMData.status_delay_secs = iValue;
        }
    }
    else if ( strcmp(parameter, "pdelay") == 0 )
    {
        if ( validate_unsigned_input(valueEntered, PDELAY_MAX, &iValue) == false )
		{
			sprintf(outBfr, "Invalid entry for 'pdelay' max value is %u", PDELAY_MAX);
			SHOW();
			return(1);
		}

        if (EEPROMData.pwr_seq_delay_msec != iValue )
        {
          isDirty = true;
          EEPROMData.pwr_seq_delay_msec = iValue;
        }
    }
    else
    {
        terminalOut( "Invalid parameter name");
        set_help();
        return(1);
    }

    if ( isDirty == true )
	{
        EEPROM_Save();
		sprintf(outBfr, "Set %s to %s", parameter, valueEntered);
		SHOW();
	}
	else
	{
		terminalOut("Value entered matches FLASH contents; no change committed");
	}

    return(0);

} // setCmd()

/**
 * @name		findPinEntry
  * @brief  	locate entry in table corresponding to bit # 0..31 of scan chain register
  * @param  	bit_no		bit number to search for in table entries
  * @retval 	unsigned    index 0..31 into table, else 0xff if not found
  * @note   	table is organized in the order the bits are in 31..0 
  * @warning 	caller must check return value to avoid overrunning table
  */
unsigned findPinEntry(unsigned bit_no)
{
	for ( unsigned i = 0; i < 32; i++ )
	{
		if ( scanBitData[i].bitNo == bit_no )
		{
			return(i);
		}
	}

	return(0xff);
}

/**
  * @name   queryScanChain
  * @brief  extract info from scan chain output
  * @param  displayResults  true to display results, else false
  * @retval uint32_t    32 bits of scan chain data received
  */
uint32_t queryScanChain(bool displayResults, bool use_1_column)
{
    uint8_t             shift = 31;                     // starting bit # for shift operations
    char                *s = outBfr;                    // pointer to output buffer
    const char          fmt[] = "%-20s %d    ";     // output format string
	const unsigned		fmtSize = 26;					// pre-calculated final length of fmt
    unsigned            i = 0;                          // indexer
	unsigned			ndx = 0;						// used to locate a pin in the table

    // clock and capture scan chain data into scanShiftRegister_0
    timers_scanChainCapture();

    if ( displayResults == true )
	{
		sprintf(outBfr, "scan chain shift register 0: %08X", (unsigned int) scanShiftRegister_0);
		terminalOut(outBfr);

		// WARNING: This code below expects the entries in scanBitData[] to be in order of 31..0
		// to align with incoming shifted bits from SCAN_DATA_IN
		// first step is to load the table with the bit values from the shift register
		while ( i < 32 )
		{
			scanBitData[i].value = (scanShiftRegister_0 & (1 << shift--)) ? 1 : 0;
			i++;
		}

		// final step is to display in the order of 0.0 - 0.7, 1.0 - 1.7 ...
		// the order of search 0..31 is not relevant; important is to search
		// the entire table looking for bit numbers 0..31. table is not
		// ordered that way because it aligns with scan register 31..0 but
		// also in order of 0.7 .. 0.0 which is inverted bit 7 then bit 0
		// but desire is bit 0 to bit 7
		i = 0;
		while ( i < 32 )
		{
			// left column
			ndx = findPinEntry(i);
			if ( ndx == 0xFF )
				break;

			sprintf(s, fmt, scanBitData[ndx].bitName, scanBitData[ndx].value);
			s += fmtSize;
			i++;

			if ( use_1_column == false )
			{
				// right column or next line if use 1 column was specified
				ndx = findPinEntry(i);
				if ( ndx == 0xFF )
					break;
				sprintf(s, fmt, scanBitData[ndx].bitName, scanBitData[ndx].value);

				// increment s pointer to end of format string and add a NULL
				i++;
				s += fmtSize;
			}

			*s = 0;

			SHOW();
			s = outBfr;
		}
	}

    return(scanShiftRegister_0);
    
} // queryScanChain()

/**
  * @name   pwrCmdHelp
  * @brief  display help for the power command
  * @param  None
  * @retval None
  */
static void pwrCmdHelp(void)
{
    terminalOut( "Usage: power <up | down | status> <main | aux | card> applies to current slot");
    terminalOut( "  'power status' requires no argument and shows the power status of NIC card");
    terminalOut( "  main = MAIN_EN to NIC card; aux = AUX_EN to NIC card; ");
    terminalOut( "  card = AUX_EN=1 then pdelay msecs then MAIN_EN=1; see 'set' command for pdelay");
}

/**
  * @name   isCardPowered
  * @brief  determine if card in slot is powered up
  * @param  slot 1 or 2
  * @retval true if the power good signal is true for that slot
  * @note   while the logic of this function is similar to code in pwrCmd() it has a different context
  */
bool isCardPowered(uint8_t slot)
{
    bool            isPowered = false;
    uint8_t         mainPin;
    uint8_t         auxPin;
    uint8_t         pwrGoodPin;
    uint8_t         mainPinValue;
    uint8_t         auxPinValue;
    uint8_t         pwrGoodPinValue;

    if ( slot == 1 )
    {
        mainPin = MAIN_PWR_EN;
        auxPin = AUX_PWR_EN;
        pwrGoodPin = NIC_PWR_GOOD_OCP1;
    }
    else
    {
        mainPin = MAIN_EN_OCP2;
        auxPin = AUX_EN_OCP2;
        pwrGoodPin = NIC_PWR_GOOD_OCP2;
    }

    // read relevent pins for selected slot
    mainPinValue = readPin(mainPin);
    auxPinValue = readPin(auxPin);
    pwrGoodPinValue = readPin(pwrGoodPin);

    // all 3 conditions must be met for NIC card to be considered powered up
    if (  mainPinValue == 1 &&  auxPinValue == 1 && pwrGoodPinValue == 1 )
        isPowered = true;

    return(isPowered);
}

/**
  * @name   pwrCmd
  * @brief  Control AUX and MAIN power to NIC 3.0 board
  * @param  argCnt  number of arguments
  * @param  tokens[1]  up, down or status
  * @param  tokens[2]   main, aux or card
  * @retval 0   OK
  * @retval 1   error
  * @note   Delay is changed with 'set pdelay <msec>'
  * @note   power <up|down|status> <main|aux|board> status has no 2nd arg
  * @note   the logic of selecting slot-specific pins cannot be done in isCardPowered()
  *         because the pin numbers and pin values are needed in the power up/down logic
  */
int pwrCmd(int argCnt)
{
    int             rc = 0;
    bool            isPowered = false;
    uint8_t         mainPin;
    uint8_t         auxPin;
    uint8_t         pwrGoodPin;
    uint8_t         mainPinValue;
    uint8_t         auxPinValue;
    uint8_t         pwrGoodPinValue;
    const char      *pwrPinString;
    const char      *mainPinString;
    const char      *auxPinString;

    if ( argCnt == 0 )
    {
        pwrCmdHelp();
        return(1);
    }

    if ( isCardPresent(currentSlot) == false )
    {
        sprintf(outBfr, "NIC card not present in selected slot %u; no power info available", currentSlot);
        terminalOut(outBfr);
        return(1);
    }

    // configure pins to use based on slot selected
    // NOTE: invalid slot cannot be selected in CLI
    if ( currentSlot == 1 )
    {
        mainPin = MAIN_PWR_EN;
        auxPin = AUX_PWR_EN;
        pwrGoodPin = NIC_PWR_GOOD_OCP1;
        pwrPinString = "NIC_PWR_GOOD_OCP1";
        mainPinString = "MAIN_PWR_EN";
        auxPinString = "AUX_PWR_EN";
    }
    else
    {
        mainPin = MAIN_EN_OCP2;
        auxPin = AUX_EN_OCP2;
        pwrGoodPin = NIC_PWR_GOOD_OCP2;
        pwrPinString= "NIC_PWR_GOOD_OCP2";
        mainPinString = "MAIN_EN_OCP2";
        auxPinString = "AUX_EN_OCP2";
    }

    // read relevent pins for selected slot
    mainPinValue = readPin(mainPin);
    auxPinValue = readPin(auxPin);
    pwrGoodPinValue = readPin(pwrGoodPin);

    // all 3 conditions must be met for NIC card to be considered powered up
    if (  mainPinValue == 1 &&  auxPinValue == 1 && pwrGoodPinValue == 1 )
        isPowered = true;

    if ( argCnt == 1 )
    {
        if ( strcmp(tokens[1], "status") == 0 )
        {
            sprintf(outBfr, "Status: card in slot %u is powered %s", currentSlot, (isPowered) ? "up" : "down");
            SHOW();
            return(rc);
        }
        else
        {
            terminalOut( "Incorrect number of command arguments");
            pwrCmdHelp();
            return(1);
        }
    }
    else if ( argCnt != 2 )
    {
        terminalOut( "Incorrect number of command arguments");
        pwrCmdHelp();
        return(1);
    }

    if ( strcmp(tokens[1], "up") == 0 )
    {
        if ( strcmp(tokens[2], "card") == 0 )
        {
            if ( isPowered == false )
            {
				if ( currentSlot == 2 && readPin(AUX_PWR_EN) == 0 )
				{
					// hardware restricts card 2 from powering up unless AUX on card is on
					terminalOut("Cannot power up slot 2 card unless slot 1 card AUX is on");
					return(1);
				}

                sprintf(outBfr, "Starting NIC slot %u power up sequence, delay = %d msec", currentSlot, EEPROMData.pwr_seq_delay_msec);
                SHOW();

                // sequence card power: AUX then delay then MAIN
                writePin(auxPin, 1);
                delay(EEPROMData.pwr_seq_delay_msec);
                writePin(mainPin, 1);

                // NIC card takes a bit of time to power up
                delay(50);
                if ( readPin(pwrGoodPin) )
                    terminalOut( "Power up sequence complete");
                else
                {
                    sprintf(outBfr, "Power up sequence failed; %s = 0", pwrPinString);
                    SHOW();
                    return(1);
                }

                terminalOut( "Waiting for scan chain data...");
                delay(2000);

                // first scan is dummy data to clock, second is real data
                queryScanChain(false, false);
                queryScanChain(true, false);
            }
            else
            {
                terminalOut( "Power is already up on NIC card");
            }
        }
        else if ( strcmp(tokens[2], "main") == 0 )
        {
            if ( mainPinValue == 1 )
            {
                sprintf(outBfr, "%s is already 1", mainPinString);
                SHOW();
                return(0);
            }
            else
            {
                writePin(mainPin, 1);
                sprintf(outBfr, "Set %s to 1", mainPinString);
                SHOW();
                return(0);
            }
        }
        else if ( strcmp(tokens[2], "aux") == 0 )
        {
            if ( auxPinValue == 1 )
            {
                sprintf(outBfr, "%s is already 1", auxPinString);
                SHOW();
                return(0);
            }
            else
            {
                writePin(auxPin, 1);
                sprintf(outBfr, "Set %s to 1", auxPinString);
                SHOW();
                return(0);
            }
        }
        else
        {
            terminalOut( "Invalid argument");
            pwrCmdHelp();
            return(1);
        }
    }
    else if ( strcmp(tokens[1], "down") == 0 )
    {
        if ( strcmp(tokens[2], "card") == 0 )
        {
            if ( isPowered == true )
            {
                writePin(mainPin, 0);
                writePin(auxPin, 0);
                delay(100);

                // all 3 pins should go to zer0 when card is powered down
                if ( readPin(pwrGoodPin) == 0 && readPin(auxPin) == 0 && readPin(mainPin) == 0 )
                    terminalOut( "Power down sequence complete");
                else
                    terminalOut( "Power down failed; use 'pins' command to view pin states");
            }
            else
            {
                terminalOut( "Power is already down on NIC card");
            }
        }
        else if ( strcmp(tokens[2], "main") == 0 )
        {
            if ( mainPinValue == 0 )
            {
                sprintf(outBfr, "%s is already 0", mainPinString);
                SHOW();
                return(0);
            }
            else
            {
                writePin(mainPin, 0);
                sprintf(outBfr, "Set %s to 0", mainPinString);
                SHOW();
                return(0);
            }
        }
        else if ( strcmp(tokens[2], "aux") == 0 )
        {
            if ( auxPinValue == 0 )
            {
                sprintf(outBfr, "%s is already 0", auxPinString);
                SHOW();
                return(0);
            }
            else
            {
                writePin(auxPin, 0);
                sprintf(outBfr, "Set %s to 0", auxPinString);
                SHOW();
                return(0);
            }
        }
        else
        {
            terminalOut( "Invalid argument");
            pwrCmdHelp();
            return(1);
        }
    }
    else
    {
        terminalOut( "Invalid subcommand: use 'up', 'down' or 'status'");
        rc = 1;
    }

    return(rc);
}

/**
  * @name   versCmd
  * @brief  Displays firmware version
  * @param  arg not used
  * @retval None
  */
int versCmd(int arg)
{
    sprintf(outBfr, "Firmware version %s built on %s at %s", VERSION_ID, BUILD_DATE, BUILD_TIME);
    SHOW();
    return(0);
}

void i2cHelp(void)
{
    terminalOut( "I2C bus numbering per PCA9546 pinout: 0=OCP slot 1, 1=OCP slot 2");
    sprintf(outBfr, "'i2c sel [0-%u]' selects I2C bus from PCA9546", MAX_I2C_BUS_NUM);
    SHOW();
    sprintf(outBfr, "'i2c scan' scans the selected I2C bus, currently %u (OCP slot %u)", currentI2C_Bus, currentSlot);
    SHOW();
}

/**
  * @name   selI2CBus
  * @brief  Select an I2C bus via PCA9546 
  * @param  None
  * @retval None
  * @note   uses I2C bus number in global currentI2C_Bus 
  * @warning not to be confused with MCU I2C channels on SERCOMs
  */
void selI2CBus(void)
{
    sprintf(outBfr, "Initializing PCA9546 for channel %u", currentI2C_Bus);
    SHOW();
    SerialUSB.flush();

    Wire.beginTransmission(PCA9546_ADDR);
    Wire.write(currentI2C_Bus + 1);              // bus channels are ordinal 1=bus 1, etc.             
    Wire.endTransmission();
    delay(500);
    sprintf(outBfr, "  PCA9546 initialized for channel %u", currentI2C_Bus);
    SHOW();
}

/**
  * @name   i2cCmd
  * @brief  I2C functionality
  * @param  tokens[1]  sub-command: sel, scan
  * @param  tokens[2]  if sel sub-command, bus # N/A for scan sub-command
  * 
  * @retval N/A
  */
int i2cCmd(int argCnt)
{
    int         chSel;

    if ( argCnt == 0 )
    {
        i2cHelp();
        return(1);
    }

    // sel 0|1 initializes PCA9546 for that channel #
    if ( strcmp(tokens[1], "sel") == 0 )
    {
        if ( argCnt != 2 )
        {
            terminalOut( "Not enough arguments for 'sel' sub-command");
            i2cHelp();
            return(1);
        }

        chSel = atoi(tokens[2]);
        if ( chSel < 0 || chSel > MAX_I2C_BUS_NUM )
        {
            sprintf(outBfr, "Invalid channel '%u'", chSel);
            SHOW();
            i2cHelp();
            return(1);
        }

        currentI2C_Bus = chSel;
        selI2CBus();
        return(0);
    }

    if ( argCnt != 1 )
    {
        terminalOut( "Too many arguments");
        i2cHelp();
        return(1);
    }

    if ( strcmp(tokens[1], "scan") == 0 )
    {
        debug_scan();
    }

    return(0);

} // i2CCmd()

/**
  * @name   isCardPresent
  * @brief  Determine if NIC card is present in a slot
  * @param  slot    slot number 1 or 2
  * @retval true if card present, else false
  * @warning assumes slot arg has been validated!
  */
bool isCardPresent(uint8_t slot)
{
    uint8_t         present;

    if ( slot == 1 )
    {
        present = readPin(PRSNTB0_N);
        present |= (readPin(PRSNTB1_N) << 1);
        present |= (readPin(PRSNTB2_N) << 2);
        present |= (readPin(PRSNTB3_N) << 3);
    }
    else
    {
        present = readPin(PRSNTB0_OCP2_N);
        present |= (readPin(PRSNTB1_OCP2_N) << 1);
        present |= (readPin(PRSNTB2_OCP2_N) << 2);
        present |= (readPin(PRSNTB3_OCP2_N) << 3);
    }    

    // if all pins are 1 no card is present because all cards
    // ground at least one pin when inserted into a slot
    if ( present == 0xF )
        return(false);
    
    return(true);
}


/**
  * @name   scanCmd
  * @brief  implement scan command
  * @param  argCnt  not used
  * @retval int 0=OK, 1=error
  */
int scanCmd(int argCnt)
{
	bool		single_column = false;

	if ( argCnt == 1 )
	{
		if ( strcmp(tokens[1], "col") == 0 )
			single_column = true;
	}

    if ( isCardPresent(currentSlot) && isCardPowered(currentSlot) )
    {
        queryScanChain(false, single_column);
        queryScanChain(true, single_column);
    }
    else
    {
        sprintf(outBfr, "NIC card not present/powered in slot %u; cannot query scan chain", currentSlot);
        SHOW();
    }

    return(0);
}

/**
  * @name   slotCmd
  * @brief  show or select NIC card slot
  * @param  argCnt  1 if selecting card
  * @retval int 0=OK, 1=error
  */
int slotCmd(int argCnt)
{
    int             temp;

    if ( argCnt == 0 )
    {
        sprintf(outBfr, "Current slot selected is %u", currentSlot);
        SHOW();
        terminalOut( "  Use 'slot [1-2]' command to select a NIC card slot 1 or 2");
        return(0);
    }

    if ( argCnt != 1 )
    {
        sprintf(outBfr, "Invalid argument count, 'slot [1-2]' with one arg is correct format");
        SHOW();
        return(1);
    }

    // convert and validate the slot number
    temp = atoi(tokens[1]);
    if ( temp == 1 || temp == 2 )
    {
        // require that a card be present in a slot in order to switch to that slot
        if ( isCardPresent(temp) == false )
        {
            sprintf(outBfr, "No card present in slot %u, cannot switch to that slot", temp);
            SHOW();
            return(1);
        }

        currentSlot = (uint8_t) temp;

        // for convenience, also change the I2C bus for the new slot (bus is ordinal numbered)
        currentI2C_Bus = temp - 1;
        selI2CBus();
        sprintf(outBfr, "Slot changed to %u, I2C bus changed to %u", currentSlot, currentI2C_Bus);
        SHOW();
        debug_scan();
        return(0);
    }

    sprintf(outBfr, "Invalid slot number '%u'; use 1 or 2", temp);
    SHOW();
    return(1);
}

int cardsCmd(int argCnt)
{
	bool 		card1 = false, card2 = false;
	uint8_t		present1, present2;

	// refactored to enable easier test automation than using
	// isCardPresent() - much of this code below is the same

	present1 = readPin(PRSNTB0_N);
	present1 |= (readPin(PRSNTB1_N) << 1);
	present1 |= (readPin(PRSNTB2_N) << 2);
	present1 |= (readPin(PRSNTB3_N) << 3);
	if ( present1 != 0x0F )
		card1 = true;

	present2 = readPin(PRSNTB0_OCP2_N);
	present2 |= (readPin(PRSNTB1_OCP2_N) << 1);
	present2 |= (readPin(PRSNTB2_OCP2_N) << 2);
	present2 |= (readPin(PRSNTB3_OCP2_N) << 3);
	if ( present2 != 0x0F )
		card2 = true;

	sprintf(outBfr, "slot 1: %X slot 2: %X", present1, present2);
	SHOW();

	if ( card1 and card2 )
	{
		terminalOut("Cards present in slots 1 and 2");
	}
	else if ( card1 )
	{
		terminalOut("Card present in slot 1");
	}
	else if ( card2 )
	{
		terminalOut("Card present in slot 2");
	}
	else
	{
		terminalOut("No cards present");
	}

	return(0);
}
