# Error Handling Standard

- **Applies to:** All layers
- **Mandatory rules:** [../rules/coding-rules.md](../rules/coding-rules.md)
  (CR-05, CR-06, CR-19)
- **Related:** [hal-api-standard.md](hal-api-standard.md),
  [../Documents/Architecture/02-hardware-abstraction.md](../Documents/Architecture/02-hardware-abstraction.md),
  [../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md),
  [../Documents/Architecture/04-execution-model.md](../Documents/Architecture/04-execution-model.md)

## 1. One status type

The framework uses exactly one status type, defined in
`Framework/Inc/common/common_status.h`.

Working definition:

```c
typedef enum
{
    FW_STATUS_OK = 0,             /**< Operation completed. */
    FW_STATUS_ERROR,              /**< Failure without a more specific status. */
    FW_STATUS_INVALID_PARAM,      /**< Invalid argument at the API boundary. */
    FW_STATUS_NOT_SUPPORTED,      /**< Valid request, unsupported by this target. */
    FW_STATUS_BUSY,               /**< Resource busy; retry may succeed. */
    FW_STATUS_TIMEOUT             /**< Operation exceeded its timeout. */
} FW_Status_t;
```

The framework-wide status type is `FW_Status_t`
([D-018](../Documents/Architecture/05-architectural-decisions.md)); it is used
by all layers, not only HAL. These rules hold:

- The type is owned by Common and defined once.
- HAL, Device, Manager, and Application return/consume this type.
- No module defines a private status enum that duplicates these meanings.
- Vendor error codes never cross a platform boundary.

Assignments are explicit; do not reorder existing enumerators casually. The
numeric value is not a stable binary ABI, but reordering makes logs and
debugger sessions misleading.

## 2. Meaning of each status

| Status                    | Use when                                                        | Do not use when                                  |
| ------------------------- | --------------------------------------------------------------- | ------------------------------------------------ |
| `FW_STATUS_OK`            | The operation completed as documented                           | The operation partially completed (see §6)       |
| `FW_STATUS_ERROR`         | A real failure with no more specific portable status            | A parameter is invalid or a feature is unsupported |
| `FW_STATUS_INVALID_PARAM` | NULL pointer, out-of-range value, invalid configuration          | Hardware fault or resource contention            |
| `FW_STATUS_NOT_SUPPORTED` | The backend cannot perform a valid operation on this hardware   | A transient failure that may succeed on retry    |
| `FW_STATUS_BUSY`          | Resource is in use and a later retry may succeed                | Permanent configuration conflict                 |
| `FW_STATUS_TIMEOUT`       | A bounded wait expired                                          | A blocking call was never bounded               |

`FW_STATUS_ERROR` is the fallback, not the default answer. If a caller can act
differently for a specific status, return that status.

## 3. Validation: public boundary vs internal invariant

### 3.1 Public API boundary

Every public function validates its inputs and returns
`FW_STATUS_INVALID_PARAM` for caller mistakes. This includes:

- NULL required pointers.
- Output pointers that would be dereferenced.
- Buffer null/size inconsistency (`data == NULL && length > 0`).
- Enum values outside the defined range.
- Resource IDs the backend cannot accept.

Validation is cheap compared with debugging a corrupted embedded target.

### 3.2 Internal invariants

Use an assertion (`FW_ASSERT` from `common_assert.h`, D-019) only for
conditions that indicate a programming error and cannot be recovered at
runtime, for example:

- An internal state machine reached an impossible state.
- A table size no longer matches its enum.
- A pointer that must have been set by initialization is NULL.

Assertions are not a substitute for public parameter validation. An assertion
in a public API path must be supported by an explicit return path, because a
build may compile assertions out.

### 3.3 Fatal conditions

A fatal condition (clock failure before recovery is possible, corrupted
configuration) invokes a documented `FW_Panic` hook. The hook is platform
provided; the framework does not call `abort()` or `exit()` directly on target.
Panic policy is finalized with the Common module.

## 4. Propagation

Rules:

1. A function returns a status; it does not swallow the failure and return OK.
2. Intermediate layers preserve the most specific status they can. Do not
   collapse `FW_STATUS_TIMEOUT` into `FW_STATUS_ERROR` without a reason.
3. If a layer must change the meaning, document the mapping where it happens.
4. The application/composition root decides whether a failure is fatal,
   retryable, or ignorable. Libraries do not decide product policy.
5. Do not log and return success. Logging is not error handling.
6. Do not retry blindly inside a driver. Expose `FW_STATUS_BUSY`/timeout and let
   the caller decide, unless the retry policy is part of the documented
   operation.

Example propagation:

```text
STM32F4 UART driver:  UART_TIMEOUT       -> FW_STATUS_TIMEOUT
STM32F4 HAL backend:  FW_STATUS_TIMEOUT  -> returned unchanged
Device:               returns the same status after cleanup
Application:          retries, reports, or enters a safe state
```

## 5. Ignoring a status

Ignoring a returned status is a defect unless one of these is true:

- The operation is documented as best-effort.
- The call is a teardown path where no recovery is possible and the reason is
  stated.
- The status is deliberately aggregated and returned later by the same
  function.

Use an explicit cast and a reason:

```c
/* Best-effort LED update during shutdown; failure cannot change the outcome. */
(void)Dev_LED_Off(led);
```

The comment is required. Bare `(void)call();` is not acceptable.

## 6. Partial operations and output parameters

- By default, a function either completes or returns an error.
- If partial transfers/results are allowed, the API MUST return a status plus
  a `transferred`/`actual_length` output and document the semantics.
- Output parameters are written only on `FW_STATUS_OK` unless the API documents
  otherwise. This prevents callers from consuming stale or partially written
  data.
- On failure, leave state in the most defined state possible: unbound, inactive,
  or safely retryable. Document which one.
- Initialization failure must not leave a handle that appears initialized. Set
  the handle state or return it to a documented safe state.

## 7. Timeouts and retries

- Timeouts are explicit parameters or documented configuration, never hidden
  constants in a framework API.
- Units are part of the parameter name (`timeout_ms`).
- Framework-wide `timeout_ms` convention:
  - `0` = non-blocking: attempt/check once without waiting; return
    `FW_STATUS_TIMEOUT` if not complete.
  - `FW_WAIT_FOREVER` (`UINT32_MAX`, defined in `common/common_time.h` in the
    M5-A timebase foundation) = wait indefinitely; the operation may still
    fail with another status.
  - Finite `0 < timeout_ms < UINT32_MAX` waits until completion or until
    wrap-safe unsigned elapsed time reaches `timeout_ms`
    (`FW_TimeElapsedMs`/`FW_TimeReached`), then returns `FW_STATUS_TIMEOUT`.
- Finite timeout intervals are bounded below `UINT32_MAX` ms; modulo-2^32
  wraparound is handled by unsigned subtraction; infinite waits are named and
  documented (`FW_WAIT_FOREVER`).
- Retry policy belongs to the caller unless the operation documents a bounded,
  internally justified retry.

The same `timeout_ms` convention applies to Hardware HAL and OS Interface
operations. See
[../Documents/Architecture/04-execution-model.md](../Documents/Architecture/04-execution-model.md)
section 7 and
[../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
section 3.

## 8. ISR error handling

An ISR must not log, block, or call application error handlers. Instead:

1. Record the error/event in a small, documented flag or queue.
2. Disable or acknowledge the failing source if required for safety.
3. Signal deferred processing.
4. Let task context translate the recorded hardware event into a framework
   status and notify the application.

The deferred path must be bounded and must not lose errors silently.

## 9. Diagnostics

- Framework code does not call `printf` (CR-13).
- A logging/assertion abstraction may expose status names when diagnostics are
  enabled, but production behavior must not depend on string formatting.
- Error strings are owned by the tooling/debug layer, not by the status enum.
- When adding a new status becomes necessary, change the Common module and
  update every switch/handler intentionally. Do not bolt on a private enum.

## 10. Review checklist

- [ ] Every fallible public function returns a framework status.
- [ ] Public parameters are validated; errors are not asserted away.
- [ ] Outputs are written only on success (or the exception is documented).
- [ ] Status propagation preserves meaning.
- [ ] No bare ignored status.
- [ ] Timeout and blocking semantics are documented.
- [ ] ISR paths record and defer; they do not log or block.
- [ ] Initialization failure leaves a documented state.
- [ ] Vendor errors are translated at the platform boundary.
- [ ] Tests cover invalid parameters and error propagation.
