# C Practices, Numeric Literals, and Example

Part of the [C Coding Standard](../c-coding-standard.md). Load this file for
project-wide practices, numeric literals, constant typing, and a complete
style example.

## Memory, concurrency, and errors

These are mandatory rules, summarized here for coding context:

- No dynamic allocation by default (CR-02).
- No mutable globals without an explicit owner and lifetime (CR-03).
- ISR/task context documented; no blocking in ISRs (CR-07).
- Shared data uses real synchronization, not `volatile` (CR-08).
- No direct stdio in framework code (CR-13).
- Status handling follows [error-handling.md](../error-handling.md).
- HAL design follows [hal-api-standard.md](../hal-api-standard.md).
- OS Interface contracts follow the parallel ops/handle/dispatch anatomy with
  the `OS_` prefix; see
  [../../Documents/Architecture/03-os-abstraction.md](../../Documents/Architecture/03-os-abstraction.md)
  and [naming.md](naming.md).

## State scope, linkage, and debug observability

- Per-instance device state belongs in caller-owned handles or contexts; do not
  move it to a file-scope variable just to expose it to the debugger.
- Use `s` + `PascalCase` for file-scope `static` state owned by one `.c` file
  (for example `sAppLedData`). It has internal linkage but remains visible in
  debugger symbols while debug info and RAM storage exist.
- Use `g` + `PascalCase` only for external-linkage state required by another
  file (for example `gAppLed`); define it once in a `.c` file and declare it
  `extern` in the owning header. Document owner and lifetime (CR-03) and
  prefer an accessor API when possible.
- Use `lower_snake_case` for function-local `static` variables. They are for
  private persistent state of one function, not primary live-watch state;
  promote the state to a file-scope `s...` variable or a documented snapshot
  if continuous observation is needed.
- Automatic local variables and parameters (including test contexts such as
  `ctx`) stay automatic and are observed at breakpoints/steps; do not widen
  their scope only for debugging.
- Debugger live watch does not relax concurrency rules: shared ISR/task data
  uses real synchronization, not `volatile` (CR-08). `volatile` is not a
  debugging mechanism; use it only for hardware/async-data reasons under the
  C language rules.

## Numeric literals and constant typing

Hex constants:

- Prefix is lowercase `0x`; hex digits are uppercase; the digit count is an
  even number (byte-padded, smallest width that holds the value where
  practical, so `0x3` becomes `0x03` and `0xF` becomes `0x0F`).
- Suffix is omitted or uppercase `U`. New hand-written code uses `U`, not
  `L`, `UL`, or `LL`.
- `U` is required for:
  - the left operand of `<<` (`1U << BIT`, `0x03U << shift`);
  - unsigned quantities such as lengths, counts, timeouts, and delays
    (`1000U`, `MODEL_LED_COUNT` values);
  - hex values at or above `0x80000000` (`0xE000E010U`).
- Small masks and offsets below `0x80000000` SHOULD omit `U` when it does not
  change meaning (`0x03`, `0x0400`). Do not carry lowercase suffixes (`0x03u`).
- A value that is a hardware register-field encoding or mask is hex; a bit
  position printed as decimal by the reference manual is decimal; driver-level
  enumerations and pure arithmetic factors are decimal.
- Use explicit casts for narrowing conversions so warnings stay clean.

Names and units:

- A constant whose unit is not obvious carries the unit in its name
  (`timeout_ms`, `frequency_hz`, `voltage_mv`).
- Hardware addresses, masks, timeouts, protocol values, and repeated literals
  use named constants. Prefer an existing macro over a duplicate raw number.
- A genuinely new shared constant is added to the owning header first (for
  example the MCU device header for register fields), then used everywhere.
- Pure local arithmetic factors may stay inline when their meaning is obvious.

## Example

```c
/* Framework/Src/dev/dev_led.c */
#include "dev_led.h"

#include <stddef.h>

#include "common/common_status.h"
#include "hal_gpio.h"

FW_Status_t Dev_LED_Init(Dev_LED_t *led, HAL_GPIO_Handle_t *gpio, HAL_GPIO_Pin_t pin)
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

This example demonstrates: include order, public API prefix, parameter
validation, status return, naming, TAB indentation, and the absence of platform
types.
