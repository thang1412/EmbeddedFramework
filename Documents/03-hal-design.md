# 03 — HAL Design

- **Status:** Accepted pattern; API details finalized in M3
- **Scope:** `Framework/Inc/hal/` and `Platform/**/HAL/`
- **Normative rules:** [../rules/architecture-rules.md](../rules/architecture-rules.md),
  [../standards/hal-api-standard.md](../standards/hal-api-standard.md)
- **Related:** [01-architecture.md](01-architecture.md),
  [02-layer-dependencies.md](02-layer-dependencies.md)

## 1. Purpose

This document defines how hardware is abstracted so that Device, Manager, and
Application code can run on STM32F4, STM32G4, and ESP32-S3 without changes.

The HAL is an **interface + backend + binding** model:

- The **interface** is MCU-agnostic and lives in `Framework/Inc/hal/`.
- The **backend** implements the interface for one MCU family and lives in
  `Platform/**/HAL/`. It is framework-owned adaptation code, not the vendor ST
  HAL; it translates HAL operations to the register-level MCU driver.
- **Binding** assigns a backend ops table to a handle at the composition root,
  before the handle is initialized.

Function pointers are the dispatch mechanism, not the architecture itself. The
architecture is dependency inversion: upper layers own the contract, platform
layers implement it.

## 2. Why function pointers

| Benefit                  | Explanation                                                              |
| ------------------------ | ------------------------------------------------------------------------ |
| Backend substitution     | STM32F4, STM32G4, and ESP32-S3 provide different ops tables               |
| Host unit testing        | A test supplies a fake ops table; no target hardware and no `#ifdef TEST` |
| Multiple instances       | Each handle carries its own ops and context (UART1, UART2, ...)           |
| Link-time decoupling     | Device code links against the interface, not a vendor library             |
| Explicit dependencies    | The composition root shows exactly which backend is used                  |

Costs:

- One indirect call per HAL operation; no inlining across the boundary.
- The compiler cannot see through the backend call.
- A NULL ops entry becomes a runtime concern, so dispatch helpers validate it.

These costs are acceptable at a hardware boundary. They are **not** acceptable
inside register-level hot loops or for tiny internal helpers. See section 8.

## 3. Pattern

```text
+-------------------+        calls         +---------------------+
| Device / Manager  | -------------------> | HAL inline thunk    |
+-------------------+                      +----------+----------+
                                                      |
                                                      | handle->ops->op(context, ...)
                                                      v
                                           +---------------------+
                                           | Backend ops table   |
                                           | STM32F4 / G4 / ESP  |
                                           +----------+----------+
                                                      |
                                                      v
                                           +---------------------+
                                           | MCU driver/registers|
                                           +---------------------+
```

Four pieces:

1. **Ops table** — `const` struct of function pointers. One instance per
   backend, shared by all handles of that backend.
2. **Handle** — `{ const ops *, void *context }`. One instance per hardware
   instance or peripheral channel.
3. **Context** — backend-private state (port base address, driver handle,
   configuration). Opaque to framework code.
4. **Dispatch helper** — inline function in the public header. Validates the
   handle and ops table, maps a NULL operation entry to
   `FW_STATUS_NOT_SUPPORTED`, then calls through the table.

## 4. GPIO walk-through (design sample)

> The code below is a **design sample**; the final GPIO types and
> configuration contract are in sections 6 and 7. The framework status type is
> `FW_Status_t` (D-018).

### 4.1 Interface

```c
/* Framework/Inc/hal/hal_gpio.h — illustrative, finalized in M3 */
#ifndef HAL_GPIO_H
#define HAL_GPIO_H

#include <stdint.h>

#include "common/common_status.h"

typedef struct
{
    uint8_t port;
    uint8_t pin;
} HAL_GPIO_Pin_t; /* Fields are opaque to framework code. */

typedef enum
{
    HAL_GPIO_LOW = 0,
    HAL_GPIO_HIGH
} HAL_GPIO_State_t;

typedef struct
{
    FW_Status_t (*init)(void *context);
    FW_Status_t (*write)(void *context,
                         HAL_GPIO_Pin_t pin,
                         HAL_GPIO_State_t state);
    FW_Status_t (*read)(void *context,
                        HAL_GPIO_Pin_t pin,
                        HAL_GPIO_State_t *state);
    FW_Status_t (*toggle)(void *context,
                          HAL_GPIO_Pin_t pin);
} HAL_GPIO_Ops_t;

typedef struct
{
    const HAL_GPIO_Ops_t *ops;
    void *context;
} HAL_GPIO_Handle_t;

static inline FW_Status_t HAL_GPIO_Init(HAL_GPIO_Handle_t *handle)
{
    if ((handle == NULL) || (handle->ops == NULL))
    {
        return FW_STATUS_INVALID_PARAM;
    }

    if (handle->ops->init == NULL)
    {
        return FW_STATUS_NOT_SUPPORTED;
    }

    return handle->ops->init(handle->context);
}

static inline FW_Status_t HAL_GPIO_Write(HAL_GPIO_Handle_t *handle,
                                         HAL_GPIO_Pin_t pin,
                                         HAL_GPIO_State_t state)
{
    if ((handle == NULL) || (handle->ops == NULL))
    {
        return FW_STATUS_INVALID_PARAM;
    }

    if (handle->ops->write == NULL)
    {
        return FW_STATUS_NOT_SUPPORTED;
    }

    return handle->ops->write(handle->context, pin, state);
}

static inline FW_Status_t HAL_GPIO_Read(HAL_GPIO_Handle_t *handle,
                                        HAL_GPIO_Pin_t pin,
                                        HAL_GPIO_State_t *state)
{
    if ((handle == NULL) || (handle->ops == NULL) || (state == NULL))
    {
        return FW_STATUS_INVALID_PARAM;
    }

    if (handle->ops->read == NULL)
    {
        return FW_STATUS_NOT_SUPPORTED;
    }

    return handle->ops->read(handle->context, pin, state);
}

static inline FW_Status_t HAL_GPIO_Toggle(HAL_GPIO_Handle_t *handle,
                                          HAL_GPIO_Pin_t pin)
{
    if ((handle == NULL) || (handle->ops == NULL))
    {
        return FW_STATUS_INVALID_PARAM;
    }

    if (handle->ops->toggle == NULL)
    {
        return FW_STATUS_NOT_SUPPORTED;
    }

    return handle->ops->toggle(handle->context, pin);
}

#endif /* HAL_GPIO_H */
```

The interface does not know GPIO port names, register layouts, pin mux
registers, or whether the MCU uses a GPIO matrix. It also does not define its
own status type.

### 4.2 Backend

```c
/* Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_gpio.c — illustrative */
#include "hal_gpio.h"
#include "stm32f446xx_gpio_driver.h"

typedef struct
{
    GPIO_TypeDef *port;
} STM32F4_GPIO_Context_t;

static FW_Status_t stm32f4_gpio_init(void *context)
{
    STM32F4_GPIO_Context_t *ctx = (STM32F4_GPIO_Context_t *)context;

    if (ctx == NULL)
    {
        return FW_STATUS_INVALID_PARAM;
    }

    /* Configure the port through the STM32F4 GPIO driver. */
    return FW_STATUS_OK;
}

static FW_Status_t stm32f4_gpio_write(void *context,
                                      HAL_GPIO_Pin_t pin,
                                      HAL_GPIO_State_t state)
{
    STM32F4_GPIO_Context_t *ctx = (STM32F4_GPIO_Context_t *)context;

    if (ctx == NULL)
    {
        return FW_STATUS_INVALID_PARAM;
    }

    /* Translate the portable request to the GPIO driver. */
    (void)pin;
    (void)state;
    return FW_STATUS_OK;
}

static FW_Status_t stm32f4_gpio_read(void *context,
                                     HAL_GPIO_Pin_t pin,
                                     HAL_GPIO_State_t *state)
{
    (void)context;
    (void)pin;
    (void)state;
    return FW_STATUS_NOT_SUPPORTED; /* Replaced by a real implementation. */
}

static FW_Status_t stm32f4_gpio_toggle(void *context, HAL_GPIO_Pin_t pin)
{
    (void)context;
    (void)pin;
    return FW_STATUS_OK;
}

const HAL_GPIO_Ops_t STM32F4_GPIO_Ops =
{
    .init = stm32f4_gpio_init,
    .write = stm32f4_gpio_write,
    .read = stm32f4_gpio_read,
    .toggle = stm32f4_gpio_toggle
};
```

Only the backend sees `GPIO_TypeDef`, the STM32 driver header, and register
semantics. The ops table is exported because the composition root must bind it;
the individual backend functions stay `static`. A platform header such as
`stm32f4_hal_gpio.h` declares `STM32F4_GPIO_Ops` and the backend context type
needed for binding. That header is visible to the BSP and the composition root,
never to framework layers.

### 4.3 Binding at the composition root

```c
/* Projects/NUCLEO_F446RE/Src/main.c — illustrative */
#include "hal_gpio.h"
#include "stm32f4_hal_gpio.h"

static STM32F4_GPIO_Context_t gpio_a_context =
{
    .port = GPIOA
};

static HAL_GPIO_Handle_t gpio_a =
{
    .ops = &STM32F4_GPIO_Ops,
    .context = &gpio_a_context
};

int main(void)
{
    FW_Status_t status;

    Platform_Init();

    status = HAL_GPIO_Init(&gpio_a);
    if (status != FW_STATUS_OK)
    {
        /* Report/stop: initialization failure is explicit. */
    }

    BSP_Init();
    /* Wire devices, managers, application... */

    for (;;)
    {
        App_Process();
    }
}
```

The context and handle are `static` because they must outlive every device that
stores a pointer to them. They are initialized once and never swapped.

### 4.4 Device usage

```c
/* Framework/Src/dev/dev_led.c — illustrative */
#include "dev_led.h"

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

`Dev_LED` contains no STM32 include, no BSP include, and no knowledge of which
backend is bound. It cannot tell whether it runs on an STM32F4, an STM32G4, an
ESP32-S3, or a host test fake.

## 5. Binding and ownership rules

1. **Bind once, before init.** `ops` and `context` are assigned before
   `HAL_<Periph>_Init` is called and are not changed afterwards. Rebinding a
   live handle is undefined behavior.
2. **Ops tables are immutable and shared.** One `const` table per backend; never
   allocate a table per instance.
3. **Context is backend-owned.** The framework treats it as `void *`. Its
   lifetime must cover the handle's lifetime; static storage is the default.
4. **Handles are caller-owned.** The framework allocates nothing. Device,
   manager, and test code provide storage.
5. **No global backend singleton.** Multiple handles may share one backend; the
   context distinguishes instances. If hardware is a true singleton (for
   example a clock controller), document it explicitly.
6. **The composition root performs binding.** Device and application code never
   reference an ops table or backend symbol.
7. **Registration means assignment, not a dynamic registry.** No global lookup
   by name or number. If a future use case needs a registry, it gets its own
   design and decision entry.

## 6. Portable resource identity

The HAL uses a dedicated portable pin type; raw `uint32_t` pin values are not
permitted. OD-01 is resolved by D-021:

```c
typedef struct
{
    uint16_t port;
    uint16_t pin;
} HAL_GPIO_Pin_t;
```

Rules:

- Only the platform backend and BSP construct or interpret the fields.
- Device and application code store and pass `HAL_GPIO_Pin_t` opaquely.
- BSP constants name the physical resource (`BSP_LED_STATUS_PIN`), not the MCU
  register.
- The STM32F4 backend owns the port-ID mapping to `GPIOA`..`GPIOH`; ESP32-S3
  maps port 0 with pin numbers in its supported range.
- The struct is a value type with two `uint16_t` fields; framework code never
  inspects or compares raw hardware numbers.

Other peripherals follow the same principle: no STM32 instance enums, DMA
stream numbers, IRQ numbers, or ESP32 channel IDs in framework headers.

## 7. Configuration is explicit

The `init(void *context)` entry in the sketch is insufficient for real GPIO:
STM32 requires per-pin mode, pull, speed, output type, and alternate function.
Hiding that configuration inside the backend context makes it invisible and
hard to test.

OD-03 is resolved by D-022 with an explicit portable configuration type:

```c
typedef enum
{
    HAL_GPIO_MODE_INPUT = 0,
    HAL_GPIO_MODE_OUTPUT,
    HAL_GPIO_MODE_ALTERNATE,
    HAL_GPIO_MODE_ANALOG
} HAL_GPIO_Mode_t;

typedef enum
{
    HAL_GPIO_PULL_NONE = 0,
    HAL_GPIO_PULL_UP,
    HAL_GPIO_PULL_DOWN
} HAL_GPIO_Pull_t;

typedef enum
{
    HAL_GPIO_SPEED_LOW = 0,
    HAL_GPIO_SPEED_MEDIUM,
    HAL_GPIO_SPEED_HIGH,
    HAL_GPIO_SPEED_VERY_HIGH
} HAL_GPIO_Speed_t;

typedef enum
{
    HAL_GPIO_OUTPUT_PUSH_PULL = 0,
    HAL_GPIO_OUTPUT_OPEN_DRAIN
} HAL_GPIO_OutputType_t;

typedef struct
{
    HAL_GPIO_Mode_t mode;
    HAL_GPIO_Pull_t pull;
    HAL_GPIO_Speed_t speed;
    HAL_GPIO_OutputType_t output_type;
    uint8_t alternate_function;
} HAL_GPIO_Config_t;
```

`init` initializes the backend or peripheral instance; `configure` applies
portable per-pin configuration:

```c
FW_Status_t (*init)(void *context);

FW_Status_t (*configure)(void *context,
                         HAL_GPIO_Pin_t pin,
                         const HAL_GPIO_Config_t *config);
```

`HAL_GPIO_Init` initializes the port/backend instance (for STM32F4, via the
imported driver's port-clock control). `HAL_GPIO_Configure` applies one pin's
configuration without hidden state; the same handle can configure multiple
pins. `alternate_function` is 0..15 and is used only with `ALTERNATE` mode.
The STM32F4 backend, dispatch helper, and fake implement `configure`; the GPIO
sample in section 4 is illustrative and omits it for brevity.

The design must:

- Keep configuration values in portable types, never in STM32 register bits.
- Let the BSP own board-specific values.
- Make unsupported combinations return `FW_STATUS_NOT_SUPPORTED`.
- Allow host tests to exercise configuration logic without hardware.
- Support multiple pins with different configurations through the same handle.

## 7.1 Time-dependent devices receive time

Devices must not call a vendor timer or a platform tick directly. Periodic
device logic receives the current time from its caller:

```c
FW_Status_t Dev_Button_Process(Dev_Button_t *button, uint32_t current_time_ms);
```

The application (or a future time manager) supplies the timestamp; host tests
inject deterministic time. This keeps debounce logic portable and avoids
creating a time HAL only for one device. M3 resolves OD-04 by deferring a HAL
timebase/logging contract (D-023); a timebase contract can be introduced later
if multiple consumers need it, and framework code does not call `printf`.

D-037 makes OS Interface Time the public execution-time contract for
Application/Manager/Device; M5-A delivers the STM32F446RE platform hardware
timebase backend (TIM5 free-running design) integrated behind that contract and
the bare-metal OS backend before HAL contracts that require `timeout_ms` are
introduced (D-028, D-038, D-039). Units, modulo-2^32 milliseconds, wrap/deadline
semantics, task/ISR access rules, and reserved timer ownership are fixed in
D-039; the public OS Interface Time header/prefix/layout are finalized by the
architecture baseline milestone before P1. Framework code still does not call
`printf`.

## 8. When to use function pointers — and when not

Use a function-pointer contract when at least one is true:

- The implementation differs per MCU family.
- The logic must be unit-tested with a fake implementation.
- More than one instance must be supported (UART1/UART2, SPI1/SPI2).
- The dependency must be injected at the composition root.

Do **not** use function pointers for:

- Private helpers inside one `.c` file.
- Pure calculations, parsers, or state-machine transitions with a single
  implementation.
- Register access inside a driver's hot path.
- Trivial getters/setters that do not cross a hardware boundary.

A direct call is easier to read, inline, and debug. Abstraction has a cost; pay
it only where substitutability is required.

## 9. Error contract

All HAL operations return the framework status type:

| Status                    | Meaning at the HAL boundary                                      |
| ------------------------- | ---------------------------------------------------------------- |
| `FW_STATUS_OK`            | Operation completed                                              |
| `FW_STATUS_ERROR`         | Hardware or driver failure; no more specific status available     |
| `FW_STATUS_INVALID_PARAM` | Handle, ops table, context, pin, or output pointer is invalid     |
| `FW_STATUS_NOT_SUPPORTED` | Backend cannot implement this operation on this MCU               |
| `FW_STATUS_BUSY`          | Resource is busy; retry may succeed                               |
| `FW_STATUS_TIMEOUT`       | Operation did not complete within the requested time              |

Rules:

- The inline dispatch helper rejects a NULL handle or ops table with
  `FW_STATUS_INVALID_PARAM`.
- A NULL operation entry is a valid way to say "not implemented" and returns
  `FW_STATUS_NOT_SUPPORTED`, never a silent success.
- The backend validates context, pin, and all other parameters.
- Backend errors are translated to the framework status; vendor error codes do
  not cross the HAL boundary.
- `FW_STATUS_ERROR` is the fallback when no better portable status applies.
  Do not invent per-peripheral status enums.

The framework status type and enumerator names are defined in Common
(`common_status.h`, D-018).

## 10. ISR and concurrency contract

Every HAL operation documents its context:

- **Task context** (default): may block or take a lock.
- **ISR-safe**: may be called from an interrupt handler; must not block,
  allocate, log, or call unbounded code.
- **ISR-only**: internal platform callback; not part of the public contract.

Rules:

- If an operation is not explicitly documented as ISR-safe, it is task-context.
- ISR callbacks are deferred: capture the event, then process it in the main
  loop or a task.
- Callback registration, if added, includes the callback context and is
  documented as invoked from ISR or task context.
- Shared state between ISR and task uses critical sections or atomics, not
  optimistic `volatile` flags.
- Deferred ISR work is posted to OS Interface primitives (event/queue) where
  available; Manager runtime policy/services in M7-A coordinate deferred
  processing without duplicating generic mechanisms. HAL callbacks remain short
  ISR callbacks and never run application state machines (D-038).

The first GPIO slice uses polling for the button. Interrupt support is added
only when the polling path and tests are stable.

## 11. Testing with fakes

A fake backend is a normal ops table, not a test-only code path:

```c
/* Tests/Unit/fake_gpio.c — illustrative */
static int write_count;
static HAL_GPIO_State_t last_state;

static FW_Status_t fake_write(void *context,
                              HAL_GPIO_Pin_t pin,
                              HAL_GPIO_State_t state)
{
    (void)context;
    (void)pin;
    write_count++;
    last_state = state;
    return FW_STATUS_OK;
}

static const HAL_GPIO_Ops_t fake_gpio_ops =
{
    .init = NULL,   /* Tests may provide only the operations they use. */
    .write = fake_write,
    .read = NULL,
    .toggle = NULL
};
```

A device test binds `fake_gpio_ops` to a handle and verifies behavior. The
production source is unchanged. This is the primary reason the HAL uses
function pointers.

## 12. Evolution

- There is no binary compatibility requirement; everything is compiled
  together.
- The ops table may gain entries between milestones. Adding an entry at the end
  is a source-compatible change; reordering or removing entries requires
  updating every backend.
- A breaking HAL change must update all backends, all fakes, and this document
  in the same change set.
- An interface that only one backend can satisfy is a portability defect; record
  it and redesign before adding a second backend.

## 13. Checklist for a new HAL contract

- [ ] Header lives in `Framework/Inc/hal/` and includes only Common.
- [ ] Types and functions use the `HAL_` prefix; no vendor type appears.
- [ ] Ops table is `const`, with context as the first parameter of every entry.
- [ ] Handle carries `{ const ops *, void *context }`.
- [ ] Inline dispatch helpers validate handle/ops, map a NULL entry to
      `FW_STATUS_NOT_SUPPORTED`, and return a status.
- [ ] Multiple instances are supported by context, not globals.
- [ ] Unsupported operations explicitly return `FW_STATUS_NOT_SUPPORTED`.
- [ ] Task/ISR context and blocking behavior are documented per operation.
- [ ] A fake ops table exists for host tests.
- [ ] A backend implements the table for every supported MCU.
- [ ] No configuration is hidden in backend state; configuration inputs are
      explicit and portable.
- [ ] A per-resource `configure` operation (or explicit equivalent) is present
      where configuration is needed.
- [ ] Unit tests cover dispatch validation and device behavior.

## 14. Related documents

- [01-architecture.md](01-architecture.md) — layers and composition.
- [02-layer-dependencies.md](02-layer-dependencies.md) — include boundaries.
- [../standards/hal-api-standard.md](../standards/hal-api-standard.md) — API style.
- [../standards/error-handling.md](../standards/error-handling.md) — status usage.
- [08-roadmap.md](08-roadmap.md) — open decisions and milestone timing.
