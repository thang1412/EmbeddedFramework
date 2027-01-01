# M5-B UART HAL Task Plan

- **Plan ID:** `270101_m5b-uart`
- **Task:** Deliver the M5-B portable UART HAL contract, STM32F446RE backend, BSP wiring, and host/target verification on top of the M5-A timebase.
- **Status:** Audit
- **Owner:** maintainer
- **Task branch:** `feature/m5b-uart`
- **Stable trunk:** `master` (task branch starts from `c389e6d`)
- **Started:** 2027-01-01
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md) (M5-B)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **HAL standard:** [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md)
- **Error handling:** [../../standards/error-handling.md](../../standards/error-handling.md)

## 1. Goal and success definition

M5-B delivers a portable, timeout-bounded UART HAL contract in `Framework/` and
its first backend on STM32F446RE, using the M5-A platform timebase for
`timeout_ms`. Success is observable when:

- The framework compiles and is host-tested without platform/CMSIS/STM32/RTOS
  includes, with a fake backend and a shared conformance contract suite.
- The STM32F446RE backend passes host-side checks for its pure logic and builds
  in both maintained toolchains (CubeIDE and Keil) with the checksum
  reproducibility gate.
- A NUCLEO-F446RE integration test exercises the HAL through the ST-LINK
  virtual COM port (USART2) and the host captures real transmit/receive and
  timeout evidence on the connected board.
- Architecture/decision documentation records the accepted HAL UART contract
  and timeout-time-source decision.

The roadmap module name is "USART"; the portable contract is proposed as
`HAL_UART` because UART is the portable asynchronous-serial abstraction and the
HAL standard already uses `hal_uart.h` / `HAL_UART_*` as its naming example.
The STM32F4 implementation uses the existing USART driver.

## 2. Scope and non-goals

- **In scope:**
  - Portable `Framework/Inc/hal/hal_uart.h` contract: handle/ops/config,
    dispatch validation, status mapping, task/ISR context documentation, and
    `timeout_ms` semantics (`0`, `FW_WAIT_FOREVER`, finite wrap-safe).
  - Host fake ops and unit tests for the contract boundary.
  - Shared contract tests under `Tests/Contract/uart/` run against the fake
    ops (and any backend with a host seam).
  - Existing STM32F446RE USART driver review; minimal driver additions needed
    to let the HAL poll with a real millisecond timeout instead of the
    driver's fixed `USART_TIMEOUT_LOOPS` budget.
  - Platform-private active-timebase helper owned by the STM32F4 timebase
    provider, used by the HAL backend without including OS Interface or RTOS
    headers.
  - STM32F4 HAL UART backend `stm32f4_hal_uart.{h,c}` with explicit instance
    contexts, validation, rollback, and mapped statuses.
  - BSP NUCLEO-F446RE UART pin/resource wiring for USART2 (ST-LINK VCP) and
    USART1 pin identities.
  - Host tests for backend pure logic and driver changes where separable;
    target integration test on real hardware through USART2 VCP.
  - Wrapper/build updates for new platform sources, two-run checksum gate in
    both toolchains, documentation and decision log updates.
- **Out of scope (deferred):**
  - Asynchronous/interrupt-driven or DMA HAL UART operations and callbacks;
    the driver's existing IT/DMA APIs remain available but are not wrapped in
    M5-B.
  - LIN, SmartCard, IrDA, multiprocessor, RS-485 driver modes.
  - Device/Manager/application protocols above the byte-stream HAL (for
    example framing, console, modem command sets).
  - ESP32-S3 UART backend and CMake STM32 target (later milestones).
  - Any change to the M5-A TIM5 timebase design or OS Interface contracts.
- **Explicitly non-negotiable:** no framework header includes platform/vendor/
  RTOS headers; no dynamic allocation; no mutable global state; register
  access only in `Platform/**/Driver/` and `Platform/**/HAL/`; no commits,
  tags, pushes, or merges without authorization (except the branch push
  required by the authorized pre-merge gate when the maintainer approves it).

## 3. Inputs and prerequisites

### 3.1 Rules and architecture read for P0

- [../../rules/README.md](../../rules/README.md),
  [../../rules/team-loop.md](../../rules/team-loop.md),
  [../../rules/build-rules.md](../../rules/build-rules.md),
  [../../rules/plan-rules.md](../../rules/plan-rules.md).
- [../../Documents/Architecture/01-system-architecture.md](../../Documents/Architecture/01-system-architecture.md)
  (dependency matrix, composition/lifecycle order, ownership).
- [../../Documents/Architecture/02-hardware-abstraction.md](../../Documents/Architecture/02-hardware-abstraction.md)
  section 7: explicit `timeout_ms`, 0/forever/finite convention, platform-
  private timebase helper, no OS Interface/RTOS includes in HAL backends.
- [../../Documents/Architecture/04-execution-model.md](../../Documents/Architecture/04-execution-model.md):
  USART/SPI/I2C blocking transfer matrix (main/task allowed, ISR forbidden,
  bounded by `timeout_ms`, one operation per handle, non-reentrant).
- [../../Documents/Architecture/05-architectural-decisions.md](../../Documents/Architecture/05-architectural-decisions.md):
  D-021/D-022 (GPIO handle/config pattern), D-025 (context-first ops),
  D-026 (driver/HAL status mapping), D-027 (callback context), D-028 (poll
  budgets and SysTick ownership), D-039 (timebase/timeout convention),
  D-042 (lifecycle), D-044 (conformance tiers).
- [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md),
  [../../standards/error-handling.md](../../standards/error-handling.md),
  [../../standards/c-coding-standard.md](../../standards/c-coding-standard.md).

### 3.2 Existing code reviewed

- `Framework/Inc/hal/hal_gpio.h` — reference HAL contract, dispatch
  validation/NULL-op policy, handle/ops layout, docs.
- `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_gpio.{h,c}` — reference
  backend/context/status pattern.
- `Tests/Unit/fake_hal_gpio.{h,c}`, `Tests/Unit/test_hal_gpio.c`,
  `Tests/Contract/` — reference fake and contract-suite layout.
- `Platform/STM32/STM32F4/STM32F446RE/Driver/Inc/stm32f446xx_usart_driver.h`
  and `Src/stm32f446xx_usart_driver.c` — USART1/6 APB2, USART2/3/UART4/5 APB1;
  `USART_Init` enables the clock, disables UE, clears prior interrupts/state,
  programs CR1/CR2/CR3/BRR, and leaves UE disabled until
  `USART_PeripheralControl`; blocking `USART_SendData`/`USART_ReceiveData` use
  fixed `USART_TIMEOUT_LOOPS` poll budget; `USART_SendDataIT`/
  `ReceiveDataIT` need ISR routing through `USART_IRQHandling`; advanced modes
  and DMA helpers exist.
- `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_os_time_provider.{h,c}` —
  TIM5 singleton/context, critical snapshot and status mapping used by M5-A.
- `BSP/NUCLEO_F446RE/bsp_nucleo_f446re.{h,c}` — board pin identity pattern.
- `Tests/Integration/NUCLEO_F446RE/README.md` — USART1 PA9/PA10 AF7 is not
  wired to ST-LINK; ST-LINK VCP uses USART2 PA2/PA3; host previously
  enumerated ST-Link VCP as COM3; no `pyserial` in the host Python
  environment (host serial peer can use Windows PowerShell/.NET
  `System.IO.Ports.SerialPort` or a stdlib Win32 helper during verification).

### 3.3 P0 findings and constraints

1. `USART_SendData`/`USART_ReceiveData` cannot satisfy the HAL `timeout_ms`
   contract: their wait is a fixed count of SR polls (`USART_TIMEOUT_LOOPS`),
   not elapsed milliseconds, and they return no partial transfer count.
2. `USART_Init` leaves `UE=0`; the HAL configure path must enable the
   peripheral after pin mux configuration, and document that GPIO pins must be
   configured before enabling `UE`.
3. The driver's `USART_WORDLEN_*` documentation says "data bits, parity bit
   excluded", but the implementation treats hardware `M` as the frame word
   length: 8-bit word + parity yields 7 data bits and 9-bit word + parity
   yields 8 data bits (`usart_write_frame`/`usart_read_frame`). M5-B must map
   portable `data_bits`/`parity` explicitly (8 data + parity maps to the
   9-bit hardware word) and the driver review must fix the misleading comment
   or confirm the intended contract with tests.
4. The HAL synchronous path must not depend on interrupt routing
   (`USART_IRQHandling`) because no ISR vector composition exists in the
   framework yet; polling through driver primitives with the platform time
   helper is the minimal lawful path.
5. The existing driver's IT state and module clocks are mutable shared state;
   the backend must serialize access per instance and document task-only,
   non-reentrant operations.
6. Host Python has no `pyserial`; the bench has an ST-LINK VCP COM port
   (COM3 previously observed). Verification must use an actually opened COM
   port and captured bytes; if the port is unavailable the target hardware
   gate is blocked and reported, not fabricated.

### 3.4 Environment and baseline prerequisites

- Maintained STM32 toolchains: CubeIDE headless and Keil µVision, discovered
  via `Tools/build/build_project.py` / `Tools/build/build_project.bat`.
- Host toolchain: CMake/CTest/Ninja, host C compiler, Python on PATH.
- Hardware: connected NUCLEO-F446RE with ST-LINK/V2-1 and host COM port for
  USART2 VCP; SWD flashing through `Tools/hw/target.py`.
- BR-19 baseline: before editing `Platform/`, `Framework/`, or `Projects/`,
  build the unchanged branch tree in both maintained toolchains and record
  logs/checksums in P0 evidence.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, research, decisions, baseline | Plan committed; decisions approved; BR-19 baseline recorded | Done |
| P1 | Portable HAL UART contract, fake, unit/contract tests | Host CTest/style/docs pass; no platform includes | Done |
| P2 | USART driver review/primitives + platform time helper | Driver/provider host tests and style pass | Done |
| P3 | STM32F4 HAL UART backend + BSP + build wrappers | Backend host checks pass; CubeIDE/Keil two-run checksum match | Done |
| P4 | Target integration test, hardware evidence, docs | Real board USART2 VCP evidence captured; docs/links pass | Done |
| P5 | Review, audit, cleanup, pre-merge verification, merge | Audit PASS; cleanup commit; local+remote CI green on exact HEAD; merge authorized | In progress |

### Phase P0 — Task setup, research, decisions, baseline

- **Objective:** establish the task branch/plan, complete design research, get
  maintainer approval for the HAL/backend decisions, and record the BR-19
  baseline before code edits.
- **Entry criteria:** user authorization to continue M5-B; clean `master` at
  `c389e6d`.
- **Work breakdown:**
  - [x] Create branch `feature/m5b-uart` from `master` and write this plan.
  - [x] Read rules, standards, architecture, roadmap, driver, HAL/BSP, tests.
  - [x] Record findings/constraints in section 3.
  - [x] Obtain maintainer approval for decisions D-045 (contract naming/API),
        timeout time source, driver primitives, and target verification method
        (section 8.4). Maintainer approved all recommended options on
        2027-01-01: `HAL_UART` naming, sync-only API, platform-private active
        TIM5 helper + minimal non-blocking driver primitives, USART2 VCP +
        focused config scope.
  - [x] Record BR-19 unchanged baseline build result and checksums in both
        toolchains.
  - [x] Commit this plan as the first commit of the task branch (`a92b3dd`).
- **Deliverables:** this plan, decision approval record, baseline logs and
  checksums.
- **Evidence/verification:**
  - Plan commit: `a92b3dd` (`docs(plans): start M5-B UART HAL task plan`).
  - Baseline command run on `a92b3dd` with clean tree and fresh CubeIDE
    workspace: `Tools\build\build_project.bat --product NUCLEO_F446RE
    --toolchain all --runs 1 --require-clean` (log captured at
    `C:/Users/Welcome/AppData/Local/Temp/ef_m5b_baseline.log`).
  - CubeIDE: 0 errors, 0 warnings; `CHECKSUM MATCH (content)`;
    `NUCLEO_F446RE_26121700_7E48.hex` xor16=7E48,
    `NUCLEO_F446RE_26121700_8270.elf` xor16=8270;
    `Projects/NUCLEO_F446RE/CubeIDE/Output/checksum-compare.txt` refreshed.
  - Keil: 0 errors, 0 warnings; `CHECKSUM MATCH (content)`;
    `NUCLEO_F446RE_26121700_3230.hex` xor16=3230,
    `NUCLEO_F446RE_26121700_DA81.axf` xor16=DA81;
    `Projects/NUCLEO_F446RE/Keil/Output/checksum-compare.txt` refreshed.
  - `python Tools/check_docs.py`: 68 Markdown files, 532 relative links,
    0 broken, 0 plan-policy violations.
- **Exit criteria:** approvals recorded; baseline succeeds (or blocker
  recorded and edits do not start); plan committed before implementation.
- **Rollback:** if baseline fails or approval is withheld, stop before editing
  code; keep branch/plan and report blocker.
- **Status:** Done.

### Phase P1 — Portable HAL UART contract, fake, unit/contract tests

- **Objective:** define and test the framework-only UART contract with no
  platform dependency.
- **Entry criteria:** P0 exit criteria met; decisions D-045 approved.
- **Work breakdown:**
  - [x] Add `Framework/Inc/hal/hal_uart.h` with opaque handle
        `HAL_UART_Handle_t` (`ops` + `context`), `HAL_UART_Ops_t`
        (context-first `init`, `configure`, `write`, `read`), configuration
        struct (baud, direction/mode, data bits, parity, stop bits, hardware
        flow), dispatch functions with boundary validation, documented
        task/ISR/blocking behavior and output rules.
  - [x] Define `timeout_ms` behavior identically to the HAL standard:
        `0` = one immediate attempt; `FW_WAIT_FOREVER` = wait indefinitely;
        finite = wrap-safe deadline via `FW_TimeElapsedMs`/`FW_TimeReached`
        in the backend; document partial transfer counts (`transferred` /
        `received`) on OK and TIMEOUT.
  - [x] Add `Tests/Unit/fake_hal_uart.{h,c}` recording calls/config/results
        with injectable return statuses and transfer counts.
  - [x] Add `Tests/Unit/test_hal_uart.c` for dispatch boundary checks,
        NULL handle/ops, NULL-op `NOT_SUPPORTED`, config/output pointer
        validation, and fake call ordering.
  - [x] Add shared `Tests/Contract/uart/test_hal_uart_contract.c` using the
        `Tests/Contract` CMake helpers to verify validation, lifecycle,
        timeout status/count semantics, and isolation against the fake.
  - [x] Register new tests in `Tests/Unit/CMakeLists.txt` and
        `Tests/Contract/CMakeLists.txt`; keep root `CMakeLists.txt` wiring
        unchanged unless required.
  - [x] Add framework contract documentation (decision D-045 record and any
        needed HAL/standard cross-reference) without editing unrelated docs.
- **Deliverables:** `hal_uart.h`, fake, unit tests, contract test, CMake
  registration, D-045 decision entry.
- **Evidence/verification:** commit `688c120`; `cmake --preset host`,
  `cmake --build --preset host`, `ctest --preset host --output-on-failure`
  reported 15/15 passed at that boundary (later 16/16 with backend tests);
  `python Tools/standards/check_c_style.py --fix` 0 violations;
  `python Tools/check_docs.py` 68 files/532 links clean; maintainer D-045
  approval recorded in P0; Framework contract includes only Common types.
- **Exit criteria:** host tests pass; style/format checks pass; no changes
  outside P1 scope; contract/API review ready.
- **Rollback:** revert P1 commit on the task branch; no platform files
  touched.
- **Status:** Done.

### Phase P2 — USART driver review/primitives and platform-private time helper

- **Objective:** make the STM32F446RE USART driver safely usable by a
  millisecond-timeout HAL backend without using fixed driver poll budgets or
  ISR routing.
- **Entry criteria:** P1 complete; baseline recorded.
- **Work breakdown:**
  - [x] Review `stm32f446xx_usart_driver.{h,c}` for M5-B: blocking-loop
        contract, `USART_Init` cleanup/rollback, word-length/parity semantics,
        frame packing/unpacking, flag clearing, error flags (FE/NE/ORE/PE),
        and status mapping.
  - [x] Add minimal non-blocking driver APIs needed by HAL polling (for
        example flag query plus try-write-frame/try-read-frame with frame
        width/capacity outputs and explicit BUSY when the hardware is not
        ready); do not change existing public API behavior unless fixing a
        confirmed defect with tests and a documented decision.
  - [x] Fix confirmed driver defects/documentation (including the
        word-length/parity mismatch) with focused changes; keep driver APIs
        free of HAL/OS/platform-time dependencies.
  - [x] Add a platform-private active-timebase getter owned by the
        STM32F4 timebase provider (`stm32f4_os_time_provider.{h,c}`): returns
        the active TIM5 monotonic millisecond value under the existing
        critical snapshot, or an error when the timebase is not initialized;
        no new OS Interface API and no HAL include of OS Interface/RTOS.
        Backend-visible declaration is isolated in
        `stm32f4_hal_time.h` to avoid pulling OS adapter headers into HAL.
  - [x] Add/extend host tests under `Tests/Platform/STM32F446RE/` for pure
        driver framing/config logic and provider helper validation where
        possible; document target-only coverage for register paths.
  - [x] Update `Platform/STM32/STM32F4/STM32F446RE/Driver/README.md` and
        decision log as needed for driver changes and the platform-private
        helper.
- **Deliverables:** reviewed/updated USART driver, host tests, provider
  helper and tests, driver/provider documentation.
- **Evidence/verification:** commit `535b012`; host CTest 15/15 at that
  boundary; style/docs clean; `USART_GetFlagStatus`, `USART_TryWriteFrame`,
  `USART_TryReadFrame`, and `STM32F4_OsTime_GetActiveMs` validation tests
  passed; driver README updated with word-length/parity and polling
  semantics; target build verified in P3.
- **Exit criteria:** new driver primitives and helper behave as specified in
  host tests; driver public API docs and tests agree; no architectural
  boundary violation.
- **Rollback:** revert P2 commit; HAL contract from P1 remains independent.
- **Status:** Done.

### Phase P3 — STM32F4 HAL UART backend, BSP, build wrappers

- **Objective:** implement the STM32F4 UART HAL backend, bind BSP board pins,
  and pass both maintained toolchain builds with reproducible checksums.
- **Entry criteria:** P1 and P2 complete; baseline recorded; decisions D-045
  approved.
- **Work breakdown:**
  - [x] Add `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_uart.{h,c}`:
        explicit instance enum/context (one per USART instance), exported
        `STM32F4_UART_Ops`, context init helper, driver-to-HAL status mapping
        through the existing mapper, validation and staged output, critical/
        busy serialization, configure (pin mux precondition, driver init,
        `UE` enable/rollback), read/write polling loops using the platform-
        private active-timebase helper and `common_time` helpers, partial
        counts, error-flag cleanup/reporting, task-only/ISR-forbidden docs.
  - [x] Ensure finite timeouts without an active timebase fail with a
        documented status (`FW_STATUS_ERROR` or approved equivalent) rather
        than using an arbitrary loop count; `timeout_ms=0` and
        `FW_WAIT_FOREVER` behavior documented.
  - [x] Update `BSP/NUCLEO_F446RE/bsp_nucleo_f446re.{h,c}` with USART2 VCP
        pin config (PA2/PA3 AF7, push-pull, no pull, appropriate speed) and
        USART1 (PA9/PA10 AF7) pin identities/helpers following existing BSP
        style; no register access in BSP.
  - [x] Add backend host tests for pure config mapping/validation/status
        transitions (with test seams or small static helpers where lawful);
        otherwise record why register-level coverage is target-only.
  - [x] Update Keil/CubeIDE wrappers/source lists for any new platform source
        files; regenerate active-source selection if needed; never touch
        vendor files.
  - [x] Run clean builds in both toolchains (`build_project.py --toolchain
        all --runs 2`) and verify `Output/checksum-compare.txt` reports
        `CHECKSUM MATCH (content)` in both; record artifact/checksum evidence
        for D-015 trailers.
- **Deliverables:** backend source/header, BSP update, wrapper/source-list
  updates, host tests, two-run build evidence.
- **Evidence/verification:** commits `d8c594a` and `4e27440`; host CTest
  16/16 (including stub-driven `test_stm32f4_hal_uart`); CubeIDE two-run
  `CHECKSUM MATCH (content)` with `7E48` hex and `05CB` elf (final state
  also matched); Keil two-run `CHECKSUM MATCH (content)` with `0B45` hex and
  `2399` axf, 0 errors/0 warnings; `stm32f4_hal_uart.c` listed in Keil
  `Platform HAL`; `check_c_style.py`, naming test, and docs checks pass.
- **Exit criteria:** both maintained toolchains build with 0 errors and
  accepted warning baseline; two independent clean builds match; host tests
  pass; layer boundaries hold.
- **Rollback:** revert P3 commit; P1/P2 stay usable; wrappers return to
  previous source list.
- **Status:** Done.

### Phase P4 — Target integration test, hardware verification, documentation

- **Objective:** prove the HAL on real NUCLEO-F446RE hardware through USART2
  VCP and finish durable documentation.
- **Entry criteria:** P3 complete; board connected; host COM port available.
- **Work breakdown:**
  - [x] Add `Tests/Integration/NUCLEO_F446RE/test_uart.c` selected via the
        active-source workflow: initialize clock/timebase, configure BSP
        USART2 GPIO pins via HAL GPIO, initialize HAL UART backend, run
        validation/uninitialized/timeout/finite-timeout checks, transmit a
        banner, echo/validate host bytes, indicate PASS/FAIL on LD2; keep main
        firmware baseline unchanged.
  - [x] Update active-source selection/wrappers for the new integration test;
        update `Tests/Integration/NUCLEO_F446RE/README.md` with test steps,
        host serial procedure, COM port settings (115200 8N1), and expected
        output.
  - [x] Flash the built integration test with `Tools/hw/target.py flash
        ... --confirm`; open the actual ST-LINK VCP COM port from the host,
        capture banner/echo/timeout evidence, verify PASS LED/state, and
        record commands/outputs (including any register checks such as
        USART2 `CR1`/`BRR` if useful).
  - [x] Update durable docs: `Documents/Architecture/05-architectural-
        decisions.md` (D-045 and any driver/time-source decision), relevant
        architecture/HAL/README/roadmap wording if needed; keep official
        files plan-agnostic and links valid.
  - [x] Run `python Tools/check_docs.py` and all static/style checks.
- **Deliverables:** integration test, README procedure, hardware evidence,
  docs/decision updates.
- **Evidence/verification:**
  - Commits `4e27440` and `e9c4c8d`; selected target `test_uart.c` built in
    both toolchains: CubeIDE `NUCLEO_F446RE_26121700_4070.hex` /
    `NUCLEO_F446RE_26121700_D0E8.elf`; Keil `NUCLEO_F446RE_26121700_4477.hex`
    / `NUCLEO_F446RE_26121700_1B0D.axf`; 0 errors/0 warnings.
  - Probe evidence: ST-LINK SN `066FFF484978525067023831`, FW `V2J48M35`,
    Board `NUCLEO-F446RE`, Device ID `0x421`, Rev A, voltage 3.25 V.
  - Flash command: `python Tools/hw/target.py flash
    "Projects/NUCLEO_F446RE/CubeIDE/Output/NUCLEO_F446RE_26121700_4070.hex"
    --confirm` -> `Flash result: SUCCESS (programmer exit code 0; verification
    requested)` / `Download verified successfully`.
  - Independent-review fixes were re-verified on hardware: rebuilt test_uart
    CubeIDE `NUCLEO_F446RE_26121700_7A4F.hex` / `_C6D0.elf` and Keil
    `NUCLEO_F446RE_26121700_493E.hex` / `_24BE.axf` (0/0); flashed `7A4F.hex`
    with verify OK; host output repeated `PROMPT_CAPTURED=NUCLEO-F446RE UART
    HAL READY`, `ACK_CAPTURED=NUCLEO-F446RE UART HAL READY<CR><LF>GO<CR><LF>`,
    `SENT_ASCII=NUCLEO-UART-ECHO`, `ECHO_ASCII=NUCLEO-UART-ECHO`,
    `ECHO_HEX=4E 55 43 4C 45 4F 2D 55 41 52 54 2D 45 43 48 4F`,
    `HOST_UART_CHECK=PASS`; `CR1=0x0000200C`, `BRR=0x0000016C` unchanged.
  - Host peer (Windows PowerShell `.NET SerialPort`, temporary script outside
    the repo) on COM3 115200 8N1: captured `PROMPT_CAPTURED=NUCLEO-F446RE UART
    HAL READY`, `ACK_CAPTURED=NUCLEO-F446RE UART HAL READY<CR><LF>GO<CR><LF>`,
    sent `NUCLEO-UART-ECHO`, echoed `ECHO_ASCII=NUCLEO-UART-ECHO`,
    `ECHO_HEX=4E 55 43 4C 45 4F 2D 55 41 52 54 2D 45 43 48 4F`,
    `HOST_UART_CHECK=PASS`.
  - SWD register evidence: USART2 `CR1` (0x4000440C) = `0x0000200C`
    (UE/TE/RE set, M=0, PCE=0), `BRR` (0x40004408) = `0x0000016C` (42 MHz /
    115200, 16x oversampling).
  - LD2 PASS pattern sampled through GPIOA IDR (0x40020010) PA5: observed
    toggles at ~0.45-0.68 s sample intervals consistent with 500 ms on/off,
    distinct from the 100 ms FAIL pattern.
  - Main target restored with `select_active_source.py --main`; final two-run
    builds matched: CubeIDE `7E48` hex / `05CB` elf, Keil `0B45` hex / `16AB`
    axf (after review fixes; earlier `2399` axf before), both `CHECKSUM MATCH
    (content)`, 0 errors/0 warnings.
  - `python Tools/check_docs.py`: 68 files, 532 links, 0 broken/plan-policy
    violations; style 95 files 0 violations; naming test OK; all Python tool
    test scripts OK (build_project, checksum_trailer, select_active_source,
    stage_artifacts, hw target, logic_sr, check_c_naming, check_c_style,
    fmt_c_style).
- **Exit criteria:** hardware evidence captured on real board; docs consistent
  and checks pass; no untracked build artifacts committed.
- **Rollback:** revert P4 test/docs commit; P1-P3 code remains.
- **Status:** Done.

### Phase P5 — Review, audit, cleanup, pre-merge verification, merge

- **Objective:** independently review/audit all acceptance criteria, delete
  the plan in a cleanup commit, pass local and remote verification on the
  exact HEAD, then merge with maintainer authorization.
- **Entry criteria:** P4 complete; implementation checkboxes complete.
- **Work breakdown:**
  - [x] Prefer independent reviewer; otherwise perform a separate solo
        self-review pass and label it "solo self-review" (never independent).
        Focus: layer/dependency rules, status/timeout/partial-count semantics,
        task/ISR context, ownership/rollback, driver changes, BSP, tests,
        docs, build wrappers. Independent review completed on HEAD `8e96122`
        with verdict APPROVE WITH FIXES; all findings resolved in `17e5844`.
  - [x] Resolve or explicitly accept review findings with maintainer; rerun
        affected checks after fixes.
  - [x] Audit every acceptance criterion in section 6 with captured evidence;
        record `PASS`/`FAIL` and evidence pointers in this plan (before
        cleanup).
  - [ ] Promote final durable decisions/docs; delete only this task's plan
        directory in a separate cleanup commit on `feature/m5b-uart`; never
        delete another plan; never delete the branch.
  - [ ] Pre-merge verification gate (BR-20/TL-08): on the exact final
        task-branch HEAD including cleanup commit, run local verification
        (host CMake/CTest, style/docs/Python checks, static checks, and
        required maintained builds/checksum gates), push the task branch
        (when authorized) and wait until all required GitHub Actions jobs on
        that exact HEAD succeed; record run ID/URL/results. Do not merge into
        `master` first; repeat verification if HEAD changes.
  - [ ] With maintainer authorization, merge `feature/m5b-uart` into
        `master` with `--no-ff`, push `master`, record post-merge CI run as
        confirmation only, and leave the branch in place. No tags unless
        explicitly authorized.
- **Deliverables:** review/audit record (in plan history before cleanup),
  cleanup commit, local/remote CI evidence, merge commit, final report.
- **Evidence/verification:** review notes/findings disposition, audit table,
  exact HEAD hashes, CI run IDs/URLs, final `git status`/log, branch list.
- **Exit criteria:** audit PASS; cleanup commit done; local + remote CI green
  on exact merged HEAD before merge; merge authorized/complete; branch kept.
- **Rollback:** do not merge on any failure; fix on branch and rerun gates.
- **Status:** Planned.

## 5. Stage gates

```text
Task start -> Research -> Planning -> Implement -> Review -> Audit
           -> Plan cleanup -> Pre-merge verification (local + remote)
           -> Merge or formal close
```

- P0 must finish research, decisions approval, and baseline before any code
  edit under `Platform/`, `Framework/`, or `Projects/`.
- Review cannot be closed by the author alone unless documented as "solo
  self-review".
- Audit is `PENDING` until P5 evidence is complete; phase status changes only
  at phase boundaries.
- Plan cleanup is a separate commit; the plan must not enter `master`.
- Pre-merge verification is mandatory on the exact task-branch HEAD to be
  merged (including cleanup commit): local verification AND remote GitHub
  Actions green before merge. A local-only/offline exception requires an
  explicit maintainer waiver recorded here. Never merge first and run remote
  CI only on `master`.

## 6. Deliverables and acceptance criteria

### Deliverables

- `Framework/Inc/hal/hal_uart.h` portable contract.
- `Tests/Unit/fake_hal_uart.{h,c}`, `Tests/Unit/test_hal_uart.c`,
  `Tests/Contract/uart/test_hal_uart_contract.c`, plus CMake registration.
- Reviewed/extended STM32F446RE USART driver and host tests.
- Platform-private active-timebase helper in STM32F4 provider and tests.
- `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_uart.{h,c}` backend.
- NUCLEO-F446RE BSP UART pin/resource update.
- Target integration test `Tests/Integration/NUCLEO_F446RE/test_uart.c` and
  README procedure.
- Build-wrapper updates and two-run checksum evidence for both maintained
  toolchains.
- Decision log entry D-045 and updated durable docs.

### Acceptance criteria

1. `Framework/` UART contract has no platform/CMSIS/STM32/vendor/RTOS
   includes and no MCU-specific types; dispatch validates handle/ops/config/
   output pointers and follows the framework status taxonomy.
2. `HAL_UART` operations document task/ISR context and blocking behavior:
   task-only, non-reentrant, one outstanding operation per handle; ISR calls
   rejected/documented as not allowed.
3. `timeout_ms` honors `0` (single immediate attempt), `FW_WAIT_FOREVER`
   (wait indefinitely), and finite wrap-safe deadline via authoritative time
   helpers; finite timeout without active platform timebase fails explicitly
   (never silently uses a fixed poll budget).
4. Partial transfers report actual `transferred`/`received` counts with
   `FW_STATUS_TIMEOUT` and documented output rules; invalid parameters do not
   partially configure hardware or write outputs.
5. STM32F4 backend maps driver statuses correctly, serializes per instance,
   rolls back failed configure, enables `UE` only after validation/pin mux
   precondition, and leaves no hidden mutable global state.
6. Driver additions are minimal, documented, test-covered where host-testable,
   and do not break existing driver APIs/TIM5 coexistence.
7. BSP provides USART2 VCP and USART1 board pin identities without register
   access or HAL dependency inversion.
8. Host CTest (including new unit/contract tests), style/format, naming,
   docs-link, Python, and layer checks pass.
9. Both maintained toolchains build 0 errors with accepted warning baseline;
   two independent clean builds produce `CHECKSUM MATCH (content)` in both
   `Output/checksum-compare.txt` files.
10. Real NUCLEO-F446RE USART2 VCP test captures banner and host echo bytes
    with the expected timeout behavior and PASS indication; evidence is
    recorded honestly (blocked if hardware unavailable).
11. Review and audit records are complete; plan cleanup commit follows audit
    PASS; local and remote CI on the exact final branch HEAD pass before
    merge; branch remains in place.

### What must not happen

- Do not modify vendor files, delete/rewrite user work, or delete branches.
- Do not add dynamic allocation, hidden mutable global state, register access
  outside `Platform/**/Driver/`/`Platform/**/HAL/`, or platform includes in
  `Framework/`.
- Do not declare M5-B complete without real hardware evidence (or an explicit
  recorded blocker/waiver) and without the pre-merge remote CI gate.
- Do not create commits/tags/pushes beyond the explicitly authorized workflow
  steps; do not tag releases without authorization.

## 7. Evidence plan

- Local static/style/docs/Python checks: record exact commands/output in P1-P4
  and pre-merge gate.
- Host: `cmake --preset host`, `cmake --build --preset host`,
  `ctest --preset host --output-on-failure` (record test count and failures=0).
- Platform: `Tests/Platform/STM32F446RE/` host tests via CTest.
- Maintained builds: `Tools\build\build_project.bat --product NUCLEO_F446RE
  --toolchain all --runs 2` (or documented equivalent) before edits (baseline)
  and after P3/P4 changes; capture artifact names, `checksum-compare.txt`
  content, build logs, and D-015 checksum trailers.
- Hardware: `python Tools/hw/target.py flash <hex/elf> --confirm`; COM port
  open at 115200 8N1; capture transmitted/received bytes and timing; observe
  LD2 PASS/FAIL and optionally `read32` USART2 registers. Record board
  identity/USB serial evidence from `target.py info`.
- CI: push task branch only when authorized; capture GitHub Actions run
  ID/URL, commit SHA, jobs and conclusions on exact final branch HEAD; record
  post-merge master run separately as confirmation.
- Cleanup: `git show --stat` of audit/cleanup commits; verify plan deleted from
  branch HEAD and never present in `master`.

## 8. Risks, rollback, and dependencies

### Risks

- **Driver semantic mismatch**: parity/word-length documentation vs
  implementation may cause wrong frame widths; mitigate with explicit mapping
  tests and driver review; if parity behavior becomes ambiguous, limit M5-B
  config to verified combinations and record deferral.
- **Timebase dependency**: finite HAL timeouts require initialized TIM5
  provider; target test/lifecycle order must initialize timebase before timed
  UART calls; if not active, operations return documented error rather than
  hanging.
- **Interrupt/DMA interaction**: existing driver IT APIs share state; keep
  HAL synchronous path polled and document no concurrent IT/DMA use on the
  same instance in M5-B.
- **Hardware host serial variability**: COM port may be absent/busy or VCP
  driver may fail; verify with actual open/read/write; if blocked, record
  blocker and do not claim pass.
- **Build wrapper/source discovery**: new `.c` files must be added correctly
  to Keil project/CubeIDE build; use selector/build scripts and verify both
  toolchains; avoid stale workspace/IDE-local artifacts.
- **Scope creep**: IT/DMA/advanced UART modes deferred; keep changes focused.
- **Review independence**: no independent reviewer available may require
  documented solo self-review; label honestly.

### Rollback

- Each phase is a separate commit/change set; revert the phase or fix forward
  on the task branch. Do not merge until all gates pass. Preserve branch and
  uncommitted user work; never force-push/delete branch.

### Dependencies

- M5-A OS Time/TIM5 provider merged at `c389e6d`; D-039/D-042 constraints.
- Existing GPIO HAL/BSP/driver/test patterns.
- Maintained toolchains and NUCLEO-F446RE board/COM port for build/hardware
  evidence.

### Decisions required before implementation (maintainer approval)

| ID | Decision | Proposed recommendation | Alternative |
| -- | -------- | ----------------------- | ----------- |
| D-045a | Contract naming | `HAL_UART` / `hal_uart.h` portable async-serial contract; STM32 backend uses USART driver | `HAL_USART` / `hal_usart.h` |
| D-045b | M5-B API surface | Synchronous `init`, `configure`, `write`, `read` with explicit `timeout_ms` and required `transferred`/`received` output; no async/IT/DMA callbacks yet | Include async callback API now |
| D-045c | Timeout time source + driver primitives | Add platform-private active-TIM5 millisecond getter owned by provider; add minimal non-blocking driver frame/flag primitives after review; HAL backend computes wrap-safe deadlines (finite timeout requires active timebase) | Reuse driver fixed-loop blocking functions (not compliant) or couple HAL to IT ISR routing |
| D-045d | Target verification/BSP | BSP adds USART2 VCP (PA2/PA3 AF7) and USART1 pin identities; target test uses USART2 VCP COM3 with host serial peer and LD2 PASS/FAIL | USART1 external adapter only |
| D-045e | M5-B configuration scope | Support 8 data bits with none/even/odd parity and 1/2 stop bits (reject unsupported values/combinations explicitly); defer 9-bit, 0.5/1.5 stop, LIN/SmartCard/IrDA/multiprocessor/DMA/IT | Broader full-feature wrapper in M5-B |

Approval of this plan's P0 decisions is required before P1 implementation.
After approval, record the durable decision in
`Documents/Architecture/05-architectural-decisions.md` as D-045 (and update
any affected architecture/standard docs).

## 9. Plan maintenance and lifecycle

- This plan is the first commit on `feature/m5b-uart`; implementation commits
  follow it.
- Phase statuses update only at phase boundaries; audit starts `PENDING`.
- Final accepted state records audit `PASS`, review disposition, local/remote
  CI evidence, and cleanup/merge outcome in this plan before the cleanup commit
  deletes the plan directory.
- Durable decisions and docs are promoted before deletion; the plan must not
  enter `master`.
- Branch deletion is the maintainer's decision; automation leaves
  `feature/m5b-uart` in place.

## 10. Audit record

- **Audit status:** PASS
- **Reviewer:** independent reviewer agent (`a767dbc0b414630e1`), fresh context,
  reviewed `master..feature/m5b-uart` at HEAD `8e96122`; verdict APPROVE WITH
  FIXES, no functional blocker. Author is not the reviewer.
- **Findings and disposition (all fixed in `17e5844`):**
  1. **Important — configure failure-state contract inconsistent:** invalid
     config left old config active while unrepresentable baud disabled the
     peripheral; BUSY status omitted from docs. Fixed by pre-validating baud
     representability (`USART_ComputeBRR` against read-back PCLK) before
     hardware mutation, keeping previous config active for all pre-apply
     failures, documenting BUSY and apply-stage rollback, and adding host
     tests for invalid/unrepresentable/busy configure after a successful
     configure.
  2. **Important — `USART_TryReadFrame` overwrote `data` on error despite
     header promise:** fixed to unpack into a local frame buffer and copy to
     caller `data` only on success; updated driver README.
  3. **Nit — duplicate `@retval FW_STATUS_ERROR` in `HAL_UART_Read`:** merged
     into one accurate retval.
  4. **Nit — `USART_GetFlagStatus` multi-flag semantics wording:** corrected
     to state shared primitive returns FLAG_SET when any selected bit is set.
  5. **Nit — 32-bit host wrap in huge-length host tests:** guarded with
     `#if SIZE_MAX > 0xFFFFFFFFUL`.
  6. **Nit — PR-09 contract-suite binding:** STM32 backend conformance uses
     equivalent stub-driven platform tests plus target integration; durable
     rationale recorded in D-045 consequences (shared-suite backend binding
     deferred until host-compilable driver seams exist).
  7. **Nit — plan hygiene:** D-045e scope wording aligned to approved 8-data-
     bit-only scope; cleanup commit deletes this plan directory and resets
     `plans/README.md` active-plan entry to `_none_`.
- **Post-fix local verification:** `cmake --preset host`/build/`ctest --preset
  host --output-on-failure` 16/16 passed; `check_c_style.py --fix` 95 files 0
  violations; `check_docs.py` 68 files/532 links clean; naming test 14 tests
  OK; all 9 Python tool test scripts OK; CubeIDE and Keil two-run builds 0
  errors/0 warnings with `CHECKSUM MATCH (content)` (`7E48` hex/`05CB` elf;
  `0B45` hex/`16AB` axf); target test built both toolchains and hardware VCP
  handshake/echo passed again on final code (evidence in P4).
- **Acceptance criteria evidence (section 6):**
  1. Framework-only UART contract, Common includes, dispatch validation: P1
     `688c120`, `test_hal_uart`/`test_hal_uart_contract` 16/16 CTest, naming
     and include boundary checks.
  2. Task/ISR/non-reentrant/blocking docs: `hal_uart.h` ops and dispatch
     docs; D-045; backend busy acquire/release tests.
  3. `timeout_ms` 0/forever/finite wrap-safe and inactive timebase error:
     `test_stm32f4_hal_uart` timeout tests (0/partial/TC/finite/forever/
     inactive timebase), `test_uart.c` hardware 0/20 ms checks.
  4. Partial counts and unchanged outputs: unit/contract tests, backend stub
     tests, host/hardware timeout evidence.
  5. Backend validation/serialization/rollback/preconditions: `17e5844`
     prevalidation + tests; P4 hardware CR1/BRR evidence.
  6. Driver minimal primitives/test coverage/Docs/TIM5 coexistence: P2
     `535b012`, `17e5844`, driver README, provider helper tests.
  7. BSP USART2/1 pins no register access: `bsp_nucleo_f446re.{h,c}` P3,
     target test PA2/PA3 AF7 usage.
  8. Host CTest, style, naming, docs, Python, layer checks: all listed in
     post-fix verification above; additional Python tool test outputs OK.
  9. Both toolchains 0 errors/0 warnings and two-run checksum match: evidence
     above and P3/P4 builds.
  10. Real NUCLEO-F446RE USART2 VCP banner/echo/timeout/PASS evidence: P4
      hardware evidence (4070 and final 7A4F flashes), host log, CR1/BRR,
      LD2 PA5 sample pattern.
  11. Review/audit/cleanup/pre-merge/merge: review and audit PASS recorded
      here; cleanup commit, local + remote CI on exact cleanup HEAD, and merge
      authorization/result recorded in the merge commit/final report because
      this plan is deleted in the cleanup commit before the pre-merge gate.
- **Open/blocking items:** none for implementation; plan cleanup and
  BR-20/TL-08 exact-HEAD local + remote verification remain before merge and
  are performed after this audit entry is committed.
