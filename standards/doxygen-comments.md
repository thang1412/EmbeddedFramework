# Doxygen Comment Standard

- **Applies to:** Public headers first; implementation comments where the
  contract is non-obvious
- **Language:** English
- **Related:** [../rules/coding-rules.md](../rules/coding-rules.md) (CR-07,
  CR-18), [hal-api-standard.md](hal-api-standard.md),
  [../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md)
  section 2.5

## 1. Purpose

Public comments are part of the API contract. They state what a caller may rely
on, not how the implementation happens to work today. Doxygen output is
generated when documentation publishing is enabled; the comments are written
from the first public API.

## 2. File header

Every public header and every C file starts with:

```c
/**
 * @file dev_led.h
 * @brief Portable LED device abstraction.
 * @ingroup dev_led
 */
```

- `@file` is the exact file name.
- `@brief` is one sentence ending with a period.
- `@ingroup` names the Doxygen module group.
- Do not add an author/year history that must be edited on every change. Git
  owns history.

## 3. Grouping

Group each module in its public header:

```c
/**
 * @defgroup dev_led LED device
 * @brief Portable LED control over a HAL GPIO handle.
 *
 * The device stores the handle and pin it receives. It does not own the
 * handle and never binds a backend itself.
 * @{
 */

/* declarations */

/** @} */
```

Groups are named `<layer>_<module>`: `hal_gpio`, `os_time`, `dev_led`,
`mng_system`, `app_main`.

## 4. Public functions

Required tags:

- `@brief` — one sentence.
- `@param` — for every parameter, with direction `[in]`, `[out]`, or
  `[in,out]`.
- `@return` — meaning of the returned status; `@retval` for specific values.
- Context note — Main/Task/ISR classification, thread safety/reentrancy, and
  blocking behavior.
- Ownership/lifetime note when a pointer is stored.
- `@pre` / `@post` when initialization or state requirements exist.
- `@warning` for behavior that can corrupt data, hang, or violate an assumption.

Template:

```c
/**
 * @brief Initialize a LED device instance.
 *
 * Binds a caller-owned GPIO handle and pin to the device. The handle must
 * already be initialized and must outlive the device.
 *
 * @param[out] led   Device instance to initialize.
 * @param[in]  gpio  Initialized GPIO handle. Must not be NULL.
 * @param[in]  pin   Board pin for the LED.
 *
 * @return FW_STATUS_OK on success.
 * @retval FW_STATUS_INVALID_PARAM if @p led or @p gpio is NULL.
 *
 * @pre @p gpio has been initialized successfully.
 * @post On success, @p led is usable until its handle goes out of scope.
 *
 * @note Task context. Not ISR-safe.
 */
FW_Status_t Dev_LED_Init(Dev_LED_t *led,
                         HAL_GPIO_Handle_t *gpio,
                         HAL_GPIO_Pin_t pin);
```

## 5. Types, enums, and struct fields

Document the meaning and ownership of a type:

```c
/**
 * @brief GPIO handle bound to a backend ops table and context.
 *
 * @c ops and @c context are assigned before initialization and must not be
 * changed while the handle is in use.
 */
typedef struct
{
    const HAL_GPIO_Ops_t *ops; /**< Backend operations; immutable after binding. */
    void *context;             /**< Backend-private state; opaque to callers. */
} HAL_GPIO_Handle_t;
```

For enums, document each value when the name alone is not enough:

```c
typedef enum
{
    HAL_GPIO_LOW = 0,  /**< Logic low / deasserted. */
    HAL_GPIO_HIGH      /**< Logic high / asserted. */
} HAL_GPIO_State_t;
```

For function-pointer tables, document the table and each entry's contract
(parameters, return values, context, ISR safety). A comment on the typedef alone
is not enough for a public contract.

## 6. Required contract notes

Every public operation states, in this order when applicable:

1. **Context:** Main, Task, or ISR; task-only, ISR-safe, or ISR-only; thread
   safety and reentrancy.
2. **Blocking:** blocking, non-blocking, or conditional.
3. **Ownership/lifetime:** who owns pointers, buffers, and callbacks.
4. **Units and ranges:** ms, Hz, mV, counts; inclusive/exclusive bounds.
5. **Status behavior:** what each return value means for this operation.
6. **Side effects:** hardware state changes, callback invocation, state
   transitions.

Use `@note` for these. Example:

```c
/**
 * @note Task context only. May block for up to @p timeout_ms.
 * @note The buffer is borrowed for the duration of the call; the HAL does not
 *       retain the pointer.
 */
```

## 7. Implementation comments

- Explain *why*, not *what*. `i++; /* increment i */` is noise.
- Document hardware workarounds with a reference to the erratum, datasheet
  section, or issue.
- Document non-obvious memory ordering, critical sections, and register
  sequences.
- Keep comments accurate when code changes; a wrong comment is a defect.
- Do not leave commented-out code (CR-18).
- Do not use `@todo` as a permanent debt tracker. Record planned work in the
  active plan's phase document or the issue tracker.

## 8. Style

- Use `/** ... */` for Doxygen blocks. Use `/* ... */` for ordinary
  implementation comments.
- `//` is acceptable for short implementation notes, not for public API docs.
- Prefer full sentences and active voice.
- Avoid abbreviations that are not defined in the glossary or the code.
- Do not wrap lines inside a Doxygen block longer than the 100-column limit.
- Escape Doxygen commands in prose when they are not intended; use `@c` for
  inline code.
- Refer to parameters with `@p name`.

## 9. Doxygen configuration

A `Doxyfile` lives under `Tools/` or `Documents/` when documentation publishing is enabled.
Configuration requirements:

- Extract all `Framework/Inc` public headers.
- Group by layer/module.
- Warn on undocumented public members.
- Generate HTML; generated output is not committed.
- Build the docs in CI once the tool is available.

## 10. Review checklist

- [ ] File header with `@file`, `@brief`, `@ingroup`.
- [ ] Module group with `@defgroup` in the public header.
- [ ] Every public function has `@brief`, `@param`, `@return`.
- [ ] Context/ISR, blocking, ownership, units, and status behavior documented.
- [ ] Struct fields and enum values documented where non-obvious.
- [ ] Comments match the implementation and the documented contract.
- [ ] No dead commented-out code or stale TODO.
- [ ] English, full sentences, 100-column limit.
