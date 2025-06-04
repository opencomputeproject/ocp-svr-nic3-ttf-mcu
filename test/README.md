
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

## ✅ Supported Commands 

| Command  | CLI  | Test Runner | Validation Type(s)         |
| -------- | -------------- | ----------- | -------------------------- |
| `cards`  | ✅              | ✅           | `match`, `presence()`      |
| `eeprom` | ✅              | ✅           | `match`                    |
| `slot`   | ✅              | ✅           | `match`                    |
| `scan`   | ✅              | ✅           | `val_scan()`, `val_pins()` |
| `read`   | ✅              | ✅           | `read_pin`                 |
| `write`  | ✅              | ✅           | `write_pin`                |
| `sleep`  | ❌              | ✅           | `sleep` (no-op)            |


## Command Syntax Legend

This syntax is used in the command descriptions below.

- `[]` = optional
- `<>` = value placeholder (user supplies actual number or string)
- `|`  = one of the listed options


---

# TODO list - commands/arguments yet to be documented


- `+					| val_scan()		| validate scan chain register`
- `+ 					| val_i2c_addr() 	| 112`
- `+ 					| val_i2c_addr() 	| 80`
- `+ 					| val_i2c_addr() 	| 82`
- `+ 					| val_i2c_cnt() 	| 2`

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
Each `cards` line in a .test file sends the command in the left column to the CLI. It then 
validates the board response based on the validation type in the middle column.  The `match` 
validation type is required and expects a string in the right column to match in the response. 

🚧 TODO finish explaining how to use this captured data.

#### ✅ Test Runner Example (2 cards inserted)
The first line below verifies that a card is present in slot 1.  The second line verifies that cards are inserted in slots 1 and 2, but
also captures the state of the PRSNTBn input pins for both cards for use in validating scan chain signals.

```
cards               | match             | Card present in slot 1
cards 				| presence()		| Cards present in slots 1 and 2
```

---

### 🧭 `eeprom`

#### 📌 Description
Show FRU EEPROM contents for the currently selected slot
- No argument: displays help  
- `show` or `dump <start_address> <byte_count>`: hex dump of FRU EEPROM contents starting at `<start_address>` for `<byte_count>` bytes.

#### 🛠️ Command Behavior 
- **Syntax:** `eeprom [<show | dump <start_address> <byte_count>]`
- **Responses:**
  - No argument → Displays help information for command.
  - Argument `<show>` → `Slot changed to N`
  - Arguments `dump <start_address> <byte_count>` 

#### 🧪 Test Runner Usage
Each `eeprom` line in a .test file sends the command and required argument in the left column to the CLI. It then validates the board response based on
the validation type in the middle column.  The `match` validation type requires a string in the right column to match in the response.  This is the
only validation available for the `slot` command.

#### ✅ Test Runner Examples

By definition in the NIC 3.0 spec, FRU EEPROMs are addressed based on slot number.  For 2 slots, the addresses are:
- Slot 1 0x50
- Slot 2 0x52

The `eeprom` command may be used in a test runner file to verify that the FRU EEPROM is present.  At this time, no parsing is done with the
command response in terms of contents of the EEPROM.

```
eeprom show             | match                         | EEPROM found at SMB address 0x50 in slot 1
eeprom show             | match                         | EEPROM found at SMB address 0x52 in slot 2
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
- **Syntax:** `scan | match | <expected response sub-string>`
- **Behavior:** Sends command, validates substring

#### ✅ Test Runner Example

```
power up card 		| match 			| Power up sequence complete
+					| val_scan()		| Validate scan chain register is not all 1's
cards 				| presence()		| Cards present in slots 1 and 2

test_info			| Check scan chain  | Verify scan data pins match h/w pins for slot
scan				| val_pins()		| 1

slot 2				| match				| Slot changed to 2
power up card		| match				| Power up sequence complete
+					| val_scan()		| Validate scan chain register is not all 1's
cards 				| presence()		| Cards present in slots 1 and 2

test_info			| Check scan chain  | Verify scan data pins match h/w pins for slot
scan				| val_pins()		| 2

slot 1				| match				| Slot changed to 1
power status		| match				| card in slot 1 is powered up
scan				| val_scan()		| Verify scan chain register
+					| val_pins()		| 1

slot 2				| match				| Slot changed to 2
power status		| match				| card in slot 2 is powered up
scan				| val_scan()		| Verify scan chain register
+					| val_pins()		| 2
```

Each `scan` line in a .test file sends the scan command and pin name in the left column to the CLI. It then validates the board response based on
the validation type in the middle column.  The `read_pin` validation type requires the expected state (0 or 1) and the expected pin direction
(Input or Output, case sensitive) in the right column to match in the response.  This is the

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
Delay for specified number of seconds.   Not available in the CLI.  Useful to delay while waiting for an event such as card power up or down.


#### 🧪 Test Runner Usage
Each `sleep <number_of_seconds>` line in a .test file invokes a delay for `<number_of_seconds>`. The `sleep` validation type is required but is a placeholder and does no validation.

#### ✅ Test Runner Example

```
sleep 5 			| sleep 			| <comment - why delay for 5 seconds>
```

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
required validation type for the `write` command.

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
