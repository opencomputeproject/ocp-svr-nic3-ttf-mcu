#ifndef _MAIN_H_
#define _MAIN_H_
//===================================================================
// main.hpp
// Definitions that are of general use for the OCP Project.
//===================================================================
#include <Arduino.h>
#include "cli.hpp"

// test versions 1.0.x during bringup then 1.1.x releases

#define VERSION_ID               "1.1.1"

#define X01_VALUE                 1
#define BUILD_DATE                __DATE__
#define BUILD_TIME                __TIME__
#define MAX_LINE_SZ               80
#define OUTBFR_SIZE               (MAX_LINE_SZ * 3)
#define MAX_I2C_BUS_NUM           1
#define PCA9546_ADDR              0x70
#define SDELAY_MAX				  120
#define PDELAY_MAX				  2000

// I/O Pins (using Arduino scheme, see variant.cpp the spacing between defines aligns with the
// comments in that file for readability purposes. 

// WARNING: Update static_pins[] also!

// >>pin definition anchor begin<<
#define OCP_SCAN_LD_N         0   // PA22
#define MAIN_PWR_EN           1   // PA23
#define OCP_SCAN_DATA_IN      2   // PA10
#define OCP_SCAN_CLK          3   // PA11

#define PRSNTB1_N             4   // PB10
#define SCAN_IN_OCP_2         5   // PB11
#define UART_TX               6   // PA20 
#define BRD_VER_0             7   // PA21

#define OCP_SCAN_DATA_OUT     8   // PA08
#define AUX_PWR_EN            9   // PA09
#define UART_RX              10   // PA19 

#define MCU_SDA               11  // PA16
#define MCU_SCL               12  // PA17

#define MAIN_EN_OCP2          13  // PB23
#define PWRBRK_N              14  // PB22

#define SCAN_OUT_OCP2         15  // PA02 
#define PRSNTB3_N             16  // PB02
#define FAN_ON_AUX            17  // PB08
#define PRSNTB0_OCP2_N        18  // PB09

#define PRSNTB2_OCP2_N        19  // PA05 
#define PRSNTB3_OCP2_N        20  // PA06
#define ATX_PWR_OK            21  // PA07

#define PRSNTB0_N             24  // PA18
#define PWRBRK_OCP2_N         25  // PA03

#define SCAN_CLK_OCP_2        26  // PA12
#define SCAN_LD_OCP2_N        27  // PA13
#define PRSNTB2_N             28  // PA14
#define BRD_VER_1             29  // PA15

#define NCSI_RST_OCP2_N       30  // PA27
#define NCSI_RST_N            31  // PA28
#define PRSNTB1_OCP2_N        32  // PA04
#define WAKE_N                33  // PB03

#define TEMP_WARN             34  // PA00
#define TEMP_CRIT             35  // PA01
#define NIC_PWR_GOOD_OCP1     36  // PB00
#define HEARTBEAT_LED         37  // PB31
#define PERST0_N              38  // PB05

#define NIC_PWR_GOOD_OCP2     39  // PB01
#define PERST4_OCP2_N         40  // PB04
#define AUX_EN_OCP2           41  // PB06

#define SCAN_IN_OCP2          42  // PB12
#define HOST1_CLK_SEL         43  // PB13
#define HOST2_CLK_SEL         44  // PB14

// >>pin definition anchor end<<

// ANSI terminal escape sequences
#define CLR_SCREEN()                terminalOut( "\x1b[2J")
#define CLR_LINE()                  terminalOut( "\x1b[0K")
#define SHOW()                      terminalOut(outBfr)

typedef enum {
  ACT_UNDEF = 0,
  ACT_LO,
  ACT_HI,
} ACTIVE_STATE;

// Pin Management structure
typedef struct pin_mgmt {
  uint8_t           pinNo;
  uint8_t           pinFunc;
  ACTIVE_STATE      activeState;
  char              name[20];
} pin_mgt_t;

// misc functions
void dumpMem(unsigned char *s, int len);
const char *getPinName(int pinNo);
int8_t getPinIndex(uint8_t pinNo);

#endif // _MAIN_H_
