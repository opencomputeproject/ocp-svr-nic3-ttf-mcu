
# 🧪 DSFF Embedded Board Test Runner

This project provides a Perl-based test runner for automated validation of embedded hardware—such as the DSFF Thermal Test Fixture (TTF) board. It integrates startup monitoring, serial command exchange, scan-chain analysis, and pin validations.

P R E L I M I N A R Y

Not intended for external use.   Will not work on Windows.  Intended for development test only on Mac/Linux.

---

## 📁 Files

- `test_runner.pl` – Main executable. Loads `.test` files, executes tests, validates responses.
- `test_validations.pl` – Collection of Perl subroutines for hardware-specific validation.
- `*.test` – Human-readable test script files (e.g. `scanchain.test`, `testcase_C.test`).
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

## Command Syntax Legend

- `[]` = optional
- `<>` = value placeholder (user supplies actual number or string)
- `|`  = one of the listed options


---


## ✅ Supported Commands (in `.test` files)

| Command         | Type | Argument(s) or comment |
|----------------|-------------|--------------------------|

- `+					| val_scan()		| validate scan chain register`
- `+ 					| val_i2c_addr() 	| 112`
- `+ 					| val_i2c_addr() 	| 80`
- `+ 					| val_i2c_addr() 	| 82`
- `+ 					| val_i2c_cnt() 	| 2`

- `eeprom show 			| match 			| EEPROM found at SMB address 0x50 in slot 1`
- `eeprom show 			| match 			| EEPROM found at SMB address 0x52 in slot 2`
- `power down card		| match				| Power down sequence complete`
- `power down card		| match				| Power is already down on NIC card`
- `power status 		| match 			| card in slot 2 is powered down`
- `power status 		| match 			| card in slot 2 is powered up`
- `power status 		| match 			| slot 1 is powered down`
- `power status 		| match 			| slot 2 is powered down`
- `power status 		| match 			| slot 2 is powered up`
- `power up aux 		| match 			| Set AUX_PWR_EN to 1`
- `power up card 		| match 			| Cannot power up slot 2 card unless slot 1 card AUX is on`
- `power up card 		| match 			| Power up sequence complete`

- `scan					| match				| card not present/powered`
- `scan					| val_pins()		| 1`
- `sleep 				| sleep 			| 1 | wait for card to power up`
- `sleep 				| sleep 			| 1 | wait for power to come up`
- `sleep 				| sleep 			| 1 | wait for power to go off`

### 🧭 `cards`

#### 📌 Description
Show which slots are occupied by a NIC card. 

#### 🛠️ Command Behavior 
- **Syntax:** `cards`
- **Responses:**
  - One card in slot N only → `Card present in slot N`
  - Two cards <N> → `Cards present in slots 1 and 2`
  - No cards → `No cards present`

#### 🧪 Test Runner Usage
Each `cards` line in a .test file sends the command in the left column to the CLI. It then validates the board response based on
the validation type in the middle column.  The `match` validation type requires a string in the right column to match in the response. The `presence()` type of validation
captures the state of PRSNTBn for any occupied slots for processing in a later command. It also validates just like the `match` type.

🚧 TODO finish explaining how to use this captured data.

#### ✅ Test Runner Example (2 cards inserted)

```
cards 				| match 			| Cards present in slots 1 and 2
cards 				| presence()		| Cards present in slots 1 and 2
```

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

Each `read` line in a .test file sends the read command and pin name in the left column to the CLI. It then validates the board response based on
the validation type in the middle column.  The `read_pin` validation type requires the expected state (0 or 1) and the expected pin direction
(Input or Output, case sensitive) in the right column to match in the response.  This is the
only validation available for the `read` command.

#### ⚙️ Notes
- At the CLI, the user must use the Arduino pin number.
- In the test runner, symbolic names are required instead of pin numbers for clarity.
- Use the `pins` command for a list of pin numbers and names.
- The slot number displayed is for convenience and does not necessarily associate the pin with a slot.

---

### 🧭 `slot`

#### 📌 Description
Show current NIC slot or select a slot.  
- No argument: displays current slot  
- `slot 1` or `slot 2`: selects NIC slot 1 or 2 respectively

#### 🛠️ Command Behavior 
- **Syntax:** `slot [<1|2>]`
- **Responses:**
  - No argument → `Current slot selected is N`
  - Argument <N> → `Slot changed to N`

#### 🧪 Test Runner Usage
Each `slot` line in a .test file sends the command and optional argument in the left column to the CLI. It then validates the board response based on
the validation type in the middle column.  The `match` validation type requires a string in the right column to match in the response.  This is the
only validation available for the `slot` command.

#### ✅ Test Runner Examples

```
slot 				| match 			| Current slot selected is 1
slot 1				| match 			| Slot changed to 1
slot 2				| match				| Slot changed to 2
```

---

### 🧭 `write`

#### 📌 Description
Write a GPIO pin value.

#### 🧑‍💻 CLI Usage
- **Syntax:** `write <pin_number> <value>`
- **<pin_number>** Numeric, Arduino-style pin number 
- **<value>** 0 or 1
- **Example:** `write 41 1` Response: `Wrote 1 to pin # 41 slot 2 (AUX_EN_OCP2)`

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
only validation available for the `write` command.

Tip: Add the `read` command immediately after a `write` command to verify that the write worked.  Output pin states can be read.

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

If a mismatch is found between expected test case count and actual, a warning is issued.  The 
expected test case count is calculated by adding the number of test cases is in the input
file to the internal test cases generated by various context in the input file.

---

## ⚙️ Features

- Auto-detects board boot state and validates banner, version, revision
- Supports human-readable `.test` scripting
- Custom validation logic via `test_validations.pl`
- Logs test pass/fail in real time with timestamped output
- Color-coded console output for clarity

---

## 🧪 Validation Routines

Use these in `.test` files as `:: function_name()` entries to analyze board responses after sending a command.

### 🔍 `val_i2c_addr()`

**Purpose:**  
Parse and log I2C addresses from the response (e.g. device discovery on the I2C bus).

---

### 🔍 `val_i2c_cnt()`

**Purpose:**  
Parse and count I2C addresses found in the response. Used to verify that a specific number of devices are present.

---

### 🔍 `val_scan()`

**Purpose:**  
Check that the scan chain shift register is not filled with all 1's (`0xFFFFFFFF`), which would indicate a scan fault.

---

### 🔍 `presence()`

**Purpose:**  
Extract and validate PRSNTB pin status from the `cards` command output. Used to detect card presence in various slots.

---

### 🔍 `val_pins()`

**Purpose:**  
Parse the scan chain response and verify that logical pin states match the expected hardware configuration. Maps bits from the scan register to known pins.

---
