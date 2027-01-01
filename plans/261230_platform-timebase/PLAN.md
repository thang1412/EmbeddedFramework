# M5-A Platform Timebase Foundation Task Plan

- **Plan ID:** `261230_platform-timebase`
- **Task:** Deliver the M5-A platform monotonic timebase contract, STM32F446RE backend, fake, and tests, and align the stable roadmap and architecture for cooperative runtime services, execution-environment portability, and update/recovery hardening.
- **Status:** Active — P0/P1/P2 complete; P3 audit **PASS** with independent review findings resolved and maintainer decisions accepted on 2027-01-01; plan cleanup and merge pending maintainer authorization
- **Owner:** maintainer
- **Task branch:** `feature/platform-timebase` (from `master` `0d85740`)
- **Stable trunk:** `master` (SHA-256 object format; baseline commit `0d85740`)
- **Started:** 2026-12-30
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Research note:** [RESEARCH.md](RESEARCH.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

Provide the platform monotonic timebase foundation required before HAL contracts
that use `timeout_ms` are introduced (D-028), and record the roadmap and
architecture direction needed by later runtime, portability, and update work.

Success means:

- The stable roadmap and architecture documents describe the two independent
  portability axes (hardware platform and execution environment), the OS
  Interface port with bare-metal as an official backend, the runtime services
  and Manager policy boundary in M7, the M5-A timebase prerequisite, the M9
  OS-backend/TizenRT scope, and the M10 update/recovery requirements; the
  corresponding decisions and open decisions are recorded.
- A portable OS Interface Time contract (location/prefix/module finalized by
  the separate architecture baseline milestone; proposed under
  `Framework/Inc/os/`) provides an explicit monotonic millisecond time query
  with standard ops-table/handle/dispatch anatomy, documented units, wrap and
  deadline semantics, task/ISR access rules, and explicit parameter/status
  behavior. Application/Manager/Device use OS Interface Time, not a hardware
  timebase handle directly.
- The STM32F446RE hardware timebase backend implements the documented reserved
  TIM5 free-running design behind the bare-metal OS backend, with read-back
  clock/TIMPRE validation and an explicit D-028 coexistence rule for SysTick
  startup/integration-test helpers; a host fake/tests verify the public time
  contract and backend-local pure logic.
- Existing GPIO/baseline behavior, maintained CubeIDE/Keil builds, host tests,
  static checks, and firmware checksum evidence remain valid; final checksums
  are recorded for the changed source set.
- Review and audit evidence is complete, and the task plan is removed in a
  separate cleanup commit before merge.

## 2. Scope and non-goals

In scope:

- Stable roadmap/architecture alignment for:
  - hardware platform versus execution environment with OS Interface as a
    first-class port and bare-metal as an official OS backend (D-037);
  - M5-A OS Interface Time/platform hardware timebase backend and finalize
    M5-B/C/D communication modules (D-038, D-039);
  - M6 watchdog/reset-cause foundation and TIM5 resource reservation;
  - OS Interface execution mechanisms (Time, Critical Section, Task/Executor,
    Sync, Event, Queue, Timer, capability) and M7-A Manager policy/coordination
    using them, plus M7-B managers (D-038);
  - M9-A second MCU port, M9-B OS-backend portability/conformance, and M9-C
    TizenRT compatibility evaluation (D-037, OD-13);
  - M10 update/recovery hardening requirements, OD-14 primitive ownership, and
    the accepted D-039 timebase/timeout/OS-boundary/D-028 clarification.
- Public OS Interface Time contract (final header/prefix/layout by architecture
  baseline), host fake, host unit tests, Common timeout helpers, and
  STM32F446RE hardware timebase backend using TIM5 free-running 1 MHz with
  overflow extension behind the bare-metal OS backend.
- Timebase resource ownership, dynamic clock/TIMPRE read-back validation,
  context/active-instance/ISR ownership, rollback contract, wrap/deadline
  semantics, and host/target verification.
- Required source-list/build-wrapper updates, documentation, decision-log
  entries, BR-19 baseline/final build evidence, host tests, static checks, and
  checksum trailers.

Explicitly deferred / out of scope:

- USART, SPI, and I2C HAL interfaces and backends (M5-B/C/D).
- Event queue, cooperative scheduler, periodic timer jobs, deferred ISR
  dispatch, watchdog supervision/reset policy, and manager services (M7-A/B).
- Bootloader, foreground/background OTA, checkpoint/resume, bank swap, or
  multi-target update implementation (M10 and OD-14).
- Full OS Interface module set beyond Time (Task/Executor, Sync, Event, Queue,
  Timer, Critical Section implementation), RTOS/SDK adapters, ESP-IDF/FreeRTOS
  work, and any TizenRT port (architecture baseline, M7, M9, and OD-13).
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
    D-035, accepted D-037/D-038/D-039 (maintainer approved 2026-12-31).
- Research inputs:
  - Cooperative runtime reference patterns: single main loop with bounded event
    queue, ISR-produced deferred events, run-to-completion periodic timer jobs
    with time-sliced work, two-flag watchdog refresh gated on main-loop and tick
    liveness, software stall deadline with explicit reset, and update state
    machines with integrity verification, persistent checkpoint/resume, and
    fail-safe activation. These patterns are generalized into M7-A/M10 scope;
    exact APIs and constants require their own task plans.
  - OS/environment portability reference: separate MCU/SoC platform from
    execution environment; Hardware HAL Interface and OS Interface are
    independent framework ports; bare-metal is an official OS backend with
    explicit capability semantics; OS Interface abstracts execution behavior,
    not vendor RTOS APIs; five guiding principles (hardware independence, OS
    independence, explicit composition, capability-driven, production
    contracts); TizenRT is an execution environment/platform SDK, not an ESP32
    HAL backend. Upstream TizenRT support was verified on 2026-12-30: the
    Samsung TizenRT repository lists ESP32-DevKitC, ESP-WROVER-KIT,
    STM32F407-DISC1, STM32F429I-DISCO, STM32L4R9AI-DISCO, ARTIK, i.MX RT, and
    QEMU targets; no official ESP32-S3 target was listed, so ESP32-S3 support
    must not be assumed.
  - Separate architecture baseline milestone: creates
    `Documents/Architecture/{01-system-architecture,02-hardware-abstraction,
    03-os-abstraction,04-execution-model,05-architectural-decisions}.md`,
    five principles, 12-ADR/decision crosswalk, production requirements, and
    Unit/Contract/Integration test strategy; finalizes OS Interface
    prefix/module/capability and dependency matrix before P1/M7/M9.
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
  - Timer prescaler `PSC` is 16-bit on every STM32F446 timer (0..0xFFFF);
    `TIM_Init` accepts 32-bit ARR/CNT only on TIM2/TIM5 (D-031). A direct
    1 kHz TIM2/TIM5 counter from 84 MHz is impossible (`PSC=83999` overflows
    the field; max prescaler gives ~1281.74 Hz). TIM6/TIM7 are basic 16-bit
    timers on APB1 (`TIM6_DAC_IRQHandler` IRQ 54 shared with DAC underrun,
    `TIM7_IRQHandler` IRQ 55 dedicated) with no capture/PWM channels; a 1 ms
    update ISR loses time when interrupts are masked across update events.
  - Recommended hardware backend design: TIM5 32-bit timer, APB1 timer clock
    derived from read-back PCLK1/APB1 prescaler/RCC_DCKCFGR.TIMPRE (baseline
    84 MHz, `TIMPRE=0`), `PSC=83` for 1 MHz and `ARR=0xFFFFFFFF`; `CNT` counts
    microseconds (wrap ~71.58 min), an overflow ISR extends it to 64-bit
    microseconds, and the time read returns `(uint32_t)(us / 1000)` modulo
    2^32 ms. `TIM5_IRQHandler` has a dedicated vector and TIM2 remains available
    for M6 TIM HAL/PWM/capture; TIM5 is reserved for the hardware timebase.
    Public time API is OS Interface Time with final header/prefix/layout
    finalized by the architecture baseline; hardware timebase stays behind the
    bare-metal OS backend/platform service.
  - Clock/TIMPRE rules (verify exact RM0390 section/page in P0 and record in
    D-039): `TIMPRE=0` gives PCLK when APB prescaler=1, otherwise 2×PCLK;
    `TIMPRE=1` gives HCLK for APB prescaler 1/2/4, otherwise 4×PCLK. `init`
    validates the running clock/TIMPRE and derives the prescaler instead of
    assuming 84 MHz; unsupported clocks return a documented error without
    starting the timer.
  - Backend ownership: caller-owned `STM32F4_Timebase_Context_t` static in the
    composition root plus one documented backend active-context pointer for
    the fixed vector (`sActiveContext`, CR-03/D-027), protected by critical
    section; failed init rolls back and clears it; `get_ms` snapshots
    overflow/counter under the critical section and services a pending update
    flag to stay coherent across the counter read.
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
| P0 | Task setup, research, roadmap/architecture alignment, and timebase decisions | Roadmap/architecture/decision entries reviewed; contract/timer ownership approved; M4-D architecture baseline gate approved; BR-19 baseline recorded | Done |
| P1 | OS Interface Time contract, host fake, and unit tests | M4-D gate + decisions approved; header/fake/tests complete; host CTest and static checks pass | Done |
| P2 | STM32F446RE backend, timer ownership, and target verification | Backend builds in both maintained IDEs; target monotonic/timeout behavior verified; no resource conflict | Done — implementation/builds verified; NUCLEO-F446RE test_timebase PASS observed (LD2 500 ms on/off, TIM5 PSC=83/ARR=0xFFFFFFFF/CNT running) |
| P3 | Final verification, docs, review, audit, cleanup, and merge | Full evidence, review/audit PASS, plan cleanup, merge decision recorded | In progress — independent review running; audit, cleanup, and merge pending |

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
    scope; run `python Tools/check_docs.py` (63 Markdown files, 295 links,
    0 broken, 0 plan-policy violations).
  - [x] Resolve independent review findings after the OS Interface revision and
    obtain approval for D-037/D-038/D-039, the M5-A scope, and recommended
    decisions D1..D9: maintainer accepted D-037/D-038/D-039 on 2026-12-31;
    promoted to Accepted in `Documents/Architecture/05-architectural-decisions.md`;
    D-028 wording and HAL/error timeout standards updated. M4-D architecture
    baseline items are completed and merged into this branch at `828a256`.
  - [x] Coordinate with the separate M4-D architecture baseline milestone
    (roadmap gate) to fix OS Interface Time header/prefix/module layout,
    capability mechanism, dependency-matrix changes, bare-metal Time seam,
    Manager watchdog/reset-cause path, target repository layout, and
    Architecture docs before P1/M7/M9 implementation; M4-D passed audit and is
    merged into this branch at `828a256`; D-040..D-044 and canonical
    `Documents/Architecture/` docs are in place; D-037/D-038/D-039 are Accepted
    and D-028/HAL/error standards are updated.
  - [x] Run the unchanged CubeIDE and Keil baseline builds; record zero-warning
    status, logs, `Output/checksum-compare.txt`, and checksums before any C or
    platform source edit. Result on `feature/platform-timebase` `af1828c`
    (`--toolchain all --require-clean`, fresh workspace
    `ef_cubeide_ws_NUCLEO_F446RE_m5a`): CubeIDE 0 errors/0 warnings,
    `CHECKSUM MATCH (content)`, `3A40.hex` / `9110.elf`; Keil 0 errors/0
    warnings, `CHECKSUM MATCH (content)`, `414E.hex` / `ECF0.axf`; logs in
    `Projects/NUCLEO_F446RE/{CubeIDE,Keil}/build.log` and manifests in
    `Output/checksums.xor16` / `build-info.json`.
- **Deliverables:** task plan/STAGES/RESEARCH and active plan index entry;
  updated official documents and decision entries; timebase design decision;
  baseline record.
- **Evidence/verification:** `git diff --check`; `python Tools/check_docs.py`
  (63 Markdown files, 295 links, 0 broken/plan-policy violations); recorded
  baseline build logs/checksums; maintainer approval note in this plan.
- **Exit criteria:** roadmap/architecture changes are consistent and link-clean;
  timebase contract and timer ownership are approved; baseline is recorded; no
  production code has been edited before approval; P1 entry requires the
  separate M4-D architecture baseline gate to have passed and D-037/D-038/D-039
  to be Accepted.
- **Status:** Done.

### Phase P1 — OS Interface Time contract, host fake, and unit tests

- **Objective:** implement the approved portable timebase contract and test
  seam without touching platform registers.
- **Entry criteria:** P0 exit criteria met; M4-D architecture baseline gate
  PASS/approved (OS Interface Time header/prefix/module, bare-metal Time seam,
  dependency matrix/layout); D-037/D-038/D-039 Accepted; contract/timer
  decisions approved; BR-19 baseline complete.
- **Work breakdown:**
  - [x] Add the architecture-baseline-approved OS Interface Time contract
    under `Framework/Inc/os/` using Common types only and the D-025/D-002
    ops-table/handle/dispatch pattern; document task/ISR context, blocking
    behavior, units, wrap/deadline semantics, and validation outcomes. Do not
    expose a hardware timebase handle directly to upper layers.
  - [x] If D3/D6 are approved, add `Framework/Inc/common/common_time.h` with
    `FW_WAIT_FOREVER` and wrap-safe elapsed/reached helpers, plus host tests;
    update the HAL API and error-handling standards to state the framework-wide
    `timeout_ms` convention (`0` non-blocking, `UINT32_MAX` wait forever).
  - [x] Add a host fake time implementation under `Tests/Unit/` with
    deterministic time control and injectable failure behavior; no target
    headers, no sleeps, no allocation.
  - [x] Add unit tests covering invalid handle/ops/output, NULL ops entry,
    status propagation, monotonic progression/wrap behavior, and any approved
    deadline helper; use explicit CMake target/source registration and the
    project warning profile.
  - [x] Run `cmake --preset host`, `cmake --build --preset host`,
    `ctest --preset host --output-on-failure`, style/naming/docs checks, and
    the repository Python test suites.
- **Deliverables:** public timebase header with final contract docs; fake;
  unit tests; CMake updates if needed.
- **Evidence/verification:** command output for host configure/build/CTest and
  static checks; compile-command/include isolation check confirming framework
  targets see no platform headers and platform tests see no project config.
- **Exit criteria:** contract is self-contained and C11-clean; fake and tests
  pass; no production platform code or firmware build files changed yet.
- **Status:** Done.

### Phase P2 — STM32F446RE backend and target verification

- **Objective:** implement the timebase on the STM32F446RE with explicit
  resource ownership and prove it on the board.
- **Entry criteria:** P1 exit criteria met; timer decision approved; board and
  debug probe available; baseline already recorded.
- **Work breakdown:**
  - [x] Add the STM32F446RE hardware timebase backend (exact platform file
    location finalized by the architecture baseline) and integrate it behind
    the approved OS Interface Time contract/bare-metal OS backend with
    caller-owned context; use TIM5 free-running 1 MHz with overflow extension,
    read-back clock/TIMPRE validation, documented active-context ISR pointer,
    rollback, re-init/before-init error behavior, timer reservation,
    initialization preconditions, and task/ISR access rules. Added
    `Platform/OS/BareMetal/{Inc/os_time_baremetal.h,Src/os_time_baremetal.c}`
    and
    `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_os_time_provider.{h,c}`.
  - [x] Add platform-local host tests for pure clock-derived prescaler and
    overflow/counter-to-millisecond conversion helpers (including synthetic
    wrap boundaries); do not create the production CMake platform target early
    (M4-C remains later). Added `Tests/Platform/STM32F446RE/`
    `test_os_time_baremetal.c` and `test_stm32f4_os_time_provider.c` and
    registered them in `Tests/Platform/CMakeLists.txt`.
  - [x] Add or extend a target integration test under
    `Tests/Integration/NUCLEO_F446RE/` using the approved active-source
    mechanism; the test source verifies monotonic progression, timeout
    behavior, measured accuracy/tolerance (with SysTick_DelayMs as independent
    reference under the clarified D-028 rule), validation/re-init failure
    paths, and coexistence with existing clock/GPIO/SysTick behavior; it builds
    cleanly in CubeIDE and Keil; do not wait 49.7 days on target for wrap
    coverage. Added `test_timebase.c`; board execution is tracked by the final
    evidence item below.
  - [x] Update maintained CubeIDE/Keil source lists only as required; run
    clean two-run builds per maintained toolchain and capture logs,
    `CHECKSUM MATCH (content)`, and checksum trailers per D-015/BR-18 if code
    or maintained build configuration changed.
  - [x] Record hardware evidence: board revision, build/load method, observed
    timebase behavior/timing tolerance, and any resource/interrupt assumptions.
    **Hardware result (2027-01-01, PASS):** NUCLEO-F446RE via on-board
    ST-LINK/V2-1 (USB VID:PID 0483:3752, ST-LINK SN
    `066FFF484978525067023831`, firmware V2J48M35; STM32CubeProgrammer reports
    Device ID `0x421`, MCU Device Revision ID Rev A; PCB silk revision not
    machine-readable). Built `test_timebase` with CubeIDE (0 errors/0 warnings;
    `4304.hex` / `CB3F.elf`), flashed with STM32CubeProgrammer CLI v2.23.0
    (`-c port=SWD -w NUCLEO_F446RE.hex -v -rst`; download + verify OK, MCU
    reset). Hot-plug SWD observation while running: core sampled inside
    `systick_delay` called from `test_timebase_blink_once` with `R1=0x1F4`
    (500 ms) repeatedly, i.e. the PASS path (`half_period_ms=500`, FAIL would
    use 100); GPIOA ODR (PA5/LD2) sampled over ~1.6 s toggled ON ~0.5 s / OFF
    ~0.5 s, matching the PASS 500 ms/500 ms pattern; TIM5 registers read
    `CR1=0x81` (CEN+ARPE), `DIER=0x01` (UIE), `SR=0x00`, `PSC=0x53` (83),
    `ARR=0xFFFFFFFF`, `CNT=0x091ACA6C` advancing, confirming the 84 MHz ->
    1 MHz prescaler derivation and running free counter. The on-target test's
    own assertions (validation/busy, origin, five 20 ms samples, 50 ms
    timeout, 1000 ms accuracy vs `SysTick_DelayMs` within +/-5 ms, GPIO/LED
    coexistence) therefore passed. Restored active source to
    `Projects/NUCLEO_F446RE/Src/main.c`; clean two-run default gate at
    `f86b55d` passed again (`7E48.hex` / `2DFD.elf`, `023A.hex` / `61CA.axf`,
    `CHECKSUM MATCH (content)`, 0 errors/0 warnings). Board left running the
    test firmware PASS blink; no PCB revision claim made.
- **Deliverables:** STM32F446RE backend source/header, platform tests/target
  verification source, updated platform README/design notes, build evidence.
  Delivered: backend and adapter sources/headers; host unit tests; target
  integration test source; `Tests/Integration/NUCLEO_F446RE/README.md` and
  `Platform/STM32/STM32F4/STM32F446RE/Driver/README.md` updates; CubeIDE/Keil
  source registration; build/checksum evidence; NUCLEO-F446RE PASS hardware
  observation recorded above.
- **Evidence/verification:** host CTest; CubeIDE and Keil clean builds with
  zero new warnings; target observation log; checksum comparisons; no vendor
  file edits.
  - Host: `cmake --preset host`, `cmake --build --preset host`,
    `ctest --preset host --output-on-failure` → **12/12 passed** (10 existing
    plus `test_os_time_baremetal`, `test_stm32f4_os_time_provider`).
  - Static/tooling: `check_c_style.py` 84 files 0 violations;
    `check_c_naming.py` 84 files 0 violations; `check_docs.py` 69 Markdown
    files / 529 links, 0 broken, 0 plan-policy violations; `git diff --check`
    clean; Python suites: standards 86 OK, build 51 OK, logic_sr 19 OK.
  - Target source builds via `select_active_source.py test_timebase`:
    CubeIDE 0 errors/0 warnings; Keil 0 errors/0 warnings; selector restored to
    `Projects/NUCLEO_F446RE/Src/main.c`.
  - Final two-run clean gate on committed tree `81b454e` (code commit
    `0937626`; docs commit `81b454e`), default `Src/main.c`:
    `build_project.py --product NUCLEO_F446RE --toolchain all --runs 2
    --require-clean`: CubeIDE 0 errors/0 warnings, `CHECKSUM MATCH (content)`,
    `7E48.hex` / `2DFD.elf`; Keil 0 errors/0 warnings,
    `CHECKSUM MATCH (content)`, `023A.hex` / `61CA.axf`; manifests in
    `Projects/NUCLEO_F446RE/{CubeIDE,Keil}/Output/`; same checksum values as
    the D-015 trailers in `0937626`.
  - Hardware: **PASS on 2027-01-01** — NUCLEO-F446RE detected and
    `test_timebase` flashed/running; LD2 PASS pattern (500 ms on/off) observed
    via SWD GPIOA ODR samples and PASS path (`R1=500`) observed in
    `systick_delay`; TIM5 `PSC=83`, `ARR=0xFFFFFFFF`, `CR1=0x81`, `DIER=0x01`,
    `CNT` advancing; active source restored to `Src/main.c` and clean two-run
    default gate re-passed. Details in the hardware-evidence item above.
- **Exit criteria:** backend compiles and links in both maintained STM32
  environments; timebase behavior is observed on NUCLEO-F446RE; timer resource
  ownership is documented and does not conflict with existing SysTick/test or
  GPIO behavior; checksum evidence recorded.
- **Status:** Done (2027-01-01) — implementation, builds, checksums, and
  NUCLEO-F446RE hardware observation verified.
- **Deferred follow-up:** OS capability headers/descriptors per D-040
  (`os_capability.h`, provider capability leaf, and
  `os_baremetal_capabilities.h`) are outside M5-A scope and remain with the
  later OS Interface capability/M7-A/M9-B task; M5-A delivers the Time module
  and its injected bare-metal source seam only.

### Phase P3 — Verification, review, audit, cleanup, and merge

- **Objective:** complete the task loop and close the plan cleanly.
- **Entry criteria:** P1 and P2 complete with evidence.
- **Work breakdown:**
  - [x] Add a reusable host-side target hardware tool under `Tools/hw/`
    (maintainer request 2027-01-01) that resolves STM32CubeProgrammer CLI and
    IDE tool paths flexibly through CLI/environment overrides, `PATH`, and
    standard standalone/CubeIDE-bundled install locations, with reusable
    probe/flash/read/observe commands and unit tests; update build-tool path
    discovery/docs so no machine-specific path is required on another machine.
    Delivered `Tools/hw/target.py`, `target.bat`, `test_target.py`,
    `README.md` (`info`/`flash`/`read32`/`regs`/`blink`); discovery order
    `--programmer-cli` -> `EF_STM32_PROGRAMMER_CLI` ->
    `EF_STM32_PROGRAMMER_PATH` -> `PATH` -> `EF_CUBEIDE_EXE` bundled plugins
    -> standard installs; safety: hotplug-only reads, explicit firmware
    extension/address validation, `--confirm`/TTY confirmation, no
    option-byte/unlock/erase-all/register-write operations; `build_project.py`
    adds `EF_CUBEIDE_HOME`/`EF_KEIL_HOME`, cross-platform standard roots, and
    natural newest selection; AGENTS/Tools docs updated; tests build 63 + hw 60
    pass.
  - [x] Resolve the independent review findings (public API name alignment,
    contract test suite, RM0390 citations and debugger/overflow documentation,
    defensive BUSY rollback, status mapping, README source-set wording, fake
    status consistency); record any maintainer-accepted deferral/residual risk.
    All code/test/doc fixes are in commits `380c320`/`873e311`/`1e92c7f`;
    maintainer accepted on 2027-01-01 the capability deferral to M7-A/M9-B
    (recorded in `Documents/08-roadmap.md`), the residual overflow-snapshot
    risk, and the PCB silk revision limitation.
  - [x] Run final full verification: repository Python tests, host
    configure/build/CTest, style/naming/docs checks, `git diff --check`,
    maintained CubeIDE/Keil two-run checksum gate, and CI status recorded
    honestly if pushed. Final clean gate `--require-clean` on committed tree
    `1e92c7f`: CubeIDE 0 errors/0 warnings `CHECKSUM MATCH (content)`
    `7E48.hex` / `8270.elf`; Keil 0 errors/0 warnings `CHECKSUM MATCH
    (content)` `3230.hex` / `DA81.axf`; CI not run (branch not pushed).
  - [x] Update affected official docs (HAL design, platform README, roadmap
    only if durable scope changed) and decision log; ensure no official file
    links to this plan. Updated Driver README, `Documents/05-repository-layout.md`,
    `standards/cmake-conventions.md`, `Documents/08-roadmap.md` staging note,
    and D-039 RM0390/debugger citations; `check_docs.py` 70 files/534 links
    0 broken/0 plan-policy.
  - [x] Perform review (independent reviewer when available; otherwise a
    separately recorded solo self-review) and resolve all blocking findings.
    Independent review and follow-up re-verification complete; findings
    1/3/4/5/6/8 fixed and verified, optional rollback/documentation nits
    fixed in `1e92c7f`, maintainer decisions on 2/7/9 accepted (see section
    11).
  - [x] Complete audit record with criterion-to-evidence traceability. Audit
    PASS recorded in section 10 (2027-01-01).
  - [ ] Delete only this plan directory in a separate cleanup commit on the
    task branch; leave the branch intact; merge with `--no-ff` only after
    maintainer approval; create tags/pushes only when authorized.
- **Deliverables:** review/audit record, final checks, cleanup commit, merge
  decision.
- **Evidence/verification (P3 progress 2027-01-01):**
  - Host CTest: `ctest --preset host --output-on-failure` -> **13/13 passed**
    including `test_os_time_contract`.
  - Static/tooling: `check_c_style.py` / `check_c_naming.py` 85 files 0
    violations; `check_docs.py` 70 Markdown files / 534 links 0 broken;
    standards 86 OK, build 63 OK, hw 60 OK, logic_sr 19 OK; `git diff --check`
    clean.
  - Updated target test build: CubeIDE 0 errors/0 warnings; Keil 0 errors/0
    warnings (`test_timebase` with ISR read).
  - Hardware via new tool: `python Tools/hw/target.py --verbose info` resolved
    CubeIDE-bundled programmer by auto-discovery and reported NUCLEO-F446RE
    (ST-LINK SN `066FFF484978525067023831`, FW V2J48M35, Device ID `0x421`,
    Rev A); `target.py flash ... --confirm` verified download OK and reset;
    latest `target.py blink --duration-ms 2600` -> **PASS** with observed
    intervals `562.0, 516.0, 406.0, 523.5 ms` in PASS window 350-650 ms;
    `target.py read32` -> TIM5 `CR1=0x81`, `DIER=0x01`, `CNT=0x00593F2B`
    advancing, `PSC=0x53`, `ARR=0xFFFFFFFF`; `target.py regs` showed
    `R1=0x1F4` (500) and `PC=0x0800069E` in `systick_delay`.
  - Final clean two-run checksum gate (`--require-clean`) on committed tree
    `1e92c7f`: CubeIDE 0 errors/0 warnings, `CHECKSUM MATCH (content)`,
    `7E48.hex` / `8270.elf`; Keil 0 errors/0 warnings, `CHECKSUM MATCH
    (content)`, `3230.hex` / `DA81.axf`; same values as the D-015 trailers in
    `1e92c7f`.
  - CI: not run/pending (branch not pushed; no CI-only flags).
- **Exit criteria:** audit PASS; plan removed before merge; branch and tags
  handled per maintainer decision.
- **Status:** Audit PASS complete (2027-01-01); plan cleanup and merge pending
  maintainer approval.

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
2. The public OS Interface Time contract (architecture-baseline-approved
   header/prefix/layout) uses the standard ops/handle anatomy and Common types
   only; it has explicit units, wrap/deadline semantics, task/ISR and blocking
   contracts, validation/status behavior, and host tests/fake. Upper layers do
   not call a hardware timebase handle directly.
3. STM32F446RE hardware timebase backend implements the approved TIM5
   free-running design and is integrated behind OS Interface Time/bare-metal
   OS backend with a documented reserved TIM5 resource, read-back
   clock/TIMPRE validation, context/ISR ownership and rollback contract;
   clock/resource calculations are cited; no framework platform/vendor include
   leak.
4. Host tests/static checks pass (including synthetic wrap cases); target
   verification on NUCLEO-F446RE proves monotonic behavior, measured accuracy
   tolerance, and approved timeout/deadline semantics.
5. Maintained CubeIDE and Keil clean builds have 0 errors/0 warnings, equal
   two-run checksums (`CHECKSUM MATCH (content)`), and accurate D-015/BR-18
   checksum trailers if code/build configuration changed.
6. Existing GPIO/baseline host tests and target behavior do not regress; no
   vendor files touched; no dynamic allocation or undocumented mutable globals
   added (documented CR-03/D-027 singleton/ISR state is explicitly allowed).
7. Review and audit PASS; only this plan is deleted before merge; no tag,
   push, force-push, or branch deletion occurs without maintainer authorization.

What must not happen:

- Implementing M5-B/C/D communication HALs, M7 runtime services/watchdog, M10
  OTA/bootloader, or M9 OS backend/TizenRT in this task.
- Adding RTOS/SDK/vendor headers, platform calls, or hardware types to
  `Framework/`; hiding configuration or timer state in undocumented backend
  globals (documented CR-03/D-027 singleton/ISR state is allowed).
- Changing the SysTick helper contract, clock baseline, or existing GPIO
  behavior to make the new timebase easier to implement; D-028 coexistence is
  clarified explicitly in D-039 before any concurrent test is implemented.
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

- **Architecture approval risk:** D-037/D-038/D-039, OS Interface Time
  header/prefix/layout, M5-A split, and M9/M10 scope changes are roadmap-level
  decisions; obtain maintainer approval and architecture baseline alignment
  before P1/P2 edits and update the plan/docs if wording changes.
- **OS Interface prefix/layout risk:** final OS Interface Time header/prefix/
  module and hardware-backend file location are fixed by the architecture
  baseline; do not hard-code `OS_Time_*`, `Framework/Inc/os/...`, or
  `hal_timebase.h` as final before that decision.
- **Timer-resource conflict risk:** reserving TIM5 removes one 32-bit
  general-purpose timer from M6/product use; document ownership, TIM HAL
  reservation, and migration path in platform docs; TIM2 remains available.
- **Clock/timer math risk:** PCLK1/APB1 prescaler/RCC_DCKCFGR.TIMPRE
  derivation must be cited against RM0390; backend validates actual clock and
  returns an error for unsupported clocks; wrong prescaler/timer math causes
  silently wrong time; host-test pure math and measure on target.
- **Overflow/read-boundary risk:** 32-bit 1 MHz counter wraps every ~71.58 min
  and a read crossing overflow must remain coherent; use the critical-section
  pending-flag snapshot protocol and host-test synthetic overflow/conversion
  cases; document debugger halt and interrupt-masking behavior.
- **Interrupt/tick overhead risk:** overflow ISR is rare; `get_ms` briefly
  masks interrupts and performs a 64-bit division/fallback; benchmark/review
  ISR-safe read cost and document priority; do not reintroduce SysTick helper
  conflicts.
- **Wrap/timeout semantics risk:** timer/ms counters wrap; define wrap-safe
  deadline behavior and `0`/`UINT32_MAX` semantics explicitly; cover boundary
  cases in host tests.
- **Hardware availability risk:** board/probe may be unavailable; stop at P2
  blocker and record it rather than fabricating target evidence.
- **Scope-creep risk:** other OS Interface modules, RTOS backends, runtime
  scheduler/watchdog, communication HAL, and OTA are reference directions only;
  they belong to architecture baseline, M5-B..D, M7-A, M9, and M10 tasks.
- **Rollback:** all new framework/platform files are additive; revert the task
  branch commits (or individual commits) and restore IDE source lists/build
  files; no existing vendor file or architecture layer is changed. Build output
  remains ignored.
- **Dependencies:** `master` `0d85740`; maintainer approval of roadmap/timebase
  decisions; separate M4-D architecture baseline gate; NUCLEO-F446RE hardware
  and maintained CubeIDE/Keil toolchains; host CMake/Ninja/GCC/Python.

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

- Date: 2027-01-01
- Auditor: task coordinator audit using the independent senior
  reviewer/auditor read-only review and follow-up verification, plus
  repository verification; independent reviewer verified the review fixes on
  HEAD `75e1e26` and the coordinator re-verified after the final nit fix
  `1e92c7f`
- Review type: independent senior architecture review (2026-12-31) and
  independent M5-A P1/P2 review plus follow-up verification (2027-01-01) —
  software implementation APPROVED; findings 1/3/4/5/6/8 verified resolved,
  optional rollback/documentation nits fixed in `1e92c7f`, and findings 2/7/9
  accepted by the maintainer
- Maintainer decisions (2027-01-01): accepted deferral of the D-040/D-041 OS
  capability leaf/descriptor/capability-bit-vs-ops contract verification to
  the subsequent OS Interface mechanisms work in M7-A, validated in M9-B, and
  recorded in `Documents/08-roadmap.md` (M5-A does not claim full D-041/PR-09
  capability conformance); accepted the residual risk that forced 71.58-min
  overflow/CNT-boundary snapshot remains covered by static review and synthetic
  host wrap tests; accepted the PCB silk revision limitation with
  SWD-readable ST-LINK/Device ID/MCU Rev A recorded.
- Rule/test evidence: host CTest 13/13 including `test_os_time_contract`;
  style/naming 85 files 0 violations; docs 70 files/534 links 0 broken;
  Python standards 86/build 63/hw 60/logic_sr 19 pass; `git diff --check`
  clean; target test builds 0 errors/0 warnings in CubeIDE and Keil; final
  default clean two-run gate at `1e92c7f`: CubeIDE 0 errors/0 warnings,
  `CHECKSUM MATCH (content)`, `7E48.hex` / `8270.elf`; Keil 0 errors/0
  warnings, `CHECKSUM MATCH (content)`, `3230.hex` / `DA81.axf`; hardware
  NUCLEO-F446RE PASS via `Tools/hw/target.py` flash/blink/read32/regs
  (intervals `562.0, 516.0, 406.0, 523.5 ms`; TIM5 `CR1=0x81`, `DIER=0x01`,
  `PSC=0x53`, `ARR=0xFFFFFFFF`, `CNT` advancing; `R1=0x1F4`). CI: not run
  (branch not pushed; no CI-only flags).
- Acceptance criteria traceability:
  1. Official roadmap/architecture docs consistent, link-clean, reviewed;
     D-037..D-044 and OD-13/OD-14 recorded -> satisfied (`check_docs.py` 70
     files/534 links 0 broken; independent architecture review; roadmap M5-A
     staging note in `1e92c7f`).
  2. Public OS Interface Time contract uses Common types/ops-handle anatomy,
     explicit units/wrap/deadline/task-ISR/blocking/validation docs, fake and
     host tests; upper layers do not call a hardware timebase handle ->
     satisfied (`Framework/Inc/os/os_time.h`, `common_time.h`, fake/unit/
     contract tests; layer/include review; independent review).
  3. STM32F446RE TIM5 backend implements approved design, resource ownership,
     read-back clock/TIMPRE validation, active-context/rollback contract,
     RM0390 citations, no framework platform/vendor include leak -> satisfied
     (provider source/header, Driver README, D-039 RM0390 Rev 9 references,
     independent review, target TIM5 register readback); capability leaf/bit
     verification deferral accepted by maintainer and recorded durably in the
     roadmap.
  4. Host tests/static checks pass including synthetic wrap cases; target
     verification proves monotonic behavior, accuracy tolerance, timeout and
     approved semantics -> satisfied (host CTest 13/13; target `test_timebase`
     PASS incl. five 20 ms samples, 50 ms timeout, 1000 ms accuracy within
     +/-5 ms vs SysTick, ISR-context read; hardware evidence via
     `Tools/hw/target.py`); forced-overflow snapshot residual risk accepted by
     maintainer.
  5. Maintained CubeIDE/Keil clean builds 0 errors/0 warnings, equal two-run
     checksums `CHECKSUM MATCH (content)`, accurate D-015 trailers ->
     satisfied at `1e92c7f` (`7E48`/`8270`, `3230`/`DA81`; trailers match).
  6. Existing GPIO/baseline host tests and target behavior do not regress; no
     vendor files touched; no dynamic allocation or undocumented mutable
     globals -> satisfied (host suite incl. GPIO/baseline/contract; target test
     checks GPIO/LED/SysTick; `git diff`/status verify vendor header and driver
     sources untouched; provider singleton documented CR-03/D-027).
  7. Review and audit PASS; only this plan deleted before merge; no tag, push,
     force-push, or branch deletion without maintainer authorization ->
     review/audit PASS recorded; plan cleanup and merge pending maintainer
     authorization; no tag/push/branch deletion performed.
- Repository verification evidence: commits `380c320` (review fixes),
  `873e311` (target tool/path flexibility), `6cc9774`/`75e1e26` (plan
  evidence), `1e92c7f` (teardown nit/roadmap/tool docs), plus this plan commit;
  branch `feature/platform-timebase`; `master` unchanged at `0d85740`; no
  merge, tag, push, or branch deletion.
- Commit/tag state: task branch active at `1e92c7f` plus this plan commit;
  cleanup commit and merge pending maintainer approval.
- Result: **PASS** (plan cleanup and merge not yet performed; require
  maintainer authorization).

## 11. Review record

### Independent Review Record (OS Interface revision)

- Date: 2026-12-31
- Reviewer: independent senior embedded firmware architecture manager
  (read-only review)
- Scope: `feature/platform-timebase` commits through `a0cb455` and `1354d96`
  (`master...HEAD`), revised D-037/D-038/D-039, `Documents/01-05/07/08`,
  `rules/architecture-rules.md`, `rules/coding-rules.md`, `AGENTS.md`,
  `README.md`, and `plans/261230_platform-timebase`. No production code changed.
- Verification: `git diff`/`status`; `python Tools/check_docs.py` (63 Markdown
  files, 295 relative links, 0 broken, 0 plan-policy violations);
  `git diff --check` clean; prior local TIM5/PSC/clock/TIMPRE evidence remains
  valid; no builds, flashes, or target timing tests were run in this read-only
  review.
- Decision verdicts: D1 APPROVE WITH CONDITIONS; D2–D6 APPROVE; D7 APPROVE
  WITH CONDITIONS; D8 APPROVE; D9 APPROVE WITH CONDITIONS; D037 APPROVE WITH
  CONDITIONS; D038 APPROVE WITH CONDITIONS; D039 APPROVE WITH CONDITIONS.
- Verdict: **APPROVED WITH CONDITIONS — architecture-baseline gated**.
- Context: this supersedes the earlier approval record for the pre-OS-Interface
  revision. The TIM5 hardware design and prior B1–B6 resolutions remain
  approved; no remaining defect was found in the TIM5/timebase design.
- Conditions / architecture-baseline gating findings:
  1. Add the required architecture baseline milestone/gate (M4-D) with scope,
     dependencies, and exit criteria to `Documents/08-roadmap.md`; make M5-A
     P1, M7-A, and M9-B depend on it; update OD-13 and plan P0/P1 gates.
  2. Architecture baseline resolves the bare-metal OS Time vs Hardware
     timebase seam and updates `Documents/01`/`02` dependency, portability,
     layout, header-visibility, and type-ownership rules (including OS backend
     private SDK headers vs public headers).
  3. M7-A/M6 define a legal Manager path to watchdog/reset-cause (Device API,
     Common contract, or approved narrow injected service); Manager never
     includes HAL Interface/backends/drivers. Baseline defines OS mechanism vs
     Manager policy boundary and M7-A records its time/sync seam.
  4. Record D-037's supersession/evolution of D-024's RTOS-port wording in the
     decision log/ADR crosswalk; keep D-037/D-038/D-039 Proposed until explicit
     maintainer acceptance, then promote and apply D-028 wording and HAL/error
     standard updates before P1/P2 or merge.
  5. Update OS handle invariants/composition flow (Documents/01 invariant 3 and
     section 6, AGENTS.md section 3, README diagram/layout) so OS handles and
     backends are explicitly bound at composition.
  6. Retain prior P0/P2 conditions: exact RM0390 section/page citations;
     coherent TIM5 overflow/CNT snapshot, active-context/NVIC ordering,
     rollback, synthetic wrap tests, measured latency/accuracy, and BR-19
     baseline/checksum evidence.
- Status: condition 1 roadmap M4-D, condition 4 D-024 evolution record, and
  condition 5 OS handle/composition wording were applied after this review.
  On 2026-12-31 the maintainer explicitly accepted D-037/D-038/D-039; they are
  now Accepted in the decision log, D-028 wording is updated, and the HAL API
  and error-handling standards record the `FW_WAIT_FOREVER`/`timeout_ms`
  convention. Conditions 2/3/6 and remaining architecture-baseline documents
  belong to M4-D/P1/P2; P1 remains gated on M4-D and fresh BR-19 baseline.

### Independent Review Record (M5-A P1/P2 implementation)

- Date: 2027-01-01
- Reviewer: independent senior embedded firmware reviewer/auditor (read-only)
- Scope: `feature/platform-timebase` software commits `6de34c2` through
  `0937626` and docs/plan `81b454e`/`f86b55d` (read at HEAD `7f80d3c`),
  `Framework/Inc/os/os_time.h`, `Framework/Inc/common/common_time.h`,
  `Tests/Unit/`, `Platform/OS/BareMetal/`,
  `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_os_time_provider.{h,c}`,
  platform/target tests, CubeIDE/Keil source-list diffs, and plan evidence.
- Verification run by reviewer: `check_c_style.py` 84 files 0 violations;
  `check_c_naming.py` 84 files 0 violations; `check_docs.py` 69 files/529
  links 0 broken; `ctest --preset host --output-on-failure` 12/12; `git diff
  --check` clean; `git status` clean at `7f80d3c`; manifests checked; hardware
  result treated as recorded coordinator evidence (reviewer did not flash or
  reproduce hardware/SWD).
- Verdict: **APPROVED WITH CONDITIONS** for software implementation; no
  blocking functional defect found in the Time contract, bare-metal adapter,
  TIM5 provider, or tests. Audit status: PENDING before fixes.
- Findings and resolutions applied after this review:
  1. Public getter name mismatch with accepted docs (`OS_Time_GetMs` vs
     `OS_Time_Get`): **fixed** by renaming the public dispatch helper to
     `OS_Time_Get` in `os_time.h`, unit/platform/target tests, and README;
     accepted architecture/naming docs already use `OS_Time_Get`.
  2. Capability leaf/descriptor deferral (D-040/D-041) and missing shared
     contract suite (D-044/PR-09): **shared contract suite fixed; capability
     deferral accepted** — added `Tests/Contract/os_time/test_os_time_contract.c`
     and `Tests/Contract/CMakeLists.txt`, registered in host CMake (tests run
     the shared contract against a fake ops table and the bare-metal adapter,
     including validation, status/output, origin, BUSY, wrap/timeout,
     failed-init retry, and isolation; CTest 13/13). On 2027-01-01 the
     maintainer accepted deferral of OS capability headers/descriptors/
     capability-bit-vs-ops tests to the next OS Interface mechanisms task in
     M7-A, validated in M9-B; recorded durably in `Documents/08-roadmap.md`
     (`1e92c7f`). Do not claim full D-041/PR-09 capability conformance in
     M5-A.
  3. Missing exact RM0390 citations and debugger-halt/interrupt-masking
     documentation: **fixed** — added RM0390 Rev 9 section/page references
     (RCC_DCKCFGR 6.3.25 pp.165-166, clock-tree notes pp.118-119, RCC_CFGR
     6.3.3 pp.130-132, TIM2-5 17.1-17.2 p.510, TIMx_SR 17.4.5 pp.554-555,
     TIMx_EGR 17.4.6 p.556, vector Table 38 p.237, DBGMCU_APB1_FZ 33.16.4
     pp.1299-1300) to the provider header, Driver README, and D-039; documented
     DBG_TIM5_STOP behavior and the single-UIF/~71.58 min lost-wrap bound.
  4. Defensive BUSY path could tear down an active TIM5 instance: **fixed** —
     init now atomically reserves the singleton active slot under the driver
     critical section before any TIM5 register access; a concurrent/repeated
     init returns BUSY without touching TIM5 or the active context; rollback
     runs only after ownership and releases the slot.
  5. Ignored/partly mapped statuses: **fixed** — `TIM_ClearFlag` failure in
     init and in the GetMs snapshot loop now maps through
     `STM32F4_HAL_StatusFromDriver` (GetMs releases the critical section and
     leaves output untouched); rollback teardown casts document best-effort
     cleanup for validated arguments.
  6. Target test README source-set/flash-gate wording omitted `test_timebase.c`:
     **fixed** in `Tests/Integration/NUCLEO_F446RE/README.md`.
  7. Coverage/residual risk: **improved and residual risk accepted** — target
     integration test adds a software-triggered unused TIM7-vector ISR-context
     `OS_Time_Get()` read (built 0/0 and verified PASS on hardware);
     register-free helpers and synthetic wrap remain host-tested. Forced
     overflow/CNT-boundary snapshot and long-term overflow service remain a
     residual risk verified by static review (TIM5 peripheral writes from tests
     were not added); on 2027-01-01 the maintainer accepted this residual risk
     for M5-A.
  8. Fake NULL-context status inconsistency: **fixed** — `fake_os_time.c`
     returns `FW_STATUS_INVALID_PARAM` for NULL context like production
     adapters/providers.
  9. Hardware evidence board-revision caveat: recorded NUCLEO-F446RE via
     ST-LINK/V2-1 (SN `066FFF484978525067023831`, FW V2J48M35), Device ID
     `0x421`, MCU Device Revision ID Rev A; PCB silk revision is not
     machine-readable. On 2027-01-01 the maintainer accepted this limitation
     and the recorded SWD-readable identification for the audit record.
- Follow-up verification: independent reviewer re-checked diff
  `7f80d3c..75e1e26` read-only and confirmed findings 1/3/4/5/6/8 resolved,
  the new provider ordering/contract suite/target ISR test/tools introduced no
  blocking defect, and remaining conditions were 2/7/9 plus governance. The
  optional rollback race nit (slot released before teardown finished) and
  GetMs retval/tool wording nits were fixed in `1e92c7f`; host CTest 13/13,
  checks, target rebuild/flash/blink PASS via `Tools/hw/target.py`, and clean
  two-run gate all re-verified.
- Status: fixes implemented and verified; maintainer decisions 2/7/9 accepted
  on 2027-01-01; audit PASS recorded in section 10; plan cleanup/merge remain
  pending maintainer approval.
