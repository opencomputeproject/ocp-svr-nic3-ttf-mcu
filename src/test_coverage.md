| Area                           | Covered?    | Validation Type                      | Notes                                                             |
| ------------------------------ | ----------- | ------------------------------------ | ----------------------------------------------------------------- |
| **Scan chain** correctness     | ✅ partial   | `val_scan()`, `val_pins()`           | Expand tests to different slot/card combinations                  |
| **PRSNTBn pins** (card detect) | ✅           | `presence()` + `val_pins()`          | Good existing test                                                |
| **Power control** (AUX/MAIN)   | ⚠️ partial  | `power`, `read_pin`, LED observation | Could verify voltage presence if GPIO reads reflect this          |
| **Pull-up verification**       | ⚠️ one case | `scan` + bit analysis                | Consider parametrized scan tests to catch silent floaters         |
| **I2C device presence**        | ✅           | `val_i2c_addr()`, `val_i2c_cnt()`    | Good, but check bus-switch failures (e.g. PCA9546 not responding) |
| **GPIO direction/config**      | ⚠️ partial  | `read_pin`, `write_pin`              | Add explicit direction checks (e.g. can't write to input)         |
| **EEPROM addressing per slot** | ✅           | `match` on `eeprom show`             | Already validated                                                 |
| **Board rev detection**        | ✅           | internal boot check                  | Check against config file                                         |
| **Pin naming and mapping**     | ⚠️ partial  | `read`, `write`, `pins` command      | Could write a sweep test to confirm mapping consistency           |
| **Heartbeat LED logic**        | ❌           | manual                               | Not testable from CLI; may need visual or photo trigger           |
| **Temperature warning pins**   | ❌           | possible via scan or read            | Worth adding if pins are defined in scan or GPIO bank             |
