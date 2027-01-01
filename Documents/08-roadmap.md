# 08 — Roadmap

- **Status:** Accepted baseline
- **Scope:** Long-term milestone sequence from repository bootstrap to multi-MCU support
- **Related:** [Architecture/01-system-architecture.md](Architecture/01-system-architecture.md),
  [04-build-system.md](04-build-system.md),
  [Architecture/05-architectural-decisions.md](Architecture/05-architectural-decisions.md),
  [../rules/plan-rules.md](../rules/plan-rules.md)

## 1. Purpose

This document is the stable roadmap for EmbeddedFramework. It defines the
milestone sequence, each milestone's goal, dependencies, and exit criteria.

It is **not** a task plan:

- A task plan is created under `plans/` when the task starts, records execution
  detail and evidence, and is deleted in a cleanup commit on the task branch
  before merge, or at formal close.
- This roadmap is retained. It must remain valid when any task plan is deleted.
- Current execution status belongs in the active task plan, not in this file.

A milestone is usually delivered by one or more tasks. Each task gets its own
branch and detailed phase-based task plan at task start. The plan is the first
commit; it is deleted in a cleanup commit on the task branch before merge, or
at formal close.

## 2. Milestone summary

| ID  | Outcome                                                       | Depends on        |
| --- | ------------------------------------------------------------- | ----------------- |
| M0  | Repository bootstrap and audit                                | —                 |
| M1  | STM32F446RE driver intake and baseline                        | M0 audit pass     |
| M2  | Common foundation and RCC clock baseline                      | M1                |
| M3  | GPIO vertical slice                                           | M2-A and M2-B     |
| M4  | Host harness, build-transition preparation, and production architecture baseline | M3        |
| M5  | Platform timebase and communication modules (USART, SPI, I2C) | M4-A, M4-D        |
| M6  | Timing, analog, watchdog, and reset-cause modules             | M5                |
| M7  | Manager layer, including cooperative runtime services         | M3–M6, M4-D       |
| M8  | Application layer and integration tests                       | M7                |
| M9  | Second MCU port and execution-environment portability         | M8, OD-08, OD-13, M4-D |
| M10 | CI/CD, checksums, bootloader/OTA, and documentation hardening | M4-C, M8, OD-14   |

Status is tracked in the active task plan. This table defines order and
dependencies only.

### 2.1 Portability axes and execution environments

Portability has two independent axes (D-037):

- **Hardware platform:** MCU/SoC family and device, register-level drivers,
  framework HAL backends, startup/system/linker, and board BSP.
- **Execution environment:** bare-metal superloop, vendor SDK/RTOS combination
  (for example ESP-IDF/FreeRTOS), TizenRT, or another RTOS/environment selected
  by the project.

`Framework/` code is independent of both axes and never includes RTOS, SDK, or
vendor execution-environment headers. Framework defines two independent port
families: Hardware HAL Interface (peripheral hardware) and OS Interface
(execution services: Task/Executor, Time, Sync, Event, Queue, Timer, Critical
Section, capability). OS Interface is not layered between Device and HAL;
Application/Manager/Device may depend on it as approved by the architecture
baseline. An execution environment is not an MCU HAL backend: TizenRT,
ESP-IDF, or a future RTOS is integrated outside `Framework/` under
`Platform/OS/<Environment>/` and selected at composition. Bare-metal is an
official OS backend with explicit semantics and capability declarations; its
cooperative superloop remains the baseline (D-024). OS Interface contracts are
introduced only for concrete consumers, abstract behavior rather than vendor
APIs, and are formalized by the separate architecture baseline milestone before
OS Interface/M7/M9 implementation. Manager runtime services (M7-A) own
coordination and policy; generic mechanisms come from OS Interface, not a
duplicate Manager implementation.

## 3. M0 — Repository bootstrap and audit

**Goal:** establish the repository structure, architecture baseline, rules,
standards, build scaffolding, and Git hygiene before driver code arrives.

**Scope:**

- Layer/platform/BSP/project/test directory skeleton.
- Architecture and dependency documents.
- Mandatory rules and standards, including the team loop and plan lifecycle.
- CMake scaffolding and toolchain definitions.
- Editor/Git configuration and documentation link hygiene.

**Exit criteria:**

1. Repository tree matches the documented target layout.
2. Rules and standards are internally consistent.
3. Relative Markdown links, code fences, and whitespace checks pass.
4. No build output, binary, secret, or IDE-local file is introduced.
5. The branch/trunk decision is recorded.
6. Commit evidence is recorded when commits are authorized; otherwise the clean
   diff and pending-commit state are recorded.
7. M0 audit passes.

M0 implementation may be complete while the audit is still pending. **M1 must
not start until the M0 audit passes.** Before that gate, only research or
inventory preparation explicitly authorized by the maintainer is allowed; do
not import or refactor driver code.

## 4. M1 — STM32F446RE driver intake and baseline

**Goal:** import the existing CubeIDE driver code without rewriting behavior,
prove the baseline builds and runs on NUCLEO-F446RE, and freeze a known point
before refactoring.

**Scope:**

- Receive the driver source set, startup, linker scripts, runtime, and examples.
- Inventory every module: files, public API, dependencies, polling/IRQ/DMA
  mode, custom changes, known issues, and exercising example.
- Move drivers, device header, startup, linker, and system files into
  `Platform/STM32/STM32F4/STM32F446RE/`, with GCC startup/linker under their
  compiler subdirectories; move GCC/Newlib runtime to
  `Platform/Common/Runtime/GCC/Newlib/`. Keep behavior unchanged.
- Make the CubeIDE project reference the shared source tree, not a copy.
- Add the Keil project and toolchain-specific startup/scatter/retarget.
- Add a dedicated baseline integration test under
  `Tests/Integration/NUCLEO_F446RE/`.
- Build, flash, and exercise the test and examples in both IDEs.
- Tag `driver-baseline` on the merge commit with checksum evidence after
  maintainer authorization.

**Task branch:** `refactor/driver-intake`.

**Exit criteria:**

1. Inventory, migration research, and baseline record are complete.
2. Moves are behavior-preserving and reviewable with file diffs, content
   comparison, and build evidence.
3. CubeIDE builds the shared tree; no duplicate source.
4. Keil builds the shared C sources; no duplicate source.
5. The baseline test and examples flash and behave as before in both IDEs.
6. Commit changes are grouped logically. Commits and tags are created only when
   the maintainer authorizes them; otherwise the commit plan and pending state
   are recorded.
7. `driver-baseline` is an annotated tag on the merge commit, with checksum
   evidence, created only after authorization and a passed audit.
8. No framework file includes a platform or vendor header.
9. Audit passes.

## 5. M2 — Common foundation and RCC baseline

M2 has two independently auditable substages.

### M2-A — Common

**Goal:** define the framework-wide types and conventions before HAL APIs.

**Scope:** `common_status.h`, `common_types.h`, `common_compiler.h`,
`common_assert.h`, and the configuration mechanism.

**Exit criteria:**

- OD-02 is resolved and one framework status type exists.
- Common compiles on host and target.
- Host tests pass for status/assert/helper behavior.
- No HAL interface defines a private status enum.
- The status contract is ready for the first HAL slice; HAL integration is
  verified in M3, not M2.

### M2-B — RCC baseline

**Goal:** turn the imported RCC driver into an explicit platform clock API and
establish the clock baseline required by later peripherals.

**Scope:** platform-specific clock initialization for the NUCLEO-F446RE clock
tree, failure reporting, and BSP/project integration.

**Exit criteria:**

- Clock initialization is explicit, documented, and returns a framework
  status.
- PLL lock/timeout behavior is handled; no silent fallback to HSI.
- Failure behavior is defined and documented:
  - which clock the CPU runs on after failure,
  - which peripheral clocks may have been enabled,
  - whether re-initialization/retry is allowed,
  - what safe state the system remains in.
- The board boots at the documented system frequency.
- Clock behavior is verified on target.
- RCC remains platform-specific and does not depend on HAL GPIO or upper
  layers.

M3 depends on both M2-A and M2-B. M2 does not create a GPIO HAL just to satisfy
a status-integration criterion.

## 6. M3 — GPIO vertical slice

**Goal:** validate the full architecture through one peripheral before scaling
to the remaining modules.

**Scope:**

- Finalize `HAL_GPIO_Pin_t` and `HAL_GPIO_Config_t` (OD-01, OD-03) using the
  imported driver, BSP needs, and ESP32-S3 portability constraints.
- GPIO HAL ops: `init`, `configure`, `write`, `read`, `toggle`; inline dispatch
  helpers; STM32F4 backend; fake GPIO implementation.
- `HAL_GPIO_Config_t` with portable mode/pull/speed/output/alternate-function
  fields; configuration is per pin, not hidden in context.
- `Dev_Button_Process(&button, current_time_ms)`: device logic receives time;
  it does not call a vendor timer. Host tests inject deterministic time.
- NUCLEO-F446RE BSP, `Dev_LED`, `Dev_Button`, demo application, composition
  root, CubeIDE project, host fake tests, and target verification.

**Exit criteria:**

1. Device code contains no MCU, platform, or BSP include.
2. The same device logic passes host tests through a fake ops table.
3. The target build flashes and runs; LED and button behavior is observed.
4. HAL status behavior matches the standard, including `NOT_SUPPORTED` for
   missing operations.
5. `configure` is implemented in ops, dispatch, backend, and fake.
6. Debounce behavior is deterministic with injected time and does not depend on
   an MCU timer.
7. Pin/configuration decisions are documented.
8. Audit passes.

## 7. M4 — Host test harness and build-transition preparation

**Goal:** add a repeatable CMake host build for unit tests while STM32
development continues in CubeIDE, and prepare the later Keil transition. M4 is
**not** a three-way build parity milestone.

**M4-A — Host build and unit tests:**

- CMake host build for framework code and fake HAL.
- Host presets, CTest, warning profiles.
- CubeIDE remains the STM32 build/flash/debug environment.
- CMake target model includes `framework_headers`; STM32 CMake targets may be
  scaffolded but are not required to be complete.
- CI runs host tests and static checks.
- Prepare the `Projects/NUCLEO_F446RE/Keil/` structure and document the
  transition; a complete Keil project is not required.

**M4-B — Keil environment (later):**

- M1 adds a Keil verification project for the imported baseline.
- M4-B turns Keil into the maintained STM32 development environment.
- Verify build, flash, and debug behavior on NUCLEO-F446RE.
- Add Keil build verification to CI or the documented release procedure.
- Keil becomes a maintained environment only after this verification.

**M4-C — CMake STM32 target (later):**

- Complete the CMake STM32 cross-build using GCC Arm (and later ARMClang where
  justified).
- No parity is required before this stage.
- Once maintained, divergence between maintained environments is a defect.

**M4-D — Production architecture baseline (documentation/decision gate):**

- Formalize the production Portable Embedded Software Platform baseline before
  OS Interface/M7-A/M9-B implementation: five principles (hardware
  independence, OS independence, explicit composition, capability-driven
  behavior, production contracts), two independent ports (Hardware HAL and OS
  Interface), bare-metal as an official OS backend, target repository layout,
  capability declaration, and Manager/Device/Application composition seams.
- Produce the canonical `Documents/Architecture/` set:
  `01-system-architecture.md`, `02-hardware-abstraction.md`,
  `03-os-abstraction.md`, `04-execution-model.md`, and
  `05-architectural-decisions.md`; migrate/redirect the existing architecture
  and decision documents with no duplicate source of truth.
- Resolve the legal bare-metal OS Time vs hardware timebase composition seam,
  Manager access to watchdog/reset-cause through Device API/Common contract or
  approved injected service (no HAL Interface/backend/driver includes), OS
  handle binding/composition flow, D-024/D-023 decision crosswalk, OS Interface
  prefix/module/capability representation, OS backend public vs private SDK
  header rules, and `Platform/Integrations/<SDK>/` layout.
- Record the 12-ADR/decision crosswalk, map production requirements PR-01..PR-12
  to mandatory rules, define Unit/Contract/Platform/Integration
  conformance-test strategy (`Tests/Contract/` target), and define build
  configuration/capability validation requirements.

**Exit criteria for M4-D:**

- The five Architecture documents are linked, reviewed, and free of duplicate or
  contradictory official statements; `Tools/check_docs.py` passes.
- Dependency matrix, layout, type ownership, OS handle invariants, composition
  flow, and production/test rules are updated and consistent with D-037/D-038/
  D-039.
- All architecture-baseline gating findings from independent review are closed
  or explicitly deferred to an owned later milestone; M5-A P1, M7-A, and M9-B
  may enter implementation only after this gate passes.

**Exit criteria for M4-A:**

- Host tests run from a clean checkout via CTest.
- CubeIDE still builds and flashes the STM32 firmware.
- Framework targets cannot see platform include directories.
- No requirement for CubeIDE/Keil/CMake parity in this stage.
- The Keil transition structure and CMake STM32 target plan are documented.

## 8. M5 — Platform timebase and communication modules

M5 has four ordered sub-stages.

### M5-A — Platform timebase and OS-interface time foundation

**Goal:** deliver the platform hardware timebase backend and its integration
behind the OS Interface Time contract/bare-metal OS backend before HAL
contracts that use `timeout_ms` are added (D-028, D-037, D-039); upper layers
use OS Interface Time rather than a hardware timebase handle.

**Scope:**

- Platform hardware timebase backend (STM32F446RE TIM5 free-running design) and
  the OS Interface Time contract/timeout convention integration with explicit
  units, modulo-2^32 wrap/deadline semantics, task/ISR access rules, and
  validation/status behavior. Public OS Interface Time contract naming,
  prefix, and location are finalized by the architecture baseline before P1.
- Host fake/tests behind the public time contract; reserved timer resource
  ownership and initialization contract; documented coexistence with SysTick
  startup/integration-test helpers and future TIM HAL.
- Target verification on NUCLEO-F446RE; no RTOS dependency and no dynamic
  allocation.
- Staging note (maintainer accepted 2027-01-01): M5-A delivers OS Time and its
  shared contract suite (`Tests/Contract/os_time/`); the D-040/D-041 OS
  capability leaf/descriptor composition and capability-bit-versus-ops contract
  verification are deferred to the subsequent OS Interface mechanisms work in
  M7-A, validated in M9-B. M5-A does not claim full D-041/PR-09 capability
  conformance until those land.

**Exit criteria:**

- Public time contract, fake, host tests, hardware backend, and target
  verification pass; the hardware timebase is not exposed directly to
  Application/Manager/Device.
- `timeout_ms` semantics required by the HAL standard are supported by the OS
  Interface/Common time contract.
- Timer resource ownership and wrap/deadline behavior are documented and do not
  conflict with existing clock, SysTick, GPIO, or future TIM ownership.

### M5-B/C/D — Communication modules

**Order:** M5-B USART → M5-C SPI → M5-D I2C.

**Scope per module:** existing driver review, HAL contract, STM32F4 backend, BSP
update, target verification, host tests for protocol/device logic, docs, audit.

**Exit criteria:** M5-A criteria and each communication module meets the
per-module definition of done in this roadmap's quality gates, including
error-path behavior and `timeout_ms` semantics through the OS Interface/Common
time convention.

## 9. M6 — Timing, analog, watchdog, and reset-cause modules

**Order:** TIM → DMA → ADC → CRC/PWR → watchdog/reset-cause.

**Scope:** timebase/PWM/input capture, DMA resource ownership, ADC acquisition,
the remaining peripheral drivers, and the watchdog and reset-cause contracts
and backends needed by M7-A supervision and M10 update paths; TIM HAL resource
allocation preserves the timer reserved for the M5-A platform timebase or
records an approved ownership decision.

**Exit criteria:** each module meets the quality gates; DMA contract exposes
only consumer needs; CRC image checksums are not confused with hardware CRC;
watchdog and reset-cause contracts provide explicit status/`NOT_SUPPORTED`
behavior where hardware lacks a feature; the M5-A timebase resource contract
remains intact.

## 10. M7 — Manager layer

**Goal:** add device-agnostic, platform-blind coordination and runtime policy
above Device, using OS Interface primitives rather than duplicating them.

**M7-A — Runtime coordination services:**

- System lifecycle/safe-state coordination, deferred-work/sequence policy, and
  periodic-job orchestration policy built on OS Interface queues, timers,
  events, and critical sections; deterministic behavior without preemption
  assumptions or RTOS vendor calls.
- Watchdog supervision policy built on the M6 watchdog and reset-cause
  contracts exposed through a Device API or Common contract (or an approved
  narrow injected service); Manager never includes HAL Interface/backends or
  MCU drivers. Hardware refresh is gated on main-loop and tick liveness where
  supported; software stall deadline and explicit safe-state/reset path; no
  silent reset loops; explicit degraded behavior where the target reports
  `NOT_SUPPORTED`.
- Host tests with fake OS Interface primitives and fake devices covering
  overflow, ordering, static capacity, timeout/wrap boundaries, and fault
  paths.
- The M7-A task plan must record its concrete time/sync seam after the
  architecture baseline approves Manager use of OS Interface contracts (or a
  narrow dependency decision); Manager code never includes platform
  drivers/registers or RTOS/SDK headers.
- Reference patterns are generalized into explicit policy contracts; generic
  event queue/scheduler mechanisms belong to OS Interface backends, and fixed
  slot counts, product state machines, and vendor calls from reference
  projects are not copied.

**M7-B — System, communication, and device managers:**

- System manager, communication manager, and device manager; static resource
  limits; host tests with fake devices.

**Exit criteria:** manager APIs are device-agnostic and platform-blind;
runtime services are deterministic, statically allocated, and host-tested;
watchdog supervision consumes an owned M6 contract; generic execution
mechanisms come from approved OS Interface contracts rather than duplicate
Manager code; the time/sync seam is recorded and approved before
implementation; initialization failures propagate; registration cannot
silently exceed static capacity; task/ISR context and blocking behavior are
explicit; host tests pass.

## 11. M8 — Application layer and integration tests

**Goal:** build the first real product behavior and prove the whole stack on
target.

**Scope:** application state machine, error/safe-state policy, initialization
and use of M7 runtime services, integration test programs, composition root
wiring.

**Exit criteria:** no application file includes platform/HAL backend/vendor
headers; target integration scenarios pass; safe-state behavior is tested;
audit passes.

## 12. M9 — Second MCU port and execution-environment portability

M9 validates portability on two axes: a second hardware platform and
non-bare-metal OS backends implementing the OS Interface. TizenRT is an
execution environment, not an MCU HAL backend (D-037).

**M9-A — Second MCU port:**

- Choose ESP32-S3 or STM32G4 (OD-08); implement the required Platform HAL
  backends, BSP, project, and target tests; record every framework change
  forced by the port.
- When ESP32-S3 is selected, ESP-IDF remains its native build environment
  (D-008); its FreeRTOS-based SDK is the first non-bare-metal execution
  environment and framework sources must compile as an ESP-IDF component
  without source changes.

**M9-B — OS-backend portability and conformance:**

- Implement and validate the required non-bare-metal OS Interface backends
  (for example FreeRTOS/ESP-IDF or TizenRT) against the OS Interface contracts
  and shared contract/conformance tests. The OS Interface architecture and
  bare-metal backend are established earlier; M9-B proves additional backends
  and capability semantics.
- Keep OS adapters under `Platform/OS/<Environment>/` separate from hardware
  HAL backends; no RTOS or SDK header may enter `Framework/`. If the selected
  port reveals no framework-visible concurrency requirement, record that
  finding instead of adding unused contracts.
- Contract module scope and prefix are fixed by the architecture baseline
  (D-040); backend support is claimed only after conformance tests pass.

**M9-C — TizenRT compatibility evaluation:**

- Evaluate TizenRT as a separate execution environment/platform SDK using an
  upstream-supported board or emulator (for example ESP32-DevKitC,
  ESP-WROVER-KIT, STM32F407-DISC1, STM32F429I-DISCO, STM32L4R9AI-DISCO) or a
  maintainer-approved port; upstream lists no official ESP32-S3 target, so
  ESP32-S3 support must be verified or approved before it is assumed.
- Record build/porting gaps, framework interface gaps, and board-support
  boundaries; this stage is a compatibility evaluation unless OD-13 accepts a
  product target later.

**Exit criteria:** shared code remains shared, or each interface change is
accepted as architecture feedback; host tests pass unchanged; the porting
report separates hardware-platform, execution-environment, and framework
interface changes; TizenRT evaluation results and the OD-13 decision are
recorded; no unapproved dependency or framework fork exists.

## 13. M10 — CI/CD, checksums, bootloader/OTA, and documentation

**Goal:** make firmware builds verifiable and reproducible. This milestone
assumes a maintained firmware CI build exists (M4-C or later); a host-only CI
cannot satisfy the checksum gates.

**Depends on:** M4-C for firmware artifacts, M8 for stable application behavior.

**Checksum principle (fixed):** two independent clean builds must produce the
same canonical artifact checksum. The algorithm, canonical HEX
representation, and normalization rules are decided by OD-11; SHA-256 is the
working candidate.

**Pipeline scope (once a maintained firmware CI build exists):**

1. Static checks, host tests, firmware cross build.
2. Build pass 1; collect `.hex`, `.elf`, `.map`.
3. Checksum pass 1 with a manifest (commit, board, toolchain).
4. Clean rebuild pass 2; recompute and compare; mismatch fails.
5. Optional ARMClang parity.
6. Bootloader path, when used.
7. Artifact archiving and HIL.

**Bootloader requirements:**

- Build and checksum the bootloader image.
- Build and checksum the application image before merge.
- Merge at documented offsets and verify no overlap, correct vector-table
  placement, and size limits.
- Build/checksum the merged image after merge.
- Rebuild and re-merge independently; compare all checksums.
- Retain bootloader, pre-merge app, and merged images plus manifests.
- Boot-verify the merged image.
- Never publish only the merged image without the pre-merge app evidence.

**Update and recovery design requirements:**

- Verify image integrity (CRC/hash) before activation; an unverified or corrupt
  image MUST NOT be swapped in or booted.
- Use an explicit update state machine with persistent checkpoint/resume at a
  documented granularity when background or resumable update is supported;
  power loss must resume safely or fall back without bricking the device.
- Activation is explicit and fail-safe: a verified inactive image may be
  swapped where the target supports it, otherwise use a documented foreground
  bootloader path; failure keeps the previous image bootable.
- A watchdog reset may be used as a deliberate transition only with documented
  reset-cause/status handling; update flows must not depend on uncontrolled
  hangs.
- Multi-target products coordinate per-target manifest/state, timeout, cancel,
  retry, and fallback, and activate the main image last when required by the
  product layout.
- The per-MCU update/activation strategy is recorded under OD-14 before
  implementation; OD-14 assigns ownership of the required flash/NVM
  driver/HAL, integrity/CRC, and reset-cause primitives (M6 supplies
  CRC/PWR and watchdog/reset-cause; flash/NVM ownership is assigned to M6 or a
  pre-M10 task); hardware flash capabilities are not assumed.

**Exit criteria:** checksum mismatch fails CI; bootloader and update artifacts
are complete and verified; update fault-injection checks (corrupt image
rejected, interrupted update resumes or falls back, activation/rollback
observed) pass for the approved target strategy; static analysis, docs,
coverage, architecture checks, and HIL run and archive evidence.

## 14. Per-module quality gates

A module is done only when all applicable items are complete:

1. Existing code reviewed; reference manual and errata checked.
2. MCU-specific API behind the platform boundary; no MCU type leaks.
3. HAL interface designed and reviewed before backend code (where portable).
4. Backend implements required ops or returns `FW_STATUS_NOT_SUPPORTED`.
5. BSP updated.
6. Target verification on NUCLEO-F446RE: build, flash, observable behavior.
7. Host test or fake-backend test where logic is testable without hardware.
8. Docs, rules, commits, and audit evidence complete.
9. CI green once CI exists.

## 15. Open decisions

Open decisions are roadmap-level and remain open until recorded in
[Architecture/05-architectural-decisions.md](Architecture/05-architectural-decisions.md).
They are not execution status and do not belong to a task plan.

| ID    | Decision                                         | Working direction                                       | Needed by |
| ----- | ------------------------------------------------ | -------------------------------------------------------- | --------- |
| OD-07 | License                                          | Decide before external publication                       | M10       |
| OD-08 | Second port: ESP32-S3 vs STM32G4                 | Decide from the next product requirement                 | M9        |
| OD-10 | ARMClang parity in CI                            | GCC required; ARMClang optional, documented gaps         | M4-C      |
| OD-11 | Checksum algorithm and HEX normalization         | SHA-256 working candidate; define canonicalization       | M10       |
| OD-12 | Bootloader merge tool and flash offsets          | `srec_cat` or `Tools/` script; single source of offsets  | M10       |
| OD-13 | TizenRT target environment/board (OS Interface contract conventions in D-040/D-041) | OS Interface is first-class (D-037); evaluate TizenRT on an upstream-supported board/emulator or approved port; no assumed ESP32-S3 support; record contract-gap findings through the decision process | M9-B, M9-C |
| OD-14 | Update/OTA activation strategy per MCU           | Verify-before-activate, fail-safe fallback, checkpoint/resume where supported; choose background dual-image vs foreground bootloader per flash capability; assign flash/NVM, integrity/CRC, reset-cause ownership before M10 exit | M10       |

OD-01 was resolved by D-021, OD-02 by D-018, OD-03 by D-022, OD-04 by D-019
(assertion/panic) and D-023 (M3 timebase/logging scope), and OD-05 by D-024 in
[Architecture/05-architectural-decisions.md](Architecture/05-architectural-decisions.md).
Execution-environment/OS Interface direction is recorded in D-037,
runtime/update direction in D-038, and the platform timebase/timeout/OS-boundary
decision in D-039 in
[Architecture/05-architectural-decisions.md](Architecture/05-architectural-decisions.md).

Trunk: `master` (D-014); the bootstrap branch `Initial` merges into it. STM32
IDE direction: STM32CubeIDE is transitional; Keil µVision is the target
(D-013).

## 16. Status and execution

This roadmap does **not** record live status. Current task, gate status, branch
and trunk state, and next actions are recorded in the active task plan under
`plans/`.

Stable gate rules remain here: M1 depends on the M0 audit, and later milestones
follow the dependency table in section 2. Do not infer completion from a roadmap
entry.

## 17. Roadmap maintenance

- This roadmap is stable and is not deleted when a task plan is deleted.
- A change to milestone scope or order is an official documentation change and
  requires review. Architecture-level changes also update the decision log.
- Do not add task checklists or daily status here. Those belong to the active
  task plan.
- A task plan references this roadmap and the official rules; the roadmap does
  not link to a specific task plan file.
