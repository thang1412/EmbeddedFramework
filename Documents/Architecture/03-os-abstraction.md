# 03 — OS Abstraction

- **Status:** Accepted baseline
- **Scope:** `Framework/Inc/os/`, `Platform/OS/<Environment>/`, and
  `Platform/Integrations/<SDK>/`
- **Normative rules:** [../../rules/architecture-rules.md](../../rules/architecture-rules.md),
  [../../rules/coding-rules.md](../../rules/coding-rules.md)
- **Related:** [01-system-architecture.md](01-system-architecture.md),
  [02-hardware-abstraction.md](02-hardware-abstraction.md),
  [04-execution-model.md](04-execution-model.md),
  [05-architectural-decisions.md](05-architectural-decisions.md),
  [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md),
  [../../standards/error-handling.md](../../standards/error-handling.md),
  [../08-roadmap.md](../08-roadmap.md)

## 1. Purpose and position

OS Interface is a first-class framework port, parallel to Hardware HAL
Interface. It is not a layer between Device and Hardware HAL, and it does not
wrap a vendor RTOS API surface. It defines the execution-service behavior that
Application, Manager, and Device need so that application logic is
OS-independent: the same code runs on bare-metal and on RTOS environments
behind one contract set (D-037, D-040).

- Application, Manager, and Device use Hardware HAL Interface for peripheral
  access and OS Interface for execution services. Both ports depend only on
  Common; the authoritative include and dependency matrix is maintained in
  [01-system-architecture.md](01-system-architecture.md) and is not duplicated
  here.
- Bare-metal is an official OS backend with explicit semantics and capability
  declarations (D-037, D-041). It is not a fallback or a test stub. RTOS
  environments (FreeRTOS, TizenRT, or another environment) implement the same
  behavior contracts through `Platform/OS/<Environment>/` adapters.
- No RTOS, SDK, vendor, or MCU header, type, or call appears in `Framework/`.
  Framework code contains no `#ifdef` on MCU, RTOS, or execution environment.
- Hardware and OS backends are independent: an MCU backend does not implement
  or require an RTOS, and an OS adapter does not depend on a specific MCU
  family. When a vendor SDK couples hardware and OS services, isolated
  `Platform/Integrations/<SDK>/` glue may depend on both; it does not leak SDK
  APIs into `Framework/`.
- OS Interface abstracts behavior required by framework consumers, not the
  vendor API surface. Contracts are introduced only for concrete consumers.
  There is no suspend, resume, delete, or priority wrapper surface unless a
  concrete product requirement justifies it and is accepted through the
  decision process.
- The boundary between OS mechanisms and Manager policy is fixed by D-038 and
  section 7; time and timeout semantics are fixed by D-039 and
  [04-execution-model.md](04-execution-model.md).

## 2. Naming, headers, and contract anatomy

### 2.1 Header layout and prefix

OS Interface headers are flat under `Framework/Inc/os/`, consistent with
`Framework/Inc/hal/`. No nested directories are required initially.

| Header                            | Module                  |
| --------------------------------- | ----------------------- |
| `Framework/Inc/os/os_time.h`      | Time                    |
| `Framework/Inc/os/os_critical.h`  | Critical Section        |
| `Framework/Inc/os/os_task.h`      | Task / Executor         |
| `Framework/Inc/os/os_sync.h`      | Sync                    |
| `Framework/Inc/os/os_event.h`     | Event                   |
| `Framework/Inc/os/os_queue.h`     | Queue                   |
| `Framework/Inc/os/os_timer.h`     | Timer                   |
| `Framework/Inc/os/os_capability.h`| Capability              |
| `Framework/Inc/os/os_lifecycle.h` | Lifecycle               |

Naming rules:

- Public functions, types, enumerators, and macros use the `OS_` layer prefix
  (`OS_Time_Get`, `OS_Time_Ops_t`, `OS_Time_Handle_t`, `OS_CAPABILITY_*`).
  Files use `os_<module>.h` / `os_<module>.c`.
- Exported backend ops tables use `OS_<Backend>_<Module>_Ops` (for example
  `OS_BareMetal_Time_Ops`). Exported backend capability descriptors use
  `OS_<Backend>_Capabilities`.
- Existing conventions remain unchanged: `HAL_*` for Hardware HAL, `FW_*` for
  Common, `Dev_*`, `Mng_*`, `App_*`, `BSP_*`, and `MODEL_*`. `OS_` is the
  OS Interface layer prefix in the same naming and type-ownership system as
  D-006 and CR-16.
- OS Interface public headers include Common headers only. They never include
  Hardware HAL, Platform, MCU driver, vendor, RTOS, or SDK headers.

### 2.2 Contract anatomy

Modules with backend substitutability follow the same ops, handle, dispatch,
and fake anatomy as Hardware HAL:

1. **Ops table** — a `const` struct of function pointers, shared by all handles
   of that backend. Every ops entry takes `void *context` first.
2. **Handle** — `{ const OS_<Module>_Ops_t *ops; void *context; }`,
   caller-owned, bound once at the composition root before initialization, and
   never rebound while live.
3. **Context** — backend-private state, opaque to framework code. Its lifetime
   must cover the handle's lifetime; static storage is the default.
4. **Dispatch helper** — inline `OS_<Module>_<Verb>` function that validates
   the handle, ops table, and output pointers, returns
   `FW_STATUS_INVALID_PARAM` for an invalid handle or ops table, maps a NULL
   ops entry to `FW_STATUS_NOT_SUPPORTED`, and writes outputs only on success.
5. **Fake ops table** — a normal ops table under `Tests/Unit/` for host tests;
   production code contains no test-only branches.
6. **Pure value helpers and constants** — timeout arithmetic and capability
   bit definitions need no handle and no ops table.

Every fallible operation returns `FW_Status_t`; no module defines a private
status enum. Timeout parameters follow the framework-wide `timeout_ms`
convention in [error-handling.md](../../standards/error-handling.md) and
[04-execution-model.md](04-execution-model.md).

## 3. Module responsibilities and minimum semantics

| Module | Responsibility | Minimum semantics and capability |
| ------ | -------------- | -------------------------------- |
| Time (`os_time.h`) | Monotonic time, delay/sleep, timeout and deadline support | 32-bit milliseconds modulo 2^32, origin 0 established at successful OS Time handle initialization (D-039). Read is Main/Task/ISR-safe, non-blocking, read-reentrant, and uses bounded interrupt masking. Initialization is task-context once after clock initialization; active re-init returns `FW_STATUS_BUSY`; invalid handle/ops/output returns `FW_STATUS_INVALID_PARAM`; missing op returns `FW_STATUS_NOT_SUPPORTED`; before init or unsupported clock returns `FW_STATUS_ERROR`. Delay semantics and capability are declared per backend; bare-metal may implement a cooperative non-blocking delay or report `NOT_SUPPORTED` for blocking sleep. |
| Critical Section (`os_critical.h`) | Protect short shared state against task/ISR interleaving | Enter/exit pair with a caller-held restore token; non-blocking, bounded, short, and strictly LIFO-paired within one execution context; exit restores the saved primitive state so nesting is correct. Bare-metal masks interrupts through an injected low-level primitive; RTOS uses an OS-aware critical section. Usable in Main/Task and, where declared, ISR context. Missing platform primitive clears the capability and returns `FW_STATUS_NOT_SUPPORTED`. |
| Task / Executor (`os_task.h`) | Execution units and their lifecycle | RTOS: task create/start/join/current context as needed by concrete consumers, with static stack and task storage. Bare-metal: single Main/Task context with a cooperative non-preemptive executor where approved, or `NOT_SUPPORTED` for independent task creation. No fake RTOS task semantics: no implicit preemption, priority, suspend/resume, or time-slicing. |
| Sync (`os_sync.h`) | Mutex and semaphore | Lock/unlock/take/give with documented ownership, blocking, `timeout_ms`, and ISR rules. Blocking waits are Main/Task only; ISR give/post only where declared ISR-safe. Bare-metal may return `NOT_SUPPORTED` or implement single-context behavior only where it is valid and documented. |
| Event (`os_event.h`) | Event flags and notification | Post/set/clear/wait with static storage and documented bit semantics (wait-any/wait-all, which bits are cleared on wait). Wait is Main/Task with `timeout_ms`; post/set is non-blocking and ISR-safe where declared. No dynamic listener registration. |
| Queue (`os_queue.h`) | Bounded message queue | Static storage with capacity and element size fixed at initialization. Send/receive with `timeout_ms`; non-blocking send is ISR-safe where declared. Overflow policy is explicit (`FW_STATUS_BUSY`, `FW_STATUS_TIMEOUT`, or documented contract status; no silent drop). Copy semantics and buffer ownership are documented; no allocation. |
| Timer (`os_timer.h`) | Software one-shot and periodic timers | Static timer objects with a callback or expiry-query mechanism. Callback execution context (ISR or task/cooperative service) and service mechanism are documented; callbacks are short and ISR-safe when invoked in ISR context. No dynamic allocation, no implicit threads. |
| Capability (`os_capability.h`) | Backend feature declaration | `OS_Capabilities_t` static const descriptor per backend derived from one build-visible capability source (section 4). Declared bits match implemented operations; unsupported operations are NULL ops or return `FW_STATUS_NOT_SUPPORTED`. |
| Lifecycle (`os_lifecycle.h`) | Portable OS backend preparation and execution start | `OS_Lifecycle_Prepare` prepares backend/kernel state without starting the scheduler and without initializing the Time origin or per-handle OS objects; `OS_Lifecycle_Start` starts the scheduler or cooperative Main execution only after all initialization. Generic BareMetal implements lifecycle ops; RTOS backends implement kernel prepare versus scheduler start. Standard handle/ops validation; NULL op returns `FW_STATUS_NOT_SUPPORTED`; `start` may not return on RTOS success (documented per backend). Main context only. |

### 3.1 Lifecycle contract (`os_lifecycle.h`)

The Lifecycle module is the portable initialization/start boundary for every OS
backend:

- `OS_Lifecycle_Ops_t` defines `FW_Status_t (*prepare)(void *context)` and
  `FW_Status_t (*start)(void *context)`.
- `OS_Lifecycle_Handle_t` is the standard `{ const OS_Lifecycle_Ops_t *ops;
  void *context; }` handle.
- Inline dispatch helpers `OS_Lifecycle_Prepare(handle)` and
  `OS_Lifecycle_Start(handle)` validate the handle and ops table
  (`FW_STATUS_INVALID_PARAM`), map a NULL ops entry to
  `FW_STATUS_NOT_SUPPORTED`, and propagate the backend `FW_Status_t`.
- `OS_Lifecycle_Prepare` prepares OS backend/kernel state without starting the
  scheduler and does not initialize the OS Time origin or per-handle OS
  objects. `OS_Lifecycle_Start` starts the RTOS scheduler or enters the
  cooperative Main execution only after all handle, device, manager, and
  application initialization. On RTOS success `start` typically does not
  return; any return is an error or a documented stop/fatal condition.
- The generic `Platform/OS/BareMetal/` backend implements lifecycle ops for
  cooperative execution start. RTOS adapters implement kernel/SDK preparation
  in `prepare` and scheduler start in `start`. A fake lifecycle ops table is
  used in host tests.

Rules across all modules:

- **Static allocation by default (D-005, CR-02).** Caller code declares or
  provides all objects, buffers, and contexts; capacities and sizes are fixed
  at build time. No module allocates dynamically or creates hidden threads.
  Where an RTOS backend offers static creation variants, they are preferred;
  dynamic creation is outside the contract unless a later decision approves it.
- **Explicit ownership and initialization.** Handles, contexts, and objects are
  caller-owned and initialized before use. Re-initialization policy is
  documented per operation; prefer `FW_STATUS_BUSY` over silently resetting a
  live object.
- **Explicit configuration.** Configuration values are portable and passed
  through named fields or parameters, never hidden in backend state. Invalid
  configuration returns `FW_STATUS_INVALID_PARAM`; valid but unsupported
  configuration returns `FW_STATUS_NOT_SUPPORTED`.
- **Context, blocking, and ISR rules.** Every public operation documents its
  execution context (Main/Task/ISR), blocking behavior, timeout semantics,
  reentrancy/thread-safety, and ownership. An operation that is not explicitly
  documented as ISR-safe is Main/Task context only. ISR-safe operations never
  block, allocate, log, or call unbounded code.
- **No vendor API surface.** No vendor RTOS status codes, handle types, task
  IDs, priorities, or macros cross the OS Interface boundary.

## 4. Capability model

Each OS backend declares its features from one build-visible source per
build; the generic bare-metal mask is composed from the single platform
provider capability leaf header selected for the build:

1. `os_capability.h` defines the shared `OS_CAPABILITY_*` bit constants and the
   `OS_Capabilities_t` descriptor (a `uint32_t mask` plus reserved fields for
   layout stability).
2. Each RTOS/external OS backend owns exactly one build-visible capability
   header, for example
   `Platform/OS/<Environment>/Inc/os_<env>_capabilities.h`, which defines
   `OS_<ENV>_CAPABILITY_MASK` and per-module bits from the shared
   `OS_CAPABILITY_*` constants.
3. **Bare-metal provider capability composition.** The generic bare-metal
   adapter does not hard-code one MCU mask. Each platform bare-metal primitive
   provider owns a build-visible leaf header, for example
   `Platform/STM32/STM32F4/STM32F446RE/.../stm32f4_os_provider_capabilities.h`,
   defining provider capability bits from the shared `OS_CAPABILITY_*`
   constants (for example `OS_BAREMETAL_PROVIDER_CAPABILITY_MASK` with TIME and
   CRITICAL_SECTION bits). Build configuration selects exactly one provider
   capability header for the build (or generates a selected-provider
   include/config header). The generic
   `Platform/OS/BareMetal/Inc/os_baremetal_capabilities.h` derives
   `OS_BAREMETAL_CAPABILITY_MASK` from the selected provider header; no
   MCU-specific `#ifdef` appears in framework or OS adapter headers and no
   second hand-maintained mask is allowed. If the selected provider lacks a
   primitive, its bit is absent and the affected ops are NULL or return
   `FW_STATUS_NOT_SUPPORTED`.
4. The runtime descriptor is derived from that same header; no second
   hand-maintained mask is allowed:

```c
const OS_Capabilities_t OS_BareMetal_Capabilities =
{
    .mask = OS_BAREMETAL_CAPABILITY_MASK
};
```

5. Configure/build validation and contract tests consume the same
   selected/derived build-visible header and mask against the product's
   required capability set. Supported combinations are validated at
   configure/build time with a clear configure/build diagnostic, not discovered
   at runtime (build configuration dimensions are documented in
   [01-system-architecture.md](01-system-architecture.md) and
   [../04-build-system.md](../04-build-system.md)).
6. Runtime behavior is explicit: a missing operation has a NULL ops entry and
   the dispatcher returns `FW_STATUS_NOT_SUPPORTED`; a cleared capability bit
   corresponds to a NULL operation or a documented `FW_STATUS_NOT_SUPPORTED`
   result. There is no silent fallback and no fake success.
7. Contract tests verify every declared capability bit against actual ops
   behavior: a declared bit maps to supported behavior, and a cleared bit maps
   to a NULL entry or `FW_STATUS_NOT_SUPPORTED`.
8. Capability descriptors are static `const`; there is no hidden mutable global
   capability state. No `#ifdef STM32`, `#ifdef FREERTOS`, or other
   MCU/environment macro selects framework or OS adapter behavior.

## 5. Bare-metal backend and injected primitive seams

The generic `Platform/OS/BareMetal/` backend implements OS Interface for the
cooperative bare-metal environment and stays MCU-independent. Two primitives
need MCU-specific knowledge and are injected from the composition root through
small adapter contracts (D-041).

### 5.1 Injected Time source

- Public contract: `Framework/Inc/os/os_time.h` with `OS_Time_Ops_t`,
  `OS_Time_Handle_t`, and `OS_Time_*` dispatch helpers. Semantics, units,
  status values, and the timeout convention follow D-039 and
  [04-execution-model.md](04-execution-model.md).
- Generic adapter: `Platform/OS/BareMetal/` implements `OS_Time_Ops_t` and
  exports its ops table. Its caller-owned context holds the injected platform
  time-source ops and context.
- Adapter contract header: `Platform/OS/BareMetal/Inc/os_time_baremetal.h`
  defines the minimal injected source callback contract: initialize the source
  and read the current millisecond value, for example
  `init(void *source_context)` and
  `get_ms(void *source_context, uint32_t *now_ms)`, or an equivalent small ops
  struct that propagates `FW_Status_t`. The header includes only Common types
  and function-pointer signatures; it includes no Hardware HAL, MCU driver,
  register, RTOS, or SDK header.
- Platform provider: the STM32F446RE TIM5 hardware timebase under
  `Platform/STM32/STM32F4/STM32F446RE/HAL/` (or an approved platform runtime
  location) implements the injected source callbacks per D-039: 32-bit
  free-running 1 MHz counter with prescaler derived dynamically from read-back
  clocks, `ARR = 0xFFFFFFFF`, overflow interrupt extension to 64-bit
  microseconds, caller-owned context plus one documented active-context pointer
  for the fixed TIM5 vector, coherent snapshot under critical section, and
  rollback on failed initialization. It is not exposed to Application, Manager,
  or Device as a Hardware HAL timebase API; no public `hal_timebase.h` is
  required. A platform-private timebase/clock helper owned by the same platform
  provider may be used by its own platform HAL backends for monotonic timeout
  time (section 5.3, [02-hardware-abstraction.md](02-hardware-abstraction.md)
  section 7); platform HAL backends must not include or call OS Interface
  contracts or RTOS APIs directly.
- RTOS backends (`Platform/OS/FreeRTOS`, `Platform/OS/TizenRT`) implement
  `OS_Time_Ops_t` directly from native time or tick facilities and do not use
  the injected hardware time source.
- The adapter validates and configures its source, propagates `FW_Status_t`,
  and reports missing or invalid sources with the documented status rather than
  success.

### 5.2 Injected Critical Section primitive

- Public contract: `Framework/Inc/os/os_critical.h`. The generic bare-metal
  adapter exports its ops table and a caller-owned context that receives
  injected low-level enter/exit callbacks and a provider context through
  `Platform/OS/BareMetal/Inc/os_critical_baremetal.h`. The injected header
  includes only Common types and function-pointer signatures; it includes no
  Hardware HAL, MCU driver, register, RTOS, or SDK header.
- Callback contract shape: a low-level enter callback that saves the prior
  primitive state into a caller-provided restore token and disables the
  interrupt or scheduler critical region, and an exit callback that restores
  that token — for example `enter(void *primitive_context, uint32_t *token)`
  and `exit(void *primitive_context, uint32_t token)` (or an equivalent small
  ops struct returning `FW_Status_t`). The public OS Critical Section API
  exposes the caller-held token: `OS_Critical_Enter(handle, &token)` and
  `OS_Critical_Exit(handle, token)`, with dispatch validation and
  `FW_STATUS_NOT_SUPPORTED` when the backend or platform cannot provide the
  primitive.
- Semantics: calls are non-blocking, bounded, short, and strictly LIFO-paired
  within one execution context. Exit restores exactly the saved state so nested
  critical sections never re-enable interrupts prematurely. Critical sections
  do not block, allocate, log, or call functions that may do so; the primitive
  provides the memory ordering required for shared state.
- Platform provider: STM32 platform code implements the callbacks through the
  approved driver or platform helper (for example PRIMASK save/restore via
  `Driver_EnterCriticalSection`/`Driver_ExitCriticalSection` or an approved
  platform helper). The token encoding (for example saved `PRIMASK`) is owned
  by the provider and opaque to framework code beyond the `uint32_t` restore
  token.
- If a platform cannot supply a critical-section primitive, the bare-metal
  Critical Section capability bit is cleared and the operations return
  `FW_STATUS_NOT_SUPPORTED`; there is no silent fallback such as assuming a
  single-core design.
- RTOS backends use their OS-aware critical-section mechanism with documented
  nesting and ISR rules behind the same public contract.

### 5.3 Composition and isolation

The composition root declares the static provider and adapter contexts in
initialization step 2, assigns the injected source and critical-section
callbacks and contexts (pure assignment, no activation), and binds the public
OS handles (for example `{ &OS_BareMetal_Time_Ops, &sOsTimeContext }` and a
lifecycle handle). It calls `OS_Lifecycle_Prepare()` in step 3; the injected
source is initialized/activated through adapter/source initialization during
bound-handle initialization in step 4 (OS Time handle initialization also
establishes the Time origin 0), and `OS_Lifecycle_Start()` starts execution last
after all initialization. The full initialization order is in
[01-system-architecture.md](01-system-architecture.md) section 6 and
[04-execution-model.md](04-execution-model.md) section 6.

The authoritative include/dependency matrix for the generic bare-metal adapter,
platform primitive providers, RTOS backends, and integration adapters is in
[01-system-architecture.md](01-system-architecture.md#dependency-matrix); the
seam-specific summary below does not replace those rows:

- `Framework/Inc/os/` remains Common-only and never includes Platform, adapter,
  Hardware HAL, RTOS, or SDK headers.
- The generic `Platform/OS/BareMetal/` adapter consumes only OS Interface,
  Common, its own injected contract headers, and the selected provider
  capability leaf header (capability bits only) through
  `os_baremetal_capabilities.h`; it contains no MCU register, Hardware HAL,
  or RTOS/SDK dependency.
- Platform primitive providers include platform driver and clock headers, their
  own platform header (including their capability leaf header), the approved
  injected contract header(s), and Common types; they do not include other
  Framework OS public contracts or Device, Manager, Application, or other
  upper-layer headers.
- Capability and status semantics do not change when a seam is injected: an
  absent or unsupported source or primitive is reported explicitly.

## 6. Backend layout and public/private header rules

Target layout (implementation follows in later milestones; this baseline
creates no empty directories):

```text
Framework/Inc/os/                 OS Interface public headers (OS_*)
Platform/OS/BareMetal/            Generic MCU-independent bare-metal adapter
Platform/OS/BareMetal/Inc/        os_time_baremetal.h, os_critical_baremetal.h,
                                  os_baremetal_capabilities.h
Platform/OS/FreeRTOS/             FreeRTOS adapter
Platform/OS/TizenRT/              TizenRT adapter
Platform/Integrations/<SDK>/      Isolated vendor SDK coupling glue
```

Rules:

- `Platform/OS/<Environment>/` public headers include only OS Interface and
  Common headers plus the adapter's own non-SDK declarations. They must not
  include RTOS/SDK headers or expose SDK types, handles, macros, or error
  codes.
- Private `.c` files (and private adapter headers) may include the required
  RTOS/SDK headers. SDK types and calls stay confined to those translation
  units and never cross the OS Interface boundary; adapter code maps native
  results to `FW_Status_t`.
- `Platform/OS/<Environment>/` does not include Device, Manager, Application,
  or BSP headers.
- `Platform/Integrations/<SDK>/` is the only place where isolated glue may
  depend on both hardware platform/provider headers and a vendor SDK or RTOS. It
  adapts SDK-coupled services without placing SDK calls in `Framework/` and
  contains no Device, Manager, or Application policy logic.
- Vendor SDK source (including TizenRT) is third-party material. Its
  provenance, version, modifications, and license are managed separately in
  [Platform/THIRD_PARTY.md](../../Platform/THIRD_PARTY.md) per AR-16 before any
  file is added; vendor code is never copied into `Framework/`.
- A backend is claimed supported only after its contract suite passes
  (section 8).

## 7. Mechanism versus policy boundary

OS Interface owns mechanisms and their semantics. Manager M7-A owns policy and
coordination above those mechanisms and never duplicates a queue, timer,
critical-section, or scheduler implementation (D-038, D-040).

| Concern | OS Interface (mechanism) | Manager M7-A (policy) | Hardware / Device layer |
| ------- | ------------------------ | --------------------- | ----------------------- |
| Time / delay / timeout | Monotonic time and delay semantics (`OS_Time_*`); Common owns pure timeout/wrap arithmetic (`FW_TimeElapsedMs`/`FW_TimeReached`) per D-039 and [04-execution-model.md](04-execution-model.md) | Chooses deadlines, polling and job cadence, timeout decisions | Hardware timebase and tick provider behind OS Time |
| Task / executor | Task and cooperative-executor lifecycle primitives | Decides which jobs and sequences run and in which order | Scheduler backend |
| Critical section / sync | Enter/exit and lock/take/give primitives | Chooses protected state and lock scope | Platform or RTOS primitive |
| Event / queue | Bounded storage and post/send/receive/wait mechanisms | Defines event IDs, payload semantics, routing, and overflow policy choice | Short driver and HAL ISR callbacks |
| Timer | Software timer mechanism and expiry | Defines periodic jobs, safe-state and watchdog thresholds, time-slicing policy | Hardware timer provider |
| Watchdog / reset | None — not an OS mechanism | Refresh cadence and gating, liveness policy, reset decision, safe state | M6 Device-layer service API over Hardware HAL/platform |
| Fault / safe state | Status propagation and ISR error recording primitives | System fault policy, reset/retry/degrade decision | Transport and driver errors |

Watchdog and reset-cause rules:

- Watchdog refresh, reset-cause query, and reset control are hardware/system
  services, not OS Interface mechanisms. M6 exposes them through a Device-layer
  service API (`Dev_Watchdog`, `Dev_ResetCause`, or one `Dev_System` service)
  implemented over Hardware HAL/platform contracts, with explicit
  `FW_Status_t` and `FW_STATUS_NOT_SUPPORTED` behavior and fake-backend
  testability.
- Manager M7-A receives the initialized Device API dependency during
  initialization and consumes it through the Device API only. Manager never
  includes `Framework/Inc/hal/`, Hardware HAL backends, MCU drivers or
  registers, BSP headers, or RTOS/SDK headers.
- A narrow alternative to the Device API path requires an approved injected
  service recorded in [05-architectural-decisions.md](05-architectural-decisions.md);
  layering is not bypassed silently.
- M7-A records its concrete time and synchronization seam in terms of OS
  Interface handles and operations. Manager APIs remain platform-blind,
  device-agnostic, statically allocated, and host-testable with fake OS and
  Device primitives.

## 8. Contract and conformance testing

OS Interface follows the four-tier test strategy (Unit, Contract, Platform,
Integration):

- **Unit (host):** Framework logic with fake OS Interface ops and fake Hardware
  HAL ops; deterministic, no sleeps or target headers.
- **Contract (host and every backend):** `Tests/Contract/` holds shared
  conformance suites per OS module. Each suite runs unchanged against host
  fakes and each OS backend and verifies handle/ops validation, status codes,
  `NOT_SUPPORTED` for NULL ops, capability bits versus actual ops behavior
  (declared bit implies supported behavior; cleared bit implies NULL entry or
  `NOT_SUPPORTED`), timeout convention and wrap behavior, ownership and static
  storage, initialization/re-initialization/failure states, and documented
  context rules.
- **Platform (host-compiled):** The generic bare-metal adapter tested with
  fake injected Time source and Critical Section callbacks; host-testable
  platform provider adapter logic, without device or application code.
- **Integration (target):** TIM5 timebase plus bare-metal adapter timing
  tolerance, wrap and critical-section behavior, interrupt latency, resource
  contention, and reset/recovery scenarios on the target board.

Rules:

- A backend is claimed supported only after its contract suite passes.
- Missing features are explicit `FW_STATUS_NOT_SUPPORTED` behavior, not
  test-only paths.
- Production sources contain no `#ifdef TEST`; fakes are normal ops tables.
- Each OS Interface or backend implementation task delivers the relevant
  contract suite scope; this baseline defines the requirement, not executable
  tests.

## 9. TizenRT and execution-environment evaluation scope

TizenRT is an execution-environment/platform SDK selection, not an MCU HAL
backend (D-037). Its compatibility evaluation is a separate roadmap stage on an
upstream-supported board or emulator, or a maintainer-approved port. Upstream
target lists do not include an official ESP32-S3 target, so ESP32-S3 support is
not assumed and must be verified or approved before it is used. The evaluation
scope and target decision are tracked as OD-13 in
[../08-roadmap.md](../08-roadmap.md); this document records no live status. Any
TizenRT integration stays under `Platform/OS/TizenRT/` or
`Platform/Integrations/`, and vendor code remains provenance-managed.

## 10. Review checklist

- [ ] Header lives in `Framework/Inc/os/`, includes only Common, uses the
      `OS_` prefix, and exposes no Platform, MCU, vendor, or RTOS type.
- [ ] Ops table is `const` with context first; handle is
      `{ const ops *, void *context }`; dispatch validates and maps NULL ops to
      `FW_STATUS_NOT_SUPPORTED`; a fake exists.
- [ ] Module semantics, status behavior, blocking, task/ISR context, timeout,
      and ownership are documented consistently with
      [04-execution-model.md](04-execution-model.md).
- [ ] Storage is static or caller-owned; no dynamic allocation, hidden threads,
      or mutable global capability state.
- [ ] Capability mask comes from one build-visible source per build (for
      bare-metal, the selected provider leaf header derived through
      `os_baremetal_capabilities.h`) and the runtime descriptor derives from
      it; contract tests cover bits versus ops.
- [ ] Lifecycle ops expose `OS_Lifecycle_Prepare`/`OS_Lifecycle_Start` with
      standard validation and NULL-op semantics; prepare does not start
      scheduling or establish the Time origin; start runs last.
- [ ] Generic bare-metal adapter includes no Hardware HAL, MCU, or RTOS
      headers; injected seam headers contain only Common types and callback
      signatures; provider isolation holds.
- [ ] Adapter public headers expose no SDK header or type; private SDK includes
      stay in `.c` files.
- [ ] Mechanism/policy boundary holds: Manager has no duplicate primitive and
      no Hardware HAL, backend, driver, or RTOS/SDK include.
- [ ] Contract/conformance coverage is planned or passing before backend
      support is claimed; docs and decision log are updated.

## 11. Related documents

- [01-system-architecture.md](01-system-architecture.md) — principles, ports,
  authoritative dependency matrix, composition root.
- [02-hardware-abstraction.md](02-hardware-abstraction.md) — parallel Hardware
  HAL port.
- [04-execution-model.md](04-execution-model.md) — contexts, lifecycle,
  cooperative and RTOS models, timeout convention, policy boundaries.
- [05-architectural-decisions.md](05-architectural-decisions.md) — D-037,
  D-038, D-039, and architecture-baseline decisions D-040, D-041, D-042,
  D-043, D-044.
- [../08-roadmap.md](../08-roadmap.md) — milestones and OD-13.
- [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md) —
  contract anatomy and timeout convention.
- [../../standards/error-handling.md](../../standards/error-handling.md) —
  status, validation, timeout, and ISR error rules.
