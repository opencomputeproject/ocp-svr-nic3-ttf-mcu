//===================================================================
// main.cpp
//
// Contains setup() initialization and main program loop() for an
// OCP Project that uses SAMD21G18A.  This file and the 2
// functions contained in it are generic.  See cli.cpp and commands.cpp
// for project-specific code. 
// Update 5/6/2023 - some project-specific GPIO pins are now in this
// file unfortunately.
//===================================================================
#include <Arduino.h>
#include "main.hpp"
#include "commands.hpp"
#include "eeprom.hpp"
#include "cli.hpp"
#include <Wire.h>
#include "main.hpp"
#include "debug.hpp"

// timers
void timers_Init(void);

// heartbeat LED blink delays in ms (approx)
#define FAST_BLINK_DELAY            200
#define SLOW_BLINK_DELAY            600

uint8_t         boardIDpins;        // or'd BOARD_ID_bits 1..0
uint8_t         boardIDReal;        // adjusted to align with base board rev X00
uint8_t         currentI2C_Bus = 0; // currently selected I2C bus, default is 0 (slot 1) (Ordinal number to align with PCA9546 pins)
uint8_t         currentSlot =  1;   // current NIC card slot in use, default is 1 (Cardinal numbering to align with silkscreen)
bool            cmdInhibit = false; // set to true if no card present in slot 1 but a card in slot 2, to inhibit commands and/or warn user

/**
  * @name   setup
  * @brief  system initialization
  * @param  None
  * @retval None
  */
void setup() 
{
  // configure I/O pins and read all inputs
  // into pinStates[]
  // NOTE: Output pins will be 0 initially
  // then updated on any writePin()
  configureIOPins();

  // workaround for issue #30
  pinMode(WAKE_N, INPUT_PULLUP);

  writePin(HEARTBEAT_LED, 1);
  readAllPins();

  // disable main & aux power to NIC 3.0 card
  writePin(MAIN_PWR_EN, 0);
  writePin(AUX_PWR_EN, 0);

  // deassert PHY reset
  writePin(NCSI_RST_N, 1);

  // get board ID
  boardIDpins = (readPin(BRD_VER_1) << 1) | readPin(BRD_VER_0);
  boardIDReal = boardIDpins;

  // initialize timer used for scan chain clock
  timers_Init();

  // Start serial interface
  // NOTE: Baud rate isn't applicable to USB...but required by interface
  // NOTE: No wait here, loop() does that to check for when it is up
  SerialUSB.begin(115200);

  // start I2C interface at 100K
  Wire.begin();
  Wire.setClock(100000);
  delay(1000);

  // design doesn't allow only a card in slot 2 so notify user
  if ( isCardPresent(2) == true && isCardPresent(1) == false )
  {
     cmdInhibit = true;
  }

  // select default bus of PCA9564A
  // moved to loop() special case; seems doing this here is too fast for I2C to handle
  // Wire.beginTransmission(PCA9546_ADDR);
  // Wire.write(currentI2C_Bus);           // selected bus is ordinal, but PCA cmd is cardinal (bus 0 = 1)
  // Wire.endTransmission();

} // setup()

/**
  * @name   loop
  * @brief  main program loop
  * @param  None
  * @retval None
  * @note   blink heartbeat LED & handle incoming characters over SerialUSB connection
  */
void loop() 
{
  int             byteIn;
  static char     inBfr[MAX_LINE_SZ];
  static int      inCharCount = 0;
  static char     lastCmd[80] = "help";
  const char      bs[4] = {0x1b, '[', '1', 'D'};  // terminal: backspace seq
  static bool     LEDstate = false;
  static uint32_t time = millis();
  static bool     isFirstTime = true;

    // blink heartbeat LED
    if ( millis() - time >= SLOW_BLINK_DELAY )
    {
        time = millis();
        LEDstate = LEDstate ? 0 : 1;
        digitalWrite(HEARTBEAT_LED, LEDstate);
    }

  if ( isFirstTime )
  {
    if ( SerialUSB )
    {
        doHello();
        EEPROM_InitLocal();
        terminalOut( "Press ENTER if prompt is not shown");

        // set defaults for slot and I2C bus and scan I2C bus 0
        currentI2C_Bus = 0;
        currentSlot = 1;
        selI2CBus();
        debug_scan();

        // issue prompt and reminder message
        doPrompt();
        SerialUSB.flush();

        // set a flag for main loop to know we just reset
        isFirstTime = false;
    }
    else
    {
        delay(500);
        return;
    }
  }

  // process incoming serial over USB characters
  if ( SerialUSB.available() )
  {
      byteIn = SerialUSB.read();
      if ( byteIn == 0x0a )
      {
          // line feed - echo it
          SerialUSB.write(0x0a);
          SerialUSB.flush();
      }
	  else if ( byteIn == 0x0d || byteIn == 0x0a )
	  {
		  // carriage return or line feed - EOL 
		  // save as the last cmd (for up arrow) and call CLI with
		  // the completed line less CR/LF
		  SerialUSB.write(' ');
		  SerialUSB.flush();
		  inBfr[inCharCount] = 0;
		  inCharCount = 0;
		  strcpy(lastCmd, inBfr);
		  cli(inBfr);
		  SerialUSB.flush();
	  
		  // If CRLF or LFCR, consume the next byte to avoid double execution
		  if ( SerialUSB.available() )
		  {
			  byte nextByte = SerialUSB.peek();
			  if ( (byteIn == 0x0d && nextByte == 0x0a) ||
				   (byteIn == 0x0a && nextByte == 0x0d) )
			  {
				  SerialUSB.read();  // discard second line ending byte
			  }
		  }
	  }	  
      else if ( byteIn == 0x1b )
      {
          // handle ANSI escape sequence - only UP arrow is supported
          if ( SerialUSB.available() )
          {
              byteIn = SerialUSB.read();
              if ( byteIn == '[' )
              {
                if ( SerialUSB.available() )
                {
                    byteIn = SerialUSB.read();
                    if ( byteIn == 'A' )
                    {
                        // up arrow: echo last command entered then execute in CLI
                        terminalOut(lastCmd);
                        SerialUSB.flush();
                        cli(lastCmd);
                        SerialUSB.flush();
                    }
                }
            }
        }
    }
    else if ( byteIn == 127 || byteIn == 8 )
    {
        // delete & backspace do the same thing which is erase last char entered
        // and backspace once
        if ( inCharCount )
        {
            inBfr[inCharCount--] = 0;
            SerialUSB.write(bs, 4);
            SerialUSB.write(' ');
            SerialUSB.write(bs, 4);
            SerialUSB.flush();
        }
    }
    else
    {
        // all other keys get echoed & stored in buffer
        SerialUSB.write((char) byteIn);
        SerialUSB.flush();
        inBfr[inCharCount] = byteIn;
        if ( inCharCount < (MAX_LINE_SZ-1) )
        {
            inCharCount++;
        }
        else
        {
            terminalOut( "Serial input buffer overflow!");
            inCharCount = 0;
        }
    }
  }

} // loop()

/**
  * @name   
  * @brief  
  * @param  None
  * @retval None
  */