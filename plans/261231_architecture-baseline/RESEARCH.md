# M4-D Architecture Baseline — P0 Decision Research

- **Date:** 2026-12-31
- **Status:** P0 research input; recommendations are proposals pending maintainer approval
- **Parent plan:** [PLAN.md](PLAN.md)
- **Prerequisite decisions:** D-037, D-038, D-039 are Accepted on
  `feature/platform-timebase`; D-028/timeout standards are updated.
- **Scope:** Close M4-D gating findings C1–C5, choose OS Interface naming/
  capability/Time-seam/Manager paths, map 12 ADR topics and PR-01..PR-12,
  define documentation migration and test/build-configuration requirements.

No production source, build configuration, or firmware behavior is changed by
this research.

## 1. Decision summary

| ID | Decision | Recommended choice |
| -- | -------- | ------------------ |
| A1 | OS Interface location/prefix/naming | `Framework/Inc/os/os_<module>.h` (flat consistent with `Framework/Inc/hal/`); `OS_*` prefix (`OS_Time_*`, `OS_Task_*`, `OS_Sync_*`, `OS_Event_*`, `OS_Queue_*`, `OS_Timer_*`, `OS_Critical_*`, `OS_Capability_*`); document as the new layer-prefix entry in D-006/naming standard. |
| A2 | OS Interface initial module set | `time`, `critical`, `task/executor`, `sync`, `event`, `queue`, `timer`, `capability`; minimal behavior contracts only for concrete consumers; no suspend/resume/delete/priority RTOS wrapper APIs; implementation staged M5-A/M7-A/M9-B. Bare-metal Critical Section uses an injected low-level primitive seam analogous to Time (A4/F2). |
| A3 | Capability declaration | One build-visible capability header/bitmask source per OS backend defines `OS_CAPABILITY_*` mask macros; the C runtime static const descriptor is derived from the same source (no second hand-maintained mask); unsupported ops are NULL or return `FW_STATUS_NOT_SUPPORTED`; configure/build validation consumes the same build-visible source; contract tests verify declared bits match ops behavior; no `#ifdef MCU/RTOS` in Framework. |
| A4 | Bare-metal OS Time vs Hardware timebase seam (C2) | Option (b): generic `Platform/OS/BareMetal` Time adapter receives an injected portable time-source ops/context from the composition root; platform STM32F446RE TIM5 hardware timebase implements that source contract under platform code; `Framework/Inc/os/` and generic backend do not include Hardware HAL Interface. FreeRTOS/TizenRT backends implement OS Time directly from native time. The same injected primitive pattern supplies low-level Critical Section enter/exit callbacks (F2). |
| A5 | Manager watchdog/reset-cause path (C3) | Option (default Device API): M6 exposes watchdog/reset-cause to Manager through a Device-layer service API (for example `Dev_Watchdog`/`Dev_ResetCause`) backed by Hardware HAL/platform contracts; Manager depends only on Device API, OS Interface, and Common. If a service needs a narrow alternative, it must be an approved injected service with no HAL/backend/driver includes. |
| A6 | OS mechanism vs Manager policy boundary | OS Interface owns mechanisms/semantics (time/delay/timeouts, critical section, executor/tasks, sync, event/queue, software timer, capability); Manager M7-A owns policy/coordination (lifecycle/safe-state, watchdog supervision cadence/reset decision, deferred-work/sequence/job policy, fault handling) and never duplicates primitive implementations. |
| A7 | Decision/ADR crosswalk (C4) | Move the full canonical decision log to `Documents/Architecture/05-architectural-decisions.md` (05 = canonical full decision log + ADR-01..12 crosswalk/index; old `07-decision-log.md` is a short redirect stub). Add proposed D-040..D-044 with defined scopes; D-037 records D-024 evolution; D-023 explicit timestamp option remains valid. |
| A8 | Documentation migration (C5) | Write five canonical `Documents/Architecture/` docs; `01-system-architecture.md` holds the single authoritative full dependency matrix (including the platform bare-metal primitive provider row); `02`/`03` link to it rather than duplicating matrix rows. Replace old `01/02/03/07` content with concise redirect stubs; update all official/rules/standards/README/AGENTS/plans/README links to canonical files. |
| A9 | Production rules and tests | Add `rules/production-rules.md` as an index/mapping of PR-01..PR-12 to existing CR/AR/BR/DR rules plus only truly missing normative requirements, and add it to `rules/README.md`; define four tiers `Tests/Unit`, `Tests/Contract`, `Tests/Platform`, `Tests/Integration`; a backend is supported only after its contract suite passes. |
| A10 | Build platform configuration/capability validation | Document build dimensions `PRODUCT`, `TARGET_MCU`, `TARGET_BOARD`, `EXECUTION_ENV`, `TOOLCHAIN`, `FRAMEWORK_MODULES`; validate supported combinations/capability masks early at configure/build time; no framework behavior selected by incidental macros; implementation later milestone. |

## 2. C2 — Bare-metal OS Time vs Hardware timebase seam

### Problem

OS Interface Time must be the public time contract for Application/Manager/Device
(D-037/D-039). On bare-metal, time comes from a platform hardware timebase
(STM32F446RE TIM5 free-running design), but the dependency matrix must not make
`Framework/Inc/os/` depend on Hardware HAL Interface or make the generic
bare-metal OS backend hard-code STM32 TIM5/RCC. Reviewer condition C2 requires a
legal composition/injection seam and clear header visibility/type ownership.

### Options

| Option | Description | Trade-offs |
| ------ | ----------- | ---------- |
| (a) Platform-owned implementation | STM32 hardware timebase directly implements the OS Interface Time ops table as the bare-metal Time backend | Fewest wrappers; but bare-metal Time becomes MCU-specific, contrary to "one OS adapter per execution environment"; duplicates OS Time status/read logic per MCU |
| (b) Injected time source | Generic `Platform/OS/BareMetal` implements OS Time semantics/status/capability and receives a caller-owned injected time-source ops/context from the composition root; platform TIM5 timebase implements that source | Keeps OS Interface and generic bare-metal adapter MCU-independent; explicit composition; host fake source tests; slight wiring boilerplate |
| (c) Integration adapter | A `Platform/Integrations/...` adapter depends on both hardware platform and OS backend | Useful for vendor-SDK coupling (ESP-IDF/TizenRT), but creates per-MCU/OS combination code for simple bare-metal time; avoid as default |

### Recommendation: option (b)

Design seam for M5-A:

- Public contract: `Framework/Inc/os/os_time.h` with `OS_Time_Ops_t`,
  `OS_Time_Handle_t`, and `OS_Time_*` dispatch/API; semantics/status/units/
  timeout convention per D-039; host fake in `Tests/Unit/` (and/or
  `Tests/Contract/` later).
- Generic bare-metal adapter: `Platform/OS/BareMetal/` implements
  `OS_Time_Ops_t`. Its caller-owned context holds the injected platform
  time-source ops/context. Its adapter header
  `Platform/OS/BareMetal/Inc/os_time_baremetal.h` defines the minimal injected
  source callback contract (`init(void *source_context)`,
  `get_ms(void *source_context, uint32_t *now_ms)`) or an equivalent small ops
  struct; no RTOS/HAL headers. The adapter validates/configures source and
  propagates `FW_Status_t`.
- Platform timebase provider: STM32F446RE TIM5 backend under
  `Platform/STM32/STM32F4/STM32F446RE/HAL/` (or approved platform runtime
  location) implements the injected source callbacks with D-039 hardware
  design (PSC from read-back clock/TIMPRE, ARR=0xFFFFFFFF, overflow extension,
  caller-owned context + documented `sActiveContext` for `TIM5_IRQHandler`,
  critical-section snapshot, rollback). It is not exposed to upper layers as a
  public Hardware HAL timebase API; no public `hal_timebase.h` is required for
  M5-A. If a low-level `HAL_Timebase` is later needed by platform drivers, it
  remains private/platform-only and cannot be used directly by
  Application/Manager/Device.
- Composition root (`Projects/<PRODUCT>/Src/main.c`) declares static bare-metal
  OS time context and static STM32 hardware timebase context, binds the
  injected source callbacks, and binds the public OS Time handle
  `{ &OS_BareMetal_Time_Ops, &os_time_context }`.
- RTOS backends (`Platform/OS/FreeRTOS`, `Platform/OS/TizenRT`) implement
  `OS_Time_Ops_t` directly with native ticks/time; they do not use the
  injected hardware source. Private `.c` files may include RTOS/SDK headers;
  public headers include only OS Interface/Common types.
- Host tests: fake source -> `Platform/OS/BareMetal` adapter contract tests
  plus public OS Time API fake for framework tests. Target tests: composition
  with STM32 TIM5 provider + bare-metal adapter verifies monotonic/timeout
  behavior and measured tolerance.

Dependency/visibility updates this requires in M4-D docs:

| Code | May include | Forbidden |
| ---- | ----------- | --------- |
| `Framework/Inc/os/` | Common | Hardware HAL, Platform, RTOS/SDK |
| Generic `Platform/OS/BareMetal/` | OS Interface, Common, its own adapter header | Hardware HAL Interface, MCU drivers/registers, RTOS/SDK |
| Platform hardware timebase provider | platform driver/clock headers, its platform header, injected source contract header | Device/Manager/Application/OS public headers beyond injected source callback types as approved |
| `Platform/OS/FreeRTOS|TizenRT` private `.c` | OS Interface, Common, RTOS/SDK headers | Device/Manager/Application; public headers must not include SDK headers |
| Project composition root | any layer/backend headers | reusable logic |

Decision D-040 (proposed) will record OS Interface `OS_*` prefix/header layout,
capability model, this bare-metal injected-seam pattern, and public/private
header rules.

## 3. OS Interface naming, modules, capability (A1–A3, A6)

### Naming/layout

- Flat headers consistent with `Framework/Inc/hal/hal_gpio.h`:
  `Framework/Inc/os/os_time.h`, `os_task.h`, `os_sync.h`, `os_event.h`,
  `os_queue.h`, `os_timer.h`, `os_critical.h`, `os_capability.h` (module names
  finalized during API tasks; no nested directories required initially).
- Prefix `OS_` for public types/functions/enums/macros; files `os_<module>.h`.
  Add `OS_` to the layer-prefix list in D-006, CR-16, the C naming standard's
  layer-prefix/file-naming tables, type-ownership/header tables, exported
  ops/capability table naming (for example `OS_BareMetal_Time_Ops`), and the
  `Tools/standards/check_c_naming.py` allowlist/rules (with matching style
  checker self-tests); existing `HAL_*`, `FW_*`, `Dev_*`, `Mng_*`, `App_*`,
  `BSP_*`, `MODEL_*` remain unchanged.
- Follow ops/handle/dispatch pattern where the module has backend
  substitutability (handle first in dispatch, context first in ops, validation
  and `NOT_SUPPORTED` for NULL entries, fake ops for host tests). Pure value
  helpers/constants (timeout math/capability bits) need no handle.

### Module responsibilities and minimum semantics

| Module | Responsibility | Minimum semantics / capability |
| ------ | -------------- | ------------------------------ |
| Time | Monotonic milliseconds, delay/sleep, timeout conversion | 32-bit ms modulo 2^32, origin 0 at init (D-039); get task/ISR-safe; delay semantics/capability documented; bare-metal may implement non-blocking/cooperative delay or report NOT_SUPPORTED for blocking sleep |
| Critical Section | Protect short shared state/ISR critical sections | enter/exit or guard object with documented nesting/IRQ masking; MCU-specific low-level ops injected in bare-metal; RTOS uses OS-aware critical section |
| Task/Executor | Execution units and lifecycle | RTOS task create/start/join/current context as needed; bare-metal cooperative executor if approved or NOT_SUPPORTED for independent task creation; never fake RTOS task semantics |
| Sync | Mutex/semaphore | Lock/unlock/take/give with ownership, timeout, blocking, ISR rules; bare-metal may report NOT_SUPPORTED or implement documented single-context behavior only if valid |
| Event | Event flags/notification | Post/set/clear/wait; ISR-safe post capability; static storage |
| Queue | Bounded message queue | Static capacity, send/receive with timeout, ISR-safe send capability, overflow/status policy |
| Timer | Software one-shot/periodic timers | Static timer objects/callback or expiry query; callback context (ISR vs task) and service mechanism documented; no dynamic allocation |
| Capability | Backend feature declaration | Static const bitmask descriptor exported by backend; OP support aligned with NULL entries/NOT_SUPPORTED |

No vendor RTOS API surface (no suspend/resume/delete/priority getters unless a
concrete product requirement proves one). `OS_MECHANISM` timers/queues/events
are mechanisms only; Manager owns policy decisions (periods, job sequences,
safe-state/watchdog thresholds).

### Capability recommendation (single build-visible source)

- `os_capability.h` defines `OS_CAPABILITY_*` bitmask constants and a small
  `OS_Capabilities_t` descriptor (`uint32_t mask;` plus reserved fields for
  layout stability).
- Each OS backend owns exactly one build-visible capability header (for example
  `Platform/OS/<ENV>/Inc/os_<env>_capabilities.h` or generated backend config
  header) defining `OS_<ENV>_CAPABILITY_MASK` (and per-module bits) from the
  shared `OS_CAPABILITY_*` constants. The C runtime descriptor is derived from
  that same header/macro, for example:
  `const OS_Capabilities_t OS_BareMetal_Capabilities = { .mask = OS_BAREMETAL_CAPABILITY_MASK };`
  No second hand-maintained capability list is allowed.
- Build/configure validation consumes the same build-visible header/macro
  (configure-time check or generated compile check) against the product's
  required capability set; runtime calls check NULL ops/`OS_CAPABILITY` bits
  and return `FW_STATUS_NOT_SUPPORTED` for missing features.
- Contract tests verify every declared capability bit matches actual ops
  behavior (declared bit -> supported behavior; cleared bit -> NULL op or
  `FW_STATUS_NOT_SUPPORTED`).
- No `#ifdef STM32`/`#ifdef FREERTOS` in `Framework/`; no dynamic
  allocation; no hidden mutable global capability state.

## 4. C3 — Manager watchdog/reset-cause path and OS/Manager boundary

### Manager watchdog/reset-cause

Recommended default: M6 delivers platform watchdog/reset-cause access through
Device-layer service APIs implemented over Hardware HAL/platform contracts:

- Hardware HAL contracts (if needed) plus STM32 backend in M6; Device-layer
  service (`Dev_Watchdog`, `Dev_ResetCause`, or one `Dev_System` service) wraps
  the hardware handle and exposes init/refresh/reset-cause query with
  `FW_Status_t` and capability/NOT_SUPPORTED behavior.
- Manager M7-A receives the initialized Device API handle/pointer during its
  init (dependency matrix already allows Manager -> Device API). It does not
  include `Framework/Inc/hal/`, Platform headers, MCU drivers, registers, or
  RTOS/SDK headers.
- Reset-cause contract must expose explicit values/unsupported status and be
  testable with fake backend; watchdog refresh result propagates. If M6 task
  finds compiling a Device API unsuitable for a specific watchdog capability,
  it may propose a narrow approved injected-service exception in its plan; it
  must be recorded as a decision, not silently bypass layering.
- M6 roadmap already owns watchdog/reset-cause foundation; M7-A roadmap text
  updated to point at this legal path.

### F2 — Bare-metal Critical Section injected primitive seam

The generic bare-metal adapter cannot use PRIMASK/NVIC or Xtensa interrupt
instructions directly, and `Framework/Inc/os/` must not depend on Hardware HAL
or MCU drivers. Use the same injected-primitive pattern as A4:

- Public OS Interface `os_critical.h` defines the Critical Section contract
  (enter/exit or guard object, nesting expectations, task/ISR/blocking rules);
  `Platform/OS/BareMetal` exports its ops table and a caller-owned context.
- Generic bare-metal adapter receives injected low-level critical-section
  callbacks/context from the composition root through a platform-adapter
  contract header (for example
  `Platform/OS/BareMetal/Inc/os_critical_baremetal.h`, which includes only
  Common types and function-pointer signatures). No Hardware HAL Interface,
  MCU driver/register header, or RTOS/SDK header is included by
  `Framework/Inc/os/` or the generic BareMetal adapter.
- The platform primitive provider (for example STM32 platform code using
  `Driver_EnterCriticalSection`/`Driver_ExitCriticalSection` or an approved
  platform runtime helper) implements the callbacks and returns primitive
  restore tokens/context. Provider dependency row is added to the single
  canonical dependency matrix in `01-system-architecture.md`.
- If a platform cannot provide a critical-section primitive, bare-metal
  Critical Section capability is cleared and operations return
  `FW_STATUS_NOT_SUPPORTED`; no silent fallback. Exact enter/exit return
  semantics, nesting/restore token, and ISR usage rules are specified in
  `03-os-abstraction.md` and `04-execution-model.md` during P1.

### OS mechanism vs Manager policy boundary

| Concern | OS Interface (mechanism) | Manager M7-A (policy) | Device/HAL/Platform |
| ------- | ------------------------ | --------------------- | ------------------- |
| Time/delay/timeout | monotonic time, timeout conversion, delay semantics | chooses deadlines, polling/job cadence, timeout decisions | hardware timebase/tick provider |
| Task/executor | task/cooperative executor lifecycle | decides which jobs/sequences run and ordering | scheduler backend |
| Critical section/sync | lock/unlock/enter/exit primitives | chooses protected state and lock scope | platform/RTOS primitive |
| Event/queue | bounded storage, send/receive/post mechanisms | defines event IDs/payload semantics, routing, overflow policy choice | driver/HAL callbacks (short ISR) |
| Timer | software timer mechanism/expiry | defines periodic jobs, safe-state/watchdog thresholds, time-slicing policy | hardware timer provider |
| Watchdog/reset | none (not an OS mechanism) | refresh cadence/gating, liveness policy, reset decision, safe-state | watchdog/reset-cause HAL/Device service |
| Fault/safe state | status propagation/ISR error recording primitives | system fault policy, reset/retry/degrade decision | transport/driver errors |

M7-A task plan must record its concrete time/sync seam using OS Interface
handles/operations after M4-D. Manager policy APIs remain platform-blind,
device-agnostic, statically allocated, and host-testable with fake OS/Device
primitives.

## 5. C4 — ADR/decision crosswalk (proposed D-040..D-044)

Keep existing D-xxx IDs as canonical records. New decisions from M4-D should be
added as D-040+ (initially Proposed until maintainer approval):

| ADR topic | Existing decisions | New/updated decision |
| --------- | ------------------ | -------------------- |
| ADR-01 Framework independent of MCU and OS | D-001, D-007, D-037 | covered; five principles restated in `01-system-architecture.md` |
| ADR-02 Dependency direction + OS port | D-001, D-037, AR-01/AR-02 | D-040 records OS Interface `OS_*` port/modules/prefix/header/capability conventions and authoritative dependency-matrix reference |
| ADR-03 DI ops table | D-002, D-025 | covered; OS modules follow same anatomy |
| ADR-04 OS abstraction independent subsystem | D-037 | D-040 OS Interface module set, public/private header rules, capability model, A6 mechanism/policy boundary |
| ADR-05 Bare-metal official backend | D-024, D-024 evolution in D-037 | D-041 records injected bare-metal Time + Critical Section primitive seams, provider row/build isolation, capability/`NOT_SUPPORTED` semantics |
| ADR-06 Execution model Main/Task/ISR | D-027, D-023 | D-042 execution contexts, context/blocking matrix, initialization lifecycle, deferred ISR/event flows |
| ADR-07 Static allocation by default | D-005, CR-02 | covered; OS config/ownership documented |
| ADR-08 Per-API thread/ISR safety | D-027, CR-07, CR-08 | covered; PR-02/03 API contract requirement added |
| ADR-09 Project composition root | D-001, D-007, AR-07, AR-09 | covered; OS handle binding/invariant 3 updated |
| ADR-10 Hardware/OS backends independent | D-037, AR-15 | D-040/D-041 record layout `Platform/OS`, `Platform/Integrations` and provider/adapter dependency rules |
| ADR-11 Build platform configuration | D-003, D-013, BR-17 | D-043 build configuration dimensions and single build-visible capability validation |
| ADR-12 Platform capability declaration | AR-10, D-037 | D-044 production rules/conformance test tiers + capability descriptor/bitmask/`NOT_SUPPORTED` verification requirement |

D-023 explicit timestamp option remains valid alongside OS Interface Time;
D-037 supersedes the D-024 phrase limiting future RTOS port to platform/manager
implementation detail while retaining bare-metal cooperative superloop baseline.

D-040..D-044 scope allocation (avoid overlap):

- **D-040** — OS Interface contract conventions: `OS_*` prefix, flat
  `os_<module>.h` layout, initial module set, capability header/descriptor
  convention, public/private SDK-header rules, authoritative dependency-matrix
  reference.
- **D-041** — Bare-metal OS backend injected primitive seam: injected Time
  source and Critical Section callbacks, platform provider dependency/build
  isolation, `Platform/OS/BareMetal` context ownership, capability semantics.
- **D-042** — Execution model and initialization lifecycle: Main/Task/ISR
  contexts, context/blocking/reentrancy matrix, cooperative executor/RTOS
  model, deferred ISR/event flows, kernel-init vs scheduler-start lifecycle.
- **D-043** — Build platform configuration and capability validation:
  dimensions and early validation against the single build-visible capability
  source; D-016/AR-17/BR-05/BR-12 alignment.
- **D-044** — Production rules and conformance test tiers: PR-01..PR-12 mapping
  index, Unit/Contract/Platform/Integration tiers, backend support gated on
  contract tests, capability-bit vs ops verification.

## 6. C5 — Canonical docs and migration map

| New canonical document | Content source/scope | Old file handling |
| ---------------------- | -------------------- | ----------------- |
| `Documents/Architecture/01-system-architecture.md` | Purpose/context, five principles, layers/ports, two axes, system/portability matrix, **single authoritative full dependency matrix** (including platform bare-metal primitive provider row and OS backend private-SDK vs public-header rules), composition root, quality gates summary | `Documents/01-architecture.md` becomes redirect stub; authoritative matrix rows from `Documents/02-layer-dependencies.md` move here |
| `Documents/Architecture/02-hardware-abstraction.md` | Hardware HAL contract/anatomy, ops/handle/binding, resource identity/config, capabilities/NULL ops, ISR/callback rules, fakes/contract tests, backend layout, HAL review checklist; links to authoritative matrix in 01 | Content from `Documents/03-hal-design.md`; old becomes redirect stub; no duplicate matrix rows |
| `Documents/Architecture/03-os-abstraction.md` | OS Interface modules, bare-metal/RTOS semantics, capability single-source header/descriptor, injected bare-metal Time + Critical Section primitive seams, public/private SDK-header rules, `Platform/OS`/`Platform/Integrations`, OS contract tests, mechanism vs policy boundary, provider build isolation; links to matrix in 01 | New content; old `Documents/02-layer-dependencies.md` becomes redirect stub |
| `Documents/Architecture/04-execution-model.md` | Main/Task/ISR contexts, blocking/ISR matrix, initialization/lifecycle (kernel init vs scheduler start), cooperative superloop/executor, RTOS task model, deferred ISR/event flow, timebase/timeout, watchdog/reset/update policy boundaries | Runtime/concurrency/lifecycle content from `Documents/01-architecture.md`, `Documents/03-hal-design.md`, D-038/D-039; summary in 01 |
| `Documents/Architecture/05-architectural-decisions.md` | **Single canonical full decision log** (D-001..D-044 entries) + ADR-01..12 crosswalk/index and decision status convention | Content from `Documents/07-decision-log.md`; `07` becomes concise redirect stub; all official links updated to canonical path |

Migration rules:

- Use concise redirect stubs ("Moved to ...") at old paths
  (`Documents/01-architecture.md`, `02-layer-dependencies.md`,
  `03-hal-design.md`, `07-decision-log.md`) pointing to canonical files: no
  duplicate content, no broken links from old plans, no change-log narrative.
- Update official references in `README.md`, `AGENTS.md`, `Documents/README.md`,
  `Documents/04-build-system.md`, `05-repository-layout.md`,
  `06-development-workflow.md`, `08-roadmap.md`, `09-project-creation-guide.md`,
  `10-vendor-low-level-setup.md`, `rules/`, `standards/`, `plans/README.md`,
  and `rules/README.md` to canonical paths/crosswalk; no authoritative matrix
  or decision content remains duplicated elsewhere.
- Keep `Documents/04-build-system.md`, `05-repository-layout.md`,
  `06-development-workflow.md`, `08-roadmap.md`, `09-...`, `10-...` as separate
  official docs; update cross-links and target layout section.
- Update `README.md` layout tree (planned `Framework/Inc/os/`, `Platform/OS/`,
  `Platform/Integrations/`, `Tests/Contract/`) without creating empty dirs.
- Update OS naming/tooling in P1/P2: D-006/CR-16 prefix lists, naming standard
  tables, type ownership/header tables, exported ops naming, and
  `Tools/standards/check_c_naming.py` allowlist + self-tests for `OS_*`.

Authoritative dependency matrix provider/adapter rows (single matrix in 01):

| Role | Allowed includes | Forbidden includes |
| ---- | ---------------- | ------------------ |
| Generic `Platform/OS/BareMetal` | OS Interface, Common, its own `os_[time|critical]_baremetal.h` injected contract headers | Hardware HAL Interface, MCU drivers/registers, RTOS/SDK headers, Device/Manager/Application |
| Platform bare-metal primitive provider | platform driver/clock headers, its own platform header, the approved injected source contract header(s), Common types | Device/Manager/Application, Framework OS public contracts beyond approved injected contract types |
| `Platform/OS/[FreeRTOS|TizenRT]` public headers | OS Interface, Common, own non-SDK private declarations | RTOS/SDK headers/types; Device/Manager/Application |
| `Platform/OS/[FreeRTOS|TizenRT]` private `.c` | OS Interface, Common, own private headers, required RTOS/SDK headers | Device/Manager/Application |
| `Platform/Integrations/<SDK>` | hardware platform/provider headers, RTOS/SDK headers, OS Interface/Common as needed for isolated glue | Framework/Device/Manager/Application policy logic |

## 7. Production rules PR-01..PR-12 and test strategy

Recommended new `rules/production-rules.md` (stable PR IDs, index/mapping to
existing rules with only missing normative requirements added; add it to
`rules/README.md`; no renumbering CR/AR/BR/DR):

| PR | Requirement | Existing coverage / new rule focus |
| -- | ----------- | ---------------------------------- |
| PR-01 | Error handling | CR-05/CR-19, error-handling standard; require public API error contract |
| PR-02 | Thread safety | CR-07/CR-08; require per-API thread-safety guarantee documented |
| PR-03 | ISR safety | CR-07, D-027; require context classification (Main/Task/ISR) and ISR-safe distinction |
| PR-04 | Resource ownership | HAL API standard §6; require explicit buffer/handle/context lifetime ownership |
| PR-05 | Memory | CR-02/D-005; static allocation default; caller-provided storage |
| PR-06 | Initialization | CR-14; require documented initialization lifecycle and failure state |
| PR-07 | Configuration validation | D-016/AR-17/CR-20; require compile-time/build validation and capability checks |
| PR-08 | Logging | CR-13; no direct stdio in framework; diagnostics outside Framework |
| PR-09 | Testing | D-009/D-030/D-035; require Unit + Contract + Platform + Integration tiers; backend support gated by contract suite |
| PR-10 | Traceability | AR-16/THIRD_PARTY; require version/source/license provenance and build config traceability |
| PR-11 | Portability | AR-02/AR-03/CR-16; no vendor/RTOS headers/types in Framework |
| PR-12 | Documentation | Doxygen/standards; require public API contract and usage docs |

Test strategy:

- `Tests/Unit/`: framework logic with fake Hardware HAL and fake OS Interface;
  host CMake/CTest, deterministic, no sleeps/target headers.
- `Tests/Contract/`: shared conformance tests per port module (HAL and OS);
  verify handle/ops/status/capability/NOT_SUPPORTED/timeout/ownership/ISR
  conventions against fakes and each backend. A backend is marked supported
  only after passing its contract suite.
- `Tests/Platform/`: existing host-compiled STM32 driver/backend tests remain.
- `Tests/Integration/`: target board/OS environment tests for timing, interrupts,
  resource contention, reset/recovery/HIL.
- Tests/Contract is a documentation target now; executable tests arrive with
  each implementation task.

## 8. Build platform configuration and capability validation

Document (no code change in M4-D) the target configuration dimensions:

```text
PRODUCT, TARGET_MCU, TARGET_BOARD, EXECUTION_ENV, TOOLCHAIN, FRAMEWORK_MODULES
```

- Build configuration selects implementation/backends and validates supported
  combinations/capability masks early (configure/build failure, not runtime
  surprise). Example: a TizenRT target must match an approved OD-13 board/port;
  ESP32-S3 TizenRT is rejected unless explicitly validated.
- Validation consumes the **single build-visible capability header/mask** from
  A3 (same source as the runtime `OS_Capabilities_t` descriptor) against the
  product's required capability set; no hand-maintained duplicate build
  capability list. Product model configuration remains D-016/AR-17;
  `FRAMEWORK_MODULES`/required capability choices use explicit named config,
  not incidental compiler macros (BR-05/BR-12).
- Current `EF_PROJECT`/model headers remain product configuration; build
  target/config work belongs M4-C/M4-D follow-up build task; no immediate
  CMake/IDE changes here.
- No `#ifdef STM32`/`#ifdef FREERTOS` in framework logic; compile-time
  compatibility macros belong to platform/build targets only.

## 9. Approval checklist before P1 docs

- [ ] Approve A1–A3: `OS_*` prefix, flat `os_<module>.h` layout, minimal module
  set, single build-visible capability header → runtime descriptor, and
  tooling/naming updates (D-006/CR-16/naming/check_c_naming.py).
- [ ] Approve A4/C2/F2: option (b) injected time-source and Critical Section
  primitive seams for generic `Platform/OS/BareMetal`, platform TIM5/provider
  row, no public `HAL_Timebase` requirement.
- [ ] Approve A5/A6/C3: Device-layer watchdog/reset-cause path for Manager and
  OS mechanism vs Manager policy boundary.
- [ ] Approve A7/C4/F1: canonical full decision log in
  `05-architectural-decisions.md` with `07` redirect stub; D-040..D-044 scope
  allocation; ADR-01..12 crosswalk/status convention.
- [ ] Approve A8/C5/F4: five canonical docs, single authoritative dependency
  matrix in 01 with provider/adapter rows, concise redirect stubs, full link
  migration including plans/README and rules/README.
- [ ] Approve A9/A10/F3: `rules/production-rules.md` mapping added to
  rules/README, four test tiers, build configuration/capability validation
  single-source contract.
- [ ] Confirm M4-D branch base once `feature/platform-timebase` is merged into
  `master`; update official docs in P1/P2 only.
