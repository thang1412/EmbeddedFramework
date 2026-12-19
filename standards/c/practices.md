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
