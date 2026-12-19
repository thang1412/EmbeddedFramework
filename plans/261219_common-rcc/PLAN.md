# M2 — Common Foundation and RCC Clock Baseline Task Plan

- **Plan ID:** `261219_common-rcc`
- **Task:** M2 — define the Common foundation and establish the NUCLEO-F446RE RCC clock baseline
- **Status:** Active — P0/P1 done; P2 implementation and dual-toolchain builds complete; target hardware verification and P3 audit pending
- **Owner:** maintainer
- **Task branch:** `feature/common-rcc-baseline`
- **Stable trunk:** `master`
- **Started:** 2026-12-19
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Baseline test plan:** [../../Tests/Integration/NUCLEO_F446RE/README.md](../../Tests/Integration/NUCLEO_F446RE/README.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

This plan is the first commit of the M2 task branch. Implementation commits
follow it.

## 1. Goal and success definition

Deliver M2 as two independently auditable substages:

- **M2-A — Common:** define the framework-wide types, status contract,
  compiler wrappers, assertion hooks, and configuration mechanism before any
  HAL API. Resolve OD-02 and the assertion/hook part of OD-04 with the
  maintainer.
- **M2-B — RCC baseline:** turn the imported STM32F446RE RCC driver into an
  explicit platform clock API for NUCLEO-F446RE, with bounded failure
  reporting and a documented clock baseline for later peripherals.

Success means:

- one framework status type exists in `Framework/Inc/common/common_status.h`;
- `common_types.h`, `common_compiler.h`, `common_assert.h`, and the explicit
  configuration mechanism exist and follow the C standard;
- Common compiles as C11 on host and STM32 target and its host tests pass;
- no HAL interface defines a private status enum;
- NUCLEO-F446RE clock initialization is explicit, platform-owned, returns the
  framework status, handles PLL lock/timeout without silent HSI fallback, and
  documents its failure behavior;
- the board boots at the documented system frequency and the result is
  verified on target;
- RCC remains platform-specific and does not depend on HAL GPIO or upper
  layers;
- evidence, decisions, and audit records are complete before M2 closes.

M3 depends on both M2-A and M2-B. M2 does not create a GPIO HAL to satisfy a
status-integration criterion.

## 2. Scope and non-goals

In scope:

- M2-A Common headers/sources, host tests for status/assert/helper behavior,
  build wiring for new Common sources, and documentation/decision updates.
- M2-B platform clock API and implementation for the NUCLEO-F446RE clock tree,
  BSP/project integration, failure-behavior documentation, target build and
  hardware verification, and relevant host-side unit tests.
- BR-19 baseline verification before edits under `Framework/`, `Platform/`, or
  `Projects/`.
- Build checksums and D-015/D-017 tags when firmware changes.

Out of scope:

- GPIO HAL, pin representation, or GPIO configuration semantics (M3; OD-01,
  OD-03 stay open until M3).
- Other HAL interfaces (USART, SPI, I2C, TIM, DMA, ADC, CRC, PWR), Device,
  Manager, and Application layers.
- Full CMake host test harness/CTest (M4-A); M2-A still needs a repeatable
  host compile/test method without pretending M4 exists.
- Developing the ESP32-S3 or STM32G4 ports.
- Refactoring the imported RCC driver's register-level API beyond what the
  explicit platform clock API needs.
- Unrelated example application rewrites or hardware example runs already
  waived by the maintainer.

## 3. Inputs and prerequisites

- M1 merged into `master` and tagged `driver-baseline`; M2 starts from
  `master` after the M1 merge commit.
- Imported files:
  `Platform/STM32/STM32F4/STM32F446RE/Driver/Inc/stm32f446xx_rcc_driver.h`,
  `Platform/STM32/STM32F4/STM32F446RE/Driver/Src/stm32f446xx_rcc_driver.c`,
  the common driver, and
  `Platform/STM32/STM32F4/STM32F446RE/System/system_stm32f446re.c`.
- Architecture, dependency, HAL design, build rules, error-handling standard,
  C standard, and Git workflow documents.
- STM32F446RE reference manual/datasheet and NUCLEO-F446RE board schematic or
  user manual for clock-tree and board oscillator facts.
- Maintained toolchains: STM32CubeIDE + GNU Tools for STM32, Keil MDK +
  ARM Compiler 6, plus a host C compiler for unit tests.
- Maintainer approval for OD-02 and the assertion/hook part of OD-04 before
  implementation. OD-01/OD-03 are not needed until M3.

Baseline checksum expectation from the M1 merge state: CubeIDE HEX `340B` /
ELF `2EEE`; Keil HEX `064B` / AXF `3572`, `CHECKSUM MATCH (content)` in both.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, decisions, and clock/test research | OD-02/OD-04 direction approved; clock and test approach recorded | Done |
| P1 | M2-A Common foundation | Common compiles host/target; host tests pass; status contract ready | Done |
| P2 | M2-B RCC clock baseline and target verification | Clock API, failure behavior, target boot evidence, and tests complete | In progress — implementation/build complete; hardware capture pending |
| P3 | Review, audit, and close | Audit PASS, merge and authorized tags complete, plan closed | Planned |

### Phase P0 — Task setup, decisions, and research

- **Objective:** establish the plan, resolve the open decisions that gate
  M2-A, and research the NUCLEO-F446RE clock tree and host test path before
  editing code.
- **Entry criteria:** M1 merged into `master`; task branch created; BR-19
  baseline build recorded.
- **Work breakdown:**
  - [x] Create the M2 task branch and commit this plan first.
  - [x] Record the BR-19 baseline build from merged `master` in both
        maintained toolchains with checksums (section 11).
  - [x] Read the rules, architecture/dependency documents, HAL design,
        error-handling standard, C standard, build rules, and imported RCC
        and common driver interfaces.
  - [x] Propose OD-02 for maintainer approval: framework status type name and
        enumerator set in `common_status.h` (working direction `FW_Status_t`
        with the existing error-handling status meanings). — Approved
        2026-12-19; D-018 recorded.
  - [x] Propose the OD-04 assertion/panic/timebase hook boundary for M2-A for
        maintainer approval: small Common hooks, explicit configuration, no
        direct `printf` in framework code, assertion compile-out rule, and
        platform/project ownership of `FW_Panic`. — Approved 2026-12-19;
        D-019 recorded; timebase/logging remain open for M3.
  - [x] Research the STM32F446RE/NUCLEO-F446RE clock tree from the reference
        manual, datasheet, and board documentation: HSE value, PLL source and
        factors, VCO limits, target SYSCLK, flash wait states, AHB/APB
        prescalers, timeout behavior, and failure states. Record citations.
        — UM1724: MB1136 C-02+ supplies 8 MHz HSE from ST-LINK MCO in bypass
        mode (no crystal populated by default); RM0390: PLLM 2..63, PLLN
        50..432, PLLP 2/4/6/8, PLLQ 2..15, VCO input 1..2 MHz, VCO output
        100..432 MHz, 168 MHz max without overdrive, flash 5 WS for
        150..180 MHz at VDD 2.7-3.6 V, PCLK1 <= 45 MHz, PCLK2 <= 90 MHz.
        Selected 168 MHz: M=4, N=168, P=2, Q=7, AHB /1, APB1 /4 = 42 MHz,
        APB2 /2 = 84 MHz; D-020 recorded.
  - [x] Decide the host compile/test method for M2-A that is consistent with
        the future M4 CMake harness and does not add a competing build system.
        — Standalone C tests under `Tests/Unit/` compiled by
        `Tools/run_host_tests.py` with host GCC C11 strict flags; CMake/CTest
        take over in M4.
  - [x] Define the Common file/API checklist and the platform clock API
        boundary (platform-specific RCC-side API, not a HAL interface).
        — Common headers are header-only; platform clock API is
        `STM32F4_ClockInit(const STM32F4_ClockConfig_t *)` in
        `Platform/STM32/STM32F4/STM32F446RE/HAL/`; NUCLEO board values live
        in `BSP/NUCLEO_F446RE/`.
- **Deliverables:** approved decisions, clock research note with sources,
  host test approach, and concrete API/file definitions for P1 and P2.
- **Evidence:** D-018/D-019/D-020 in `Documents/07-decision-log.md`;
  section 11 baseline record; research note above.
- **Exit criteria:** OD-02 and assertion/hook direction approved; clock
  baseline and verification method documented; no blocking unknown remains.
- **Status:** Done.

### Phase P1 — M2-A Common foundation

- **Objective:** implement the framework-wide Common types, status contract,
  compiler wrappers, assertion hooks, configuration mechanism, and host tests.
- **Entry criteria:** P0 exit; OD-02 and OD-04 direction approved; BR-19
  baseline recorded.
- **Work breakdown:**
  - [x] Implement `Framework/Inc/common/common_status.h` with the approved
        single status type and enumerators.
  - [x] Implement `Framework/Inc/common/common_types.h` and
        `common_compiler.h` with portable C11 helpers, guarded compiler
        abstractions, and explicit fallbacks; no unguarded extensions.
  - [x] Implement `Framework/Inc/common/common_assert.h` with `FW_ASSERT` and
        the approved panic/hook behavior; assertions must be compilable out
        without changing public parameter validation.
  - [x] Implement the explicit configuration mechanism approved in P0; no
        incidental build-system macros. — D-016 remains the project model
        configuration contract; `FW_ASSERT_ENABLED` is the explicit
        assertion compile switch (default 1, validated 0/1).
  - [x] Add minimal Common implementation files only where a header cannot
        provide the required behavior; keep private symbols `static`.
        — Common is header-only; no Common `.c` file was needed.
  - [x] Add host unit tests under `Tests/Unit/` for status values/helpers,
        assert/hook behavior, and compiler/type helpers.
  - [x] Wire new Common sources into the maintained CubeIDE and Keil targets
        when needed; update `.project`/`.cproject`/`.uvprojx` source lists
        explicitly. — Header-only Common is included by `test_baseline.c` and
        the platform clock header; no Common source entry was required, while
        the new HAL and BSP `.c` files are wired into both wrappers.
  - [x] Record D-015 checksums after clean builds in both maintained
        toolchains; keep 0 errors/0 warnings.
  - [x] Update `Documents/07-decision-log.md`, error-handling/HAL standards,
        and architecture/build docs for the resolved decisions; official docs
        must not link plan files.
  - [x] Run formatter, C style checker, host tests, docs checks, and both
        target builds; record evidence.
- **Deliverables:** Common headers/sources, host tests, target build wiring,
  decision-log entries, and updated standards/docs.
- **Evidence:** host GCC 15.2.0 strict C11 compile and 2/2 host tests pass;
  CubeIDE and Keil clean builds 0 errors/0 warnings including all Common
  headers; `check_c_style.py` 53 files/0 violations; `fmt_c_style.py` 53
  files/0 need formatting; `Tools/check_docs.py` 61 files/273 links; strict
  `arm-none-eabi-gcc -std=c11` syntax checks pass for `main.c` and the new
  HAL/BSP/RCC sources.
- **Exit criteria (M2-A):** OD-02 resolved and one framework status type
  exists; Common compiles on host and target; host tests pass for
  status/assert/helper behavior; no HAL interface defines a private status
  enum; the status contract is ready for the first HAL slice (HAL integration
  is verified in M3, not M2).
- **Status:** Done — implementation and checks complete; final review/audit
  in P3.

### Phase P2 — M2-B RCC clock baseline and target verification

- **Objective:** provide an explicit platform clock API for NUCLEO-F446RE,
  handle clock failure without silent fallback, integrate it with BSP/project,
  and verify the documented clock baseline on target.
- **Entry criteria:** P0 research complete; P1 M2-A status contract available;
  maintainer-approved clock tree design and failure policy.
- **Work breakdown:**
  - [x] Define the platform clock API (header/source location, init function,
        clock read-back/reporting, error statuses, blocking/context rules) under
        `Platform/STM32/STM32F4/STM32F446RE/`; it remains platform-specific
        and does not depend on HAL GPIO or upper layers. — Implemented in
        `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_clock.{h,c}`.
  - [x] Implement NUCLEO-F446RE clock initialization using the imported RCC
        driver: HSE start, PLL configuration, flash latency, bus prescalers,
        SYSCLK switch and read-back, with bounded lock/switch timeouts.
  - [x] Handle PLL/oscillator/switch timeouts explicitly; never silently fall
        back to HSI. Document the failure behavior:
        - which clock the CPU runs on after failure,
        - which peripheral clocks may have been enabled,
        - whether re-initialization/retry is allowed,
        - what safe state the system remains in.
        — Documented in the header and D-020; rollback restores HSI 16 MHz,
        PLL/HSE off, HSE bypass cleared, prescalers /1, flash latency 0,
        caches/prefetch off, and leaves peripheral clock enables untouched;
        no automatic retry.
  - [x] Integrate the clock baseline with `BSP/NUCLEO_F446RE/` and/or the
        project composition root as appropriate; keep BSP board wiring only.
        — `BSP/NUCLEO_F446RE` owns the 168 MHz config; `main.c` and
        `test_baseline.c` call the platform clock API explicitly before any
        peripheral clock; `SystemInit` stays reset-clock-only.
  - [ ] Add the target verification path for the documented system frequency
        and clock read-back; record maintainer real-board evidence (UART or
        equivalent) without fabricating hardware observations. — Verification
        path is implemented (updated T3 checks init status, SYSCLK, HCLK,
        PCLK1, PCLK2 and README table); maintainer real-board flash/UART
        capture for firmware `0071` (CubeIDE) / `0C41` (Keil) is pending.
  - [x] Add host unit tests for any extracted pure clock-validation logic;
        keep HAL/register access out of host tests. — No pure clock logic was
        extracted; validation stays in the platform HAL and is exercised by
        target builds; host tests cover Common.
  - [x] Build clean in CubeIDE and Keil with 0 errors/0 warnings; record
        D-015 checksums. — CubeIDE HEX `0071`/ELF `E7A7` MATCH; Keil HEX
        `0C41`/AXF `438C` MATCH (collected before implementation commit
        `6c8e4da`; clean commit-state rebuild remains a P3 audit check).
  - [x] Update the affected architecture, layout, build, and project docs and
        decision log as needed.
- **Deliverables:** platform clock API and implementation, BSP/project
  integration, failure-behavior documentation, target verification evidence,
  tests, and updated docs.
- **Evidence:** clock-tree research citations (P0 and D-020); clean build
  logs/checksums; style/docs checks; target boot report still pending.
- **Exit criteria (M2-B):** clock initialization is explicit, documented, and
  returns a framework status; PLL lock/timeout is handled with no silent HSI
  fallback; failure behavior is documented for CPU clock, peripheral clocks,
  retry, and safe state; the board boots at the documented system frequency and
  is verified on target; RCC remains platform-specific and does not depend on
  HAL GPIO or upper layers.
- **Status:** In progress — implementation, build, and documentation complete;
  maintainer real-board flash/UART verification pending (no hardware
  observation has been claimed).

### Phase P3 — Review, audit, and close

- **Objective:** review the M2 implementation, audit M2-A and M2-B exit
  criteria with evidence, merge, tag, and close the task.
- **Entry criteria:** P1 and P2 exit criteria met.
- **Work breakdown:**
  - [ ] Review the diff against layer rules, status handling, context/
        blocking rules, ownership, tests, and docs.
  - [ ] Perform a separate solo self-review pass if no independent reviewer is
        available; record it as `solo self-review`, never independent.
  - [ ] Audit M2-A and M2-B exit criteria and the acceptance criteria in
        section 6 with concrete evidence.
  - [ ] Record D-015 checksum trailers on code/build-config commits.
  - [ ] Merge the task branch into `master` with `--no-ff` after audit PASS
        and maintainer authorization; create the annotated merge tag and the
        D-017 project tag if the Keil `modelversion_checksum` changed, with
        maintainer authorization.
  - [ ] Delete only this plan after merge confirmation, in a separate cleanup
        commit; leave the branch to the user.
- **Deliverables:** review/audit record, merged M2, authorized annotated tags,
  and closed M2.
- **Evidence:** review findings, dual-toolchain build evidence, target clock
  evidence, checksum trailers, merge/tag record.
- **Exit criteria:** audit PASS, merge complete, required tags created when
  authorized, plan cleaned up after merge confirmation.
- **Status:** Planned.

## 5. Stage gates

Every phase follows research → planning → implement → review → audit. Detailed
gate requirements and the audit-record template are in [STAGES.md](STAGES.md).

| Stage     | M2 evidence                                                   |
| --------- | ------------------------------------------------------------- |
| Research  | OD-02/OD-04 proposals, clock-tree citations, host test method |
| Planning  | This plan, API boundaries, failure policy, acceptance criteria|
| Implement | Common headers/tests and clock API/implementation              |
| Review    | Diff/layer/status/context/tests/docs review evidence          |
| Audit     | M2-A/M2-B exit-criteria evidence, target boot evidence        |

## 6. Deliverables and acceptance criteria

Deliverables:

- Common foundation headers and any minimal Common source files.
- Host tests for Common status/assert/helper behavior.
- Explicit platform clock API for NUCLEO-F446RE and BSP/project integration.
- Documented clock baseline and failure behavior.
- Target verification evidence.
- Updated rules/standards/docs and decision-log entries.
- Audit record and authorized merge/project tags.

Acceptance criteria:

1. OD-02 is resolved with maintainer approval and exactly one framework
   status type exists in Common.
2. The assertion/panic/configuration direction needed by M2-A is resolved
   with maintainer approval and documented.
3. Common compiles as C11 on host and STM32 target with 0 errors and the
   accepted warning baseline (0 warnings).
4. Host tests pass for status, assert/hook, and helper behavior.
5. No HAL interface defines a private status enum; the status contract is
   ready for the first HAL slice.
6. Clock initialization is an explicit platform API that returns the
   framework status and uses the imported RCC driver without adding vendor
   types to Framework headers.
7. PLL lock/timeout and clock-switch failures are handled with no silent
   fallback to HSI; failure behavior documents CPU clock, peripheral clocks,
   retry policy, and safe state.
8. The NUCLEO-F446RE boots at the documented system frequency and the result
   is verified on target with recorded evidence.
9. RCC remains platform-specific and does not depend on HAL GPIO or upper
   layers; no file under `Framework/` includes platform or vendor headers.
10. Documentation and decision records are updated; formatter, C style
    checker, self-tests, docs checks, and both toolchain builds pass.
11. D-015 checksum trailers accompany code/build-configuration commits; merge
    and D-017 project tags are created only when authorized.
12. Audit record is complete before close.

What must not happen:

- Creating a GPIO HAL or finalizing OD-01/OD-03 in M2.
- Exposing STM32, CMSIS, or vendor types in framework public headers.
- Adding dynamic allocation or mutable global state without a decision.
- Falling back silently to HSI when HSE/PLL configuration fails.
- Claiming hardware verification without a recorded board observation.

## 7. Evidence plan

- Baseline BR-19 builds from merged `master` in CubeIDE and Keil with
  checksums.
- Host compiler output and unit-test results for Common.
- CubeIDE and Keil clean build logs, sizes, warnings, and `Output/`
  checksum manifests after each firmware-affecting change.
- Clock-tree references (reference manual/datasheet/board manual sections)
  recorded in the P0 research note.
- Target boot/clock report and maintainer hardware evidence for M2-B.
- Style checker/formatter output, tool tests, `Tools/check_docs.py`, and
  `git diff --check`.
- Decision-log entries, commit checksum trailers, merge/tag records.

## 8. Risks, rollback, and dependencies

Risks:

- OD-02/OD-04 approval was pending and blocked P1 implementation; resolved
  2026-12-19 (D-018/D-019).
- Wrong PLL factors, flash wait states, or bus prescalers could produce an
  unstable or out-of-specification clock.
- Timeout behavior may depend on clock state; failure semantics must be
  verified and documented, not assumed. Failure recovery is implemented and
  documented; no hardware failure injection has been run yet.
- The NUCLEO-F446RE HSE path depends on MB1136 C-02+ solder bridges and the
  ST-LINK MCO 8 MHz clock; the M1 bench report did not record the board
  revision, so the real-board run must confirm the board revision and HSE
  bypass path.
- Host test tooling could drift from the future M4 CMake harness.
- Target hardware availability may delay M2-B verification.
- Scope creep into GPIO/HAL work belonging to M3.
- GCC and ARMClang differences in warnings or startup behavior; both
  maintained toolchains currently build with 0 errors/0 warnings.

Rollback:

- M2-A headers/sources are additive and can be reverted independently.
- M2-B clock code is platform-local; keep the existing startup/baseline path
  intact until the new clock API is verified, then switch integration in a
  separate commit.
- Revert isolated commits if needed; do not rewrite trunk history.

Dependencies:

- Maintainer approval of OD-02 and the OD-04 assertion/hook boundary —
  approved 2026-12-19 (D-018/D-019).
- NUCLEO-F446RE board and probe for M2-B target verification.
- CubeIDE and Keil maintained toolchains plus host C compiler.
- M1 baseline tag and checksums.

Decisions required before implementation:

- OD-02 framework status type name and enumerator set — resolved as
  `FW_Status_t` (D-018).
- OD-04 assertion/panic/timebase hook boundary for M2-A — resolved for
  assertion/panic (D-019); timebase/logging remain open for M3.
- Documented NUCLEO-F446RE clock frequency, PLL/flash/bus settings, and
  failure policy — resolved as 168 MHz HSE bypass (D-020).

## 9. Plan maintenance and lifecycle

- This plan is created before work starts and is the first commit of
  `feature/common-rcc-baseline`.
- The plan starts with audit `PENDING`; update phase status at phase
  boundaries and record evidence as work completes.
- The final accepted state records audit `PASS` and concrete evidence.
- Promote durable decisions and requirements to official docs or the decision
  log before plan cleanup.
- After merge confirmation, delete only this task's plan directory in a
  separate cleanup commit; leave branch deletion to the user.
- M2 is complete only when M2-A and M2-B are independently auditable and the
  M2 exit gate passes.

## 10. Review focus

- Layer boundaries and include isolation for Common and platform clock code.
- Single status type and status propagation.
- Assert/hook compile-out behavior and explicit configuration mechanism.
- Clock-tree arithmetic, timeout bounds, and failure/safe-state behavior.
- BSP/project ownership and composition root wiring.
- Host test coverage and target verification evidence.
- D-015/D-017 checksum and tag evidence.

## 11. Baseline record (BR-19)

Before any edit under `Framework/`, `Platform/`, or `Projects/`, the merged
`master` baseline was built from the unchanged working tree on 2026-12-19:

- Merge commit: `b01ba14f92a04dd97e18ca44ef903b61fed0319e`.
- CubeIDE clean build: 0 errors, 0 warnings; text 8880, data 0, bss 1568;
  `NUCLEO_F446RE_26121700_340B.hex` (`340B`),
  `NUCLEO_F446RE_26121700_2EEE.elf` (`2EEE`), `CHECKSUM MATCH (content)`.
- Keil clean rebuild: 0 errors, 0 warnings; Code 16116, RO-data 1612,
  RW-data 0, ZI-data 1096; `NUCLEO_F446RE_26121700_064B.hex` (`064B`),
  `NUCLEO_F446RE_26121700_3572.axf` (`3572`), `CHECKSUM MATCH (content)`.
- Both `build-info.json` files record the clean merge commit and model version
  `26121700`; no configuration-profile field is present.

### 11.1 M2 implementation build evidence (implementation commit `6c8e4da`)

- Implementation commit: `6c8e4da` on `feature/common-rcc-baseline`; docs
  commit `845fd49`; this plan update follows. Both `build-info.json` files
  recorded `dirty: true` when collected before the commit; a clean
  commit-state rebuild remains a P3 audit check.
- CubeIDE clean build twice (fresh workspace): 0 errors, 0 warnings; text
  13332, data 0, bss 1568; `NUCLEO_F446RE_26121700_0071.hex` (`0071`),
  `NUCLEO_F446RE_26121700_E7A7.elf` (`E7A7`), `CHECKSUM MATCH (content)`.
- Keil clean rebuild twice: 0 errors, 0 warnings; Code 19632, RO-data 1680,
  RW-data 0, ZI-data 1096; `NUCLEO_F446RE_26121700_0C41.hex` (`0C41`),
  `NUCLEO_F446RE_26121700_438C.axf` (`438C`), `CHECKSUM MATCH (content)`.
- Source list: CubeIDE and Keil include the new
  `Platform/.../HAL/stm32f4_hal_clock.c` and `BSP/NUCLEO_F446RE/bsp_nucleo_f446re.c`;
  Common headers are header-only and included by `test_baseline.c`.
- Static/host checks: `check_c_style.py` 53 files/0 violations;
  `fmt_c_style.py` 53 files/0 need formatting; host tests `common` and
  `common_assert_disabled` pass with host GCC 15.2.0
  (`-std=c11 -Wall -Wextra -Werror -pedantic`); `Tools/standards` 49 tests
  OK; `Tools/build` 7 tests OK; `Tools/check_docs.py` 61 Markdown files/273
  relative links, 0 broken/0 plan-policy; XML parse OK for `.project`,
  `.cproject`, `.uvprojx`; strict `arm-none-eabi-gcc -std=c11` syntax checks
  pass for `main.c` and new HAL/BSP/RCC sources.
- Target hardware: NOT YET RUN for the new clock firmware. The maintainer
  must flash the board and capture the updated T1-T6 report; T3 must show
  `init=ok sysclk=168000000 hclk=168000000 pclk1=42000000 pclk2=84000000`.

## 12. Audit record

- Date: pending (P3)
- Auditor: pending
- Review type: solo self-review planned; independent review not performed
- M2-A exit criteria: implementation/build/host-test evidence complete; P3
  audit pending
- M2-B exit criteria: implementation/build/README evidence complete; target
  real-board clock/boot capture pending
- CubeIDE build evidence: build PASS (0 errors/0 warnings, text 13332/data 0/
  bss 1568, `0071`/`E7A7` `CHECKSUM MATCH`, working tree dirty); target flash/
  run pending
- Keil build evidence: build PASS (0 errors/0 warnings, Code 19632/RO 1680/
  RW 0/ZI 1096, `0C41`/`438C` `CHECKSUM MATCH`, working tree dirty); target
  flash/run pending
- Target clock/boot evidence: pending maintainer real-board run
- Documentation updated: D-018/D-019/D-020, standards/error-handling,
  HAL design, C language standard, architecture, roadmap, baseline test
  README, Tools README updated; docs check PASS
- Commit/tag state: M2 implementation committed in `6c8e4da` (D-015 checksum
  trailers recorded); docs committed in `845fd49`; this plan commit follows;
  branch `feature/common-rcc-baseline` based on `master` `b01ba14`; no
  tag/merge/push yet; P2 hardware verification and P3 audit pending
- Result: **PENDING** (P3 review/audit not started)
