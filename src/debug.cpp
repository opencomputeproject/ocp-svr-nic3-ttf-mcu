//===================================================================
// debug.cpp
//                     DEBUG FUNCTIONS
//===================================================================
#include <Arduino.h>
#include "main.hpp"
#include "Wire.h"
#include "eeprom.hpp"

extern uint8_t          eepromAddresses[];
extern EEPROM_data_t    EEPROMData;
static char             outBfr[OUTBFR_SIZE];
extern char             *tokens[];
extern uint8_t          eepromAddrCount;

// --------------------------------------------
// dumpMem() - debug utility to dump memory
// --------------------------------------------
void dumpMem(unsigned char *s, int len)
{
    char        lineBfr[100];
    char        *t = lineBfr;
    char        ascii[20];
    char        *a = ascii;
    int         lc = 0;
    int         i = 0;

    while ( i < len )
    {
        sprintf(t, "%02x ", *s);
        t += 3;
        i++;

        if ( isprint(*s) )
            *a = *s;
        else
            *a = '.';

        s++;
        a++;

        // 16 bytes per line + ascii representation
        if ( ++lc == 16 )
        {
            *t = 0;
            *a = 0;
            sprintf(outBfr, "%s | %s |", lineBfr, ascii);
            terminalOut(outBfr);

            lc = 0;
            t = lineBfr;
            a = ascii;
        }
    }

    *t = 0;
    *a = 0;

    if ( lineBfr[0] != 0 )
    {
        sprintf(outBfr, "%s | %s |", lineBfr, ascii);
        terminalOut(outBfr);
    }

} // dumpMem()

// --------------------------------------------
// debug_scan() - I2C bus scanner
//
// While not associated with the board function,
// this was developed in order to locate the
// temp sensor. Left in for future use.
// --------------------------------------------
void debug_scan(void)
{
  byte        count = 0;
  int         scanCount = 0;
  uint32_t    startTime = millis();
  const char  *s = "unknown" ;

//  delay(1000);
  //terminalOut ((char *) "Initializing PCA9546 for channel 0");
  // Wire.beginTransmission(0x70);
  // Wire.write(0x01);              // Enable channel 0
  // Wire.endTransmission();
  //terminalOut ((char *) "  Initialization complete");

  terminalOut ((char *) "Scanning I2C bus...");

  for (byte i = 8; i < 128; i++)
  {
    scanCount++;
    Wire.beginTransmission(i);
    if (Wire.endTransmission() == 0)
    {
      // if ( i == 0x40 )
      //   s = "U2 INA219";
      // else if ( i == 0x41 )
      //   s = "U3 INA219";
      // else
      // {
      //   s = "Unknown device";
      //   for ( int j = 0; j < eepromAddrCount; j++ )
      //   {
      //       if ( eepromAddresses[j] == i )
      //       {
      //           s = "FRU EEPROM";
      //           break;
      //       }
      //   }
      // }

      sprintf(outBfr, "Found device at address %d (0x%2X) %s ", i, i, s);
      terminalOut(outBfr);
      count++;
 
    } 
    delay(10); 
  } 

  sprintf(outBfr, "Scan complete, %d addresses scanned in %lu ms", scanCount, millis() - startTime);
  terminalOut(outBfr);

  if ( count )
  {
    sprintf(outBfr, "Found %d I2C device(s)", count);
    terminalOut(outBfr);
  }
  else
  {
    terminalOut((char *) "No I2c device found");
  }
}

#if 0 
// Arduino sample code - save
#include <Wire.h>

#define PCA9546_ADDR  0x70  // adjust based on A0–A2 wiring

void select_channel(uint8_t channel) {
  Wire.beginTransmission(PCA9546_ADDR);
  Wire.write(1 << channel);  // Channel 0 = 0x01, Channel 1 = 0x02, etc.
  Wire.endTransmission();
  delay(10);  // allow switch to settle
}

bool probe_device(uint8_t addr) {
  Wire.beginTransmission(addr);
  return (Wire.endTransmission() == 0);  // 0 means ACK
}

void scan_channel(uint8_t channel) {
  Serial.print("Scanning PCA9546 channel ");
  Serial.println(channel);
  select_channel(channel);

  for (uint8_t addr = 0x03; addr <= 0x77; addr++) {
    if (probe_device(addr)) {
      Serial.print("Found I2C device at 0x");
      Serial.println(addr, HEX);
    }
  }
}

void setup() {
  Wire.begin();
  Serial.begin(115200);
  delay(1000);

  for (uint8_t ch = 0; ch < 4; ch++) {
    scan_channel(ch);
  }

  // Optionally deselect all channels
  Wire.beginTransmission(PCA9546_ADDR);
  Wire.write(0x00);
  Wire.endTransmission();
}

void loop() {
  // Do nothing
}
#endif

// --------------------------------------------
// debug_reset() - force board reset
// --------------------------------------------
void debug_reset(void)
{
    terminalOut((char *) "Board reset will disconnect USB-serial connection now.");
    terminalOut((char *) "Repeat whatever steps you took to connect to the board.");
    delay(1000);
    NVIC_SystemReset();
}

// --------------------------------------------
// debug_dump_eeprom() - Dump EEPROM contents
// --------------------------------------------
void debug_dump_eeprom(void)
{
    terminalOut((char *) "FLASH Contents:");
    sprintf(outBfr, "Signature:                            %08X", (unsigned int) EEPROMData.sig);
    terminalOut(outBfr);
    sprintf(outBfr, "sdelay - status refresh delay (secs): %d", EEPROMData.status_delay_secs);
    SHOW();
    sprintf(outBfr, "pdelay - power delay (msec):          %d", EEPROMData.pwr_seq_delay_msec);
    SHOW();

    // TODO add more fields
}

static void debug_help(void)
{
    terminalOut((char *) "xdebug subcommands are:");
    terminalOut((char *) "\tscan ..... I2C bus scanner");
    terminalOut((char *) "\treset .... Reset board, requires reconnection to serial");
    terminalOut((char *) "\tflash .... Dump FLASH-simulated EEPROM parameters");

    // add new command help here
    // NOTE: debug stuff is not part of CLI so
    // the built-in CLI help doesn't apply
}

// --------------------------------------------
// debug() - Main debug program for 'xdebug' command
//
// arg = number of arguments, if any, not
// including the debug command itself; args
// are in ASCII and if intended to be numeric
// have to be converted to int. tokens[n] is
// the nth argument after 'debug' 
// 
// --------------------------------------------
int debug(int arg)
{
    if ( arg == 0 )
    {
        debug_help();
        return(0);
    }

    // very simplistic 'parser' since debug is not part of the requirements
    // add new 'else if ...' for a new debug command here, add help above,
    // then add debug_<function>() function above debug() to avoid having to
    // prototype that function.
    if ( strcmp(tokens[1], "scan") == 0 )
      debug_scan();
    else if ( strcmp(tokens[1], "reset") == 0 )
      debug_reset();
    else if ( strcmp(tokens[1], "flash") == 0 )
      debug_dump_eeprom();
      else if ( strcmp(tokens[1], "init") == 0 )  // debug - init pca9546
      {
        terminalOut((char *) "Initializing PCA9546...");
        SerialUSB.flush();
        Wire.beginTransmission(0x70);
        Wire.write(0x01);              // Enable channel 0
        Wire.endTransmission();
      }
    else
    {
      terminalOut((char *) "Invalid debug command");
      debug_help();
      return(1);
    }

    return(0);
}
