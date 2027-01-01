# 04 — Execution Model

- **Status:** Accepted baseline
- **Scope:** Execution contexts, scheduling models, initialization lifecycle,
  timebase and timeout rules, and runtime policy boundaries for all products
- **Normative rules:** [../../rules/architecture-rules.md](../../rules/architecture-rules.md),
  [../../rules/coding-rules.md](../../rules/coding-rules.md)
- **Related:** [01-system-architecture.md](01-system-architecture.md),
  [02-hardware-abstraction.md](02-hardware-abstraction.md),
  [03-os-abstraction.md](03-os-abstraction.md),
  [05-architectural-decisions.md](05-architectural-decisions.md),
  [../../standards/error-handling.md](../../standards/error-handling.md),
  [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md),
  [../08-roadmap.md](../08-roadmap.md)

## 1. Purpose

This document defines how framework code executes on bare-metal and RTOS
environments: execution contexts, blocking and ISR rules, initialization order,
the two execution models, time and timeout semantics, and the ownership
boundaries for watchdog, reset, safe-state, and update policy.

Application, Manager, and Device code is independent of the execution
environment (D-037). Portable code must not assume preemption, multiple threads,
implicit blocking, or hidden scheduling. Every public API states its execution
contracts; code behaves according to those contracts on every OS backend.
Mechanism ownership belongs to OS Interface and policy ownership to Manager
(D-038); time and timeout semantics follow D-039. The bare-metal cooperative
superloop remains the baseline (D-024), evolved by D-037 into an official OS
backend contract. The explicit device timestamp option of D-023 remains valid.

## 2. Execution contexts

| Context | Definition | Typical entry | Rules |
| ------- | ---------- | ------------- | ----- |
| **Main** | Reset and initialization context. Runs the composition root and, on bare-metal, the cooperative superloop/executor as the single schedulable context. | `main()` after reset; `OS_Lifecycle_Start()` on bare-metal | Owns ordered initialization, handle binding, `OS_Lifecycle_Prepare()`, and `OS_Lifecycle_Start()`. No hidden constructors or lazy initialization. Static storage is initialized explicitly. |
| **Task** | Schedulable execution unit provided by the OS backend: an RTOS task, or the Main/task context on bare-metal. | OS Task/Executor ops; RTOS task entry | Only Main/Task context may call operations documented as blocking. Task stacks and objects use static or caller-provided storage. Framework never calls RTOS APIs directly. |
| **ISR** | Hardware interrupt or exception handler, including driver callbacks documented as ISR context. | Vector table and interrupt controller | Asynchronous, highest priority. Short and bounded: acknowledge hardware, capture data, signal deferred work. Must not block, allocate, log, call stdio, run unbounded code, or call application state machines. |

Clarifications:

- In API documentation, **task context** means Main or Task: any schedulable
  non-ISR context. Bare-metal has one such context; an RTOS may have several.
- If an operation is not explicitly documented as ISR-safe, it is Main/Task
  context only (CR-07). ISR-only operations are internal platform callbacks and
  are not public framework contracts.
- Callback context is part of the callback contract. HAL and driver callbacks
  run in ISR context and must defer application work. Software timer callbacks
  run in the backend-documented context (ISR or task/cooperative service).
- **Non-reentrant** means concurrent calls from multiple contexts are
  undefined. **Read-reentrant** means concurrent read-only calls are safe.
  Thread-safe or ISR-safe holds only when explicitly documented for that
  operation.
- Every public API documents its context(s), blocking behavior, timeout
  parameter and semantics, reentrancy/thread-safety, and ownership/lifetime.
  An undocumented operation is assumed Main/Task context, non-reentrant, and
  not ISR-safe.

## 3. Context, blocking, and reentrancy matrix

The matrix is representative. Each API's own contract remains authoritative
for its exact rules. "Where declared" means the operation, backend, and
capability declaration must explicitly support it.

| Operation | Main | Task | ISR | Blocking / timeout | Reentrancy and ownership |
| --------- | ---- | ---- | --- | ------------------ | ------------------------ |
| HAL non-blocking read/write (for example GPIO) | Yes | Yes | Only where declared ISR-safe | Non-blocking | Per-handle; not reentrant unless documented; handle and context caller-owned |
| HAL blocking transfer with `timeout_ms` (USART/SPI/I2C, later milestones) | Yes | Yes | No | May block up to `timeout_ms`; `0` is a non-blocking attempt; `FW_WAIT_FOREVER` waits indefinitely | One outstanding operation per handle; not reentrant; handle and context caller-owned |
| HAL asynchronous start / DMA with callback | Yes (start) | Yes (start) | No (start) | Start is non-blocking | Callback runs in ISR context, short and ISR-safe; buffers caller-owned until completion; not reentrant per handle |
| OS Time read (`OS_Time_Get`) | Yes | Yes | Yes | Non-blocking | Read-reentrant; bounded interrupt masking; output written only on success |
| OS delay / sleep | Yes | Yes | No | Blocking for requested duration where supported and declared; bare-metal cooperative/non-blocking or `NOT_SUPPORTED` | Caller-context wait only; no busy-wait in framework code (CR-12) |
| OS Critical Section enter/exit | Yes | Yes | Yes where backend declares ISR-safe (bare-metal) | Non-blocking, bounded, short | LIFO-paired within one context; caller holds restore token; no blocking, allocation, or logging inside; injected platform primitive on bare-metal |
| OS Sync lock/take/give (mutex/semaphore) | Yes | Yes | Blocking take is No; non-blocking give only where declared ISR-safe | Blocking waits use `timeout_ms` in Main/Task | Ownership and recursion rules documented per type; object/handle caller-owned |
| OS Event wait / post | Wait: Yes; Post: Yes | Wait: Yes; Post: Yes | Wait: No; Post: only where declared ISR-safe | Wait blocks with `timeout_ms`; post is non-blocking | Event object static; wait clears only documented bits; no dynamic registration |
| OS Queue send / receive | Yes | Yes | Only non-blocking send where declared ISR-safe; receive No | Send/receive use `timeout_ms`; ISR send is non-blocking (`0`) | Bounded static capacity; overflow status explicit; object and buffers caller-owned; non-reentrant unless documented |
| OS Task create/start/join/current | Yes | Yes (join in task context only) | No | Create/start non-blocking; join may block | Static task storage; join only from task context; not reentrant per task object |
| Software timer callback | n/a | n/a | Backend-documented: ISR or task/cooperative service | Non-blocking and short in either context | Timer object static; one-shot/periodic semantics per contract; must not block or allocate |
| Watchdog refresh / reset request (M6 Device API) | Yes | Yes | No | Refresh is a short non-blocking call; a reset request may not return | Refresh gated by Manager policy; handle and context caller-owned; Manager uses Device API only |
| Reset-cause query (M6 Device API) | Yes | Yes | No | Non-blocking | Returns an explicit cause or `NOT_SUPPORTED`; no hidden reset |

ISR rules that apply to every row:

- ISRs acknowledge hardware, capture minimal data, and defer work through
  ISR-safe OS Interface primitives (event post, non-blocking queue send,
  critical-section flag update) or a documented HAL/driver deferred flag.
- ISRs never block, allocate, log, call stdio, wait on a synchronization
  object, or call application state machines.
- Errors detected in ISR context are recorded in a small documented flag or
  queue and translated to a framework status in Main/Task context.

## 4. Cooperative bare-metal model

The baseline bare-metal backend (D-024, evolved by D-037) is single-threaded
and run-to-completion cooperative:

- After initialization, the Main context enters the superloop or cooperative
  executor through `OS_Lifecycle_Start()`. Only ISRs preempt Main/Task
  execution.
- There is no implicit preemption, time-slicing, or priority scheduling. Code
  must not assume that another task can run while it waits or that a callback
  is preempted by a task. Long work is split into bounded polling/step calls or
  run-to-completion jobs.
- Task/Executor support on bare-metal is explicit: a cooperative executor may
  dispatch non-preemptive run-to-completion jobs where an accepted contract
  requires it; otherwise independent task creation, join, or blocking waits
  return `FW_STATUS_NOT_SUPPORTED`. Complete RTOS task semantics are never
  imitated: no fake priorities, suspend/resume, or hidden context switches.
  Capability bits declare exactly what the backend provides.
- A blocking delay or wait is supported only when the backend can implement it
  correctly (for example a cooperative delay using `OS_Time_Get`); otherwise
  the operation returns `FW_STATUS_NOT_SUPPORTED`. Framework and device code
  contain no busy-wait loops (CR-12); platform early clock initialization is
  the documented exception.
- ISRs defer work to Main/task context; Manager processes deferred policy and
  application state in Main/task context. No ISR runs policy or application
  logic.
- Each superloop iteration performs bounded work: Manager policy steps, device
  processing, and deferred events. Periodic jobs are scheduled from OS Time,
  not from loop iteration counts. Work must not starve watchdog or liveness
  servicing.
- All task, executor, queue, event, and timer storage is static or
  caller-owned; capacities and sizes are fixed at build time. No dynamic
  allocation (D-005, CR-02) and no hidden threads.

## 5. RTOS task model

- RTOS backends under `Platform/OS/<Environment>/` implement the same OS
  Interface contracts with native tasks, synchronization, and timers.
  `Framework/` contains no RTOS headers, API calls, or vendor types.
- Tasks are created through the OS Task/Executor contract with static stack and
  task storage. Creation and object setup occur before `OS_Lifecycle_Start()`;
  tasks run only after the scheduler starts. Scheduling, preemption, and
  priority, where the backend provides them, are backend behavior declared
  through capability
  and semantics; portable code does not assume them. Vendor API surface such as
  priority getters or suspend/delete wrappers is not added unless a concrete
  requirement is accepted.
- Blocking OS operations are called only from task context. ISRs use ISR-safe
  operations and defer work to a task. Shared state is protected with OS
  critical section or synchronization primitives; `volatile` is not a
  synchronization tool (CR-08).
- Application, Manager, and Device code and the initialization order are the
  same as on bare-metal. Only the composition root and bound backends change.

## 6. Initialization lifecycle

Initialization is explicit, ordered, and owned by the composition root
(`Projects/<PRODUCT>/Src/main.c`):

```text
Reset / vector table            Platform/**/Startup/
  |
  v
main()                          composition root
  |
  +-> 1. Platform_Init()        clocks and low-level platform setup
  +-> 2. Bind HAL and OS handles
  |                             ops/context assigned once for every handle;
  |                             bind static bare-metal provider contexts/
  |                             callbacks (pure assignment; no activation)
  +-> 3. OS_Lifecycle_Prepare() prepare OS backend/kernel; scheduler NOT started
  +-> 4. Init bound handles     HAL_<Periph>_Init(), OS Time init (Time origin 0,
  |                             activates injected time source), OS task/queue/
  |                             timer/critical object init as needed
  +-> 5. BSP_Init()             board pin map and board-level setup
  +-> 6. Device init            Dev_<X>_Init(&dev, hal_handle, os_handle, resource)
  +-> 7. Manager init           Mng_<X>_Init(...)
  +-> 8. Application init       App_Init(...)
  +-> 9. OS_Lifecycle_Start()   start RTOS scheduler or enter cooperative loop
  |
  v
Main/Task execution
  +-> App_Process()
  +-> Mng_Process()
  +-> device processing (polling, event-driven, or OS task/executor)
```

Kernel initialization versus scheduler start:

- `OS_Lifecycle_Prepare()` prepares OS backend/kernel state (on an RTOS:
  kernel/SDK preparation for static object creation before the scheduler
  starts; on bare-metal: backend preparation). It must not start the scheduler
  or allow tasks to run, and it does not establish the OS Time origin or
  initialize per-handle OS objects.
- Binding (step 2) is pure static assignment of Hardware HAL and OS Interface
  handles plus injected bare-metal provider contexts and callbacks with no
  activation. Injected seams are initialized/activated through adapter/source
  initialization during bound-handle/resource initialization in step 4. OS
  Time handle initialization establishes the Time origin 0.
- `OS_Lifecycle_Start()` starts the scheduler on an RTOS (on success it
  typically does not return; any return is an error or documented stop/fatal
  condition) or enters the cooperative superloop on bare-metal (returning only
  on a documented fatal or stop condition). No task runs before
  `OS_Lifecycle_Start()`. No layer may start scheduling, create hidden threads,
  or spawn work implicitly.
- On an RTOS, Main executes before scheduler start; initialization APIs called
  before start must be documented as valid in that phase.

Failure handling and rollback:

- Every fallible initialization step returns or is checked for
  `FW_Status_t`. The composition root stops the ordered sequence at the first
  failure and decides retry, degradation, safe state, or a documented
  fail-safe reset/panic path. There is no silent fallback (for example clock
  failure never silently falls back to HSI, D-020), and missing capability is
  reported as `FW_STATUS_NOT_SUPPORTED`.
- A failed initialization leaves the object in a documented state (unbound,
  inactive, or safe to retry). Resources already acquired are rolled back
  where the contract requires it (for example timebase rollback on failed
  initialization, D-039). A handle never appears initialized after failure.
- Order constraints: clocks before OS lifecycle preparation and OS Time/hardware
  timebase initialization; handles and injected seams bound before
  `OS_Lifecycle_Prepare()`; `OS_Lifecycle_Prepare()` before any OS handle or
  resource initialization; OS Time initialization (origin 0) and injected
  source activation during step 4; BSP after platform and HAL initialization;
  devices receive already-bound, initialized handles; Manager and Application
  receive initialized dependencies; `OS_Lifecycle_Start()` starts the scheduler
  or cooperative execution last.
- The composition root owns the order, binding, and top-level error policy and
  contains no reusable logic. There are no hidden constructors
  (`__attribute__((constructor))`), lazy singletons, or implicit hardware setup
  (CR-14).

## 7. Timebase and timeout model

- **Public time contract.** Application, Manager, and Device obtain time through
  OS Interface Time only: 32-bit milliseconds, origin 0 at successful OS Time
  handle initialization (not in `OS_Lifecycle_Prepare()`), monotonic modulo
  2^32 ms (about 49.7 days, D-039). Upper layers never use a hardware timebase
  handle or a vendor tick symbol.
- **`OS_Time_Get` rules.** Main/Task/ISR-safe, non-blocking, read-reentrant,
  and bounded in its interrupt masking. Initialization is task-context once
  after clock initialization. Invalid handle, ops, or output pointer returns
  `FW_STATUS_INVALID_PARAM`; missing op returns `FW_STATUS_NOT_SUPPORTED`;
  active re-initialization returns `FW_STATUS_BUSY`; before initialization or
  with an unsupported clock returns `FW_STATUS_ERROR`. Output is written only
  on success.
- **`timeout_ms` convention (framework-wide):**
  - `0` — attempt or check once without waiting; return `FW_STATUS_TIMEOUT` if
    the operation is not complete.
  - `FW_WAIT_FOREVER` (`UINT32_MAX`, defined in `common/common_time.h`) — wait
    indefinitely; other error statuses are still possible.
  - Finite `0 < timeout_ms < UINT32_MAX` — wait until completion or until
    wrap-safe unsigned elapsed time reaches `timeout_ms`, then return
    `FW_STATUS_TIMEOUT`.
  - Timeout parameters carry their unit in the name (`timeout_ms`). Hidden
    backend timeout constants are forbidden.
- **Wrap-safe arithmetic.** Compute elapsed time with
  `FW_TimeElapsedMs(start_ms, now_ms)` and deadlines with
  `FW_TimeReached(start_ms, now_ms, timeout_ms)` from
  `Framework/Inc/common/common_time.h`. Never compare wrapped absolute
  timestamps with plain `<` or `>`.
- **Delay.** Delay/sleep is Main/Task context only, with semantics and
  capability documented per backend. Bare-metal may provide a cooperative
  delay or return `NOT_SUPPORTED` for blocking sleep. Framework code contains
  no busy-wait (CR-12).
- **Hardware timebase behind the backend.** On STM32F446RE, TIM5 is reserved
  as a free-running 1 MHz 32-bit hardware timebase with overflow extension
  serving the bare-metal OS Time backend through the injected Time seam (see
  [03-os-abstraction.md](03-os-abstraction.md) and D-039). It is a platform
  detail, not a public upper-layer handle. RTOS backends may derive OS Time
  from native tick or time facilities.
- **SysTick coexistence (D-028, D-039).** SysTick helpers remain exclusive to
  SysTick and must not run concurrently with an RTOS tick or a timebase
  implementation that owns SysTick. A hardware timebase on a separate timer
  such as TIM5 may coexist with SysTick helpers when documented.
- **Explicit device timestamps (D-023) remain valid.** Devices such as
  `Dev_Button_Process(&button, current_time_ms)` may receive an explicit
  timestamp from Application/Manager (sampled through OS Time) or deterministic
  timestamps from host tests. Devices do not call a vendor timer or a hardware
  timebase; an OS handle is passed only when the device contract explicitly
  requires it. D-037 retains this option alongside OS Interface Time.

## 8. Watchdog, reset-cause, safe-state, and update boundaries

| Concern | Owner | Contract path | Rules |
| ------- | ----- | ------------- | ----- |
| Watchdog hardware access and reset-cause query | M6 | Device-layer service API (`Dev_Watchdog`, `Dev_ResetCause`, or `Dev_System`) over Hardware HAL/platform | Explicit `FW_Status_t` and `NOT_SUPPORTED` where hardware lacks a feature; testable with a fake backend. Not an OS Interface mechanism. |
| Supervision policy | Manager M7-A | Initialized Device API handle plus OS Interface primitives | Refresh cadence and gating, software stall deadline, reset decision, safe-state/degrade policy. Never duplicates queue, timer, critical-section, or scheduler mechanisms. No HAL, Platform, driver, BSP, RTOS, or SDK includes. |
| Execution mechanisms | OS Interface | Time, timer, event, queue, critical section | Provides bounded mechanisms used by policy. Contains no watchdog refresh cadence, reset decision, or reset-cause storage. |
| Fault and safe-state response | Manager and Application | Framework statuses and error-handling standard | ISRs record and defer errors; Manager owns system fault policy; Application decides product response. No log-and-continue. |
| Update and activation policy | M10, Manager, Application | Update state machine with flash, integrity, and reset-cause primitives | Requirements below; policy is not an OS Interface primitive. |

Watchdog and reset-cause rules:

- Hardware refresh, reset-cause query, and reset control are Device-layer
  services; Manager consumes them only through the Device API. Refresh is gated
  on real liveness (main-loop progress and tick progress where supported), not
  refreshed unconditionally from an ISR or timer.
- A watchdog reset is a deliberate transition with documented reset-cause and
  status handling. Where the target reports `NOT_SUPPORTED`, degraded behavior
  is documented explicitly; Manager never silently pretends supervision is
  active, and never creates an uncontrolled reset loop.

Update and recovery requirements (D-038, M10):

- Verify image integrity before activation; an unverified or corrupt image must
  not be swapped in or booted.
- Use an explicit update state machine with persistent checkpoint/resume at a
  documented granularity when background or resumable update is supported;
  power loss resumes safely or falls back without bricking the device.
- Activation is explicit and fail-safe: a verified inactive image may be
  swapped where the target supports it; otherwise use a documented foreground
  bootloader fallback. Failure keeps the previous image bootable.
- Reset-cause and watchdog transition handling is explicit; update flows must
  not depend on uncontrolled hangs.
- Multi-target products coordinate per-target manifest/state, timeout, cancel,
  retry, and fallback, and activate the main image last when the product layout
  requires it.
- Update policy belongs to M10, Manager, and Application update components, not
  to OS Interface primitives. The per-MCU strategy and ownership of flash/NVM,
  integrity, and reset-cause primitives are decided by OD-14 in
  [../08-roadmap.md](../08-roadmap.md); hardware flash capabilities such as
  dual-image support are never assumed.

## 9. Review checklist

- [ ] Every public API documents context(s), blocking, timeout, reentrancy and
      thread-safety, and ownership/lifetime.
- [ ] ISRs are short and bounded: no blocking, allocation, logging, stdio,
      unbounded loops, or application state machines; deferred work uses
      ISR-safe OS primitives.
- [ ] No hidden constructor, lazy singleton, implicit hardware setup, or
      implicit scheduler start; initialization order and failure handling are
      explicit.
- [ ] Failed initialization propagates to the composition root, leaves a
      documented state, and rolls back where the contract requires.
- [ ] No busy-wait in framework or device code; no vendor tick or hardware
      timebase handle in upper layers.
- [ ] Timeout comparisons use `FW_TimeElapsedMs`/`FW_TimeReached`; timeout
      values follow the `0`/`FW_WAIT_FOREVER`/finite convention.
- [ ] Static allocation is the default; capacities and configuration are
      explicit; no hidden threads.
- [ ] Watchdog, reset-cause, and update policy stays in its owning layer;
      Manager uses the Device API and has no duplicate mechanisms.
- [ ] Bare-metal and RTOS backends honor the same contracts; no fake RTOS
      semantics; unsupported behavior returns `FW_STATUS_NOT_SUPPORTED`.

## 10. Related documents

- [01-system-architecture.md](01-system-architecture.md) — layers, ports,
  composition root, authoritative dependency matrix.
- [02-hardware-abstraction.md](02-hardware-abstraction.md) — Hardware HAL
  contracts and callbacks.
- [03-os-abstraction.md](03-os-abstraction.md) — OS Interface modules,
  capabilities, bare-metal injected seams, and policy boundary.
- [05-architectural-decisions.md](05-architectural-decisions.md) — D-023,
  D-024, D-027, D-028, D-037, D-038, D-039, D-040, D-041, and D-042.
- [../08-roadmap.md](../08-roadmap.md) — milestones, OD-13, OD-14.
- [../../standards/error-handling.md](../../standards/error-handling.md) —
  status, validation, timeout, and ISR error handling.
- [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md) —
  HAL context, blocking, and timeout requirements.
