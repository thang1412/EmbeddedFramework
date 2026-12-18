# C Naming

Part of the [C Coding Standard](../c-coding-standard.md). Load this file when
choosing file, type, function, macro, enum, guard, or variable names.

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
| Macro / constant             | `SCREAMING_SNAKE_CASE`                          | `HAL_GPIO_PIN_COUNT`                         |
| Public variable              | Avoid; if unavoidable, `PREFIX_lower_snake`     | —                                            |
| Struct member                | `lower_snake_case`                              | `pin_count`, `timeout_ms`                    |
| Local variable / parameter   | `lower_snake_case`                              | `handle`, `state`                            |
| Boolean                      | `is_*`, `has_*`, `can_*`                        | `is_ready`, `has_data`                       |
| Header guard                 | `LAYER_MODULE_H`                                | `HAL_GPIO_H`, `COMMON_STATUS_H`              |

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

Do not use Hungarian notation (`pHandle`, `u32Count`). Units belong in the name:
`timeout_ms`, `frequency_hz`, `voltage_mv`.
