# OCP NIC 3.0 DSFF Thermal Test Fixture (TTF)
Written by Richard Lewis (rick@fmspcb.com) for Fusion Manufacturing Services.
    
Originated April 17, 2025 at [GitHub](https://github.com/bentprong/ocp_ttf_dsff)
Initial Firmware Release: v1.1.1 June 13, 2025

## 🧾 Firmware Release Notes — Version `v1.1.1`

- **Release Date:** 2025-06-13 
- **Target Board:** `DSFF (TTF)`  Rev X02
- **Toolchain:** `Arduino Core for SAMD`, PlatformIO / Arduino Framework

---

### 🔧 Summary

First official release of DSFF firmware after testing phase.  Many firmware issues were
fixed or resolved, too many to enumerate.  See closed issues for details.  Some, however,
are commented below with issue # in parenthesis.

---

### ✅ New Features

- Added support for detecting malformed FRU TLV headers (#33)
- Added detection logic for Dell-encoded v. IPMI-encoded FRUs (#33)
- Fixed terminal glitches where characters were lost or lines truncated/misplaced
- Increase CLI response time to display large text blocks
- Fixed issue (#32) where the `eeprom dump...` command returned zeros unless `eeprom show` done first
- Implemented status command with slot 2 signals (#5)
- Implemented `cards` command to display slot status
- Moved I2C sub-command from `xdebug` to main CLI menu `i2c` command
- Moved FLASH (EEPROM) display of settings from `xdebug flash` to `set` if no arg is provided
- Added validation of sdelay (max 120 secs) and pdelay settings (max 2000 msec) (#7)
- Added `slot` command to change card slots, required by 2-slot DSFF format
- New `dsff[n]>` prompt where `n` is the currently selected card slot (1 or 2)
- Fixed issues with `scan` command (scan chain request) not working for slot 2
- Changed order of AUX and MAIN pins in `power up card` command sequence (#6)
- Added `i2c` command to manually select I2C bus (done automatically when slot is changed)
- Added `col` argument to `scan` command to format scan chain data in a single column (related to #8)
- Reordered scan chain output to match OCP specification (#8)
- Fixed issue with board ID (revision) being inverted bit-wise
- Added automated test software fixture - internal use only

Test releases v1.0.0-13 are not documented here.  See closed issues for details.

### 🔧 Open Issues (as of June 13, 2025)

| #   | Title                                         | Labels                             | Author       | Opened           |
|-----|-----------------------------------------------|-------------------------------------|--------------|------------------|
| #30 | Cornelius Networks NIC card WAKE_N = 0        | `HW TODO` (orange)                 | bentprong    | 2 weeks ago      |
| #25 | Resolve DSFF dual-slot functionality          | `enhancement`, `help wanted`       | bentprong    | April 30, 2025   |
| #11 | LEDs are too bright                           | `HW TODO`                          | bentprong    | May 17, 2023     |
| #10 | [SFF] Can't enter AUX mode.                   | `help wanted`, `question`          | eyehoshua    | May 16, 2023     |


> ⚠️ **Note:** The [Test Runner Documentation](test/README.md) is more actively maintained and may contain newer information than this main README. Please refer to it for up-to-date details on command behavior, validation logic, and usage examples.


[![PlatformIO](https://img.shields.io/badge/platformio-tested-blue)](https://platformio.org/)
[![License: MIT](https://img.shields.io/badge/license-MIT-green.svg)](LICENSE)

- [OCP NIC 3.0 DSFF Thermal Test Fixture (TTF)](#ocp-nic-30-dsff-thermal-test-fixture-ttf)
	- [🧾 Firmware Release Notes — Version `v1.1.1`](#-firmware-release-notes--version-v111)
		- [🔧 Summary](#-summary)
		- [✅ New Features](#-new-features)
		- [🔧 Open Issues (as of June 13, 2025)](#-open-issues-as-of-june-13-2025)
	- [📄 Test Runner](#-test-runner)
	- [Overview](#overview)
	- [Operating Instructions](#operating-instructions)
	- [board's firmware.  See \[defaults\] listed above.](#boards-firmware--see-defaults-listed-above)
		- [Tips](#tips)
	- [Getting Started](#getting-started)
	- [Usage](#usage)
	- [Development Environment Setup](#development-environment-setup)
	- [Wiring Instructions](#wiring-instructions)
		- [LED Behavior](#led-behavior)
	- [🧰 Build and Debug Instructions](#-build-and-debug-instructions)
		- [🔧 Debugging](#-debugging)
		- [⚠️ Expected Build Warnings](#️-expected-build-warnings)
	- [Firmware Upload](#firmware-upload)
	- [Binary Executable Instructions](#binary-executable-instructions)
	- [Building Release Firmware](#building-release-firmware)
	- [Microchip Studio](#microchip-studio)
	- [Studio, unplug the Atmel-ICE, wait a few seconds, plug the Atmel-ICE back in, then restart Studio.](#studio-unplug-the-atmel-ice-wait-a-few-seconds-plug-the-atmel-ice-back-in-then-restart-studio)
	- [Terminal Instructions](#terminal-instructions)
		- [🖥️ Terminal Quick Reference](#️-terminal-quick-reference)
		- [Windows](#windows)
			- [VERY IMPORTANT NOTES About TeraTerm or Putty on Windows](#very-important-notes-about-teraterm-or-putty-on-windows)
		- [Mac](#mac)
		- [Linux (eg Ubuntu)](#linux-eg-ubuntu)
	- [Issues](#issues)

## 📄 Test Runner
[DSFF Test Runner Documentation](test/README.md)


## Overview

Please note that "TTF" in this repository and these notes refers to TTF DSFF. This repository
was cloned from the original TTF project due to the similaries.  Both boards are Thermal Test
Fixtures so the nomenclature was retained.   Apologies for any confusion.

These instructions have been tested on Windows and Mac.  If you are using a variant of Linux, the
instructions for Mac should apply except possibly for the "screen" terminal emulator program.  At
a minimum you need to select a Linux terminal emulation program and open the USB TTY with it 
using the recommended 115200 baud rate and default options.

The project is built using the PlatformIO extension for Visual Studio Code.  An ATMEL-ICE was
used to debug the code on the board and can be used to program the binary using Microchip Studio.

## Operating Instructions

Enter the `help` command to get a list of the available commands, and details about usage of
each command.  There are no other written instructions for use of the board.

The simulated EEPROM (in FLASH) is used to store 2 settings:
   sdelay - delay in seconds between status screen updates [default 3]
   pdelay - delay in milliseconds between asserting MAIN_EN and AUX_EN signals to power up
       the NIC 3.0 board [default 250]

Use the `set <param> <value>` command to change these settings.

Do  not confuse this simulated EEPROM with the FRU EEPROM on a NIC 3.0 board.  The command to
access FRU EEPROM contents is just `eeprom show` (see `help` for more).

The signature of the simulated EEPROM should always be DE110C04.  Decoded, this means:
   "DE11" = project ID ('Dell' encoded)
   "0C" = Open Compute
   "04" = 4th OCP project: 01=Vulcan, 02=Xavier, 03=TTF, 04=TTF DSFF

---
WARNING: Flashing the board with (new) firmware WILL erase the EEPROM and you will need to re-enter
the settings afterwards.  The board will display "EEPROM Validation Failed..." to indicate that
this has happened, but it is a good practice to always check the settings after flashing the
board's firmware.  See [defaults] listed above.
---

### Tips

Backspace and delete are implemented and erase the previous character typed.
Up arrow executes the previous command or help if no command has yet been entered.
In this document, <ENTER> means press the keyboard Enter key.

## Getting Started

Follow the Wiring and Terminal Instructions below to get started using the TTF board.

The board firmware prompt is `dsff[n]>`  (n=current slot 1 or 2 selected) and when you see 
that, you can enter `help` for help on the available commands. 
The help info, and the Usage section below, is the only documentation provided for board use.

The purpose of the board is to provide support for thermal testing of NIC 3.0 cards.  

## Usage

Be sure to wire up TTF to a host computer per the instructions in this file.

The expected workflow follows:

1. With TTF powered down, insert 1 or 2 NIC 3.0 cards into the slots in TTF.   It is not supported to insert
a card in slot 2 but not in slot 1.   While the cards themselves are hot-swappable, hot swapping is not
supported in the TTF firmware and will not work as one might expect. Do not do it!

2. Power up the card.  Wait for the heartbeat LED to transition from solid on to slow blink.

3. Connect via serial cable.   If you don't see the expected prompt, press `ENTER` several times to get the prompt.
   You should see 'OCP NIC 3.0 DSFF Thermal Test Fixture V1.0.6 Board Rev X02' plus other information before the
   prompt.   Note that 'V1.0.6' and 'Board Rev X02' will differ on your system. 

4. The default slot is always slot 1.  This is shown in the prompt `dsff[n]>`.  
5. Use the Use the `slot [1-2]` command to change slots.  Most commands work on the current slot so it is important to select the proper slot.

6. For each slot, the following is recommended:

a. 'i2c scan' will show the I2C devices on the current slot's I2C bus.   I2C busses are ordinally numbered, so
   for slot 1 the bus is 0.  You should see the FRU EEPROM and the PCA9546 devices, plus on some cards, other
   devices.  If you switch slots with the slot command, the I2C scan is done automatically for you.

b. `eeprom show` will display the selected contents of the FRU EEPROM.  Verify that information.

c. 'power up card' will power up the card completely (AUX and MAIN).   Use the help feature for other options.

d. Verify signals in the 'pins' command output.  You can read and write pins using pin number in this output.
   You cannot write to an input pin.  Use the help feature for details on the read and write commands.

At any time you can enter `vers` to get the firmware version.  Be sure you have the latest version in GitHub.

The 'status' command starts a realtime updated display.  That screen is only partially implemented as of the
initial release of DSFF firmware.  Use at your own risk.

## Development Environment Setup

This varies slightly between platforms including Mac, Linux and Windows.  This is NOT needed if you only want to
flash the firmware into a board - see Binary Executable Instructions below in that case.

1. Download and install Visual Studio Code.

2. In VS Code ("VSC"), go to Extensions and search for "platformio" and install it.  This will take some time, so
watch the status area in the bottom right of VSC for progress.  Note that PlatformIO ("PIO") also installs C/C++ 
extensions which are needed.

When finished you will see a prompt "Please restart VSCode" so do that.

Windows only: It is recommended that you install cygwin so that you have a bash terminal to use git.  There are other 
options such as GitBash.  Point is, command-line git needs to be run to clone the source code repo unless you 
already have/know a tool that will allow you to clone and manage a GitHub repository.

3. Set up a Projects folder if you don't already have one.  For these instructions it is assumed that this is
<home>/Documents/Projects.  VSC "may" be able to accommodate other directory structures, but of course, those
have not been tested.

    Windows:  <home> = C:/Users/<username>
    Mac:      <home> = Users/<username>

4. Log into GitHub.com using your OWN PERSONAL credentials then clone this repository: 
    bentprong/ocp_ttf_dsff
    
into your Projects folder.  Eg, <home>/Documents/Projects/ocp_ttf_dsff

    GitHub Requirements:
        a. SSH key generated and installed on this (YOUR) computer for YOU (new GitHub requirement)
        b. SSH key for YOU installed in YOUR GitHub.com account

5. In VSC, choose File | Open Folder... and navigate to <home>/<Projects>/ocp_ttf_dsff then highlight that, and
click Select Folder.

6. In VSC, click the checkmark in the blue bar at the bottom to build.  This should install necessary files, 
libraries and tools.  It may take quite a bit of time.  This builds the release code - not debug code. The
release code is flashed to the board using Microchip Studio usually, while the debug code is used by VSC/PIO
for debugging purposes.

NOTE: All of the source files to build the firmware are now contained within the repository.  The need to
copy files into the Arduino Framework path has been resolved.

---

## Wiring Instructions

1. Connect TTF board to ATMEL-ICE and connect ATMEL-ICE to computer

2. Connect TTF board USB-C port to computer USB C port using a DATA CABLE (not a charging only cable). Refrain
   from using USB-A to USB-C cables as they have been problematic on older Windows machines.


3. Windows only: If not already installed, install a terminal emulator program such as TeraTerm. You 
may also need to install a USB Serial Driver.  Mac/Linux have built-in terminal programs (see below).
Refer to Terminal Instructions below.
 
### LED Behavior

Once the TTF board has been powered up, there will be 4 LEDs that are on solid: one
for 3.3V and one for 12V which are near the Power connector.  If either is off, a hardware issue
exists in one or both power supplies.  The other LED that should be on is near the 3.3V 
regulator and labeled 3V3AUX3.  Finally, the heartbeat LED will go on solid when the
firmware takes the MCU out of reset and starts initialization.

Once initialization is complete and a serial connection can be established with a host computer, the heartbeat
LED will blink slowly to indicate that the firmware is operational.  If this LED does not
come on when power is applied, or stays on solid after about 30 seconds, there is an initialization error.
If the board is in a reset loop, the heartbeat LED will flash quickly.  This is an indication of a serious
hardware or firmware issue and can only be resolved by erasing the FLASH and programming a known good
version of firmware.

Other LEDs may be lit if a NIC 3.0 board is inserted into a slot and the power is good to that board. 
Neither NIC 3.0 board is powered up when the TTF board is powered up.  
Use the 'power' command to power up the NIC 3.0 board.

## 🧰 Build and Debug Instructions

### 🔧 Debugging
In VSC, click Run | Start Debugging.  The code will be built for debug and you should see the debugger
stop in main() at the init() call.   Click the blue |> icon in the debugger control area of VSC.

NOTE: Sometimes when using the debugger, the serial over USB does not immediately connect.  See 
Terminal Instructions below for more info.

### ⚠️ Expected Build Warnings

There should only be 3 warnings and no errors when building for debug or release.   The expected warnings
are:

src/USBCore.cpp:32:2: warning: #warning Using expected USBCore.cpp with OCP modifications [-Wcpp]
src/variant.cpp:14:2: warning: #warning You should see this message if you are using the correct variants.cpp file for DSFF [-Wcpp]
   NOTE: The first 2 warnings are intentional to ensure that the proper source files (local) are being compiled.

<home>.platformio/packages/framework-arduino-samd/cores/arduino/wiring_analog.c: In function 'analogRead':
   NOTE: The warning in wiring_analog.c is a library issue and won't be fixed.  It's harmless.

## Firmware Upload

To program release firmware in VSC, click the -> in the blue bottom line of VSC.  Requires ATMEL-ICE.

## Binary Executable Instructions

Firmware is prebuilt in GitHub and located at:
    bentprong/ocp_ttf_dsff/.pio/build/samd21g18a/firmware.bin

    https://github.com/bentprong/ocp_ttf_dsff/tree/main/.pio/build/samd21j18a

Use any flash utility such as Microchip Studio to erase and flash this .bin file into the TTF board.

NOTE: PIO "upload" does not work because there is intentionally no bootloader on the TTF board.  At this
time, this OCP project does not support Arduino sketches.

## Building Release Firmware

It is not necessary to build the firmware in order to use the released firmware.  In the paragraph
below is the location of the firmware.bin file that needs to be programmed into the board using a tool
such as Microchip Studio.

To build release firmware, in VSC, click the checkmark in the blue line at the bottom.  If no problems
are reported (there should be none), the executable is located in the local directory here:
    <home>/Projects/ocp-ttf_dsff/.pio/build/samd21j18a/firmware.bin

Note that in this same location is also the firmware.elf file which is the debug version of firmware.

See notes above about expected compiler warnings!

## Microchip Studio

1. Open Studio then select Tools | Device Programming.
2. Select Atmel-ICE from the Tool pulldown menu.  Verify that the Device is ATSAMD21J18A then click
the Apply button.  A menu of options will appear on the left of the screen now.
3. Select Memories then Erase Chip & Erase now.
4. In the Flash (256KB) section, use the ... button to navigate to the binary file described above.
That full path and filename should be shown in the long text area.
5. Click the Program button and wait for the status messages which should be:
    Erasing device...OK
    Programming Flash...OK
    Verifying Flash...OK
6. Click the Close button.

---
NOTE:  There may be a conflict between VSC and Microchip Studio if you are trying to use Studio to
flash the firmware.  Close out VSC and Studio, then restart Studio.  The conflict would be in these
2 software programs trying to use the Atmel-ICE at the same time.  If the problem persists, close
Studio, unplug the Atmel-ICE, wait a few seconds, plug the Atmel-ICE back in, then restart Studio.
---

## Terminal Instructions

Serial over USB does not require any of the traditional UART parameters such as baud rate. However,
many terminal programs do require this, so use 115200 in all tools.

### 🖥️ Terminal Quick Reference

| Platform | Recommended Terminal | Baud Rate | Notes |
|----------|----------------------|-----------|-------|
| Windows  | **CoolTerm**         | 115200    | No lockups on power cycle, easier reconnects than PuTTY/TeraTerm |
| Windows  | TeraTerm / PuTTY     | 115200    | Must close and reopen after power cycle; reset won't reconnect |
| Mac      | `screen` (built-in)  | 115200    | Use `/dev/tty.usbmodem*`; reconnect manually after power cycle |
| Linux    | `screen` / `minicom` | 115200    | Use `/dev/ttyUSB*`; reconnect manually after power cycle |

💡 All terminals must be set to **115200 baud**, even though USB CDC ignores it.  
💡 CoolTerm requires setting `Line Mode`, disabling flow control, and may misalign output (no VT-100).  
⚠️ **CoolTerm does not support row/column addressing** — the `status` command will not render correctly.  
💡 Use `help` at the `dsff[n]>` prompt for command listing.


### Windows

UPDATE: Highly recommended to use CoolTerm because it does NOT lock up when you power cycle or reset TTF.

It is helpful to have Device Manager ("DM") open and the Ports (COM & LPT) section expanded.  When first
plugging the TTF board into a Windows computer and powering up TTF, a new COM port will be enumerated 
for the serial terminal on TTF.   There is often an Intel(R) Active Management Technology - SOL (COMn) 
port already showing in DM that is NOT the COM port for TTF.

Unzip /tools/CoolTermWin64Bit.zip into a folder of your choosing, then double click CoolTerm.exe to run.  
Recommended to create a Desktop shortcut, and don't unzip into the repository.

There is no installation necessary so you won't need admin privileges to use this software.   
The CoolTerm ReadMe.txt has the license agreement in it which is very open-ended.
```
In Options | Terminal
  Select Line Mode not Raw Mode
  Uncheck Software Supported Flow Control
  Uncheck Block keystrokes while flow is halted
In Options | Serial Port
  Select 115200 baud rate
```

CoolTerm should automatically connect to the proper COM port like it did for me by clicking Connect.
If not, Options | Serial Port has a pull-down to select the COM port.  Then OK and click Connect.

Enter the `help` command then stretch the window vertically so that you can see all of the output from help.

If CoolTerm doesn't automatically reconnect after a power cycle, click Connect.

You can also save the connection info if you like.

Caveats:
1. The little down arrow on the right of the command bar doesn't work to retrieve past commands.  
2. Up arrow requires an `ENTER` key afterwards.  
3. the prompt `dsff[n]>`  floats above the command entry bar which can be a little
disconcerting at first.   Type your command into the command bar at the bottom and press `ENTER`.
4. Some output may be not aligned in terms of columns, because CoolTerm does not do VT-100 emulation.
5. At 115200 baud, some characters are being dropped.  Recommend using a slower baud rate. This does not require
any changes in TTF firmware.
 
Small prices to pay for no more hang ups!

If you insist on using TeraTerm or Putty...

Once you see the COM port in DM, open TeraTerm, then start a new serial connection on the new COM port. 
You should see the TTF welcome message and TTF prompt `dsff[n]>` in the TeraTerm window.  Use baud rate
of 115200 and defaults for the other options. Note: 'n' is the slot number selected.

#### VERY IMPORTANT NOTES About TeraTerm or Putty on Windows

1. If the board is powered down, you must close TeraTerm. After the board is powered back up, 
and the COM port is shown in DM, re-open TeraTerm and start a new connection.  It may also be 
necessary to unplug the board from USB while it is powered down, then re-plug the board.  This is a
known issue with Windows.

2. The reset button on TTF will NOT re-establish a serial connection.

If in doubt about the serial connection, press the ENTER key a few times in TeraTerm.  That 
should display the prompt.  If the prompt doesn't appear, close TeraTerm, power cycle TTF, 
then open TeraTerm and try again.

### Mac

Get a listing of TTYs like this:
    user@computer ~ % ls -l /dev/tty.usb*
    crw-rw-rw-  1 root  wheel    9,   2 Jan 17 14:02 /dev/tty.usbmodem146201 

Enter "screen /dev/tty.usbmodem146201 115200" (or whatever the output of the ls command indicates)
and you should see the DSFF welcome message and DSFF prompt `dsff[n]>` in the terminal window.  While the
baud rate of 115200 doesn't apply to serial over USB, it is required by the screen command.

### Linux (eg Ubuntu)

You can install 'screen' or 'minicom' using apt.  For screen, use the ls command
as shown in the Mac section above to find the USBn device, then enter the command:
"screen /dev/ttyUSB0 115200" for example if the connection is on ttyUSB0.  

For minicom, please search online for a tutorial on installation and usage.

For Mac and Linux, if TTF is powered down, you will see the connection drop in screen.  After the
board is powered back up, use up arrow or enter the same command used to start the connection.

## Issues

    See: [https://github.com/bentprong/ocp_ttf_dsff/issues](https://github.com/bentprong/ocp_ttf_dsff/issues)



Maintainer Info:
To update TOC, Command | Shift | P search for Markdown All In One TOC