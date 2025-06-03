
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
- Firmware version extraction
- Board revision detection

Each of these generates an **internal test case**, reported in the final summary.

---

## 📝 Test File Format (`.test`)

Each line is a pipe-delimited command:

```text
<command> | <label> | <match text or function> | <optional notes>
```

Blank lines and comments (`#`) are ignored.

### Sample:

```text
test_info         | Use Case A            | Verifying dual board presence
cards             | presence()            | Cards present in slots 1 and 2
scan              | val_scan()            | Validate scan chain register is not all 1's
slot 2            | match                 | Slot changed to 2
```

---

## ✅ Supported Commands (in `.test` files)

| Command         | Description |
|----------------|-------------|
| `test_info`     | Logs a label or description |
| `slot N`        | Sends `slot N` to board |
| `scan`, `cards`, etc. | Sends literal command to board |
| `:: match ::`   | Wait for expected string in response |
| `:: val_xxx()`  | Calls a validation function (defined in `test_validations.pl`) |

---

## 🧩 Example Line Breakdown

```text
cards | presence() | Cards present in slots 1 and 2
```

- Sends: `cards`
- Expects: Line containing `"Cards present in slots 1 and 2"`
- Runs: `presence()` validation on response

```text
scan | val_pins() | 1
```

- Sends `scan`
- Runs `val_pins()` validation using captured hardware pin state

---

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
=== TEST SUMMARY ===
Testcases:      15 from scanchain.test
Tests run:      25 (includes 4 internal testcases)
Passed:         25
Failed:         0
```

If a mismatch is found between expected test case count and actual, a warning is issued.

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
