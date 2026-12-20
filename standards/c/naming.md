# C Naming

Part of the [C Coding Standard](../c-coding-standard.md). Load this file when
choosing file, type, function, macro, enum, guard, or variable names.
Automated enforcement: [check_c_naming.py](../../Tools/standards/check_c_naming.py).

## File naming

| Kind                  | Pattern                          | Example                         |
| --------------------- | -------------------------------- | ------------------------------- |
| HAL interface         | `hal_<peripheral>.h`             | `hal_gpio.h`                    |
| Device                | `dev_<component>.{h,c}`          | `dev_led.c`                     |
| Manager               | `mng_<service>.{h,c}`            | `mng_system.c`                  |
| Application           | `app_<module>.{h,c}`             | `app_main.c`                    |
| Common                | `common_<topic>.{h,c}`           | `common_status.h`               |
| Platform HAL backend  | `<mcu>_hal_<peripheral>.c`       | `stm32f4_hal_gpio.c`            |
| MCU driver            | `stm32f446xx_<module>_driver.{h,c}` | `stm32f446xx_gpio_driver.c`  |
| BSP                   | `bsp_<board>.{h,c}`              | `bsp_nucleo_f446re.c`           |
| Test                  | `test_<unit>.c`                  | `test_dev_led.c`                |
| Example               | `<NN>_<name>.c`                  | `01_led_toggle.c`               |

Use lowercase `snake_case` for file names. Directory names keep their
documented capitalization (`Framework/`, `Platform/`, `STM32F4`, ...).

## Naming

| Entity                       | Convention                                      | Example                                      |
| ---------------------------- | ----------------------------------------------- | -------------------------------------------- |
| Public function              | `Prefix_PascalCase`                             | `HAL_GPIO_Write`, `Dev_LED_Init`             |
| Static function              | `lower_snake_case`                              | `stm32f4_gpio_write`                         |
| Exported ops table           | `PREFIX_Peripheral_Ops`                         | `STM32F4_GPIO_Ops`                           |
| Type                         | `PascalCase_t`                                  | `FW_Status_t`, `HAL_GPIO_Handle_t`           |
| Enum type                    | `PascalCase_t`                                  | `HAL_GPIO_State_t`                           |
| Enumerator                   | `PREFIX_SCREAMING_SNAKE`                        | `HAL_GPIO_HIGH`, `FW_STATUS_OK`              |
| Macro / compile-time const   | `SCREAMING_SNAKE_CASE`                          | `HAL_GPIO_PIN_COUNT`                         |
| File-scope static variable   | `s` + `PascalCase`                              | `sAppLedData`, `sDevButtonState`             |
| External global variable     | `g` + `PascalCase`                              | `gAppLed`, `gAppLedConfig`                   |
| Function-local static        | `lower_snake_case`                              | `debounce_start_ms`                          |
| Struct member                | `lower_snake_case`                              | `pin_count`, `timeout_ms`                    |
| Local variable / parameter   | `lower_snake_case`                              | `handle`, `state`, `ctx`                     |
| Boolean                      | `is_*`, `has_*`, `can_*`                        | `is_ready`, `has_data`                       |
| Header guard                 | `LAYER_MODULE_H`                                | `HAL_GPIO_H`, `COMMON_STATUS_H`              |

Compile-time constants (`#define`, enum values) remain
`SCREAMING_SNAKE_CASE`. File-scope `const` data objects follow the `s`/`g`
variable convention (for example `sAppLedConfig`); exported ops tables keep
the `PREFIX_Peripheral_Ops` form.

### When to use snake_case versus PascalCase

- `lower_snake_case` is for names whose scope is local or internal to a
  translation unit: file names, static functions, struct members, automatic
  local variables and parameters, and function-local `static` variables.
- `PascalCase` (with its required prefix or `_t` suffix) is for
  externally-named entities: types (`PascalCase_t`), public functions
  (`Prefix_PascalCase`), and file-scope data objects (`s`/`g` + `PascalCase`).
- `SCREAMING_SNAKE_CASE` is for macros, enumerators, and compile-time
  constants.
- Prefer caller-owned handles/contexts and accessor APIs over shared mutable
  globals. When a file-scope or external variable is unavoidable, document its
  owner and lifetime (CR-03); external variables are defined once in a `.c`
  file and declared with `extern` in the owning header.

The lowercase `s` and `g` are storage-linkage prefixes, not type prefixes:
`s` marks a file-scope `static` variable (internal linkage), while `g` marks
an external-linkage global used from another file. They are the only permitted
variable prefix letters. Do not use type or unit Hungarian prefixes such as
`pHandle`, `u32Count`, or `bFlag`; units belong in the name (`timeout_ms`,
`frequency_hz`, `voltage_mv`). Keeping `s`/`g` variables in PascalCase makes
persistent file/global state visually distinct from local `lower_snake_case`
variables and easy to recognize in debugger live-watch windows. Function-local
`static` variables stay `lower_snake_case`; if a value needs continuous debug
observation, prefer a file-scope `s...` variable or a documented snapshot.

Project-owned C sources, headers, tests, examples, and example file names were
migrated to this policy under D-034; future code must follow it. Do not mix a
bulk rename with a behavior change. Memory-mapped register field names in
`stm32f446xx.h` mirror the reference-manual register names and are exempt from
struct-member casing; vendor runtime wrappers and the exported
`PREFIX_Peripheral_Ops` table pattern are also retained. Static inline helper
functions follow the static-function rule (`lower_snake_case`), and public API
abbreviations are spelled out where practical (for example
`PeripheralClockControl`, not `PeriClockControl`).

Layer prefixes:

| Prefix                     | Owner                                  |
| -------------------------- | -------------------------------------- |
| `FW_`                      | Common framework infrastructure        |
| `HAL_`                     | HAL interface                          |
| `Dev_`                     | Device layer                           |
| `Mng_`                     | Manager layer                          |
| `App_`                     | Application layer                      |
| `BSP_`                     | Board support                          |
| `STM32F4_`, `STM32G4_`, `ESP32S3_` | Platform backends             |
