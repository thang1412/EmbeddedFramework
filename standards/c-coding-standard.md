# C Coding Standard

- **Language:** C11
- **Formatting source of truth:** [../.clang-format](../.clang-format)
- **Mandatory constraints:** [../rules/coding-rules.md](../rules/coding-rules.md),
  [../rules/architecture-rules.md](../rules/architecture-rules.md)

## 1. Formatting

- Indentation: 4 spaces, no tabs.
- Braces: Allman style (opening brace on its own line) for functions, structs,
  enums, and control statements.
- Braces are always required, even for one-line bodies.
- Maximum line length: 100 columns.
- One statement per line; one declaration per line.
- Pointer star binds to the name: `void *context`, `HAL_GPIO_Handle_t *handle`.
- Spaces around binary operators; no space after a cast: `(uint8_t)value`.
- Use `NULL` for null pointers in framework code (`stddef.h`).
- Files end with one newline, LF line endings.
- Run `clang-format -i` on changed C files before commit. Do not hand-fight the
  formatter.

## 2. Files and headers

### 2.1 File naming

| Kind                  | Pattern                          | Example                         |
| --------------------- | -------------------------------- | ------------------------------- |
| HAL interface         | `hal_<peripheral>.h`             | `hal_gpio.h`                    |
| Device                | `dev_<component>.{h,c}`          | `dev_led.c`                     |
| Manager               | `mng_<service>.{h,c}`            | `mng_system.c`                  |
| Application           | `app_<module>.{h,c}`             | `app_main.c`                    |
| Common                | `common_<topic>.{h,c}`           | `common_status.h`               |
| Platform HAL backend  | `<mcu>_hal_<peripheral>.c`       | `stm32f4_hal_gpio.c`            |
| Imported MCU driver   | Preserve legacy name until refactor | `stm32f446xx_gpio_driver.c`  |
| BSP                   | `bsp_<board>.{h,c}`              | `bsp_nucleo_f446re.c`           |
| Test                  | `test_<unit>.c`                  | `test_dev_led.c`                |

Use lowercase `snake_case` for file names. Directory names keep their
documented capitalization (`Framework/`, `Platform/`, `STM32F4`, ...).

### 2.2 Header guards

Use a unique guard derived from layer, module, and file:

```c
#ifndef HAL_GPIO_H
#define HAL_GPIO_H

/* ... */

#endif /* HAL_GPIO_H */
```

Private platform headers include the MCU prefix, for example
`STM32F4_HAL_GPIO_H`. Do not use `#pragma once` in portable framework headers.

### 2.3 Header contents

- Public headers declare the public API only. Implementation details stay in
  `.c` or private headers beside it.
- Public headers are self-contained and include every dependency.
- Do not expose internal struct fields unless callers must allocate the object;
  if they must, document the fields that are not for public use.
- No `static` variables in headers (except intentional `static inline`
  functions).
- No executable code in headers except `static inline` dispatch helpers and
  constant definitions.

### 2.4 Include order

Groups separated by one blank line, in this order:

1. The matching header of the `.c` file (if any).
2. C standard headers (`<stdint.h>`, `<stddef.h>`, `<stdbool.h>`).
3. Framework public headers (`"common_*.h"`, `"hal_*.h"`, `"dev_*.h"`, ...).
4. Platform/private headers.
5. Vendor/CMSIS headers (platform code only).

Never use relative paths such as `"../hal/hal_gpio.h"`. Include directories are
part of the build target contract. Do not rely on transitive includes
(CR-15).

## 3. Naming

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

## 4. Types and declarations

- Use `<stdint.h>` fixed-width types at hardware and protocol boundaries.
- Use `bool` from `<stdbool.h>`, not `int` or custom `BOOL`.
- Use `size_t` for object sizes and counts in memory APIs.
- Define an enum with explicit values when the numeric value is part of a
  protocol, register, or persisted format.
- Do not `typedef` pointer types. A pointer must be visible at the call site.
- Use `const` for input pointers and read-only data.
- Use designated initializers for structs with more than a few fields.
- Prefer returning a struct by value only for small, trivially copyable
  aggregates; use output parameters for larger values.
- `void *context` is an opaque backend boundary type. It is cast to the
  backend's private context inside the backend, never in framework code.
- Do not use bitfields to model hardware registers; use masks and shifts with
  explicit-width unsigned types.
- Do not use floating point in framework logic unless the feature requires it;
  document precision and toolchain assumptions when it is used.

## 5. Functions and statements

- Public functions validate their parameters (CR-06).
- Fallible functions return `FW_Status_t` (working name; see
  [error-handling.md](error-handling.md)).
- Out parameters are written only on success unless the contract says
  otherwise; document this.
- Use early returns for error handling. `goto cleanup` is allowed for a single,
  clearly labeled cleanup path; never jump backwards.
- Every `switch` has a `default` unless the enum is exhaustively checked and
  the compiler enforces it; the default still returns or handles the error.
- Do not put assignments inside conditions. Do not use comma expressions for
  side effects.
- Parenthesize mixed operators; do not rely on reader memory of precedence.
- Use `UINT32_C(...)`, `INT32_C(...)` when a literal's type matters.
- Do not rely on implementation-defined integer conversions. Cast explicitly
  when narrowing, and validate the range first.
- Function prototypes in public headers name their parameters; this is part of
  the documentation.

## 6. Preprocessor

- Use header guards, not `#pragma once`.
- Function-like macros: uppercase, parenthesize every parameter and the whole
  expression, and wrap multi-statement macros in `do { ... } while (0)`.
- Prefer `static inline` functions to function-like macros where both work.
- Use `#if defined(X)` rather than `#ifdef X` for composed conditions.
- Do not define macros that hijack common identifiers or keywords.
- Compile-time configuration uses named headers, not incidental build flags
  (CR-20).
- `#error` for unsupported configurations is preferable to silently compiling a
  wrong firmware.

## 7. Memory, concurrency, and errors

These are mandatory rules, summarized here for coding context:

- No dynamic allocation by default (CR-02).
- No mutable globals without an explicit owner and lifetime (CR-03).
- ISR/task context documented; no blocking in ISRs (CR-07).
- Shared data uses real synchronization, not `volatile` (CR-08).
- No direct stdio in framework code (CR-13).
- Status handling follows [error-handling.md](error-handling.md).
- HAL design follows [hal-api-standard.md](hal-api-standard.md).

## 8. Example

```c
/* Framework/Src/dev/dev_led.c */
#include "dev_led.h"

#include <stddef.h>

#include "common_status.h"
#include "hal_gpio.h"

FW_Status_t Dev_LED_Init(Dev_LED_t *led,
                         HAL_GPIO_Handle_t *gpio,
                         HAL_GPIO_Pin_t pin)
{
    if ((led == NULL) || (gpio == NULL))
    {
        return FW_STATUS_INVALID_PARAM;
    }

    led->gpio = gpio;
    led->pin = pin;

    return FW_STATUS_OK;
}

FW_Status_t Dev_LED_On(Dev_LED_t *led)
{
    if (led == NULL)
    {
        return FW_STATUS_INVALID_PARAM;
    }

    return HAL_GPIO_Write(led->gpio, led->pin, HAL_GPIO_HIGH);
}
```

This example demonstrates: include order, `static`-free public API prefix,
parameter validation, status return, naming, and the absence of platform types.

## 9. Exceptions and legacy code

- Imported driver code is exempt from this standard until its refactor.
- The exemption is recorded per module, not globally.
- While exempt, legacy code still must not leak MCU headers into `Framework/`.
- When a module is refactored, its new public headers and changed functions
  follow this standard completely. Do not leave a module half-standardized
  without a recorded reason.
