
# 🧪 DSFF Embedded Board Test Runner

This project provides a Perl-based test runner for automated validation of embedded hardware—such as the DSFF Thermal Test Fixture (TTF) board. It integrates startup monitoring, serial command exchange, scan-chain analysis, and pin validations.

> ⚠️ **Development Use Only**  
> 
> This is a preliminary internal tool. Not tested on Windows. Use only on Mac/Linux for hardware bring-up and validation.

## 📚 Table of Contents

- [🧪 DSFF Embedded Board Test Runner](#-dsff-embedded-board-test-runner)
	- [📚 Table of Contents](#-table-of-contents)
	- [📁 Files](#-files)
	- [▶️ Running the Test Runner](#️-running-the-test-runner)
		- [Example:](#example)
	- [🛠 Internal Boot Checks (Automatic)](#-internal-boot-checks-automatic)
	- [💻 Environment](#-environment)
	- [🧪 Test Runner Usage Pattern](#-test-runner-usage-pattern)
	- [✅ Supported Commands](#-supported-commands)
	- [Command Syntax Legend](#command-syntax-legend)
		- [🧭 `cards`](#-cards)
			- [📌 Description](#-description)
			- [🛠️ CLI Usage](#️-cli-usage)
			- [🧪 Test Runner Usage](#-test-runner-usage)
			- [✅ Test Runner Example (2 cards inserted)](#-test-runner-example-2-cards-inserted)
		- [🧭 `eeprom`](#-eeprom)
			- [📌 Description](#-description-1)
			- [🛠️ Command Behavior](#️-command-behavior)
			- [🧪 Test Runner Usage](#-test-runner-usage-1)
			- [✅ Test Runner Examples](#-test-runner-examples)
		- [EEPROM Show Example](#eeprom-show-example)
		- [EEPROM Dump Example](#eeprom-dump-example)
		- [🧭 `power`](#-power)
			- [📌 Description](#-description-2)
			- [🧑‍💻 CLI \& Test Runner Usage](#-cli--test-runner-usage)
			- [✅ Test Runner Example](#-test-runner-example)
			- [⚙️ Notes](#️-notes)
		- [🧭 `read`](#-read)
			- [📌 Description](#-description-3)
			- [🧑‍💻 CLI Usage](#-cli-usage)
			- [🧪 Test Runner Usage](#-test-runner-usage-2)
			- [✅ Test Runner Example](#-test-runner-example-1)
			- [⚙️ Notes](#️-notes-1)
		- [🧭 `scan`](#-scan)
			- [📌 Description](#-description-4)
			- [🧑‍💻 CLI Usage](#-cli-usage-1)
			- [🧪 Test Runner Usage](#-test-runner-usage-3)
			- [✅ Test Runner Example](#-test-runner-example-2)
			- [Scan Chain Data Examples](#scan-chain-data-examples)
			- [⚙️ Notes](#️-notes-2)
		- [🧭 `sleep`](#-sleep)
			- [📌 Description](#-description-5)
			- [🧪 Test Runner Usage](#-test-runner-usage-4)
			- [✅ Test Runner Example](#-test-runner-example-3)
			- [⚙️ Notes](#️-notes-3)
		- [🧭 `slot`](#-slot)
			- [📌 Description](#-description-6)
			- [🛠️ Command Behavior](#️-command-behavior-1)
			- [🧪 Test Runner Usage](#-test-runner-usage-5)
			- [✅ Test Runner Examples](#-test-runner-examples-1)
			- [⚙️ Notes](#️-notes-4)
		- [🧭 `test_info`](#-test_info)
			- [📌 Description](#-description-7)
			- [🧪 Test Runner Usage](#-test-runner-usage-6)
			- [✅ Test Runner Example](#-test-runner-example-4)
			- [⚙️ Notes](#️-notes-5)
		- [🧭 `write`](#-write)
			- [📌 Description](#-description-8)
			- [🧑‍💻 CLI Usage](#-cli-usage-2)
			- [🧪 Test Runner Usage](#-test-runner-usage-7)
			- [✅ Test Runner Example](#-test-runner-example-5)
			- [⚙️ Notes](#️-notes-6)
	- [🖨 Terminal Output Example](#-terminal-output-example)
	- [✅ Test Summary](#-test-summary)
	- [📝 Output Logging](#-output-logging)
		- [📦 Log File Behavior](#-log-file-behavior)
		- [🧪 Use Cases](#-use-cases)
		- [🛠 Notes](#-notes)
	- [⚙️ Features](#️-features)
	- [🧪 Validation Routines](#-validation-routines)
		- [🔍 `val_i2c_addr()` \& `val_i2c_cnt()`](#-val_i2c_addr--val_i2c_cnt)
			- [⚙️ Notes](#️-notes-7)
		- [🔍 `val_scan()`](#-val_scan)
		- [🔍 `presence()`](#-presence)
		- [🔍 `val_pins()`](#-val_pins)

---

## 📁 Files

- `test_runner.pl` – Main executable. Loads `.test` files, executes tests, validates responses.
- `test_validations.pl` – Collection of Perl subroutines for hardware-specific validation.
- `<example>.test` – Human-readable test script files (e.g. `scanchain.test`, `testcase_C.test`).
- `dsff.conf` – Optional board-specific configuration file, automatically loaded.

---

## ▶️ Running the Test Runner

```bash
./test_runner.pl -f your_test_file.test
```

### Example:

```bash
./test_runner.pl -f scanchain.test
```

---

## 🛠 Internal Boot Checks (Automatic)

Before test execution begins, the runner automatically performs:

- Boot message capture
- Firmware version extraction and validation version in config file (allows regression)
- Board revision detection

Each of these generates an **internal test case**, reported in the final summary.

## 💻 Environment

- OS: macOS, Linux (not Windows-compatible)
- Perl: 5.x with standard modules
- Terminal: ANSI color support recommended
- Hardware: DSFF TTF board or compatible

## 🧪 Test Runner Usage Pattern

Each test line in a `.test` file:

- Sends the command in the left column (plus any arguments) to the CLI
- Applies the validation (if any) in the middle column
- Compares against the expected value in the right column

Unless otherwise noted:
- Pin names should use symbolic names (not numbers)
- `match()`, `read_pin()`, `write_pin()`, and other routines are described in the [Validation Routines](#-validation-routines).



## ✅ Supported Commands

| Command     | CLI  | Test Runner | Validation Type(s)         |
|-------------|------|-------------|-----------------------------|
| `cards`     | ✅   | ✅          | `match()`, `presence()`       |
| `eeprom`    | ✅   | ✅          | `match()`                     |
| `slot`      | ✅   | ✅          | `match()`                     |
| `scan`      | ✅   | ✅          | `val_scan()`, `val_pins()`  |
| `read`      | ✅   | ✅          | `read_pin`                  |
| `write`     | ✅   | ✅          | `write_pin`                 |
| `power`     | ✅   | ✅          | `match()`                   |
| `sleep`     | ❌   | ✅          | `sleep` (2-column only)²    |
| `test_info`¹| ❌   | ✅          | none (logging only)         |

¹ `test_info` is a test runner annotation used for readability. It does not send a command or expect a response.  
² `sleep` is a local delay directive processed by the test runner. It is **not** sent to the board.




## Command Syntax Legend

This syntax is used in the command descriptions below.

- `[]` = optional
- `<>` = value placeholder (user supplies actual number or string)
- `|`  = one of the listed options


---

### 🧭 `cards`

#### 📌 Description
Show which slots are occupied by a NIC card, if any.

#### 🛠️ CLI Usage 
- **Syntax:** `cards`
- **Responses:**
  - One card in slot N only → `Card present in slot N`
  - Two cards inserted → `Cards present in slots 1 and 2`
  - No cards → `No cards present`

#### 🧪 Test Runner Usage
The `match()` 
validation type expects a string in the right column to match in the response.  The `presence()` validation type captures the PRSNTBn_N and/or PRSNTBn_OCP2_N input pin states for use later in the `val_pins()` validation routine.

#### ✅ Test Runner Example (2 cards inserted)
The first line below verifies that a card is present in slot 1.  The second line verifies that cards are inserted in slots 1 and 2, but
also captures the state of the PRSNTBn input pins for both cards for use in validating scan chain signals.

```
cards               | match()           | Card present in slot 1
cards 				| presence()		| Cards present in slots 1 and 2
```

---

### 🧭 `eeprom`

#### 📌 Description
Show FRU EEPROM contents for the currently selected slot
- No argument: displays help  
- `show` or `dump <start_address> <byte_count>`: hex dump of FRU EEPROM contents starting at `<start_address>` for `<byte_count>` bytes.

#### 🛠️ Command Behavior 
- **Syntax:** `eeprom [show | dump <start_address> <byte_count>]`
- **Responses:**
  - No argument → Displays help information for command.
  - Argument `<show>` → `Slot changed to N`
  - Arguments `dump <start_address> <byte_count>` 

#### 🧪 Test Runner Usage
The `match` validation type requires a string in the right column to match in the response.  This is the
only validation available for the `eeprom` command.

#### ✅ Test Runner Examples

According to the NIC 3.0 specification, FRU EEPROM I2C (SMB) addresses are assigned based on slot number.

- Slot 1 0x50 (decimal 80)
- Slot 2 0x52 (decimal 82)

The `eeprom` command may be used in a test runner file to verify that the FRU EEPROM is present.  At this time, no parsing is done with the
command response in terms of contents of the EEPROM.

```
eeprom show             | match()                     | EEPROM found at SMB address 0x50 in slot 1
eeprom show             | match()                     | EEPROM found at SMB address 0x52 in slot 2
```

### EEPROM Show Example
```
dsff[1]> eeprom show 
FRU EEPROM found at SMB address 0x50 in slot 1
--- COMMON HEADER DATA
Format version:  1
Int Use Area:    0
Chassis Area:    0
Board Area:      8
Product Area:    80 (not supported)
MRecord Area:    232 (not supported)
--- BOARD AREA DATA
Language Code:   00
Mfg Date/Time:   Fri Mar 22 18:33:00 2019
Bd Area Length:  72
Manufacturer:    GH/O
Product Name:    BRCM 4P 1G BT 5720 OCP NIC      
Serial Number:   CN7361493D009V
Part Number:     0G9XC9X01
FRU File ID:     07
```

### EEPROM Dump Example

This example does a hex dump of FRU EEPROM contents starting at 0 for 32 bytes.

```
dsff[1]> eeprom dump 0 32 
83 64 c9 b2 e0 42 52 43 4d 20 34 50 20 31 47 20  | .d...BRCM 4P 1G  |
42 54 20 35 37 32 30 20 4f 43 50 20 4e 49 43 20  | BT 5720 OCP NIC  |
```

### 🧭 `power`

#### 📌 Description
Power up or down a card or obtain status of power to a slot.

#### 🧑‍💻 CLI & Test Runner Usage
- **Behavior:** Sends command and args, sets or gets power status
- **Syntax:** `power <sub-command> <parameter>`
- **<sub-command>**: `up | down | status`
- **<parameter>**: `main | aux | card`
- **Examples:** 
  
    -`power` displays help

	-`power up card` powers up card in current slot

	-`power down card` powers off card in current slot


#### ✅ Test Runner Example

```
power down card | match() | Power down sequence complete

2025-06-04 13:57:25 [LINE] 41: power down card :: match :: Power down sequence complete
2025-06-04 13:57:25 [SENT] 'power down card'
2025-06-04 13:57:31 [RECV] Power down sequence complete dsff[1]> 
2025-06-04 13:57:31 [PASS] response contains 'Power down sequence complete'
```

 The `match()` validation type requires the expected response message string in the right column to match in the response.  This is the
required validation type for the `power` command.

#### ⚙️ Notes
- Not recommended to use `power` without arguments in test runner because it just shows help
- By hardware design, card in slot 2 cannot be powered unless at least AUX is on to card 1
- Board firmware will respond according to the status of power in the current slot and the current command (eg `Power is already up on NIC card`)

---

### 🧭 `read`

#### 📌 Description
Read a GPIO pin value.

#### 🧑‍💻 CLI Usage
- **Syntax:** `read <pin_number>`
- **<pin_number>** Numeric, Arduino-style pin number 
- **Example:** `read 7` Response: `Input Pin 7 slot 1 (BRD_VER_0) = 1`

#### 🧪 Test Runner Usage
- **Syntax:** `read SYMBOLIC_NAME | read_pin | <expected_state> | <expected_direction>`
- **Behavior:** Sends command, validates expected pin state and direction

#### ✅ Test Runner Example

```
read AUX_PWR_EN 		| read_pin 			| 1 | Output

2025-06-03 10:11:54 [LINE] 56: read BRD_VER_0 :: read_pin :: 1 Input
2025-06-03 10:11:54 [SENT] 'read 7'
2025-06-03 10:12:01 [RECV] Input Pin 7 slot 1 (BRD_VER_0) = 1 dsff[1]> 
2025-06-03 10:12:01 [PASS] read pin 7 = 1 [Input] OK
```

The `read_pin` validation type requires the expected state (0 or 1) and the expected pin direction
(Input or Output, case sensitive) in the right column to match in the response.  This is the
required validation type for the `read` command.

#### ⚙️ Notes
- At the CLI, the user must use the Arduino pin number.
- In the test runner, symbolic names are required instead of pin numbers for clarity.
- Use the `pins` command for a list of pin numbers and names.
- The slot number displayed is for convenience and does not necessarily associate the pin with a slot.

---

### 🧭 `scan`

#### 📌 Description
Perform scan chain data acquisition on the NIC card in the currently selected slot.

#### 🧑‍💻 CLI Usage
- **Syntax:** `scan [col]`
- **[col]:** Formatting option, if present, scan chain data will be in single-column format. Otherwise in 2 columns.
- **Responses:**
  - One card in slot N not powered up → `NIC card not present/powered in slot N; cannot query scan chain`
  - No cards present → `NIC card not present/powered in slot N; cannot query scan chain`
  - Card in current slot N → scan chain data (see examples below)

#### 🧪 Test Runner Usage
- **Syntax:** `scan | match() | <expected response sub-string>`
- **Behavior:** Sends command, validates substring

#### ✅ Test Runner Example

```
power up card 		| match() 			| Power up sequence complete
+					| val_scan()		| Validate scan chain register

# capture PRNSTBn pins for val_pins() & verify both cards are present
cards 				| presence()		| Cards present in slots 1 and 2

test_info			| Check scan chain  | Verify scan data pins match h/w pins for slot 1
scan				| val_pins()		| 1

slot 2				| match()			| Slot changed to 2
power up card		| match()			| Power up sequence complete
+					| val_scan()		| Validate scan chain register is not all 1's
cards 				| presence()		| Cards present in slots 1 and 2

test_info			| Check scan chain  | Verify scan data pins match h/w pins for slot
scan				| val_pins()		| 2

slot 1				| match()			| Slot changed to 1
power status		| match()			| card in slot 1 is powered up
scan				| val_scan()		| Verify scan chain register
+					| val_pins()		| 1

slot 2				| match()			| Slot changed to 2
power status		| match()			| card in slot 2 is powered up
scan				| val_scan()		| Verify scan chain register
+					| val_pins()		| 2
```


The `val_scan()` and `val_pins()` validations are specific to scan chain responses. Scan chain responses are generated by the board CLI for
`power up card` and `scan` commands.


#### Scan Chain Data Examples
```
dsff[1]> scan 
scan chain shift register 0: 73FFFFFF
0.0 PRSNTB[0]_P#     1    0.1 PRSNTB[1]_P#     1    
0.2 PRSNTB[2]_P#     0    0.3 PRSNTB[3]_P#     0    
0.4 WAKE_N           1    0.5 TEMP_WARN_N      1    
0.6 TEMP_CRIT_N      1    0.7 FAN_ON_AUX       0    
1.0 LINK_SPDA_PO#    1    1.1 LINK_SPDB_PO#    1    
1.2 ACT_PO#          1    1.3 LINK_SPDA_P1#    1    
1.4 LINK_SPDB_P1#    1    1.5 ACT_P1#          1    
1.6 LINK_SPDA_P2#    1    1.7 LINK_SPDB_P2#    1    
2.0 ACT_P2#          1    2.1 LINK_SPDA_P3#    1    
2.2 LINK_SPDB_P3#    1    2.3 ACT_P3#          1    
2.4 LINK_SPDA_P4#    1    2.5 LINK_SPDB_P4#    1    
2.6 ACT_P4#          1    2.7 LINK_SPDA_P5#    1    
3.0 LINK_SPDB_P5#    1    3.1 ACT_P5#          1    
3.2 LINK_SPDA_P6#    1    3.3 LINK_SPDB_P6#    1    
3.4 ACT_P6#          1    3.5 LINK_SPDA_P7#    1    
3.6 LINK_SPDB_P7#    1    3.7 ACT_P7#          1  
```

```
dsff[1]> scan col 
scan chain shift register 0: 73FFFFFF
0.0 PRSNTB[0]_P#     1    
0.1 PRSNTB[1]_P#     1    
0.2 PRSNTB[2]_P#     0    
0.3 PRSNTB[3]_P#     0    
0.4 WAKE_N           1    
0.5 TEMP_WARN_N      1    
0.6 TEMP_CRIT_N      1    
0.7 FAN_ON_AUX       0    
1.0 LINK_SPDA_PO#    1    
1.1 LINK_SPDB_PO#    1    
1.2 ACT_PO#          1    
1.3 LINK_SPDA_P1#    1    
1.4 LINK_SPDB_P1#    1    
1.5 ACT_P1#          1    
1.6 LINK_SPDA_P2#    1    
1.7 LINK_SPDB_P2#    1    
2.0 ACT_P2#          1    
2.1 LINK_SPDA_P3#    1    
2.2 LINK_SPDB_P3#    1    
2.3 ACT_P3#          1    
2.4 LINK_SPDA_P4#    1    
2.5 LINK_SPDB_P4#    1    
2.6 ACT_P4#          1    
2.7 LINK_SPDA_P5#    1    
3.0 LINK_SPDB_P5#    1    
3.1 ACT_P5#          1    
3.2 LINK_SPDA_P6#    1    
3.3 LINK_SPDB_P6#    1    
3.4 ACT_P6#          1    
3.5 LINK_SPDA_P7#    1    
3.6 LINK_SPDB_P7#    1    
3.7 ACT_P7#          1 
```

#### ⚙️ Notes
- Requires NIC card to be powered up. 
- When powering up a NIC card, the scan chain is automatically performed.


--- 

### 🧭 `sleep`

#### 📌 Description
Delay for specified number of seconds in a .test file.   Useful to delay while waiting for an event such as card power up or down.

> 🔒 **Test Runner Only** – This command is not sent to the board.

#### 🧪 Test Runner Usage
Each `sleep <number_of_seconds> | <comment>` line in a .test file invokes a delay for `<number_of_seconds>`. This is one command that only uses 2 columns in the .test file.

#### ✅ Test Runner Example

```
sleep 1			| wait for power to go off

2025-06-04 13:57:31 [LINE] 42: sleep 1 :: wait for power to go off :: 
2025-06-04 13:57:31 [INFO] Sleeping for 1 sec :: delay $duration_sec seconds
2025-06-04 13:57:32 [LINE] 
```

#### ⚙️ Notes
- This command is not available in the CLI.

---

### 🧭 `slot`

#### 📌 Description
Show current NIC slot or select a slot.  
- No argument: displays current slot  
- `slot 1` or `slot 2`: selects NIC slot 1 or 2 respectively

#### 🛠️ Command Behavior 
- **Syntax:** `slot` or `slot <1 | 2>`
- **Responses:**
  - No argument → `Current slot selected is N`
  - Argument <N> → `Slot changed to N`

#### 🧪 Test Runner Usage
Each `slot` line in a .test file sends the command and optional argument in the left column to the CLI. It then validates the board response based on
the validation type in the middle column.  The `match()` validation type requires a string in the right column to match in the response.  This is the
only direct validation available for the `slot` command. See [Validation Routines](#-validation-routines) for more detail.


#### ✅ Test Runner Examples

```
slot 				| match() 			| Current slot selected is 1
slot 1				| match() 			| Slot changed to 1
slot 2				| match()			| Slot changed to 2
```

#### ⚙️ Notes
- See Validations Routines section below for options
  
---

### 🧭 `test_info`

#### 📌 Description  
Insert a human-readable comment or marker in the `.test` file output. It is **not sent to the board** and **does not expect a response**.

Use this to:
- Clarify intent or structure of a test sequence
- Divide logical sections in test output
- Aid in troubleshooting and documentation

#### 🧪 Test Runner Usage  
Each `test_info` line uses only 2 columns in the `.test` file: `test_info | <free-form comment>`


- No command is sent to the CLI
- No validation is applied
- Output is logged in the same format as other test lines, with `[INFO]` level tag

#### ✅ Test Runner Example  

```
test_info | Capture PRSNTBn pin states for both slots (used later)

2025-06-04 14:20:25 [TEST] Capture PRSNTBn pin states for both slots (used later) :: 
```

#### ⚙️ Notes
- Test runner interprets this as a **comment** that appears inline with actual test execution
- Can be used anywhere in the `.test` file
- No validation routines or results are associated with this entry


---

### 🧭 `write`

#### 📌 Description
Write a GPIO pin value.

#### 🧑‍💻 CLI Usage
- **Syntax:** `write <pin_number> <value>`
- **<pin_number>** Numeric, Arduino-style pin number 
- **<value>** 0 or 1
- **Example (slot 2):** `write 41 1` Response: `Wrote 1 to pin # 41 slot 2 (AUX_EN_OCP2)`

#### 🧪 Test Runner Usage
- **Syntax:** `write SYMBOLIC_NAME <value> | write_pin | <new_state>`
- **Behavior:** Sends command, validates expected new pin state `value` in the response

#### ✅ Test Runner Example

```
write AUX_EN_OCP2 1		| write_pin 			| 1

2025-06-03 15:50:57 [LINE] 6: write AUX_EN_OCP2 1 :: write_pin :: 1
2025-06-03 15:50:57 [SENT] 'write 41 1'
2025-06-03 15:51:02 [RECV] Wrote 1 to pin # 41 slot 1 (AUX_EN_OCP2) dsff[1]> 
2025-06-03 15:51:02 [PASS] write pin 41 1 confirmed OK
```

Each `write` line in a .test file sends the write command, pin name and new pin value in the left column to the CLI. It then validates the board response based on
the validation type in the middle column.  The `write_pin` validation type requires the expected state (0 or 1) in the right column to match in the response.  This is the
required validation type for the `write` command.

Tip: Add the `read` command immediately after a `write` command to verify that the write worked.  Output pin states can be read because they are latched in firmware and accessible for verification.

#### ⚙️ Notes
- At the CLI, the user must use the Arduino pin number.
- In the test runner, symbolic names are required instead of pin numbers for clarity.
- Use the `pins` command for a list of pin numbers and names.
- The slot number displayed is for convenience and does not necessarily associate the pin with a slot.


## 🖨 Terminal Output Example

```text
2025-06-02 14:37:28 [PASS] Firmware version '1.0.11 ' OK
2025-06-02 14:37:28 [INFO] Internal testcase added for firmware version, new total is 3
2025-06-02 14:37:28 [LINE] 1: power up card :: match :: Power up sequence complete
2025-06-02 14:37:33 [PASS] response contains 'Power up sequence complete'
2025-06-02 14:37:33 [PASS] Scan chain shift register is valid: 73FFFFFF
```

---

## ✅ Test Summary

At the end of each run:

```text
======= TEST SUMMARY =======
Elapsed time:           00:02:22
Testcases:              28 from testcase_C.test
Internal testcases:     8
TOTAL TESTS:            36

Tests run:              36
Passed:                 36
Failed:                 0

****     *     ****    ****    
*  *    * *   *       *        
***    *****   ***     ***     
*      *   *      *       *    
*      *   *  ****    ****  
```

If a mismatch is found between expected test case count and actual tests run, a warning is issued.  The 
expected test case count is calculated by adding the number of test cases in the input
file to the internal test cases generated by various context in the input file.

--- 

## 📝 Output Logging

For every test run, the test runner creates an **automatic log file** matching the input test file name, with a `.out` extension.

### 📦 Log File Behavior

- **Location**: Written to the current working directory
- **Filename**: Matches the test file name  
  - Example: `testcase_C.test` → `testcase_C.out`
- **Contents**:  
  - Plain text, no ANSI color codes
  - Includes all terminal output: test lines, pass/fail status, timestamps, and responses
  - Matches exactly what is printed to the screen (minus color)

### 🧪 Use Cases

- Archive test results for audit, QA review or firmware release documentation
- Diff against previous runs for regression tracking
- Debug unexpected failures without rerunning tests

### 🛠 Notes

- Existing `.out` files with the same name will be **overwritten**
- For versioned logging, run with a different `.test` filename or manually copy the output file after execution

---

## ⚙️ Features

- Auto-detects board boot state and validates banner, version, revision
- Supports human-readable `.test` scripting
- Custom validation logic via `test_validations.pl`
- Logs test pass/fail in real time with timestamped output
- Color-coded console output for clarity

---

## 🧪 Validation Routines

Use these in `.test` files as `+  | function_name() | expected text` entries to analyze board responses after sending a `slot` command to change to a new slot.  The continuation symbol `+` is used in the next line(s) in the .test file after the relevant command.

### 🔍 `val_i2c_addr()` & `val_i2c_cnt()`

**Purpose:**  
Parse and log I2C information from the response (e.g. device discovery on the I2C bus).

```
2025-06-04 14:06:40 [TEST] Verify switch to slot 2 and check I2C :: 
2025-06-04 14:06:40 [LINE] 18: slot 2 :: match :: Slot changed to 2
2025-06-04 14:06:40 [SENT] 'slot 2'
2025-06-04 14:06:46 [RECV] Initializing PCA9546 for channel 1 PCA9546 initialized for channel 1 Slot changed to 2, I2C bus changed to 1 Scanning I2C bus # 1 for slot 2 Found device at address 73 (0x49) Unknown device Found device at address 82 (0x52) FRU EEPROM Found device at address 97 (0x61) Unknown device Found device at address 112 (0x70) PCA9546 Scan complete, 120 addresses scanned in 1965 ms Found 4 I2C device(s) dsff[2]> 
2025-06-04 14:06:46 [PASS] response contains 'Slot changed to 2'

2025-06-04 14:06:46 [LINE] 19: + :: val_i2c_addr() :: 82
2025-06-04 14:06:46 [CONT]  19: slot 2 :: val_i2c_addr() :: 82
2025-06-04 14:06:46 [PASS] found I2C address '82'

2025-06-04 14:06:46 [LINE] 20: + :: val_i2c_addr() :: 112
2025-06-04 14:06:46 [CONT]  20: slot 2 :: val_i2c_addr() :: 112
2025-06-04 14:06:46 [PASS] found I2C address '112'

2025-06-04 14:06:46 [LINE] 21: + :: val_i2c_cnt() :: 2
2025-06-04 14:06:46 [CONT]  21: slot 2 :: val_i2c_cnt() :: 2
2025-06-04 14:06:46 [PASS] found 4 I2C devices (minimum expected 2)
```

#### ⚙️ Notes
- The I2C [Validation Routines](#-validation-routines) use decimal numbers instead of hex
- NIC 3.0 specification states that FRU EEPROM in slot 1 has I2C address of 0x50 or 80 decimal, and EEPROM in slot 2 has I2C address of 0x52 or 82 decimal.  Use the decimal numbers in the .test file.
- The validation function `val_i2c_cnt()` checks for a **minimum** number of I2C devices detected, not the exact count;  some boards have other I2C devices which we do not care about
- 
---

### 🔍 `val_scan()`

**Purpose:**  
Check that the scan chain shift register is not filled with all 0's (`0x00000000`) or all  1's (`0xFFFFFFFF`), which would indicate a scan fault.  May be used after the `scan` or `power up card` commands.

```
2025-06-04 14:20:43 [LINE] 11: power up card :: match :: Power up sequence complete
2025-06-04 14:20:43 [SENT] 'power up card'
2025-06-04 14:20:49 [RECV] Starting NIC slot 2 power up sequence, delay = 250 msec Power up sequence complete Waiting for scan chain data... scan chain shift register 0: 67FFFFFF 0.0 PRSNTB[0]_P# 1 0.1 PRSNTB[1]_P# 1 0.2 PRSNTB[2]_P# 1 0.3 PRSNTB[3]_P# 0 0.4 WAKE_N 0 0.5 TEMP_WARN_N 1 0.6 TEMP_CRIT_N 1 0.7 FAN_ON_AUX 0 1.0 LINK_SPDA_PO# 1 1.1 LINK_SPDB_PO# 1 1.2 ACT_PO# 1 1.3 LINK_SPDA_P1# 1 1.4 LINK_SPDB_P1# 1 1.5 ACT_P1# 1 1.6 LINK_SPDA_P2# 1 1.7 LINK_SPDB_P2# 1 2.0 ACT_P2# 1 2.1 LINK_SPDA_P3# 1 2.2 LINK_SPDB_P3# 1 2.3 ACT_P3# 1 2.4 LINK_SPDA_P4# 1 2.5 LINK_SPDB_P4# 1 2.6 ACT_P4# 1 2.7 LINK_SPDA_P5# 1 3.0 LINK_SPDB_P5# 1 3.1 ACT_P5# 1 3.2 LINK_SPDA_P6# 1 3.3 LINK_SPDB_P6# 1 3.4 ACT_P6# 1 3.5 LINK_SPDA_P7# 1 3.6 LINK_SPDB_P7# 1 3.7 ACT_P7# 1 dsff[2]> 
2025-06-04 14:20:49 [PASS] response contains 'Power up sequence complete'

2025-06-04 14:20:49 [LINE] 12: + :: val_scan() :: Validate scan chain register
2025-06-04 14:20:49 [CONT]  12: power up card :: val_scan() :: Validate scan chain register is not all 1's
2025-06-04 14:20:49 [PASS] Scan chain shift register is valid: 67FFFFFF
```

---

### 🔍 `presence()`

**Purpose:**  
Extract and validate PRSNTBn_N and/or PRSNTBn_OCP2_N pin status from the `cards` command output. Used to detect card presence in various slots.  May only be used with the `cards` command.

```
2025-06-04 14:20:49 [LINE] 13: cards :: presence() :: Cards present in slots 1 and 2
2025-06-04 14:20:49 [SENT] 'cards'
2025-06-04 14:20:56 [RECV] slot 1: 3 slot 2: 7 Cards present in slots 1 and 2 
2025-06-04 14:20:56 [PASS] Found expected card presence text: 'Cards present in slots 1 and 2'
2025-06-04 14:20:56 [INFO] Captured PRSNTB0_N = 1 from slot 1
2025-06-04 14:20:56 [INFO] Captured PRSNTB1_N = 1 from slot 1
2025-06-04 14:20:56 [INFO] Captured PRSNTB2_N = 0 from slot 1
2025-06-04 14:20:56 [INFO] Captured PRSNTB3_N = 0 from slot 1
2025-06-04 14:20:56 [INFO] Captured PRSNTB0_OCP2_N = 1 from slot 2
2025-06-04 14:20:56 [INFO] Captured PRSNTB1_OCP2_N = 1 from slot 2
2025-06-04 14:20:56 [INFO] Captured PRSNTB2_OCP2_N = 1 from slot 2
2025-06-04 14:20:56 [INFO] Captured PRSNTB3_OCP2_N = 0 from slot 2
2025-06-04 14:20:56 [INFO] Internal testcase(s) added: pin capture (+1), new total = 9
2025-06-04 14:20:56 [PASS] PRSNTBn pins captured from cards output
```

The presence() routine captures PRSNTBn and/or PRSNTBn_OCP2 pins and saves them internally.  See `val_pins()` description for usage.

---

### 🔍 `val_pins()`

**Purpose:**  
Parse the scan chain response bit-wise and verify that pin states for the PRSNTBn match the expected hardware configuration. Maps bits from the scan register to known pins. May only be used with the `scan` command.

```
2025-06-04 14:20:56 [TEST] Verify scan data pins match h/w pins for slot 2 :: 
2025-06-04 14:20:56 [LINE] 16: scan :: val_pins() :: 2
2025-06-04 14:20:56 [SENT] 'scan'
2025-06-04 14:21:01 [RECV] scan chain shift register 0: 67FFFFFF 0.0 PRSNTB[0]_P# 1 0.1 PRSNTB[1]_P# 1 0.2 PRSNTB[2]_P# 1 0.3 PRSNTB[3]_P# 0 0.4 WAKE_N 0 0.5 TEMP_WARN_N 1 0.6 TEMP_CRIT_N 1 0.7 FAN_ON_AUX 0 1.0 LINK_SPDA_PO# 1 1.1 LINK_SPDB_PO# 1 1.2 ACT_PO# 1 1.3 LINK_SPDA_P1# 1 1.4 LINK_SPDB_P1# 1 1.5 ACT_P1# 1 1.6 LINK_SPDA_P2# 1 1.7 LINK_SPDB_P2# 1 2.0 ACT_P2# 1 2.1 LINK_SPDA_P3# 1 2.2 LINK_SPDB_P3# 1 2.3 ACT_P3# 1 2.4 LINK_SPDA_P4# 1 2.5 LINK_SPDB_P4# 1 2.6 ACT_P4# 1 2.7 LINK_SPDA_P5# 1 3.0 LINK_SPDB_P5# 1 3.1 ACT_P5# 1 3.2 LINK_SPDA_P6# 1 3.3 LINK_SPDB_P6# 1 3.4 ACT_P6# 1 3.5 LINK_SPDA_P7# 1 3.6 LINK_SPDB_P7# 1 3.7 ACT_P7# 1 dsff[2]> 
2025-06-04 14:21:01 [PASS] PRSNTB0_OCP2_N = 1 (from scan chain PRSNTB[0]_P# = 1 )
2025-06-04 14:21:01 [PASS] PRSNTB1_OCP2_N = 1 (from scan chain PRSNTB[1]_P# = 1 )
2025-06-04 14:21:01 [PASS] PRSNTB2_OCP2_N = 1 (from scan chain PRSNTB[2]_P# = 1 )
2025-06-04 14:21:01 [PASS] PRSNTB3_OCP2_N = 0 (from scan chain PRSNTB[3]_P# = 0 )
2025-06-04 14:21:01 [INFO] Validated 4 of 4 scan-linked pins.
2025-06-04 14:21:01 [INFO] Internal testcase(s) added: pin checks (+3), new total = 12
```

---
