# 02 — Hardware Abstraction

- **Status:** Accepted baseline
- **Scope:** Hardware HAL Interface (`Framework/Inc/hal/`) and platform
  hardware backends (`Platform/**/HAL/`)
- **Normative rules:** [../../rules/architecture-rules.md](../../rules/architecture-rules.md),
  [../../rules/coding-rules.md](../../rules/coding-rules.md)
- **Standards:** [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md),
  [../../standards/error-handling.md](../../standards/error-handling.md)
- **Related:** [01-system-architecture.md](01-system-architecture.md),
  [03-os-abstraction.md](03-os-abstraction.md),
  [04-execution-model.md](04-execution-model.md),
  [05-architectural-decisions.md](05-architectural-decisions.md)

## 1. Purpose and model

Hardware HAL Interface makes peripheral hardware accessible through one
portable contract so that Device, Manager, and Application code can run on
STM32F4, STM32G4, and ESP32-S3 without changes.

The HAL is an **interface + backend + binding** model (D-002):

- The **interface** is MCU-agnostic and lives in `Framework/Inc/hal/`. It is
  headers-only: types, ops tables, handles, and inline dispatch helpers.
- The **backend** implements the interface for one MCU family and lives under
  `Platform/**/HAL/`. It is framework-owned adaptation code, not the vendor ST
  HAL; it translates HAL operations to the register-level MCU Driver.
- **Binding** assigns a backend ops table and context to a handle at the
  composition root, before the handle is initialized (AR-09).

Function pointers are the dispatch mechanism, not the architecture itself. The
architecture is dependency inversion: upper layers own the contract, platform
layers implement it. Which layers and roles may include HAL headers, platform
headers, or vendor headers is defined once in the authoritative
[dependency matrix](01-system-architecture.md#dependency-matrix); this
document does not repeat those rows.

Vendor SDK, CMSIS, startup, linker, and runtime files are third-party material.
They keep their own identity and are recorded in
[../../Platform/THIRD_PARTY.md](../../Platform/THIRD_PARTY.md) (AR-16); they
are never mistaken for framework-owned platform backends.

## 2. Why function-pointer contracts

| Benefit | Explanation |
| ------- | ----------- |
| Backend substitution | STM32F4, STM32G4, and ESP32-S3 provide different ops tables |
| Host unit testing | A test supplies a fake ops table; no target hardware and no `#ifdef TEST` |
| Multiple instances | Each handle carries its own ops and context (UART1, UART2, GPIO ports) |
| Link-time decoupling | Device code links against the interface, not a vendor library |
| Explicit dependencies | The composition root shows exactly which backend is used |

Costs:

- One indirect call per HAL operation; no inlining across the boundary.
- The compiler cannot see through the backend call.
- A NULL ops entry is a runtime concern, so dispatch helpers validate it.

These costs are acceptable at a hardware boundary. They are not acceptable
inside register-level hot loops or for tiny internal helpers.

Use a function-pointer contract when at least one is true:

- The implementation differs per MCU family.
- The logic must be unit-tested with a fake implementation.
- More than one instance must be supported.
- The dependency must be injected at the composition root.

Do not use function pointers for:

- Private helpers inside one `.c` file.
- Pure calculations, parsers, or state-machine transitions with one
  implementation.
- Register access inside a driver's hot path.
- Trivial getters/setters that do not cross a hardware boundary.

## 3. Contract anatomy

Every HAL peripheral provides:

1. A public header in `Framework/Inc/hal/hal_<periph>.h`.
2. An ops table type `HAL_<Periph>_Ops_t`.
3. A handle type `HAL_<Periph>_Handle_t` with
   `{ const HAL_<Periph>_Ops_t *ops; void *context; }`.
4. Inline dispatch helpers `HAL_<Periph>_<Verb>`.
5. The framework status type `FW_Status_t` (D-018); no per-HAL status enum.
6. A platform backend under `Platform/**/HAL/` exporting one
   `const HAL_<Periph>_Ops_t <PLATFORM>_<Periph>_Ops` table.
7. A fake ops table for host tests.

The header template and parameter order are defined in
[../../standards/hal-api-standard.md](../../standards/hal-api-standard.md);
the rules below are normative for every HAL contract.

| Piece | Contract |
| ----- | -------- |
| Ops table | `const` struct of function pointers; one instance per backend, shared by all handles of that backend; never allocated per instance and never modified at runtime |
| Handle | `{ const ops *, void *context }`, one per hardware instance or peripheral channel; caller-owned |
| Context | Backend-private state (port base, driver handle, configuration); opaque `void *` to framework code; backend-owned |
| Dispatch helper | `static inline` function in the public header; validates the handle and ops table, maps a NULL op entry to `FW_STATUS_NOT_SUPPORTED`, then calls through the table with `context` |

Rules:

- **Handle first, context first.** Dispatch helpers take the handle first.
  Every ops entry takes `void *context` as its first parameter (D-025); the
  handle is never passed to the backend, so backends cannot depend on handle
  layout.
- **Dispatch validation.** A NULL handle or NULL ops table is
  `FW_STATUS_INVALID_PARAM`, not an unsupported operation. Dispatch and
  backend validate required public parameters (output pointers, buffer
  null/size consistency, ranges).
- **NULL op is unsupported.** A NULL operation entry means "not implemented"
  and returns `FW_STATUS_NOT_SUPPORTED`, never a silent success. Output
  parameters are written only on `FW_STATUS_OK` unless the API documents
  otherwise.
- **Portable signatures only.** Public HAL headers use only `FW_*`, `HAL_*`,
  and standard C types; no vendor, MCU, register, IRQ, DMA, RTOS, or SDK type
  or constant appears. Headers are self-contained (AR-03, AR-08).
- **Naming.** `HAL_<Periph>_Ops_t`, `HAL_<Periph>_Handle_t`, resource
  `HAL_<Periph>_Resource_t` or `_Pin_t`, configuration `HAL_<Periph>_Config_t`,
  dispatch `HAL_<Periph>_<Verb>`, backend table `<PLATFORM>_<Periph>_Ops`, and
  `lower_snake_case` ops members (verbs). Accepted names such as `HAL_*`,
  `FW_*`, and `FW_STATUS_NOT_SUPPORTED` remain unchanged; see
  [../../standards/c/naming.md](../../standards/c/naming.md).
- **Factories and platform helpers.** Platform binding headers may expose
  construction helpers for backend context (for example
  `STM32F4_GPIO_ContextInit`) and the exported ops table; backend operations
  themselves stay `static`.

## 4. Binding, ownership, and lifetime

1. **Bind once, before init.** `ops` and `context` are assigned before
   `HAL_<Periph>_Init` is called and are not changed afterwards. Rebinding a
   live handle is undefined behavior.
2. **Ops tables are immutable and shared.** One `const` table per backend;
   never allocate or modify a table per instance.
3. **Context is backend-owned.** The framework treats it as `void *`. Its
   lifetime must cover every handle use; static storage is the default.
   Backends validate context at the boundary.
4. **Handles are caller-owned.** The HAL allocates nothing. Device, Manager,
   and test code provide storage; callers keep it alive for all users.
5. **No dynamic allocation.** Fixed-size storage is caller-provided or static
   with a documented lifetime (D-005, CR-02).
6. **No global backend singleton.** Multiple handles may share one backend;
   the context distinguishes instances. If hardware is a true singleton (for
   example a clock controller), document it explicitly and justify the state
   (CR-03).
7. **The composition root performs binding.** Device and Application code
   never reference an ops table or backend symbol. BSP supplies resource
   identity and board configuration, not product state.
8. **Registration means assignment, not a dynamic registry.** No global lookup
   by name or number. A future registry requires its own design and decision
   entry.

## 5. Resource identity and configuration

Resource identity and configuration are explicit, portable, and opaque to
framework code (AR-03, CR-20):

- Use a dedicated portable type for resource identity; raw `uint32_t` pin,
  channel, or register values are forbidden in framework APIs.
- Only the platform backend and BSP construct or interpret identity fields.
  Device, Manager, and Application store and pass the value opaquely; they
  never inspect fields, compare raw hardware numbers, or assume an encoding.
- BSP constants name the physical resource (`BSP_LED_STATUS_PIN`), not an MCU
  register. The backend owns the mapping to port bases, instances, channels,
  or an ESP32 GPIO matrix.
- No STM32 instance enums, DMA stream numbers, IRQ numbers, ESP32 channel IDs,
  or vendor pin encodings appear in framework headers.

Resolved portable types:

- **GPIO pin identity.** `HAL_GPIO_Pin_t` is an opaque value struct with two
  `uint16_t` fields (`port`, `pin`) (D-021). Only the platform backend and BSP
  construct or interpret it. STM32F4 maps port IDs to `GPIOA`..`GPIOH`;
  ESP32-S3 maps port 0 and its supported pin range.
- **GPIO configuration.** `HAL_GPIO_Config_t` carries portable per-pin
  `mode`, `pull`, `speed`, `output_type`, and `alternate_function` (0..15,
  used only with alternate mode) passed to `HAL_GPIO_Configure` (D-022).

Configuration rules:

- **Initialization and configuration are separate.** `init` initializes the
  backend/peripheral instance (for STM32F4, the port clock); a per-resource
  `configure` applies explicit portable configuration without hidden state.
- **One handle, many resources.** The same handle configures multiple pins or
  resources of its instance; configuration does not depend on call order or
  hidden backend state.
- **BSP owns board values.** Configuration values remain portable enums and
  scalars, never register bits; the BSP supplies board-specific choices.
- **Unsupported combinations are explicit.** Return `FW_STATUS_NOT_SUPPORTED`
  for a valid request the backend cannot perform, or
  `FW_STATUS_INVALID_PARAM` for an invalid value, as documented per contract.
- **Host-testable.** Configuration logic is exercised with fake ops without
  hardware.

## 6. Capabilities and unsupported operations

- A NULL ops entry is the default declaration that an operation is not
  implemented; dispatch returns `FW_STATUS_NOT_SUPPORTED`.
- Where feature presence varies by hardware beyond individual operations,
  backends declare capability bits from one build-visible source and expose a
  static `const` capability descriptor derived from that same source. The
  build/configure validation consumes the same source; contract tests verify
  that each declared bit matches actual ops behavior (declared bit means
  supported behavior; cleared bit means NULL op or `FW_STATUS_NOT_SUPPORTED`).
- Capability limits are explicit: no `#ifdef` on MCU, RTOS, vendor, or board
  in framework logic; no silent fallback; unsupported behavior is never
  reported as success.
- Platform backends implement contracts; they do not extend them with hidden
  public APIs that upper layers call directly (AR-10). Backend-specific
  operations that no portable contract needs remain private to the platform.
- The OS backend capability header/descriptor pattern, including bare-metal
  provider capability composition from the selected provider leaf header, is
  defined in [03-os-abstraction.md](03-os-abstraction.md) section 4; the
  general capability-driven principle and build validation dimensions are in
  [01-system-architecture.md](01-system-architecture.md) section 2.4.

## 7. Timeouts, blocking, and waiting

Every HAL operation that can wait takes an explicit `uint32_t timeout_ms`
parameter; the unit is part of the name.

| `timeout_ms` value | Behavior |
| ------------------ | -------- |
| `0` | Non-blocking: attempt/check once without waiting; return `FW_STATUS_TIMEOUT` if not complete |
| `FW_WAIT_FOREVER` (`UINT32_MAX`, defined in `common/common_time.h`) | Wait indefinitely; the operation may still fail with another status |
| `0 < timeout_ms < UINT32_MAX` | Wait until completion or until wrap-safe unsigned elapsed time reaches `timeout_ms` (`FW_TimeElapsedMs`/`FW_TimeReached`), then return `FW_STATUS_TIMEOUT` |

Rules:

- Finite intervals are bounded below `UINT32_MAX` ms; modulo-2^32 wraparound
  is handled by unsigned subtraction. Infinite waits are named and documented.
- Timeout constants are never hidden in backend `.c` files. A HAL backend
  obtains the monotonic time needed for `timeout_ms` from a platform-private
  timebase/clock helper owned by the same MCU platform provider (for example
  the same module/services as the injected bare-metal Time source) and
  computes deadlines with the Common `FW_TimeElapsedMs`/`FW_TimeReached`
  helpers. A HAL backend must not include or call OS Interface contracts or
  RTOS APIs directly, and it does not pass a hidden driver loop count as a
  timeout.
- Driver-level blocked waits use documented poll budgets where no timebase
  applies; poll budgets are driver units and do not substitute for
  `timeout_ms` in HAL contracts (D-028).
- Upper layers use OS Interface Time as their time contract; they never call a
  hardware timebase handle directly (D-037, D-039).
- Blocking behavior, cancellation, and output/partial-result semantics are
  documented per operation; unreachable or hidden blocking is a defect.

OS Interface Time semantics and the shared timeout convention are defined in
[03-os-abstraction.md](03-os-abstraction.md) and
[04-execution-model.md](04-execution-model.md).

## 8. Task/ISR context and callbacks

Every public HAL operation documents:

- **Context:** task only, ISR-safe, or ISR-only.
- **Blocking:** blocking, non-blocking, or may block under stated conditions.
- **Reentrancy:** safe or unsafe for concurrent calls from multiple contexts.
- **Cancellation:** supported or not, and interaction with timeouts.

An undocumented operation is assumed task-context and non-reentrant. A
task-context operation may block or take a lock; an ISR-safe operation must
not block, allocate, log, or call unbounded code; ISR-only operations are
internal platform callbacks and not part of the public contract (CR-07).

Asynchronous callback rules (D-027):

- Define callback types as
  `typedef void (*HAL_<Periph>_Callback_t)(void *user_context, ...);`.
- Register a callback together with its `void *user_context`; the context is
  the first callback parameter and is never stored in a global lookup.
- A registered callback runs in ISR context, must be short and ISR-safe, and
  must defer application work. It never runs application state machines or
  long protocol handling in an interrupt.
- The caller owns the callback target and `user_context` lifetime; the driver
  or HAL does not own it. Unregistration while an operation is in flight is
  defined by the contract.
- Shared state between ISR and task uses a critical section, atomic access, or
  a lock-free protocol with documented ordering; `volatile` is not a
  synchronization tool (CR-08).
- Deferred ISR work is posted to OS Interface event/queue primitives where
  available; Manager runtime policy coordinates deferred processing without
  duplicating the mechanism, and HAL callbacks remain short ISR callbacks.
- A synchronous or polling path is preferred first; interrupt support is added
  with an explicit context contract and tests.

## 9. Error and status contract

All HAL operations return the single framework status type `FW_Status_t`
(D-018). Vendor and driver error codes never cross the HAL boundary.

| Status | Meaning at the HAL boundary |
| ------ | --------------------------- |
| `FW_STATUS_OK` | Operation completed as documented |
| `FW_STATUS_ERROR` | Hardware or driver failure without a more specific portable status |
| `FW_STATUS_INVALID_PARAM` | Invalid handle, ops table, context, resource identity, configuration, or output pointer |
| `FW_STATUS_NOT_SUPPORTED` | Valid request the backend cannot implement on this MCU or configuration |
| `FW_STATUS_BUSY` | Resource is busy; retry may succeed |
| `FW_STATUS_TIMEOUT` | Operation did not complete within the requested time |

Rules:

- The inline dispatch helper rejects a NULL handle or ops table with
  `FW_STATUS_INVALID_PARAM`. A NULL operation entry returns
  `FW_STATUS_NOT_SUPPORTED`, never a silent success.
- The backend validates context, resource identity, configuration, and buffer
  ranges.
- **Driver status mapping (D-026).** MCU drivers keep their register-level
  `Status_t` with explicit values; platform HAL backends translate driver
  status through one shared platform mapping helper with an explicit case per
  status. `STATUS_OK`, `STATUS_ERROR`, `STATUS_TIMEOUT`, `STATUS_BUSY`,
  `STATUS_INVALID_PARAM`, and `STATUS_NOT_SUPPORTED` map one-to-one to their
  `FW_STATUS_*` counterparts; `FW_STATUS_ERROR` is the fallback only when no
  better portable status applies. The switch is written so the compiler warns
  on an unhandled enum value; a new driver status requires updating the
  mapper.
- Do not invent per-peripheral status enums. `FW_STATUS_ERROR` is a fallback,
  not the default answer.
- Output parameters are written only on `FW_STATUS_OK` unless the API
  documents otherwise. Partial operations return a status plus an actual
  length/transferred output and document the semantics.
- Initialization failure leaves a documented state (unbound, inactive, or
  safely retryable); never return a partially initialized handle as success.
  Prefer `FW_STATUS_BUSY` over silently resetting hardware in use.
  Deinitialization is optional; if provided, document the resulting state.
- Callers handle every returned status; ignoring one is allowed only for a
  documented best-effort or teardown path with a comment (CR-05).

Status meanings, propagation, and validation are normative in
[../../standards/error-handling.md](../../standards/error-handling.md).

## 10. Backend layout and build visibility

Target layout for one MCU:

```text
Platform/<VENDOR>/<FAMILY>/<MCU>/
├── Driver/{Inc,Src}/       register-level drivers (own status type, no Framework headers)
├── HAL/                    framework HAL backends + binding headers
│   ├── <mcu>_hal_<periph>.c
│   ├── <mcu>_hal_<periph>.h   exported <PLATFORM>_<Periph>_Ops, context type, helpers
│   └── <mcu>_hal_status.h     shared driver-status -> FW_Status_t mapper
├── Startup/{GCC,ARMClang}/ reset handler and vector table per compiler
├── System/                 clock/system startup
└── Linker/{GCC,ARMClang}/  memory layout
```

Example: `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_gpio.c` and
`stm32f4_hal_gpio.h` provide `STM32F4_GPIO_Ops`, `STM32F4_GPIO_Context_t`, and
binding helpers for BSP/composition-root use.

Rules:

- **Backend header visibility.** A platform HAL binding header is visible to
  the BSP and composition root, never to framework upper layers. Backend
  operation functions are `static`; only the `const` ops table and documented
  binding helpers are exported.
- **Include boundary.** Platform hardware backends and MCU drivers follow the
  authoritative [dependency matrix](01-system-architecture.md#dependency-matrix);
  backends never include Device, Manager, Application, BSP, Project, OS
  Interface, or RTOS/SDK headers, and drivers never include framework headers.
  A backend may use a platform-private timebase/clock helper owned by the same
  MCU platform provider for `timeout_ms` time (section 7).
- **Project configuration isolation.** Platform, HAL backend, MCU driver, and
  BSP targets do not include project model configuration headers or receive
  the project configuration include directory (D-016/AR-17).
- **Build visibility.** Platform targets link `framework_headers`, not
  `framework_core`; framework targets never receive platform include
  directories. `Framework/Inc/hal/` has no `Framework/Src/hal/`.
- **Third-party material.** Vendor files, CMSIS, startup, linker, and runtime
  files stay separate from framework-owned platform backends and are recorded
  in [../../Platform/THIRD_PARTY.md](../../Platform/THIRD_PARTY.md). If vendor
  ST HAL is ever introduced it is third-party code in its own directory and
  does not replace framework backends.

Illustrative binding at the composition root:

```c
/* Projects/NUCLEO_F446RE/Src/main.c — illustrative binding, not final code */
#include "hal/hal_gpio.h"
#include "stm32f4_hal_gpio.h"

static STM32F4_GPIO_Context_t sGpioContext;
static HAL_GPIO_Handle_t sGpioHandle =
{
    .ops = &STM32F4_GPIO_Ops,
    .context = &sGpioContext
};

/* Run after platform clock setup and before handle initialization. */
static FW_Status_t bind_gpio_a(void)
{
    FW_Status_t status = STM32F4_GPIO_ContextInit(&sGpioContext,
                                                  STM32F4_GPIO_PORT_A);

    if (status == FW_STATUS_OK)
    {
        status = HAL_GPIO_Init(&sGpioHandle);
    }

    return status;
}
```

The context and handle are `static` because they must outlive every device
that stores a pointer to them. They are bound once and never swapped.

## 11. Fakes and contract tests

A fake backend is a normal ops table, not a test-only production code path
(D-009, AR-11):

- A fake implements only the operations under test; missing entries are NULL
  and dispatch returns `FW_STATUS_NOT_SUPPORTED` for them.
- A fake may record calls and arguments; it requires no hardware and no
  dynamic allocation for normal test use.
- Unit tests bind fake HAL and OS ops to handles and verify success and every
  reachable error status, including invalid parameters and `NOT_SUPPORTED`.
- Contract tests in `Tests/Contract/` hold shared conformance suites per HAL
  port. Each suite runs unchanged against fakes and every backend and verifies
  handle/ops validation, NULL-op and `NOT_SUPPORTED` behavior, capability bits
  versus ops behavior, timeout convention and wrap behavior, ownership and
  static storage, initialization/failure states, configuration handling, and
  documented context rules.
- A backend is claimed supported only after its contract suite passes.
  Interface tasks deliver the suite scope for the port; backend tasks deliver
  the backend binding and its contract run.
- Host-compiled platform driver/backend tests live in `Tests/Platform/`;
  target tests live in `Tests/Integration/<BOARD>/`. Production sources contain
  no `#ifdef TEST` or test hooks (AR-14).
- Test tiers and backend-support gates are summarized in
  [01-system-architecture.md](01-system-architecture.md#quality-gates).

## 12. Evolution

- There is no binary compatibility requirement; everything is compiled
  together.
- The ops table may gain entries between milestones. Adding an entry at the
  end is a source-compatible change; reordering or removing entries requires
  updating every backend and fake.
- A breaking HAL change must update every backend, every fake, every call
  site, and the affected documents in the same change set; architecture-level
  changes also update the decision log (AR-12).
- An interface that only one backend can satisfy is a portability defect:
  record it and redesign before adding a second backend.
- Interface design and review precede backend implementation; a new HAL
  contract is not complete while one maintained backend or fake still
  implements the old version.

## 13. Checklist for a new HAL contract

- [ ] Header lives in `Framework/Inc/hal/hal_<periph>.h`, includes only
      Common, is self-contained, and exposes no vendor/MCU type, register,
      pin/IRQ/DMA enum, or RTOS/SDK type.
- [ ] Types and functions use the `HAL_` prefix; status is the shared
      `FW_Status_t`.
- [ ] Ops table is `const`; context is the first parameter of every entry; the
      handle is not passed to the backend (D-025).
- [ ] Handle is `{ const ops *, void *context }`; ops tables are shared and
      immutable.
- [ ] Inline dispatch helpers validate handle/ops and public parameters; a
      NULL entry maps to `FW_STATUS_NOT_SUPPORTED`; output parameters are
      written only on success.
- [ ] Multiple instances are supported through context, not globals; no
      dynamic allocation; ownership and lifetime are documented.
- [ ] Resource identity is portable and opaque; configuration is explicit and
      portable, not hidden in backend state; per-resource `configure` exists
      where configuration is needed.
- [ ] Capability/unsupported semantics are explicit and consistent with
      contract tests.
- [ ] Waiting operations take `timeout_ms` using the framework convention; no
      hidden timeout constants.
- [ ] Task/ISR context, blocking, reentrancy, cancellation, and callback
      `user_context` rules are documented.
- [ ] Vendor/driver status is explicitly mapped to `FW_Status_t`; no private
      status enum; initialization failure leaves a documented state.
- [ ] A fake ops table exists in host tests; contract-suite coverage is
      planned or implemented; every supported MCU backend implements the
      table.
- [ ] Documentation, affected backends/fakes, and the decision log are updated
      for a breaking change.

## 14. Related documents

- [01-system-architecture.md](01-system-architecture.md) — principles, layers,
  authoritative dependency matrix, composition root, and quality gates.
- [03-os-abstraction.md](03-os-abstraction.md) — OS Interface Time, capability
  model, and mechanism/policy boundary.
- [04-execution-model.md](04-execution-model.md) — Main/Task/ISR contexts,
  blocking and timeout rules, deferred ISR flow.
- [05-architectural-decisions.md](05-architectural-decisions.md) — D-002,
  D-005, D-018, D-021, D-022, D-025, D-026, D-027, and related decisions.
- [../05-repository-layout.md](../05-repository-layout.md) — placement rules.
- [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md) —
  header template, parameters, ownership, testing seam, and review checklist.
- [../../standards/error-handling.md](../../standards/error-handling.md) —
  status meanings, validation, propagation, and timeout convention.
- [../../standards/cmake-conventions.md](../../standards/cmake-conventions.md) —
  target model and include scoping.
