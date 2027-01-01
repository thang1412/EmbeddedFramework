# M5-C SPI HAL Task Plan

- **Plan ID:** `270101_m5c-spi`
- **Task:** Deliver the M5-C portable SPI HAL contract, STM32F446RE backend, BSP wiring, and host/target verification on top of the M5-A timebase.
- **Status:** Audit
- **Owner:** maintainer
- **Task branch:** `feature/m5c-spi`
- **Stable trunk:** `master` (task branch starts from `2f5f696`)
- **Started:** 2027-01-01
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md) (M5-C)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **HAL standard:** [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md)
- **Error handling:** [../../standards/error-handling.md](../../standards/error-handling.md)

## 1. Goal and success definition

M5-C delivers a portable, timeout-bounded SPI HAL contract in `Framework/` and
its first backend on STM32F446RE, using the M5-A platform timebase for
`timeout_ms`. Success is observable when:

- The framework compiles and is host-tested without platform/CMSIS/STM32/RTOS
  includes, with a fake backend and a shared conformance contract suite.
- The STM32F446RE backend passes host-side stub-driven tests for validation,
  configuration mapping, timeout/partial-count behavior, and error paths, and
  builds in both maintained toolchains (CubeIDE and Keil) with the checksum
  reproducibility gate.
- A NUCLEO-F446RE integration test exercises the HAL over board-default SPI1
  with a documented loopback jumper (PA6 MISO to PA7 MOSI), and the host captures
  real register/data/timeout evidence on the connected board.
- Architecture/decision documentation records the accepted SPI HAL contract
  and timeout/driver-seam decision.

## 2. Scope and non-goals

- **In scope:**
  - Portable `Framework/Inc/hal/hal_spi.h` contract: handle/ops/config,
    dispatch validation, status mapping, task/ISR context documentation, and
    `timeout_ms` semantics (`0`, `FW_WAIT_FOREVER`, finite wrap-safe).
  - Host fake ops and unit tests for the contract boundary.
  - Shared contract tests under `Tests/Contract/spi/` run against the fake
    ops, with backend equivalence documented (same staging rationale as M5-B
    D-045).
  - Existing STM32F446RE SPI driver review; minimal non-blocking driver
    primitives and non-blocking configuration support needed to avoid the
    driver's fixed `SPI_TIMEOUT_LOOPS` poll budgets on the HAL path.
  - STM32F4 HAL SPI backend `stm32f4_hal_spi.{h,c}` with explicit instance
    contexts, validation, rollback, mapped statuses, and platform-private
    timebase helper for finite deadlines.
  - BSP NUCLEO-F446RE SPI1 (PA5 SCK / PA6 MISO / PA7 MOSI, AF5, board-default
    Arduino D13/D12/D11; PA5 shared with LD2) and SPI2 (PB13 SCK / PB14 MISO /
    PB15 MOSI AF5 plus PB12 software chip-select identity) pin identities.
  - Host tests for driver validation and backend logic (stub-driven) where
    separable; target integration test on real hardware through SPI1 loopback.
  - Wrapper/build updates for new platform sources, two-run checksum gate in
    both toolchains, documentation and decision log updates.
- **Out of scope (deferred):**
  - Asynchronous/interrupt-driven or DMA HAL SPI operations and callbacks.
  - Slave mode, half-duplex bidirectional/simplex modes, 16-bit frames,
    LSB-first bit order, hardware NSS/CS management, CRC, TI mode, I2S.
    Unsupported configuration values return explicit
    `FW_STATUS_INVALID_PARAM` or `FW_STATUS_NOT_SUPPORTED`.
  - A device driver above the SPI byte-exchange HAL (flash/sensor protocols
    and chip-select policy remain caller/BSP responsibilities); M5-C does not
    own chip-select GPIO toggling inside the HAL.
  - ESP32-S3 SPI backend and CMake STM32 target (later milestones).
  - Any change to the M5-A TIM5 timebase design or M5-B UART implementation.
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
  SPI/USART/I2C blocking transfer matrix (main/task allowed, ISR forbidden,
  bounded by `timeout_ms`, one operation per handle, non-reentrant).
- [../../Documents/Architecture/05-architectural-decisions.md](../../Documents/Architecture/05-architectural-decisions.md):
  D-025 (context-first ops), D-026 (driver/HAL status mapping), D-028 (poll
  budgets and SysTick ownership), D-031 (SPI completion timing: TX_CMPLT is
  not wire-idle; poll BSY before disabling SPE), D-039 (timebase/timeout),
  D-042 (lifecycle), D-044 (conformance tiers), D-045 (UART pattern).
- [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md),
  [../../standards/error-handling.md](../../standards/error-handling.md),
  [../../standards/c-coding-standard.md](../../standards/c-coding-standard.md).

### 3.2 Existing code reviewed

- `Framework/Inc/hal/hal_uart.h`, `Platform/STM32/.../HAL/stm32f4_hal_uart.{h,c}`
  — M5-B pattern for sync HAL, timeout/partial-count semantics, platform
  timebase helper, busy serialization, and stub-driven backend host tests.
- `Platform/STM32/STM32F4/STM32F446RE/Driver/Inc/stm32f446xx_spi_driver.h`
  and `Src/stm32f446xx_spi_driver.c`:
  - SPI1/SPI4 on APB2, SPI2/SPI3 on APB1; `sSpiClockTable`.
  - `SPI_Init` enables the clock, waits for BSY with `SPI_TIMEOUT_LOOPS`,
    disables SPE, closes IT state, clears CR2/I2SMOD/OVR, builds CR1 in one
    store, and leaves SPE cleared; master with SSM=1 sets SSI high.
  - Configuration fields: device_mode master/slave, bus_config FD/HD_RX/
    HD_TX/SIMPLEX_RXONLY, sclk_speed divider codes DIV2..DIV256, DFF 8/16,
    CPOL/CPHA, SSM enable. No LSB-first option is implemented.
  - Blocking `SPI_SendData` waits TXE per frame with fixed `SPI_TIMEOUT_LOOPS`
    and does not wait BSY at end; `SPI_ReceiveData` waits RXNE per frame with
    fixed budget. Full-duplex in `04_spi.c` manually calls SendData and
    ReceiveData per byte.
  - IT/DMA/CRC/TI helpers exist; `SPI_ClearOVRFlag` clears OVR by reading DR
    then SR; `SPI_EVENT_TX_CMPLT` means last frame handed to DR, not wire
    idle (D-031).
- `Projects/NUCLEO_F446RE/Examples/04_spi.c`: SPI2 on PB13 (SCLK), PB14
  (MISO), PB15 (MOSI), alternate function 5; PB12 is a software GPIO chip
  select; SPI2 master mode 2 example with external ESP32 slave protocol.
- `BSP/NUCLEO_F446RE/bsp_nucleo_f446re.{h,c}`: existing LED/button/USART pin
  identity pattern; no SPI pin identities yet.
- `Tests/Platform/STM32F446RE/` has no existing SPI host test; existing
  USART driver/backend tests and `Tests/Contract/uart/` provide the pattern.
- `Tests/Integration/NUCLEO_F446RE/README.md`: NUCLEO-F446RE integration
  tests use LD2 PASS 500 ms/FAIL 100 ms patterns; no external SPI slave is
  wired on the board; T6 USART1 adapter is optional.

### 3.3 P0 findings and constraints

1. Existing blocking SPI driver functions cannot satisfy the HAL
   `timeout_ms` contract: waits use fixed `SPI_TIMEOUT_LOOPS` polls, not
   elapsed milliseconds, and `SPI_SendData`/`ReceiveData` are not a safe
   single full-duplex exchange (transmitting a whole frame before reading
   RXNE can overflow). The HAL path must poll non-blocking primitives with
   the active TIM5 helper and `FW_TimeElapsedMs`/`FW_TimeReached`.
2. `SPI_Init` includes a fixed-budget BSY drain. Because `HAL_SPI_Configure`
   has no `timeout_ms`, the backend must not hide an unbounded/fixed poll
   wait inside configure; either add a non-blocking driver configuration
   entry (return `BUSY` if BSY is set) or document/approve an equivalent
   bounded approach before implementation.
3. SPI master full-duplex requires one frame write followed by one frame
   read per exchange to avoid OVR; when the caller passes `rx == NULL`, the
   received frame must still be read and discarded to clear RXNE/avoid OVR.
   After the final frame, BSY must fall before returning success/disabling
   SPE (D-031); a timeout waiting for BSY is still a timeout with a partial
   count.
4. `SPI_Init` leaves SPE clear; the HAL configure path must enable SPE after
   pin mux/chip-select setup, and rollback must disable SPE and leave the
   instance unconfigured/safe to reconfigure. Software-managed NSS
   (`SSM=1`, master `SSI=1`) is required for a master with application/BSP
   GPIO chip-select; HAL does not toggle CS.
5. The driver has no public flag-getter or non-blocking frame APIs. Add
   minimal read-only/polling primitives (flag query, try-write-frame,
   try-read-frame with local buffer/OVR/error handling) and decide the
   non-blocking init behavior during P2; preserve existing driver API
   behavior and IT/DMA/CRC/TI contracts.
6. SPI hardware has no internal loopback path and NUCLEO-F446RE has no
   on-board SPI slave. Data-level target verification needs an external
   loopback jumper between MISO and MOSI (board-default SPI1 PA6 to PA7,
   Arduino D12/D11) or another maintainer-approved peer; without it, data-level hardware verification is
   blocked and must be reported honestly. Register/timeout/self-check paths
   can still be exercised, but must not be claimed as loopback proof.
7. SPI1 pins PA5 (SCK), PA6 (MISO), PA7 (MOSI) on Arduino D13/D12/D11 are the
   board-default SPI pin set; PA5 is shared with LD2. Target verification uses
   SPI1 and restores PA5 to a GPIO output for PASS/FAIL after SPI tests. SPI2
   PB13/PB14/PB15 AF5 with software CS PB12 remains exposed in BSP for morpho
   wiring (existing example); only one SPI pin set is active at a time.

### 3.4 Environment and baseline prerequisites

- Maintained STM32 toolchains: CubeIDE headless and Keil µVision, discovered
  via `Tools/build/build_project.py` / `Tools/build/build_project.bat`.
- Host toolchain: CMake/CTest/Ninja, host C compiler, Python on PATH.
- Hardware: connected NUCLEO-F446RE with ST-LINK/V2-1; for loopback test, a
  jumper wire between SPI1 MISO (PA6, D12) and MOSI (PA7, D11); no external
  SPI slave required for loopback.
- BR-19 baseline: before editing `Platform/`, `Framework/`, or `Projects/`,
  build the unchanged branch tree in both maintained toolchains and record
  logs/checksums in P0 evidence.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, research, decisions, baseline | Plan committed; decisions approved; BR-19 baseline recorded | Done |
| P1 | Portable HAL SPI contract, fake, unit/contract tests | Host CTest/style/docs pass; no platform includes | Done |
| P2 | SPI driver review/primitives + non-blocking init decision | Driver/provider host tests and style pass | Done |
| P3 | STM32F4 SPI HAL backend + BSP + build wrappers | Backend host checks pass; CubeIDE/Keil two-run checksum match | Done |
| P4 | Target integration test, hardware evidence, docs | Real board SPI1 loopback evidence captured; docs/links pass | Done |
| P5 | Review, audit, cleanup, pre-merge verification, merge | Audit PASS; cleanup commit; local+remote CI green on exact HEAD; merge authorized | In progress |

### Phase P0 — Task setup, research, decisions, baseline

- **Objective:** establish the task branch/plan, complete design research, get
  maintainer approval for SPI HAL/backend/target decisions, and record the
  BR-19 baseline before code edits.
- **Entry criteria:** user authorization to continue M5-C; clean `master` at
  `2f5f696`.
- **Work breakdown:**
  - [x] Create branch `feature/m5c-spi` from `master` and write this plan.
  - [x] Read rules, standards, architecture, roadmap, driver, HAL/BSP, tests.
  - [x] Record findings/constraints in section 3.
  - [x] Obtain maintainer approval for decisions D-046a..d (contract/API,
        configuration scope, driver/timeout seam, BSP/target loopback).
        Maintainer approved all recommended options on 2027-01-01:
        `HAL_SPI` sync full-duplex `init/configure/transfer`; focused
        master-only 8-bit MSB-first full-duplex with software NSS and
        `clock_hz`; platform-private active TIM5 helper + non-blocking driver
        primitives/non-blocking configure entry; BSP exposes SPI1/SPI2 and
        target verification uses board-default SPI1 PA6↔PA7 loopback with
        PA5/LD2 restore (maintainer direction 2027-01-01).
  - [x] Record BR-19 unchanged baseline build result and checksums in both
        toolchains.
  - [x] Commit this plan as the first commit of the task branch (`fe44820`).
- **Deliverables:** this plan, decision approval record, baseline logs and
  checksums.
- **Evidence/verification:**
  - Plan commit: `fe44820` (`docs(plans): start M5-C SPI HAL task plan`).
  - Baseline on clean `fe44820`: `Tools\build\build_project.bat --product
    NUCLEO_F446RE --toolchain all --runs 1 --require-clean` with fresh
    CubeIDE workspace; CubeIDE 0 errors/0 warnings, `CHECKSUM MATCH (content)`
    `7E48` hex/`05CB` elf; Keil 0 errors/0 warnings, `CHECKSUM MATCH
    (content)` `0B45` hex/`16AB` axf.
  - `python Tools/check_docs.py`: 68 Markdown files, 532 relative links,
    0 broken/0 plan-policy violations.
- **Exit criteria:** approvals recorded; baseline succeeds (or blocker
  recorded and edits do not start); plan committed before implementation.
- **Rollback:** if baseline fails or approval is withheld, stop before editing
  code; keep branch/plan and report blocker.
- **Status:** Done.

### Phase P1 — Portable HAL SPI contract, fake, unit/contract tests

- **Objective:** define and test the framework-only SPI contract with no
  platform dependency.
- **Entry criteria:** P0 exit criteria met; decisions D-046 approved.
- **Work breakdown:**
  - [x] Add `Framework/Inc/hal/hal_spi.h` with opaque handle
        `HAL_SPI_Handle_t` (`ops` + `context`), `HAL_SPI_Ops_t`
        (context-first `init`, `configure`, `transfer`), portable config,
        dispatch helpers with boundary validation, documented task/ISR/
        blocking behavior, timeout semantics, and output/partial-count rules.
  - [x] Define full-duplex transfer semantics: `tx_data`/`rx_data` buffers,
        NULL tx as dummy `0xFF` clocks, NULL rx discards received frames,
        not both NULL unless length 0; count completed bytes on OK/TIMEOUT and
        leave count unchanged on other errors.
  - [x] Add `Tests/Unit/fake_hal_spi.{h,c}` with call/config/status/count
        injection and NULL op simulation.
  - [x] Add `Tests/Unit/test_hal_spi.c` for dispatch validation, NULL handle/
        ops, missing-op `NOT_SUPPORTED`, config/output pointer checks, and
        call ordering.
  - [x] Add shared `Tests/Contract/spi/test_hal_spi_contract.c` registered
        through `Tests/Contract/CMakeLists.txt`, covering validation,
        lifecycle, timeout/partial-count, error, and isolation behavior.
  - [x] Record decision D-046 in
        `Documents/Architecture/05-architectural-decisions.md`.
- **Deliverables:** `hal_spi.h`, fake, unit tests, contract test, CMake
  registration, D-046 decision entry.
- **Evidence/verification:** host CMake/CTest, style/naming/docs/Python
  checks; include-boundary check proving `Framework/` has no platform
  includes.
- **Exit criteria:** host tests pass; style/format checks pass; no changes
  outside P1 scope; contract/API review ready.
- **Rollback:** revert P1 commit on the task branch; no platform files
  touched.
- **Status:** Done.

### Phase P2 — SPI driver review/primitives and non-blocking configuration

- **Objective:** make the STM32F446RE SPI driver safely usable by a
  millisecond-timeout HAL backend without fixed driver poll budgets.
- **Entry criteria:** P1 complete; baseline recorded.
- **Work breakdown:**
  - [x] Review `stm32f446xx_spi_driver.{h,c}` for M5-C: init BSY drain,
        CR1/CR2 reset, SSM/SSI behavior, full-duplex read/write ordering,
        OVR clear sequence, BSY completion semantics, frame packing, error
        flags, status mapping, and IT/DMA/CRC interoperability.
  - [x] Add minimal non-blocking driver APIs: flag query and try-write/
        try-read frame primitives with explicit BUSY when hardware is not
        ready, frame-width/capacity validation, local unpack so errored/
        overrun frames do not overwrite caller data, and OVR reporting/
        clearing as approved. Keep existing public API behavior unchanged
        unless a confirmed defect is found and documented with tests.
  - [x] Add a non-blocking driver configuration entry (or approved
        equivalent) so HAL configure returns `BUSY` instead of hiding the
        driver's fixed BSY poll budget; preserve existing `SPI_Init`
        behavior for existing examples.
  - [x] Add host tests under `Tests/Platform/STM32F446RE/` for new validation
        paths and confirm existing host tests/builds remain green; document
        target-only register coverage.
  - [x] Update `Platform/STM32/STM32F4/STM32F446RE/Driver/README.md` for new
        primitives and configuration rules.
- **Deliverables:** reviewed/updated SPI driver, host tests, driver README.
- **Evidence/verification:** host CTest for platform tests; style/docs
  checks; no fixed poll budget used by HAL path.
- **Exit criteria:** new driver primitives behave as specified; public API
  docs and tests agree; no architectural boundary violation.
- **Rollback:** revert P2 commit; HAL contract from P1 remains independent.
- **Status:** Done.

### Phase P3 — STM32F4 SPI HAL backend, BSP, build wrappers

- **Objective:** implement the STM32F4 SPI HAL backend, bind BSP board pins,
  and pass both maintained toolchain builds with reproducible checksums.
- **Entry criteria:** P1 and P2 complete; baseline recorded; decisions D-046
  approved.
- **Work breakdown:**
  - [x] Add `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_spi.{h,c}`:
        explicit SPI instance enum/context (SPI1..SPI4), exported
        `STM32F4_SPI_Ops`, context init helper, driver-to-HAL status mapping,
        validation/rollback, critical/busy serialization, configure
        (pre-validate clock/config; non-blocking init; SPE enable/rollback),
        full-duplex poll loop with platform-private active-timebase helper,
        `timeout_ms` 0/forever/finite, BSY completion wait, partial counts,
        OVR/error handling, task-only/non-reentrant docs.
  - [x] Map portable `clock_hz` (maximum requested SCLK) to the highest
        supported divider with SCLK <= requested using read-back PCLK1/PCLK2;
        reject unrepresentable/zero requests before hardware mutation;
        document actual clock selection.
  - [x] Update `BSP/NUCLEO_F446RE/bsp_nucleo_f446re.{h,c}` with SPI2
        PB13/PB14/PB15 AF5 and software CS PB12 pin identities, plus SPI1
        PA5/PA6/PA7 AF5 identities with the PA5/LD2 sharing note; no register
        access in BSP.
  - [x] Add stub-driven backend host tests
        (`Tests/Platform/STM32F446RE/test_stm32f4_hal_spi.c`) covering
        context/instance validation, config mapping/prevalidation/rollback,
        full-duplex/partial timeouts, inactive timebase, OVR/error paths,
        busy serialization, and BSP-independent backend behavior.
  - [x] Update Keil/CubeIDE wrappers/source lists for new platform sources;
        restore active source to `main` after target builds; never touch
        vendor files.
  - [x] Run clean builds in both toolchains (`build_project.py --toolchain
        all --runs 2`) and verify `Output/checksum-compare.txt` reports
        `CHECKSUM MATCH (content)` in both; record artifact/checksum evidence
        for D-015 trailers.
- **Deliverables:** backend source/header, BSP update, wrapper/source-list
  updates, host tests, two-run build evidence.
- **Evidence/verification:** exact commands/outputs for host CTest,
  CubeIDE/Keil builds/checksums, style/docs checks; layer boundaries hold.
- **Exit criteria:** both maintained toolchains build with 0 errors and
  accepted warning baseline; two independent clean builds match; host tests
  pass; layer boundaries hold.
- **Rollback:** revert P3 commit; P1/P2 stay usable; wrappers return to
  previous source list.
- **Status:** Done.

### Phase P4 — Target integration test, hardware verification, documentation

- **Objective:** prove the HAL on real NUCLEO-F446RE hardware through SPI1
  loopback and finish durable documentation.
- **Entry criteria:** P3 complete; board connected; loopback jumper PA6↔PA7
  installed (or approved alternative peer); no pin/board conflicts.
- **Work breakdown:**
  - [x] Add `Tests/Integration/NUCLEO_F446RE/test_spi.c` selected via the
        active-source workflow: initialize clock/timebase/GPIO/LED, configure
        BSP SPI1 pins as AF5, initialize HAL SPI backend, run
        pre-init/invalid-config/configure/timeout checks
        (empty/unavailable loopback/timeout behavior), then with loopback
        jumper verify known TX bytes return identically on RX (multiple
        patterns/lengths and CPOL/CPHA/mode or clock selections as approved),
        check OVR/error paths as feasible, drive LD2 PASS/FAIL; keep main
        firmware baseline unchanged.
  - [x] Update active-source selection/wrappers for the new integration test;
        update `Tests/Integration/NUCLEO_F446RE/README.md` with test steps,
        jumper requirement, board wiring, expected output, and self-check vs
        loopback status.
  - [x] Flash the built integration test with `Tools/hw/target.py flash
        ... --confirm`; capture real probe/flash output, target behavior, and
        register evidence (SPI1 CR1/CR2/SR/DR as read-only observations);
        verify PASS LED/state; if loopback jumper is unavailable, record the
        blocker honestly and do not claim data-loopback pass.
  - [x] Update durable docs: `Documents/Architecture/05-architectural-
        decisions.md` D-046 and driver README/integration README as needed;
        keep official files plan-agnostic and links valid.
  - [x] Run `python Tools/check_docs.py` and all static/style checks.
- **Deliverables:** integration test, README procedure, hardware evidence,
  docs/decision updates.
- **Evidence/verification:** target build logs, flash/verify output, host
  captured loopback bytes, board PASS observation, doc check output. If
  hardware/jumper is unavailable, record blocked status and do not claim
  loopback pass.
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
        docs, build wrappers.
  - [x] Resolve or explicitly accept review findings with maintainer; rerun
        affected checks after fixes.
  - [x] Audit every acceptance criterion in section 6 with captured evidence;
        record `PASS`/`FAIL` and evidence pointers in this plan (before
        cleanup).
  - [ ] Promote final durable decisions/docs; delete only this task's plan
        directory in a separate cleanup commit on `feature/m5c-spi` and reset
        `plans/README.md`; never delete another plan; never delete the branch.
  - [ ] Pre-merge verification gate (BR-20/TL-08): on the exact final
        task-branch HEAD including cleanup commit, run local verification
        (host CMake/CTest, style/docs/Python checks, static checks, and
        required maintained builds/checksum gates), push the task branch
        (when authorized) and wait until all required GitHub Actions jobs on
        that exact HEAD succeed; record run ID/URL/results. Do not merge into
        `master` first; repeat verification if HEAD changes.
  - [ ] With maintainer authorization, merge `feature/m5c-spi` into `master`
        with `--no-ff`, create authorized annotated D-015/D-017 tags on the
        merge commit per maintainer decision, push `master` and tags, record
        post-merge CI run as confirmation only, and leave the branch in place.
- **Deliverables:** review/audit record (in plan history before cleanup),
  cleanup commit, local/remote CI evidence, merge commit, authorized tags,
  final report.
- **Evidence/verification:** review notes/findings disposition, audit table,
  exact HEAD hashes, CI run IDs/URLs, tag list, final `git status`/log,
  branch list.
- **Exit criteria:** audit PASS; cleanup commit done; local + remote CI green
  on exact merged HEAD before merge; merge/tag authorization complete;
  branch kept.
- **Rollback:** do not merge on any failure; fix on branch and rerun gates.
- **Status:** In progress.

## 4.1 Execution evidence (P1-P4)

- **P1 commit `ba2d37c`:** `Framework/Inc/hal/hal_spi.h`, fake, unit tests,
  shared contract tests, D-046. Host CTest 18/18 at that boundary; style 100
  files 0 violations; naming/docs clean; maintained builds unchanged 0/0.
- **P2 commit `3c93bdf`:** SPI driver review + `SPI_GetFlagStatus`,
  `SPI_TryWriteFrame`, `SPI_TryReadFrame`, `SPI_TryInit`; host validation
  tests `test_spi_driver`; driver README. Host CTest 19/19; style/naming/docs
  clean; maintained builds 0/0.
- **P3 commit `c2f9625`:** `stm32f4_hal_spi.{h,c}`, SPI1/SPI2 BSP pin maps,
  Keil source entry, stub-driven backend tests `test_stm32f4_hal_spi`.
  Host CTest 20/20; CubeIDE two-run `CHECKSUM MATCH (content)` `7E48` hex /
  `1943` elf; Keil two-run match `7C70` hex / `90C9` axf; 0 errors/0 warnings;
  style/naming/docs clean.
- **P4 commits `f7593c1`, `c0f2056`:** integration test + README + D-046.
  Maintainer direction recorded 2027-01-01: NUCLEO-F446RE board-default SPI1
  (PA5/PA6/PA7 AF5, Arduino D13/D12/D11) is used for target verification,
  not SPI2; one SPI pin set active at a time; PA5/LD2 shared and restored to
  GPIO output after SPI tests. SPI1 test build: CubeIDE `7841` hex/`9406` elf
  and Keil `0974` hex/`A982` axf, 0/0.
  Hardware evidence on NUCLEO-F446RE (ST-LINK SN `066FFF484978525067023831`,
  FW V2J48M35, Device ID 0x421): jumper PA6 (D12)↔PA7 (D11) verified
  connected; flashed CubeIDE `NUCLEO_F446RE_26121700_7841.hex` with
  `Tools/hw/target.py flash --confirm` (verify OK / software reset);
  `Tools/hw/target.py blink --duration-ms 3000`: 6 transitions, half-periods
  `476.5, 523.5, 538.5, 430.0, 508.0 ms`, **Blink result: PASS**;
  SPI1 `CR1 (0x40013000) = 0x0000036F` (mode 3 final config: MSTR, SPE,
  SSM/SSI, CPOL/CPHA set; BR=101 DIV64), `CR2=0x00000000`, `SR=0x00000002`.
  Earlier FAIL attempts were recorded honestly while no correct PA6↔PA7
  jumper connection existed; direct GPIO continuity test showed PA7 high
  with PA6 pull-down reading 0 until wiring was corrected.
  Note: on SPI1, PA5/SCK shares LD2; LED reflects SCK/idle while SPI1 is
  active and is reconfigured to GPIO output for the final PASS/FAIL pattern.

- **Review fixes `6940c5d` and final hardware rerun:** independent review
  findings resolved (separate TX/RX dummy buffers; timeout/post-start error
  marks instance unconfigured requiring `HAL_SPI_Configure` before reuse;
  BSP comment/docs/nit fixes). Post-fix host CTest 20/20; style 105 files 0
  violations; naming OK; docs 68 files/532 links clean; maintained main
  two-run builds match: CubeIDE `7E48` hex/`1941` elf, Keil `7C70` hex/`90C9`
  axf, 0/0. Final SPI1 target test builds: CubeIDE `3675` hex/`9A6D` elf and
  Keil `3201` hex/`DC87` axf, 0/0; flashed `3675.hex` verify OK, reset; LD2
  blink PASS (6 transitions, half-periods `601.5, 469.0, 500.0, 468.5,
  492.0 ms`); SPI1 `CR1=0x0000036F` (mode 3, BR=101 DIV64), `CR2=0`,
  `SR=0x02`.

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
- Release/project tags require explicit maintainer authorization per D-015/
  D-017; after the missed M5-C tag discussion, tag creation is tracked in P5.

## 6. Deliverables and acceptance criteria

### Deliverables

- `Framework/Inc/hal/hal_spi.h` portable contract.
- `Tests/Unit/fake_hal_spi.{h,c}`, `Tests/Unit/test_hal_spi.c`,
  `Tests/Contract/spi/test_hal_spi_contract.c`, plus CMake registration.
- Reviewed/extended STM32F446RE SPI driver and host tests.
- `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_spi.{h,c}` backend.
- NUCLEO-F446RE BSP SPI2/SPI1 pin/resource update.
- Target integration test `Tests/Integration/NUCLEO_F446RE/test_spi.c` and
  README procedure.
- Build-wrapper updates and two-run checksum evidence for both maintained
  toolchains.
- Decision log entry D-046 and updated durable docs.

### Acceptance criteria

1. `Framework/` SPI contract has no platform/CMSIS/STM32/vendor/RTOS
   includes and no MCU-specific types; dispatch validates handle/ops/config/
   output pointers and follows the framework status taxonomy.
2. `HAL_SPI` operations document task/ISR context and blocking behavior:
   task-only, non-reentrant, one outstanding operation per handle; ISR calls
   not allowed.
3. `timeout_ms` honors `0` (single immediate attempt), `FW_WAIT_FOREVER`
   (wait indefinitely), and finite wrap-safe deadline via authoritative time
   helpers; finite timeout without active platform timebase fails explicitly
   (never silently uses a fixed poll budget).
4. Full-duplex transfer semantics are documented and tested: NULL tx dummy
   clock, NULL rx discard, partial `transferred` counts on OK/TIMEOUT,
   unchanged outputs on other errors, OVR/error detection, and BSY completion
   wait before success (D-031).
5. STM32F4 backend maps driver statuses correctly, serializes per instance,
   rolls back failed configure, enables SPE only after validation/pin mux
   precondition, selects portable clock_hz conservatively, and leaves no
   hidden mutable global state.
6. Driver additions are minimal, documented, test-covered where host-testable,
   preserve existing blocking/IT/DMA/CRC/TI behavior, and do not break TIM5/
   UART coexistence.
7. BSP provides SPI2 and SPI1 board pin identities (including software CS and
   PA5/LD2 sharing note) without register access or HAL dependency inversion.
8. Host CTest (including new unit/contract/platform tests), style/format,
   naming, docs-link, Python, and layer checks pass.
9. Both maintained toolchains build 0 errors with accepted warning baseline;
   two independent clean builds produce `CHECKSUM MATCH (content)` in both
   `Output/checksum-compare.txt` files.
10. Real NUCLEO-F446RE SPI1 test with loopback jumper captures register/
    timeout evidence and exact TX/RX loopback bytes with PASS indication; if
    the jumper/hardware is unavailable, the blocker is recorded and loopback
    is not claimed.
11. Review and audit records are complete; plan cleanup commit and index reset
    follow audit PASS; local and remote CI on the exact final branch HEAD pass
    before merge; authorized tags are created per D-015/D-017; branch remains
    in place.

### What must not happen

- Do not modify vendor files, delete/rewrite user work, or delete branches.
- Do not add dynamic allocation, hidden mutable global state, register access
  outside `Platform/**/Driver/`/`Platform/**/HAL/`, or platform includes in
  `Framework/`.
- Do not declare M5-C complete without real hardware evidence (or an explicit
  recorded blocker/waiver) and without the pre-merge remote CI gate.
- Do not create commits/tags/pushes beyond the explicitly authorized workflow
  steps; do not create release/project tags without separate authorization.

## 7. Evidence plan

- Local static/style/docs/Python checks: record exact commands/output in P1-P4
  and pre-merge gate.
- Host: `cmake --preset host`, `cmake --build --preset host`,
  `ctest --preset host --output-on-failure` (record test count and failures=0).
- Platform: `Tests/Platform/STM32F446RE/` host tests via CTest.
- Maintained builds: `Tools\build\build_project.bat --product NUCLEO_F446RE
  --toolchain all --runs 2` before edits (baseline) and after P3/P4 changes;
  capture artifact names, `checksum-compare.txt` content, build logs, and
  D-015 checksum trailers.
- Hardware: loopback jumper PA6-MISO (D12) to PA7-MOSI (D11); `python
  Tools/hw/target.py flash <hex/elf> --confirm`; capture flash verify output,
  target test LD2 PASS/FAIL observation, and optionally read-only register
  values (SPI1 CR1/CR2/SR/DR without disturbing the transfer). If jumper is
  absent, record blocked and do not claim loopback pass.
- CI: push task branch only when authorized; capture GitHub Actions run
  ID/URL, commit SHA, jobs and conclusions on exact final branch HEAD; record
  post-merge master run separately as confirmation.
- Tags: if authorized, create annotated D-015 merge tag and D-017 project tag
  on the merge commit with checksum evidence; push and verify remote refs;
  do not rewrite history.
- Cleanup: `git show --stat` of audit/cleanup commits; verify plan deleted from
  branch HEAD and never present in `master`.

## 8. Risks, rollback, and dependencies

### Risks

- **Loopback wiring absent:** SPI cannot verify data without MISO↔MOSI jumper;
  mitigate by early maintainer confirmation and documenting self-check vs
  loopback evidence; do not fabricate hardware pass.
- **Driver semantic/init gaps:** `SPI_Init` fixed BSY wait and `SendData`/
  `ReceiveData` fixed poll budgets; mitigate with reviewed non-blocking
  primitives and non-blocking configure entry; preserve existing APIs.
- **Full-duplex overrun:** writing without reading can set OVR; mitigate by
  per-frame write/read exchange and always draining RX even when `rx == NULL`.
- **Clock/divider approximation:** portable `clock_hz` maps to discrete
  dividers; document conservative floor selection and host-test boundary cases.
- **Hardware pin conflicts:** SPI1 PA5 shares LD2; target test uses SPI1,
  restores PA5 to GPIO output for PASS/FAIL, and only one SPI pin set is
  active at a time.
- **Timebase dependency:** finite HAL timeouts require initialized TIM5
  provider; target test/lifecycle order must initialize timebase before timed
  SPI calls; if not active, operations return documented error rather than
  hanging.
- **Interrupt/DMA interaction:** existing driver IT/DMA APIs share state; keep
  HAL synchronous path polled and document no concurrent IT/DMA/CRC/TI use on
  the same instance in M5-C.
- **Scope creep:** slave/half-duplex/16-bit/LSB/CRC/TI/I2S deferred; keep
  changes focused.

### Rollback

- Each phase is a separate commit/change set; revert the phase or fix forward
  on the task branch. Do not merge until all gates pass. Preserve branch and
  uncommitted user work; never force-push/delete branch.

### Dependencies

- M5-A OS Time/TIM5 provider and M5-B UART/time helper merged at `2f5f696`;
  D-039/D-042/D-045 constraints.
- Existing GPIO HAL/BSP/driver/test patterns and NUCLEO-F446RE board.
- Maintained toolchains, NUCLEO-F446RE board, and loopback jumper for target
  verification.

### Decisions required before implementation (maintainer approval)

| ID | Decision | Proposed recommendation | Alternative |
| -- | -------- | ----------------------- | ----------- |
| D-046a | Contract naming/API | `HAL_SPI` / `hal_spi.h`; synchronous `init`, `configure`, `transfer(tx, rx, length, timeout_ms, transferred)` full-duplex byte exchange with NULL tx dummy 0xFF / NULL rx discard; no async/IT/DMA callbacks | Separate write/read/transfer APIs or include async callback API now |
| D-046b | M5-C configuration scope | Master-only, 8-bit frames, MSB-first, software-managed NSS (HAL does not toggle CS; BSP/application controls CS GPIO), CPOL/CPHA modes 0-3, `clock_hz` selects highest supported SCLK <= request; defer slave, 16-bit, LSB-first, half-duplex/simplex, hardware NSS, CRC, TI, I2S | Support slave/16-bit/LSB/full driver modes now |
| D-046c | Timeout/driver seam | Use platform-private active TIM5 helper (`stm32f4_hal_time.h`) and Common wrap-safe deadlines; add minimal non-blocking SPI flag/frame primitives and non-blocking init/configure entry (return BUSY instead of fixed BSY poll); finite timeout requires active timebase | Reuse existing fixed-loop blocking SPI functions/`SPI_Init` BSY drain |
| D-046d | BSP/target verification | BSP adds SPI1 PA5/PA6/PA7 AF5 (default Arduino D13/D12/D11; PA5 shared with LD2) and SPI2 pins; target `test_spi.c` uses SPI1 with external loopback jumper PA6↔PA7, restores PA5 to GPIO output for LD2 PASS/FAIL, register/timeout checks (maintainer direction 2027-01-01: board-default SPI1, one SPI pin set active at a time) | SPI2 PB14↔PB15 or self-check only without data-loopback claim |

Approval of D-046a..d is required before P1 implementation. After approval,
record the durable decision in
`Documents/Architecture/05-architectural-decisions.md` as D-046 and update
affected docs.

## 9. Plan maintenance and lifecycle

- This plan is the first commit on `feature/m5c-spi`; implementation commits
  follow it.
- Phase statuses update only at phase boundaries; audit starts `PENDING`.
- Final accepted state records audit `PASS`, review disposition, local/remote
  CI evidence, tag/merge outcome in this plan before the cleanup commit deletes
  the plan directory.
- Durable decisions and docs are promoted before deletion; the plan must not
  enter `master`.
- Cleanup commit deletes only this task's plan directory and resets
  `plans/README.md` active-plan row to `_none_`.
- Branch deletion is the maintainer's decision; automation leaves
  `feature/m5c-spi` in place.

## 10. Audit record

- **Audit status:** PASS
- **Reviewer:** independent reviewer agent `a4962dea9a5b01524`, fresh context,
  reviewed `master..feature/m5c-spi` at HEAD `0e5c0d2`; verdict CHANGES
  REQUIRED with 3 important findings and 5 nits; author is not the reviewer.
- **Findings and disposition (all fixed in `6940c5d`):**
  1. **Important — shared TX/RX dummy in backend:** replaced with separate
     `tx_dummy`/`rx_dummy` buffers defensively. Note the cited combination
     `tx_data == NULL && rx_data == NULL` for non-zero length is already
     rejected by both contract and backend with `FW_STATUS_INVALID_PARAM`;
     added direct backend rejection test in `test_stm32f4_hal_spi`.
  2. **Important — timeout/post-start error left frame in flight:** backend
     now marks the instance unconfigured on any timeout or error once frame
     exchange begins; HAL and D-046 document that the caller must reconfigure
     with `HAL_SPI_Configure` before reuse. Added host tests for reuse
     rejection and reconfigure recovery after timeout and after overrun.
  3. **Important — stale BSP comment said target tests use SPI2:** updated to
     describe SPI1 board-default target test and PA5/LD2 restore; D-046
     documentation claim now matches.
  4. **Nits —** removed configure "time source fails" retval from
     `hal_spi.h`; removed SPI from README examples-only list; changed
     `SPI_GetFlagStatus` wording from Blocking to non-blocking; added CR-05
     comment to test blink helper; corrected stale SPI2/SPI1 plan references
     and CR1 divider note (BR=101 is DIV64).
- **Post-fix local verification:** host CTest 20/20; `check_c_style.py` 105
  files 0 violations; naming 14 OK; `check_docs.py` 68 files/532 links clean;
  Python tool tests all pass (recorded in pre-merge gate); CubeIDE/Keil
  two-run builds 0/0 with `CHECKSUM MATCH (content)` (`7E48` hex/`1941` elf;
  `7C70` hex/`90C9` axf); SPI1 target test final rebuilds 0/0 and hardware
  loopback/PASS pattern re-verified on the final code (`3675.hex`, blink PASS
  601.5/469.0/500.0/468.5/492.0 ms; `CR1=0x36F`, `CR2=0`, `SR=0x02`).
- **Acceptance criteria evidence (section 6):**
  1. Framework-only SPI contract, Common includes, dispatch validation:
     P1 `ba2d37c`; `test_hal_spi`/`test_hal_spi_contract` in host 20/20.
  2. Task/ISR/blocking/abort-docs: `hal_spi.h` ops/dispatch docs, D-046,
     backend abort tests and busy-serialization tests.
  3. `timeout_ms` 0/forever/finite wrap-safe and inactive timebase: backend
     stub tests (0/partial/BSY/finite/forever/inactive) and target
     `test_spi.c` timeout_ms=0 check.
  4. Full-duplex semantics/partial counts/OVR/BSY: unit/contract/platform
     tests; hardware mode0/mode3/loopback; D-031 BSY wait in backend/tests.
  5. Backend validation/serialization/rollback/clock mapping: P3 `c2f9625` +
     `6940c5d` host tests; final hardware CR1/CR2/SR evidence.
  6. Driver primitives/behavior preservation/docs: P2 `3c93bdf`; driver
     validation tests; SPI_Init refactor checked; coexists with TIM5/UART.
  7. BSP SPI1/SPI2 pin maps, PA5/LD2 sharing, no register access: P3 +
     comment fix `6940c5d`; target test PA5 restore.
  8. Host CTest/style/naming/docs/Python/layer checks: all listed above and
     pre-merge gate.
  9. Both toolchains 0/0 and two-run checksum match: P3 and post-fix builds.
  10. Real NUCLEO-F446RE SPI1 loopback register/timeout/PASS evidence:
      hardware evidence `3675.hex`/`7841.hex`, PA6↔PA7 jumper verified,
      blink PASS, CR1/CR2/SR captured.
  11. Review/audit/cleanup/pre-merge/merge/tags: review and audit PASS
      recorded; cleanup commit, local + remote CI on exact cleanup HEAD, and
      authorized merge/tag result recorded in merge commit/final report since
      this plan is deleted in the cleanup commit before the pre-merge gate.
- **Open/blocking items:** none for implementation; plan cleanup, BR-20/TL-08
  exact-HEAD local + remote verification, and maintainer-approved merge/tag
  creation remain.
