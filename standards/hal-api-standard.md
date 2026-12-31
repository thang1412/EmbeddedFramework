# HAL API Standard

- **Applies to:** `Framework/Inc/hal/`, `Platform/**/HAL/`
- **Design rationale:** [../Documents/Architecture/02-hardware-abstraction.md](../Documents/Architecture/02-hardware-abstraction.md)
- **Mandatory rules:** [../rules/architecture-rules.md](../rules/architecture-rules.md),
  [../rules/production-rules.md](../rules/production-rules.md)
- **OS Interface contract:** [../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
  — OS Interface follows the same ops/handle/dispatch anatomy with the `OS_`
  prefix and parallel-port rules; this standard's HAL-specific rules apply to
  Hardware HAL unless stated.

## 1. Required anatomy

Every HAL peripheral provides:

1. A public header in `Framework/Inc/hal/hal_<periph>.h`.
2. An ops table type named `HAL_<Periph>_Ops_t`.
3. A handle type named `HAL_<Periph>_Handle_t` containing
   `{ const HAL_<Periph>_Ops_t *ops; void *context; }`.
4. Inline dispatch helpers named `HAL_<Periph>_<Verb>`.
5. A status type from Common; no per-HAL status enum.
6. A platform backend in `Platform/**/HAL/` exporting one
   `const HAL_<Periph>_Ops_t <PLATFORM>_<Periph>_Ops` table.
7. A fake ops table for host tests.

## 2. Header template

```c
#ifndef HAL_EXAMPLE_H
#define HAL_EXAMPLE_H

#include <stddef.h>
#include <stdint.h>

#include "common/common_status.h"

/* Resource identity: portable, opaque to framework code. */
typedef struct
{
    uint16_t instance;
    uint16_t channel;
} HAL_EXAMPLE_Resource_t;

/* Fields are peripheral-specific; this is a placeholder shape. */
typedef struct
{
    uint32_t mode;
    uint32_t flags;
} HAL_EXAMPLE_Config_t;

typedef struct
{
    FW_Status_t (*init)(void *context);
    FW_Status_t (*configure)(void *context,
                             HAL_EXAMPLE_Resource_t resource,
                             const HAL_EXAMPLE_Config_t *config);
    FW_Status_t (*read)(void *context,
                        HAL_EXAMPLE_Resource_t resource,
                        uint8_t *data,
                        size_t length);
    FW_Status_t (*write)(void *context,
                         HAL_EXAMPLE_Resource_t resource,
                         const uint8_t *data,
                         size_t length);
} HAL_EXAMPLE_Ops_t;

typedef struct
{
    const HAL_EXAMPLE_Ops_t *ops;
    void *context;
} HAL_EXAMPLE_Handle_t;

static inline FW_Status_t HAL_EXAMPLE_Write(HAL_EXAMPLE_Handle_t *handle,
                                            HAL_EXAMPLE_Resource_t resource,
                                            const uint8_t *data,
                                            size_t length)
{
    if ((handle == NULL) || (handle->ops == NULL) ||
        ((data == NULL) && (length > 0U)))
    {
        return FW_STATUS_INVALID_PARAM;
    }

    if (handle->ops->write == NULL)
    {
        return FW_STATUS_NOT_SUPPORTED;
    }

    return handle->ops->write(handle->context, resource, data, length);
}

#endif /* HAL_EXAMPLE_H */
```

The template is illustrative; names and operations are adapted to the
peripheral.

## 3. Naming

| Element                 | Convention                              | Example                              |
| ----------------------- | --------------------------------------- | ------------------------------------ |
| Header                  | `hal_<peripheral>.h`                    | `hal_uart.h`                         |
| Ops type                | `HAL_<Periph>_Ops_t`                    | `HAL_UART_Ops_t`                     |
| Handle type             | `HAL_<Periph>_Handle_t`                 | `HAL_UART_Handle_t`                  |
| Resource type           | `HAL_<Periph>_Resource_t` / `_Pin_t`    | `HAL_GPIO_Pin_t`                     |
| Config type             | `HAL_<Periph>_Config_t`                 | `HAL_UART_Config_t`                  |
| Dispatch function       | `HAL_<Periph>_<Verb>`                   | `HAL_UART_Start`                     |
| Ops member              | `lower_snake_case` verb                 | `init`, `configure`, `write`, `stop` |
| Exported backend table  | `<PLATFORM>_<Periph>_Ops`               | `STM32F4_UART_Ops`                   |
| Backend static function | `lower_snake_case`                      | `stm32f4_uart_write`                 |

Ops members are verbs, not full `HAL_` names: the table already names the
peripheral.

## 4. Parameters

- **Handle first** in dispatch helpers.
- **Context first** in ops entries; the handle is not passed to the backend.
- **Resource identity next** for multi-resource peripherals (pin, channel,
  instance).
- **Input buffer** as `const uint8_t *data, size_t length`.
- **Output buffer** as `uint8_t *data, size_t capacity`, plus an output length
  when partial results are allowed.
- **Configuration** as `const HAL_<Periph>_Config_t *config`.
- **Output parameter last.** Validate it; write it only on success unless
  documented otherwise.
- **Timeout** as `uint32_t timeout_ms` using the framework-wide convention in
  [error-handling.md](error-handling.md) section 7 and
  [../Documents/Architecture/04-execution-model.md](../Documents/Architecture/04-execution-model.md)
  section 7: `0` = non-blocking attempt/check once without waiting;
  `FW_WAIT_FOREVER` (`UINT32_MAX`) = wait indefinitely; finite values
  `< UINT32_MAX` compare elapsed time with wrap-safe unsigned arithmetic
  (`FW_TimeElapsedMs`/`FW_TimeReached` from `common/common_time.h`, introduced
  with the M5-A timebase foundation). Do not hide timeouts in backend
  constants. OS Interface waiting operations use the same convention; see
  [../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
  section 3.
- **User context** for callbacks: `void *user_context` passed at registration,
  not stored in a global.
- Avoid `void *` except for the backend context and callback user data.
- Avoid boolean mode parameters; use an enum with named states.

## 5. Return behavior

| Situation                                      | Return                                |
| ---------------------------------------------- | ------------------------------------- |
| Success                                        | `FW_STATUS_OK`                        |
| Invalid handle/ops/output pointer              | `FW_STATUS_INVALID_PARAM`             |
| Valid request unsupported by this backend      | `FW_STATUS_NOT_SUPPORTED`             |
| Resource busy, retry may succeed               | `FW_STATUS_BUSY`                      |
| Operation exceeded its timeout                 | `FW_STATUS_TIMEOUT`                   |
| Hardware/driver failure, no better status      | `FW_STATUS_ERROR`                     |

Rules:

- The inline helper validates `handle`, `ops`, and output pointers that would be
  dereferenced. A NULL handle or ops table is `FW_STATUS_INVALID_PARAM`.
- The backend validates context, resource identity, configuration, and buffer
  ranges.
- A NULL ops entry means "not implemented" and returns
  `FW_STATUS_NOT_SUPPORTED`, never `FW_STATUS_OK`.
- Vendor error codes are translated inside the backend.
- Do not return a partially initialized handle as success. Document whether
  failed initialization leaves the handle unbound, inactive, or safe to retry.

## 6. Ownership and lifetime

- The caller owns the handle and context storage.
- Context lifetime must cover every handle use.
- Ops tables are `const`, shared, and statically allocated.
- Binding (`handle->ops = ...; handle->context = ...;`) happens before
  initialization and never changes afterwards.
- The HAL never frees or allocates memory.
- Callbacks (if any) are registered with their context; the HAL does not own the
  callback target's lifetime.

## 7. Initialization and configuration

- Handle initialization and resource configuration are separate concerns.
- Configuration is explicit and portable; do not hide board values in backend
  state.
- Unsupported configuration combinations return `FW_STATUS_NOT_SUPPORTED` or
  `FW_STATUS_INVALID_PARAM` with documented semantics.
- Re-initialization policy is documented per peripheral. Prefer returning
  `FW_STATUS_BUSY` over silently resetting hardware in use.
- Deinitialization is optional; if provided, document the resulting state.

## 8. Asynchronous operations and callbacks

Synchronous APIs come first. When asynchronous behavior is required:

- Define callback types as
  `typedef void (*HAL_<Periph>_Callback_t)(void *user_context, ...);`.
- Register the callback and its `user_context` together.
- Document whether the callback runs in ISR or task context.
- Do not call application code directly from an ISR; signal a deferred handler.
- Define what happens on callback unregistration during an in-flight operation.
- Define whether callback registration is optional and how errors surface.

## 9. ISR and blocking contract

Every public operation documents:

- **Context:** Main/Task context, ISR-safe, or ISR-only.
- **Blocking:** blocking, non-blocking, or may block under specified conditions.
- **Reentrancy:** safe/unsafe for concurrent calls from multiple contexts
  (thread-safety guarantee).
- **Cancellation:** supported or not, and how it interacts with timeouts.

An undocumented operation is assumed Main/Task context and non-reentrant. OS
Interface operations follow the same context and blocking rules; see
[../Documents/Architecture/04-execution-model.md](../Documents/Architecture/04-execution-model.md)
sections 2 and 3 and
[../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
section 2.2.

## 10. Testing seam

- Every HAL interface ships with a fake ops table under `Tests/Unit/`.
- A fake implements only the operations under test; missing entries are `NULL`
  and the dispatcher returns `FW_STATUS_NOT_SUPPORTED` for them.
- Tests validate both success and each error status.
- A fake may record calls and arguments; it must not require hardware or
  dynamic allocation for normal test use.
- Every port contract has a shared conformance suite in `Tests/Contract/`
  covering fakes and each backend; a backend is claimed supported only after
  that suite passes. See
  [../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md#quality-gates)
  and PR-09 in [../rules/production-rules.md](../rules/production-rules.md).

## 11. Anti-patterns

| Anti-pattern                                             | Why it is wrong                                      |
| -------------------------------------------------------- | ---------------------------------------------------- |
| `HAL_GPIO_Write(uint32_t pin, ...)` with STM32 pin values | Leaks MCU encoding into the contract                 |
| Global `HAL_UART_Handle_t uart1` inside a backend        | Breaks multiple instances and testability            |
| Per-peripheral `HAL_UART_Status_t`                       | Fragments error handling across the framework        |
| `void *` parameters for ordinary data                    | Loses type safety; reserve for context/user data     |
| Hidden configuration in backend `.c`                     | BSP cannot own board values; tests cannot vary it    |
| `ops` table modified at runtime                          | Race and lifetime hazards; binding is immutable      |
| `#ifdef TEST` inside production code                     | Couples production to the test build                 |
| Function pointers for local helpers                      | Indirection without substitutability                 |

## 12. Interface review checklist

- [ ] Header includes only Common; no platform/vendor type.
- [ ] Ops table is `const`; every entry has a clear contract.
- [ ] Handle is `{ const ops *, void *context }`.
- [ ] Inline dispatch validates handle and used entry.
- [ ] Multiple instances supported via context.
- [ ] Resource identity is portable and opaque to framework code.
- [ ] Configuration is explicit and portable.
- [ ] Status behavior is documented for every operation.
- [ ] Main/Task/ISR context, thread safety, and blocking behavior are
      documented.
- [ ] Ownership and lifetime are documented.
- [ ] Unsupported operations return `FW_STATUS_NOT_SUPPORTED`.
- [ ] A fake ops table and contract-suite coverage are planned or implemented.
- [ ] Every backend compiles against the interface with warnings enabled.
- [ ] Documentation and the
      [decision log](../Documents/Architecture/05-architectural-decisions.md)
      are updated for breaking changes.
