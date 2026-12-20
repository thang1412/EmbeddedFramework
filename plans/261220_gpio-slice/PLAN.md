# M3 — GPIO Vertical Slice Task Plan

- **Plan ID:** `261220_gpio-slice`
- **Task:** M3 — validate the layered architecture with a complete GPIO vertical slice
- **Status:** Active — P0 done; P1–P3 planned; implementation handoff ready
- **Owner:** maintainer
- **Task branch:** `feature/gpio-slice`
- **Stable trunk:** `master`
- **Started:** 2026-12-20
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

This plan is the first commit of the M3 task branch. Implementation commits
follow it.

## 1. Goal and success definition

Prove the Application → Manager → Device → HAL Interface → Platform backend →
MCU Driver architecture with one complete peripheral slice: GPIO.

Success means:

- `HAL_GPIO_Pin_t` and `HAL_GPIO_Config_t` are finalized with maintainer
  approval (OD-01 and OD-03);
- `Framework/Inc/hal/hal_gpio.h` defines the portable GPIO ops contract and
  inline dispatch helpers for `init`, `configure`, `write`, `read`, and
  `toggle`;
- the STM32F446RE GPIO HAL backend implements the contract over the imported
  register-level GPIO driver without leaking vendor types into `Framework/`;
- a fake GPIO ops table and host tests verify dispatch and device behavior;
- `Dev_LED` and `Dev_Button` are portable device modules; debounce uses only
  the caller-supplied `current_time_ms`;
- the NUCLEO-F446RE BSP supplies the board pin map and the project composition
  root wires clock, GPIO handles, BSP pins, and devices into a demo
  application;
- the target build flashes and demonstrates LED and button behavior on the
  board;
- decisions, docs, evidence, and audit records are complete before close.

M3 depends on M2-A Common and M2-B RCC baseline, both complete and merged in
`common-rcc-baseline`.

## 2. Scope and non-goals

In scope:

- `HAL_GPIO` interface, STM32F4 backend, fake ops table, and host tests.
- `Dev_LED` and `Dev_Button` device headers/implementations and host tests.
- NUCLEO-F446RE BSP GPIO pin map and board configuration for LD2 (PA5) and B1
  (PC13).
- Demo composition root in `Projects/NUCLEO_F446RE/Src/main.c` using the HAL
  and devices; wrappers keep exactly one active application source.
- Target build/flash/behavior verification and D-015 checksum evidence.
- Documentation, decision-log entries, and audit record.

Out of scope:

- GPIO interrupt/EXTI HAL callbacks (the imported driver retains EXTI support;
  a portable interrupt HAL contract is deferred until a later task requires
  it).
- Manager, Application layer framework modules, and other peripherals.
- CMake host build and CTest harness (M4-A); M3 extends the standalone host
  runner as needed.
- RTOS integration; M3 uses the bare-metal superloop with explicit task/ISR
  context documentation.
- New clock-tree changes; M2 clock baseline is reused.
- Hardware example rewrites or example hardware runs already waived.

## 3. Inputs and prerequisites

- M2 merged on `master` at `2483b57` with tags `common-rcc-baseline` and
  `NUCLEO_F446RE_26121700_0C41`; clean working tree.
- Common headers: `common_status.h`, `common_types.h`, `common_compiler.h`,
  `common_assert.h`.
- STM32F446RE platform HAL clock and RCC driver; BSP clock configuration.
- Imported GPIO driver:
  `Platform/STM32/STM32F4/STM32F446RE/Driver/Inc/stm32f446xx_gpio_driver.h`
  and its source.
- Existing project model contract (D-016): `MODEL_LED_COUNT=2`,
  `MODEL_BUTTON_COUNT=1`, `MODEL_FEATURE_LED_DRIVER=1`,
  `MODEL_FEATURE_BUTTON_DEBOUNCE=0` for NUCLEO_F446RE; `HOST_TEST` has counts
  and features 0. M3 enables button debounce for the NUCLEO demo and keeps
  host-test model flags aligned with the features exercised by host tests
  (resource counts remain 0 for HOST_TEST).
- Maintainer approved OD-01/OD-03/OD-04(M3)/OD-05 on 2026-12-20
  (D-021/D-022/D-023/D-024).
- NUCLEO-F446RE board with functioning HSE bypass clock (verified in M2) and
  LED/B1 pins.

BR-19 baseline from `master` `2483b57`: CubeIDE HEX `0071` / ELF `E7A7`
(text 13332, data 0, bss 1568); Keil HEX `0C41` / AXF `438C` (Code 19632,
RO-data 1680, RW-data 0, ZI-data 1096); both 0 errors/0 warnings,
`CHECKSUM MATCH (content)`.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, research, and OD approvals | OD-01/OD-03/OD-04(M3)/OD-05 approved; API and test design recorded | Done |
| P1 | HAL GPIO interface, STM32F4 backend, fake, host tests | Interface/backend/fake/tests complete with checks | Planned |
| P2 | Devices, BSP, demo composition root, target verification | Dev_LED/Dev_Button/BSP/demo build and real-board behavior verified | Planned |
| P3 | Review, audit, and close | Audit PASS, merge and authorized tags complete, plan closed | Planned |

### Phase P0 — Task setup, research, and decisions

- **Objective:** confirm requirements, resolve the open GPIO/timebase/RTOS
  decisions with the maintainer, and define the exact API and test plan.
- **Entry criteria:** M2 merged on `master`; clean baseline builds recorded.
- **Work breakdown:**
  - [x] Create the M3 task branch and commit this plan first.
  - [x] Record the BR-19 baseline from merged `master` in section 11.
  - [x] Read the roadmap M3 scope, HAL design, HAL API standard, error
        handling, architecture/dependency rules, imported GPIO driver, BSP,
        project model headers, and wrappers.
  - [x] Obtain maintainer approval for OD-01: opaque `HAL_GPIO_Pin_t`
        struct with `uint16_t port` and `uint16_t pin` fields; only platform
        backend and BSP interpret fields (D-021).
  - [x] Obtain maintainer approval for OD-03: explicit portable
        `HAL_GPIO_Config_t` per pin passed to `configure` with portable mode
        (input/output/alternate/analog), pull (none/up/down), speed
        (low/medium/high/very-high), output type (push-pull/open-drain), and
        `alternate_function` (0..15) fields (D-022).
  - [x] Resolve M3 scope of OD-04: defer timebase/logging contracts;
        `Dev_Button_Process` receives `current_time_ms` from the application;
        no framework `printf`/logging in M3 (D-023).
  - [x] Resolve OD-05: bare-metal superloop for M3 with documented
        task/ISR/blocking context and RTOS-friendly interfaces; no RTOS
        dependency (D-024).
  - [x] Record approved decisions in `Documents/07-decision-log.md`
        (D-021..D-024) and update `Documents/03-hal-design.md`,
        `Documents/08-roadmap.md`, and `Documents/01-architecture.md`.
  - [x] Define the exact GPIO HAL types/ops/dispatch signatures, STM32F4
        backend context and port mapping, fake GPIO behavior, and host test
        plan (see API/test design baseline below).
  - [x] Decide target verification/demo wiring: `Projects/NUCLEO_F446RE/Src/main.c`
        is the active demo composition root; the baseline test remains listed
        in both wrappers but excluded; document source-toggle steps.
  - [x] Decide model feature alignment: set
        `MODEL_FEATURE_BUTTON_DEBOUNCE=1` for NUCLEO_F446RE (LED driver is
        already 1); enable LED/button-debounce feature flags for HOST_TEST
        where host tests exercise them while keeping resource counts 0;
        update model headers/checksums in P2 if changed.
- **API/test design baseline (handoff contract):**
  - `Framework/Inc/hal/hal_gpio.h`: `HAL_GPIO_Pin_t { uint16_t port;
    uint16_t pin; }`; `HAL_GPIO_State_t { HAL_GPIO_LOW = 0, HAL_GPIO_HIGH }`;
    mode/pull/speed/output enums and `HAL_GPIO_Config_t` from D-022;
    `HAL_GPIO_Ops_t` with `init`, `configure`, `write`, `read`, `toggle`;
    `HAL_GPIO_Handle_t { const HAL_GPIO_Ops_t *ops; void *context; }`; inline
    dispatch helpers `HAL_GPIO_Init`, `HAL_GPIO_Configure`, `HAL_GPIO_Write`,
    `HAL_GPIO_Read`, `HAL_GPIO_Toggle` with full validation and NULL-op
    `FW_STATUS_NOT_SUPPORTED`.
  - Backend `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_gpio.{h,c}`:
    exports `STM32F4_GPIO_Ops`; exposes `STM32F4_GPIO_PortId_t` for BSP use;
    owns mapping to `GPIOA`..`GPIOH`; `init` enables the port clock via the
    imported driver; `configure` maps portable config to `GPIO_PinConfigSet`;
    read/write/toggle call the driver and map `Status_t` to `FW_Status_t`;
    validates context, port, pin (0..15), config, and output pointers.
  - Fake GPIO under `Tests/Unit/` records calls/configs, supports configurable
    statuses, and provides NULL ops for not-supported tests.
    `Tools/run_host_tests.py` is extended to compile tests from multiple
    framework/test sources with the needed include paths.
  - Device direction: `Dev_LED_Init(Dev_LED_t *led, HAL_GPIO_Handle_t *gpio,
    HAL_GPIO_Pin_t pin, HAL_GPIO_State_t active_state)` with
    `Dev_LED_On/Off/Toggle`; `Dev_Button_Init(Dev_Button_t *button,
    HAL_GPIO_Handle_t *gpio, HAL_GPIO_Pin_t pin,
    HAL_GPIO_State_t active_state, uint32_t debounce_ms)`,
    `Dev_Button_Process(Dev_Button_t *button, uint32_t current_time_ms)`, and
    a status-returning pressed-state query; debounce uses only injected time.
  - Target demo: `main.c` binds static GPIO handles/contexts to
    `STM32F4_GPIO_Ops`, configures BSP pins, initializes devices, and runs a
    bare-metal superloop with a millisecond timestamp supplied to the button
    device; CubeIDE/Keil source lists add `Framework/Src/dev` and
    `stm32f4_hal_gpio.c` and keep exactly one active application source.
- **Deliverables:** approved OD decisions, API/test plan, target verification
  approach, and updated decision/documentation records.
- **Evidence:** D-021..D-024 in `Documents/07-decision-log.md`; HAL design,
  roadmap open decisions, and architecture runtime wording updated; section 11
  baseline record.
- **Exit criteria:** OD-01/OD-03/OD-04(M3)/OD-05 approved; API and test plan
  recorded; no blocking question remains.
- **Status:** Done.

### Phase P1 — HAL GPIO interface, STM32F4 backend, fake, and host tests

- **Objective:** implement the portable GPIO contract, its STM32F4 backend,
  the fake implementation, and host tests.
- **Entry criteria:** P0 exit; decisions recorded; BR-19 baseline recorded.
- **Work breakdown:**
  - [ ] Implement `Framework/Inc/hal/hal_gpio.h`:
        - `HAL_GPIO_Pin_t`, `HAL_GPIO_State_t`, `HAL_GPIO_Config_t`, portable
          mode/pull/speed/output-type enums per approved OD-01/OD-03;
        - `HAL_GPIO_Ops_t` with `init`, `configure`, `write`, `read`,
          `toggle`;
        - `HAL_GPIO_Handle_t { const HAL_GPIO_Ops_t *ops; void *context; }`;
        - inline dispatch helpers `HAL_GPIO_Init`, `HAL_GPIO_Configure`,
          `HAL_GPIO_Write`, `HAL_GPIO_Read`, `HAL_GPIO_Toggle` with complete
          validation, NULL ops -> `FW_STATUS_NOT_SUPPORTED`, and output-only-
          on-success rules.
  - [ ] Implement `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_gpio.h`
        and `.c`:
        - backend context for one GPIO port and exported
          `const HAL_GPIO_Ops_t STM32F4_GPIO_Ops`;
        - translate portable pin/config fields to `GPIO_Handle_t` and
          `GPIO_PinConfigSet`/`GPIO_Init`/pin operations;
        - `init` enables the port clock through the MCU driver and validates
          the context; `configure` applies one pin without hidden state;
        - map driver `Status_t` to `FW_STATUS_*`; validate context/pin/config
          and return `FW_STATUS_INVALID_PARAM` or `FW_STATUS_NOT_SUPPORTED`
          where appropriate;
        - no Device/Manager/Application/BSP includes and no vendor types in
          Framework headers.
  - [ ] Implement a fake GPIO ops table under `Tests/Unit/` (for example
        `fake_hal_gpio.h/.c`) that records calls, supports configurable
        return statuses, and uses NULL entries to test
        `FW_STATUS_NOT_SUPPORTED`.
  - [ ] Add host tests for `hal_gpio.h` dispatch validation, configure,
        write, read, toggle, missing ops, and backend-independent behavior;
        keep register access out of host tests.
  - [ ] Ensure framework code remains C11-clean, follows the C standard and
        style checker/formatter, and contains no dynamic allocation, stdio,
        or mutable global state.
  - [ ] Run `Tools/run_host_tests.py`, tool tests, style checks, and docs
        checks; record evidence.
- **Deliverables:** `hal_gpio.h`, STM32F4 GPIO backend, fake GPIO, host
  tests, and any needed host-runner updates.
- **Evidence:** host test output, style checker/formatter output, target
  compile verification, docs checks.
- **Exit criteria:** GPIO HAL contract and fake pass host tests; backend
  compiles cleanly in target builds; `configure` exists in ops, dispatch,
  backend, and fake; missing operations return `FW_STATUS_NOT_SUPPORTED`.
- **Status:** Planned.

### Phase P2 — Devices, BSP, demo application, and target verification

- **Objective:** build portable LED/button devices, board pin map, demo
  composition root, and verify the slice on the real NUCLEO-F446RE.
- **Entry criteria:** P1 exit; decisions and API stable.
- **Work breakdown:**
  - [ ] Implement `Framework/Inc/dev/dev_led.h` and
        `Framework/Src/dev/dev_led.c`:
        - device stores a borrowed `HAL_GPIO_Handle_t *` and `HAL_GPIO_Pin_t`;
        - explicit init/on/off/toggle behavior with parameter validation and
          status propagation;
        - explicit active state supplied by BSP/project during initialization;
          NUCLEO LD2 is active high; error/status paths documented.
  - [ ] Implement `Framework/Inc/dev/dev_button.h` and
        `Framework/Src/dev/dev_button.c`:
        - device stores borrowed handle, pin, active level, and debounce
          state;
        - `Dev_Button_Process(Dev_Button_t *button, uint32_t current_time_ms)`
          performs deterministic debounce using only injected time and no MCU
          timer;
        - define/document pressed/released state access and edge-reporting
          needed by the demo; handle time wrap or document the contract.
  - [ ] Extend `BSP/NUCLEO_F446RE/bsp_nucleo_f446re.h/.c` with portable pin
        identities for LD2 (PA5, active high) and B1 (PC13, active low
        external pull-up), board defaults/config helpers, and any required
        port IDs from the platform GPIO backend header; keep BSP free of
        Device/Manager/Application includes.
  - [ ] Implement the demo composition root in
        `Projects/NUCLEO_F446RE/Src/main.c`:
        - clock init first (M2 API), bind static GPIO handles/contexts to
          `STM32F4_GPIO_Ops`, configure BSP pins through `HAL_GPIO_Configure`,
          initialize `Dev_LED`/`Dev_Button`;
        - bare-metal superloop supplies a millisecond timestamp to
          `Dev_Button_Process` and demonstrates LED output and button
          response; no framework printf/stdio.
  - [ ] Update CubeIDE `.cproject` and Keil `.uvprojx` source lists/include
        paths for `Framework/Src/dev`, `Platform/.../HAL/stm32f4_hal_gpio.c`,
        and the active demo source; keep exactly one application source active
        and leave the baseline test listed but excluded; update wrapper notes
        and test/baseline README as needed.
  - [ ] Add host tests for `Dev_LED` and `Dev_Button` using the fake GPIO:
        - LED init/on/off/toggle and error paths;
        - deterministic debounce with injected timestamps (bounce, press,
          hold, release, invalid params, long time gaps/time wrap);
        - verify device sources contain no MCU/platform/BSP includes.
  - [ ] Build clean in CubeIDE and Keil with 0 errors/0 warnings; record
        D-015 checksums; flash the demo on NUCLEO-F446RE and record real-board
        LED/button behavior evidence (maintainer run; do not fabricate).
  - [ ] Update affected docs/README and record evidence in this plan.
- **Deliverables:** `Dev_LED`, `Dev_Button`, BSP GPIO map, demo `main.c`,
  updated wrappers, host tests, target build/hardware evidence.
- **Evidence:** host tests, clean build logs/checksums, real-board LED/button
  observation record, docs checks.
- **Exit criteria:** M3 roadmap exit criteria 1–7 satisfied (see section 6);
  target builds and board behavior verified; D-015 evidence recorded.
- **Status:** Planned.

### Phase P3 — Review, audit, and close

- **Objective:** review the M3 implementation, audit acceptance criteria,
  merge, tag, and clean up the plan.
- **Entry criteria:** P1 and P2 exit criteria met.
- **Work breakdown:**
  - [ ] Review the diff against layer rules, status handling,
        task/ISR/blocking contract, ownership, tests, and docs.
  - [ ] Perform a separate solo self-review pass if no independent reviewer is
        available; record it as `solo self-review`, never independent.
  - [ ] Audit M3 exit criteria and section 6 acceptance criteria with
        concrete evidence.
  - [ ] Record D-015 checksum trailers on code/build-config commits.
  - [ ] Delete only this plan in a separate cleanup commit on the task branch
        before merging into `master` (current rules/standard; plan must not
        enter master).
  - [ ] Merge `feature/gpio-slice` into `master` with `--no-ff` after audit
        PASS and maintainer authorization; create the annotated merge tag and
        the D-017 project tag if the Keil `modelversion_checksum` changed,
        with maintainer authorization.
  - [ ] Leave branch deletion to the user.
- **Deliverables:** review/audit record, plan cleanup commit, merged M3,
  authorized annotated tags.
- **Evidence:** review findings, host/target build evidence, hardware
  observation, checksum trailers, merge/tag record.
- **Exit criteria:** audit PASS, plan removed before merge, merge complete,
  required tags created when authorized.
- **Status:** Planned.

## 5. Stage gates

Every phase follows research → planning → implement → review → audit. Detailed
gate requirements and the audit-record template are in [STAGES.md](STAGES.md).

| Stage     | M3 evidence                                                   |
| --------- | ------------------------------------------------------------- |
| Research  | OD-01/OD-03/OD-04/OD-05 proposals, driver/board research      |
| Planning  | This plan, HAL/config/device API design, test/verification plan |
| Implement | HAL, backend, fake, devices, BSP, demo, tests                 |
| Review    | Diff/layer/status/context/test/docs review evidence           |
| Audit     | Roadmap M3 exit criteria and acceptance criteria evidence     |

## 6. Deliverables and acceptance criteria

Deliverables:

- `Framework/Inc/hal/hal_gpio.h` and portable GPIO contract.
- STM32F4 GPIO HAL backend and fake GPIO ops table.
- `Framework/Inc/dev/dev_led.h` / `Src/dev/dev_led.c`,
  `Framework/Inc/dev/dev_button.h` / `Src/dev/dev_button.c`.
- NUCLEO-F446RE BSP GPIO pin map and demo composition root.
- Updated CubeIDE/Keil target source lists and host tests.
- Real-board LED/button verification evidence.
- Decision-log entries, updated docs, and audit record.

Acceptance criteria (roadmap M3 exit criteria 1–7 plus repository gates):

1. Device code contains no MCU, platform, or BSP include.
2. The same device logic passes host tests through a fake ops table.
3. The target build flashes and runs; LED and button behavior is observed on
   the board.
4. HAL status behavior matches the standard, including
   `FW_STATUS_NOT_SUPPORTED` for missing operations.
5. `configure` is implemented in the ops table, dispatch helper, STM32F4
   backend, and fake.
6. Debounce behavior is deterministic with injected time and does not depend
   on an MCU timer.
7. Pin/configuration decisions (OD-01, OD-03) and OD-04/OD-05 decisions are
   documented in official docs/decision log.
8. Framework layering rules hold: no platform/vendor includes in `Framework/`,
   no vendor types in framework public headers, no mutable global state or
   dynamic allocation without a decision.
9. C11 builds, style checker/formatter, host tests, tool tests, docs link
   checks, and both maintained toolchain builds pass.
10. D-015 checksum trailers are present on code/build-config commits; D-017
    project tags are created only when authorized.
11. Audit record is complete; plan is removed in a cleanup commit on the task
    branch before merge (plan does not enter `master`).

What must not happen:

- Leaking STM32 register/port/pin constants into `Framework/`.
- Hiding pin configuration in backend context or BSP global state.
- Calling a vendor timer or platform tick from device code.
- Adding `#ifdef TEST` or test-only branches in production sources.
- Using dynamic allocation or mutable globals without a decision.

## 7. Evidence plan

- BR-19 baseline build logs/checksums from `master` `2483b57`.
- Decision-log entries for OD-01, OD-03, OD-04 (M3 scope), OD-05.
- Host test output from `Tools/run_host_tests.py` and tool test suites.
- Style checker/formatter output and docs link checks.
- CubeIDE/Keil clean build logs, warnings, sizes, and `Output/` checksum
  manifests after each firmware-affecting change.
- Target flash/run evidence for LED/button demonstration; maintainer
  observation/capture with no fabricated claims.
- Commit checksum trailers, merge/tag records, and plan cleanup commit.

## 8. Risks, rollback, and dependencies

Risks:

- Open OD decisions block P1/P2; resolve and record them before coding.
- Config mapping between portable fields and STM32 driver register encodings
  could silently disagree; add host/fake tests and review mapping tables.
- GPIO driver read/status APIs return values without errors for invalid pins;
  the backend must validate before calling and map errors precisely.
- Target verification may be delayed by hardware access; do not mark P2 Done
  without recorded board behavior.
- Redefining the active application source could confuse baseline checks;
  keep exactly one active source and document source-toggle steps.
- Wrapper source-list drift between CubeIDE and Keil; verify both builds.
- Scope creep into EXTI callbacks or timebase/RTOS work.

Rollback:

- M3 additions are isolated to new HAL/dev/BSP/demo/test files and wrapper
  source entries; revert individual commits if needed.
- Keep the M2 baseline test and clock path available; do not alter M2 clock
  behavior.

Dependencies:

- Maintainer approval of OD-01, OD-03, OD-04 (M3 scope), and OD-05 —
  approved 2026-12-20 (D-021..D-024).
- NUCLEO-F446RE board and probe for target verification.
- CubeIDE and Keil maintained toolchains plus host GCC.
- M2 merged baseline (`common-rcc-baseline`) and checksum evidence.

Decisions required before implementation:

- OD-01 pin representation — resolved by D-021 (opaque `uint16_t` port/pin
  struct).
- OD-03 configuration semantics — resolved by D-022 (explicit per-pin config).
- OD-04 timebase/logging M3 scope — resolved by D-023 (deferred).
- OD-05 RTOS adoption — resolved by D-024 (bare-metal superloop).

## 9. Plan maintenance and lifecycle

- This plan is created before work starts and is the first commit of
  `feature/gpio-slice`.
- Update phase statuses at phase boundaries and record evidence as work
  completes; audit record starts `PENDING`.
- Promote durable decisions to official docs or the decision log before plan
  cleanup.
- Delete only this task's plan in a separate cleanup commit on the task branch
  before merging into `master`; the plan must not enter the trunk.
- Leave branch deletion to the user.
- M3 is complete only when all roadmap M3 exit criteria and repository gates
  pass and the plan is closed.

## 10. Review focus

- Pin/config portability across STM32F4 and future ESP32-S3 GPIO matrix.
- HAL dispatch validation, `NOT_SUPPORTED` behavior, and status mapping.
- Backend context/port mapping and clock initialization through the driver.
- Device purity: no MCU/platform/BSP includes, no hidden globals.
- Deterministic debounce with injected time; time-wrap behavior.
- BSP pin map correctness (PA5 LD2, PC13 B1 active-low).
- Composition root ownership/binding and active-source selection.
- Host test coverage, target hardware evidence, and checksum/tag evidence.

## 11. Baseline record (BR-19)

Before any edit under `Framework/`, `Platform/`, or `Projects/`, the merged
`master` baseline is recorded from `2483b57` on 2026-12-19:

- CubeIDE clean build: 0 errors, 0 warnings; text 13332, data 0, bss 1568;
  `NUCLEO_F446RE_26121700_0071.hex` (`0071`),
  `NUCLEO_F446RE_26121700_E7A7.elf` (`E7A7`), `CHECKSUM MATCH (content)`,
  `build-info` `dirty: false`.
- Keil clean rebuild: 0 errors, 0 warnings; Code 19632, RO-data 1680,
  RW-data 0, ZI-data 1096; `NUCLEO_F446RE_26121700_0C41.hex` (`0C41`),
  `NUCLEO_F446RE_26121700_438C.axf` (`438C`), `CHECKSUM MATCH (content)`,
  `build-info` `dirty: false`.
- M2 merged tags: `common-rcc-baseline`, `NUCLEO_F446RE_26121700_0C41`.

## 12. Audit record

- Date: pending
- Auditor: pending
- Review type: solo self-review planned; independent review not performed
- OD-01/OD-03/OD-04/OD-05 decisions: approved 2026-12-20 (D-021..D-024)
- HAL/backend/fake/host-test evidence: pending
- Device/BSP/demo evidence: pending
- CubeIDE build/target evidence: pending
- Keil build/target evidence: pending
- Target LED/button behavior evidence: pending
- Documentation updated: pending
- Commit/tag state: pending
- Result: **PENDING**
