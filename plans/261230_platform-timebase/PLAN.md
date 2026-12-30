# M5-A Platform Timebase Foundation Task Plan

- **Plan ID:** `261230_platform-timebase`
- **Task:** Deliver the M5-A platform monotonic timebase contract, STM32F446RE backend, fake, and tests, and align the stable roadmap and architecture for cooperative runtime services, execution-environment portability, and update/recovery hardening.
- **Status:** Active — P0 roadmap/architecture alignment in review; implementation pending maintainer approval
- **Owner:** maintainer
- **Task branch:** `feature/platform-timebase` (from `master` `0d85740`)
- **Stable trunk:** `master` (SHA-256 object format; baseline commit `0d85740`)
- **Started:** 2026-12-30
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

Provide the platform monotonic timebase foundation required before HAL contracts
that use `timeout_ms` are introduced (D-028), and record the roadmap and
architecture direction needed by later runtime, portability, and update work.

Success means:

- The stable roadmap and architecture documents describe the two independent
  portability axes (hardware platform and execution environment), the
  cooperative runtime services added to M7, the M5-A timebase prerequisite, the
  M9 execution-environment/TizenRT scope, and the M10 update/recovery
  requirements; the corresponding decisions and open decisions are recorded.
- A portable HAL timebase contract (proposed `Framework/Inc/hal/hal_timebase.h`)
  provides an explicit monotonic millisecond (or approved unit) time query with
  the standard ops-table/handle/dispatch anatomy, documented units, wrap and
  deadline semantics, task/ISR access rules, and explicit parameter/status
  behavior.
- The STM32F446RE platform backend implements the contract with a documented,
  reserved timer resource and no conflict with the SysTick startup/integration
  test helpers; a host fake and deterministic host tests verify the contract
  and backend-local pure logic.
- Existing GPIO/baseline behavior, maintained CubeIDE/Keil builds, host tests,
  static checks, and firmware checksum evidence remain valid; final checksums
  are recorded for the changed source set.
- Review and audit evidence is complete, and the task plan is removed in a
  separate cleanup commit before merge.

## 2. Scope and non-goals

In scope:

- Stable roadmap/architecture alignment for:
  - hardware platform versus execution environment (D-037);
  - M5-A platform timebase and M5-B/C/D communication modules (D-038);
  - M7-A cooperative runtime services and M7-B managers (D-038);
  - M9-A second MCU port, M9-B execution-environment/OS abstraction, and
    M9-C TizenRT compatibility evaluation (D-037, OD-13);
  - M10 update/recovery hardening requirements and OD-14.
- Portable HAL timebase contract, host fake, host unit tests, and STM32F446RE
  HAL backend.
- Timebase resource ownership, timer/clock calculation, ISR/task contract,
  wrap/deadline semantics, and host/target verification.
- Required source-list/build-wrapper updates, documentation, decision-log
  entries, BR-19 baseline/final build evidence, host tests, static checks, and
  checksum trailers.

Explicitly deferred / out of scope:

- USART, SPI, and I2C HAL interfaces and backends (M5-B/C/D).
- Event queue, cooperative scheduler, periodic timer jobs, deferred ISR
  dispatch, watchdog supervision/reset policy, and manager services (M7-A/B).
- Bootloader, foreground/background OTA, checkpoint/resume, bank swap, or
  multi-target update implementation (M10 and OD-14).
- OS abstraction contracts, RTOS/SDK adapters, ESP-IDF/FreeRTOS work, and any
  TizenRT port (M9-A/B/C and OD-13).
- Logging, shell, dynamic allocation, release-profile/LTO work, and CMake STM32
  cross targets (M4-B/M4-C).
- Copying product-specific reference constants, fixed 100-slot schedules,
  project state machines, or vendor SDK calls into the framework.

## 3. Inputs and prerequisites

- Governing documents:
  - [Documents/08-roadmap.md](../../Documents/08-roadmap.md) (updated M5-A,
    M5, M6, M7, M9, M10, OD-13, OD-14).
  - [Documents/01-architecture.md](../../Documents/01-architecture.md),
    [Documents/02-layer-dependencies.md](../../Documents/02-layer-dependencies.md),
    [Documents/03-hal-design.md](../../Documents/03-hal-design.md),
    [Documents/05-repository-layout.md](../../Documents/05-repository-layout.md).
  - [standards/hal-api-standard.md](../../standards/hal-api-standard.md),
    [rules/architecture-rules.md](../../rules/architecture-rules.md),
    [rules/coding-rules.md](../../rules/coding-rules.md),
    [rules/build-rules.md](../../rules/build-rules.md),
    [standards/c-coding-standard.md](../../standards/c-coding-standard.md).
  - Decision log: D-016, D-018, D-019, D-023, D-024, D-025, D-028, D-030,
    D-035, D-037, D-038.
- Research inputs:
  - Cooperative runtime reference patterns: single main loop with bounded event
    queue, ISR-produced deferred events, run-to-completion periodic timer jobs
    with time-sliced work, two-flag watchdog refresh gated on main-loop and tick
    liveness, software stall deadline with explicit reset, and update state
    machines with integrity verification, persistent checkpoint/resume, and
    fail-safe activation. These patterns are generalized into M7-A/M10 scope;
    exact APIs and constants require their own task plans.
  - OS/environment portability reference: separate MCU/SoC platform from
    execution environment; keep OS abstraction contracts separate from hardware
    HAL; add OS abstraction only for a concrete second execution environment;
    treat TizenRT as an execution environment/platform SDK, not an ESP32 HAL
    backend. Upstream TizenRT support was verified on 2026-12-30: the Samsung
    TizenRT repository lists ESP32-DevKitC, ESP-WROVER-KIT, STM32F407-DISC1,
    STM32F429I-DISCO, STM32L4R9AI-DISCO, ARTIK, i.MX RT, and QEMU targets; no
    official ESP32-S3 target was listed, so ESP32-S3 support must not be
    assumed.
- Existing implementation inputs:
  - `Framework/Inc/hal/hal_gpio.h` and Common headers for contract/style
    patterns; `Framework/Inc/common/common_status.h`.
  - STM32F446RE TIM driver, RCC/clock HAL, BSP clock configuration, startup
    and integration-test SysTick helpers, `Tests/Integration/NUCLEO_F446RE/`
    test selection procedure, and `Tools/build/select_active_source.py`.
  - Host CMake/CTest structure under `Tests/Unit/CMakeLists.txt` and
    `Tests/Platform/CMakeLists.txt`, static checkers, and CI workflow.
- Timebase research notes from the current tree (P0 must verify against RM0390
  and record exact section pages in the design decision):
  - BSP clock configuration (D-020): 168 MHz SYSCLK/HCLK, APB1 42 MHz (/4),
    APB2 84 MHz (/2); APB1 timers receive twice PCLK1 (84 MHz) when the APB1
    prescaler is not 1.
  - `SysTick_Init`, `SysTick_DelayMs`, and `SysTick_DelayUs` reconfigure/stop
    SysTick and are used by existing integration tests; D-028 makes them a
    caller-owned delay/startup facility, not a general timebase. A production
    timebase must not silently conflict with them.
  - Candidate timers: TIM6/TIM7 are basic 16-bit timers on APB1 with IRQ
    vectors `TIM6_DAC_IRQHandler` (IRQ 54, shares the vector with DAC
    underrun) and `TIM7_IRQHandler` (IRQ 55), and have no capture/PWM channels;
    1 MHz counter (PSC=83) plus ARR=999 yields a 1 kHz update interrupt.
    TIM2/TIM5 are 32-bit general-purpose timers (D-031) usable as free-running
    microsecond counters or 1 kHz timers (for example PSC=0, ARR=83999) but
    consume capture/PWM resources. P0 selects one, documents reservation and
    clock math, and checks `TIM_Init`/IRQ/startup behavior in the driver.
  - `TIM_Init` enables the timer clock, stops and clears the timer, programs
    PSC/ARR, generates an update event, and leaves the counter disabled; P0
    must confirm startup/enable/interrupt sequencing and re-init behavior.
- Baseline prerequisite (BR-19): the implementation agent MUST build the
  unchanged tree in CubeIDE and Keil and record logs/checksums before editing
  `Framework/`, `Platform/`, or `Projects/`. Historical evidence from the
  merged tree is CubeIDE `3A40.hex`/`9110.elf` and Keil `414E.hex`/`ECF0.axf`
  with `CHECKSUM MATCH (content)`; it is not a substitute for the fresh
  branch baseline.
- Maintainer approvals required before P1/P2 edits: D-037/D-038 and the
  roadmap alignment; the timebase contract shape, units/wrap semantics, timer
  resource ownership, and backend initialization/ownership contract recorded in
  P0.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, research, roadmap/architecture alignment, and timebase decisions | Roadmap/architecture/decision entries reviewed; contract/timer ownership approved; BR-19 baseline recorded | In progress |
| P1 | Portable HAL timebase contract, host fake, and unit tests | Header/fake/tests complete; host CTest and static checks pass | Planned |
| P2 | STM32F446RE backend, timer ownership, and target verification | Backend builds in both maintained IDEs; target monotonic/timeout behavior verified; no resource conflict | Planned |
| P3 | Final verification, docs, review, audit, cleanup, and merge | Full evidence, review/audit PASS, plan cleanup, merge decision recorded | Planned |

### Phase P0 — Task setup, research, and roadmap/architecture alignment

- **Objective:** establish the next phase plan and durable roadmap direction,
  and resolve the timebase contract and timer ownership before implementation.
- **Entry criteria:** `master` clean at `0d85740`; no active plan; M4-A merged
  and verified.
- **Work breakdown:**
  - [x] Read rules, standards, architecture, roadmap, decision log, driver/clock
    sources, and integration-test procedure.
  - [x] Create the task branch and commit this plan first.
  - [x] Update official roadmap/architecture/decision-log/layout/README docs
    with D-037/D-038, OD-13/OD-14, M5-A, M7-A/B, M9-A/B/C, and M10 update/recovery
    scope; run `python Tools/check_docs.py` (62 Markdown files, 292 links,
    0 broken, 0 plan-policy violations).
  - [ ] Obtain maintainer approval for D-037/D-038 and the M5-A scope.
  - [ ] Decide and record the timebase contract details: header/type/function
    names, unit and resolution, monotonic wrap/deadline semantics, behavior of
    `timeout_ms` values `0` and `UINT32_MAX`, return/validation contract, host
    test seam, and whether the first slice exposes `now_ms` only or also a
    deadline helper. Existing HAL convention requires handle-first dispatch,
    context-first ops, `FW_Status_t` returns, and no framework platform headers.
  - [ ] Decide and record timer ownership and initialization: compare the
    STM32F446RE 32-bit TIM2/TIM5 options against basic TIM6/TIM7 and the
    existing SysTick helper ownership (D-028); cite RM0390 clock-tree/register
    math (168 MHz SYSCLK, 42 MHz APB1, 84 MHz APB1 timer clock, timer clock
    derivation), timer resource reservation for the TIM HAL and future runtime
    services, interrupt priority and ISR cost, TIM6_DAC shared-vector impact,
    and behavior before/after initialization.
  - [ ] Run the unchanged CubeIDE and Keil baseline builds; record zero-warning
    status, logs, `Output/checksum-compare.txt`, and checksums before any C or
    platform source edit.
- **Deliverables:** task plan/STAGES and active plan index entry; updated
  official documents and decision entries; timebase design decision; baseline
  record.
- **Evidence/verification:** `git diff --check`; `python Tools/check_docs.py`
  (62 Markdown files, 292 links, 0 broken/plan-policy violations); recorded
  baseline build logs/checksums; maintainer approval note in this plan.
- **Exit criteria:** roadmap/architecture changes are consistent and link-clean;
  timebase contract and timer ownership are approved; baseline is recorded; no
  production code has been edited before approval.
- **Status:** In progress.

### Phase P1 — HAL timebase contract, host fake, and unit tests

- **Objective:** implement the approved portable timebase contract and test
  seam without touching platform registers.
- **Entry criteria:** P0 exit criteria met; contract/timer decisions approved;
  BR-19 baseline complete.
- **Work breakdown:**
  - [ ] Add the approved contract under `Framework/Inc/hal/` (proposed
    `hal_timebase.h`) using Common types only and the D-025/D-002
    ops-table/handle/dispatch pattern as appropriate; document task/ISR
    context, blocking behavior, units, wrap/deadline semantics, and validation
    outcomes.
  - [ ] Add a host fake timebase under `Tests/Unit/` with deterministic time
    control and injectable failure behavior; no target headers, no sleeps, no
    allocation.
  - [ ] Add unit tests covering invalid handle/ops/output, NULL ops entry,
    status propagation, monotonic progression/wrap behavior, and any approved
    deadline helper; use explicit CMake target/source registration and the
    project warning profile.
  - [ ] Run `cmake --preset host`, `cmake --build --preset host`,
    `ctest --preset host --output-on-failure`, style/naming/docs checks, and
    the repository Python test suites.
- **Deliverables:** public timebase header with final contract docs; fake;
  unit tests; CMake updates if needed.
- **Evidence/verification:** command output for host configure/build/CTest and
  static checks; compile-command/include isolation check confirming framework
  targets see no platform headers and platform tests see no project config.
- **Exit criteria:** contract is self-contained and C11-clean; fake and tests
  pass; no production platform code or firmware build files changed yet.
- **Status:** Planned.

### Phase P2 — STM32F446RE backend and target verification

- **Objective:** implement the timebase on the STM32F446RE with explicit
  resource ownership and prove it on the board.
- **Entry criteria:** P1 exit criteria met; timer decision approved; board and
  debug probe available; baseline already recorded.
- **Work breakdown:**
  - [ ] Add the STM32F4 HAL backend under
    `Platform/STM32/STM32F4/STM32F446RE/HAL/` exporting the approved ops table;
    use the platform clock/TIM driver boundaries and document timer
    reservation, initialization preconditions, re-init behavior, and
    task/ISR access rules.
  - [ ] Add platform-local host tests for pure conversion/deadline helpers
    where feasible; do not create the production CMake platform target early
    (M4-C remains later).
  - [ ] Add or extend a target integration test under
    `Tests/Integration/NUCLEO_F446RE/` using the approved active-source
    mechanism; verify monotonic progression, wrap-safe timeout/deadline
    behavior, initialization failure paths where safely testable, and
    coexistence with existing clock/GPIO/SysTick test behavior.
  - [ ] Update maintained CubeIDE/Keil source lists only as required; run
    clean two-run builds per maintained toolchain and capture logs,
    `CHECKSUM MATCH (content)`, and checksum trailers per D-015/BR-18 if code
    or maintained build configuration changed.
  - [ ] Record hardware evidence: board revision, build/load method, observed
    timebase behavior/timing tolerance, and any resource/interrupt assumptions.
- **Deliverables:** STM32F446RE backend source/header, platform tests/target
  verification source, updated platform README/design notes, build evidence.
- **Evidence/verification:** host CTest; CubeIDE and Keil clean builds with
  zero new warnings; target observation log; checksum comparisons; no vendor
  file edits.
- **Exit criteria:** backend compiles and links in both maintained STM32
  environments; timebase behavior is observed on NUCLEO-F446RE; timer resource
  ownership is documented and does not conflict with existing SysTick/test or
  GPIO behavior; checksum evidence recorded.
- **Status:** Planned.

### Phase P3 — Verification, review, audit, cleanup, and merge

- **Objective:** complete the task loop and close the plan cleanly.
- **Entry criteria:** P1 and P2 complete with evidence.
- **Work breakdown:**
  - [ ] Run final full verification: repository Python tests, host
    configure/build/CTest, style/naming/docs checks, `git diff --check`,
    maintained CubeIDE/Keil two-run checksum gate, and CI status recorded
    honestly if pushed.
  - [ ] Update affected official docs (HAL design, platform README, roadmap
    only if durable scope changed) and decision log; ensure no official file
    links to this plan.
  - [ ] Perform review (independent reviewer when available; otherwise a
    separately recorded solo self-review) and resolve all blocking findings.
  - [ ] Complete audit record with criterion-to-evidence traceability.
  - [ ] Delete only this plan directory in a separate cleanup commit on the
    task branch; leave the branch intact; merge with `--no-ff` only after
    maintainer approval; create tags/pushes only when authorized.
- **Deliverables:** review/audit record, final checks, cleanup commit, merge
  decision.
- **Evidence/verification:** final command outputs, checksum manifests, CI
  result or pending status, audit record.
- **Exit criteria:** audit PASS; plan removed before merge; branch and tags
  handled per maintainer decision.
- **Status:** Planned.

## 5. Stage gates

Every phase follows `Research → Planning → Implement → Review → Audit` from
[../../rules/team-loop.md](../../rules/team-loop.md). Architecture/HAL/CI-level
changes require maintainer approval before implementation. P0's roadmap and
architecture changes are reviewed before P1/P2 code edits; a finding returns
the task to P0 planning rather than being worked around in code.

| Gate         | Required output                                              | Evidence                                      |
| ------------ | ------------------------------------------------------------ | --------------------------------------------- |
| Task start   | Branch created; detailed plan committed first                | Plan commit on `feature/platform-timebase`    |
| Research     | Rules, code, references, and baseline constraints recorded   | Sections 3 and P0                             |
| Planning     | Contract/timer decisions and roadmap changes approved        | Approval note and decision-log entries        |
| Implement    | Contract, fake, tests, backend, target evidence complete     | Diff, test/build/target logs                  |
| Review       | Findings resolved/deferred; independent or labeled solo pass | Review record in this plan                    |
| Audit        | Acceptance criteria traced to evidence                       | Audit record in this plan                     |
| Plan cleanup | Only this plan deleted before merge                          | Separate cleanup commit on task branch        |
| Merge        | Maintainer-approved `--no-ff` merge; branch left intact      | Merge commit; tags/push only if authorized    |

## 6. Deliverables and acceptance criteria

Deliverables:

- Roadmap/architecture/decision-log/README/layout updates recording D-037,
  D-038, OD-13, OD-14 and the M5-A/M5-B..D/M7-A..B/M9-A..C/M10 scope.
- Approved portable timebase contract, STM32F446RE backend, host fake, unit
  tests, and target verification evidence.
- Updated documentation, decision record for the concrete timebase contract,
  review/audit records, and a clean task branch ready for merge decision.

Acceptance criteria:

1. Official roadmap/architecture docs are internally consistent, link-clean,
   and reviewed; D-037/D-038 and open decisions OD-13/OD-14 are recorded.
2. The timebase contract uses the standard HAL anatomy and Common types only;
   it has explicit units, wrap/deadline semantics, task/ISR and blocking
   contracts, validation/status behavior, and host tests/fake.
3. STM32F446RE backend implements the approved contract with a documented
   reserved timer resource; clock/resource calculations are cited; no
   framework platform/vendor include leak.
4. Host tests/static checks pass; target verification on NUCLEO-F446RE proves
   monotonic behavior and approved timeout/deadline semantics.
5. Maintained CubeIDE and Keil clean builds have 0 errors/0 warnings, equal
   two-run checksums (`CHECKSUM MATCH (content)`), and accurate D-015/BR-18
   checksum trailers if code/build configuration changed.
6. Existing GPIO/baseline host tests and target behavior do not regress; no
   vendor files touched; no dynamic allocation or hidden mutable globals added.
7. Review and audit PASS; only this plan is deleted before merge; no tag,
   push, force-push, or branch deletion occurs without maintainer authorization.

What must not happen:

- Implementing M5-B/C/D communication HALs, M7 runtime services/watchdog, M10
  OTA/bootloader, or M9 OS abstraction/TizenRT in this task.
- Adding RTOS/SDK/vendor headers, platform calls, or hardware types to
  `Framework/`; hiding configuration or timer state in backend globals.
- Changing the SysTick helper contract, clock baseline, or existing GPIO
  behavior to make the new timebase easier to implement.
- Copying reference-project constants/schedules/state machines or adding
  unused abstractions.
- Adding CI-only switches, weakening warning profiles, committing build output,
  modifying vendor files, or entering the plan into `master`.

## 7. Evidence plan

- Documentation: `python Tools/check_docs.py`; `git diff --check`; manual link
  and plan-policy review.
- Host build/tests: `cmake --preset host`,
  `cmake --build --preset host`,
  `ctest --preset host --output-on-failure`, plus `python
  Tools/run_host_tests.py` compatibility check; target/host compile-command
  scope inspection for framework/platform separation.
- Static/tooling: `python Tools/standards/check_c_style.py`, `python
  Tools/standards/check_c_naming.py`, `python -m unittest discover -s
  Tools/standards -p "test_*.py"`, `python -m unittest discover -s Tools/build
  -p "test_*.py"`, and `python Tools/logic_sr/test_logic_sr.py`.
- Firmware: run `Tools/build/build_project.py --product NUCLEO_F446RE --runs 2
  --require-clean` (or documented `Build_STM32F446RE.bat`/`build_project.bat`
  equivalent) for CubeIDE and Keil; capture logs, zero warnings, `CHECKSUM
  MATCH (content)`, `Output/checksum-compare.txt`, and checksum values. Never
  fabricate a checksum; if a build cannot run, record the blocker.
- Hardware: NUCLEO-F446RE board revision, load/debug procedure, observation
  method and measured behavior for monotonic tick/timeout checks; record
  whether SysTick/GPIO/existing tests remain functional.
- CI: record actual GitHub Actions result only after push; otherwise record
  pending/not run. No CI-only flags.

## 8. Risks, rollback, and dependencies

- **Architecture approval risk:** D-037/D-038, M5-A split, and M9/M10 scope
  changes are roadmap-level decisions; obtain maintainer approval before P1/P2
  edits and update the plan/docs if wording changes.
- **Timer-resource conflict risk:** choosing TIM2/TIM5 or another resource can
  collide with future TIM HAL or RTOS tick; P0 must document ownership,
  initialization, and migration path; reserve it in the platform README and
  design notes.
- **Clock/timer math risk:** 168 MHz SYSCLK with APB1 /4 and timer clock
  derivation must be cited against RM0390; wrong prescaler/period math causes
  silently wrong time; host-test pure math and measure on target.
- **Interrupt/tick overhead risk:** a 1 ms interrupt or critical-section read
  affects latency and ISR-safe APIs; P0 must choose free-running counter versus
  interrupt tick and document priority/overhead; do not reintroduce SysTick
  helper conflicts.
- **Wrap/timeout semantics risk:** timer/ms counters wrap; define wrap-safe
  deadline behavior and `0`/`UINT32_MAX` semantics explicitly; cover boundary
  cases in host tests.
- **Hardware availability risk:** board/probe may be unavailable; stop at P2
  blocker and record it rather than fabricating target evidence.
- **Scope-creep risk:** runtime scheduler/watchdog, communication HAL, OTA, and
  OS abstraction are reference directions only; they belong to M5-B..D, M7-A,
  M10, and M9 tasks.
- **Rollback:** all new framework/platform files are additive; revert the task
  branch commits (or individual commits) and restore IDE source lists/build
  files; no existing vendor file or architecture layer is changed. Build output
  remains ignored.
- **Dependencies:** `master` `0d85740`; maintainer approval of roadmap/timebase
  decisions; NUCLEO-F446RE hardware and maintained CubeIDE/Keil toolchains;
  host CMake/Ninja/GCC/Python.

## 9. Plan maintenance and lifecycle

- This plan is the first commit of `feature/platform-timebase`; implementation
  commits follow it.
- Status and audit are updated at phase boundaries with concrete evidence.
- Durable roadmap/architecture decisions are promoted to official docs and
  `Documents/07-decision-log.md` before plan cleanup.
- After audit PASS and maintainer approval of merge/formal close, delete only
  this plan directory in a separate cleanup commit on the task branch; never
  delete another task's plan or the branch. Tags, pushes, and history changes
  require explicit authorization.

## 10. Audit record

- Date: 2026-12-30
- Auditor: pending
- Review type: pending
- Rule/test evidence: pending
- Repository verification evidence: pending
- Commit/tag state: plan commit follows; implementation/cleanup/merge pending
- Result: **PENDING**
