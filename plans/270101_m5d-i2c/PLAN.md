# M5-D I2C HAL Task Plan

- **Plan ID:** `270101_m5d-i2c`
- **Task:** Deliver the M5-D portable I2C HAL contract, STM32F446RE polling master backend, BSP I2C pin map, and host/target verification on top of the M5-A timebase.
- **Status:** Active
- **Owner:** maintainer
- **Task branch:** `feature/m5d-i2c` (from `master` `69e8993`)
- **Stable trunk:** `master`
- **Started:** 2027-01-01
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md) (M5-D)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **HAL standard:** [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md)
- **Error handling:** [../../standards/error-handling.md](../../standards/error-handling.md)

## 1. Goal and success definition

M5-D adds a portable, timeout-bounded synchronous I2C master HAL contract in
`Framework/` and its first backend on STM32F446RE, using the M5-A platform
TIM5 timebase for `timeout_ms`. Success is observable when:

- `Framework/Inc/hal/hal_i2c.h` defines the portable master-only 7-bit
  contract (`init`, `configure`, `write`, `read`, `write_read`) with `{ ops,
  context }` handles, parameter validation, documented task/ISR context,
  status semantics, and abort/reconfigure requirements; framework code remains
  free of platform/vendor/RTOS includes.
- The contract ships with fake ops, host unit tests, and shared contract tests
  under `Tests/Contract/i2c/`, all registered in host CMake/CTest.
- The STM32F446RE driver gains minimal non-blocking polling primitives needed by
  the HAL backend without changing existing blocking/IT/slave API behavior; the
  driver README and host driver tests cover the new primitives.
- `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_i2c.{h,c}` implements the
  contract with pre-apply validation/rollback, clock selection among
  {100 kHz, 200 kHz, 400 kHz}, TIM5-backed `timeout_ms`, error/bus-busy/abort
  handling, and stub-driven host platform tests.
- `BSP/NUCLEO_F446RE` exposes I2C1 (PB8 SCL / PB9 SDA, AF4) and I2C2 (PB10 SCL /
  PB11 SDA, AF4) pin identities and instance identities.
- A NUCLEO-F446RE integration test exercises I2C1 master against an I2C2 slave
  on the same board through 2 external jumper wires and 2 external 4.7 kOhm
  pull-ups to 3.3 V (UM1724 Rev 17 Table 19/29: PB8/PB9 on CN10 pins 3/5,
  PB10/PB11 on CN10 pins 25/18), with honest hardware evidence captured on the
  connected board.
- D-047 records the accepted I2C HAL contract, scope, timeout/driver seam, BSP
  mapping, target verification wiring, and explicit deferrals.
- Baseline (BR-19) and post-change two-run clean CubeIDE/Keil builds pass with
  zero errors/warnings and `CHECKSUM MATCH (content)`; independent review,
  audit, plan cleanup, exact-HEAD local/remote CI, and merge gates pass.

## 2. Scope and non-goals

- **In scope:**
  - Portable `Framework/Inc/hal/hal_i2c.h` contract: master-only synchronous
    7-bit operations `init`, `configure`, `write`, `read`, `write_read`;
    `{ ops, context }` handle; `clock_hz` = maximum requested SCL, backend
    selects the highest supported speed at or below it among 100 kHz, 200 kHz,
    and 400 kHz; `timeout_ms` convention (`0`, `FW_WAIT_FOREVER`, finite
    wrap-safe).
  - `write`: complete START + address(W) + data + STOP transaction.
  - `read`: complete START + address(R) + data + STOP transaction.
  - `write_read`: START + address(W) + tx bytes + repeated START + address(R)
    + rx bytes + STOP for register-style reads.
  - Zero-length behavior: `write` with length 0 and `read` with capacity 0
    succeed with zero count without touching the bus; `write_read` requires
    both a non-empty transmit header and receive buffer (invalid otherwise).
  - Timeout/error covenant consistent with D-046: pre-start validation and
    bus-busy failures leave the previous configuration active; once a
    transaction starts, any timeout or error (including NACK/address error,
    bus error, overrun, or timebase failure mid-transfer) leaves the instance
    unconfigured and the caller must call `HAL_I2C_Configure()` successfully
    before reuse; the backend makes a bounded best-effort STOP/error-clear
    recovery.
  - Host fake I2C ops and unit/contract tests; stub-driven STM32F4 backend
    tests and driver primitive tests.
  - Minimal STM32F446RE I2C driver non-blocking primitives (flag/status query,
    start/byte try operations, address-flag clear, error clear/abort recovery,
    bus-busy check helpers) and any small driver review fixes required for
    correctness; preserve existing blocking/IT/slave APIs.
  - STM32F4 HAL backend with explicit instance contexts, validation,
    rollback, mapped statuses, and TIM5 time source.
  - NUCLEO-F446RE BSP I2C1/I2C2 pin/AF/instance getters; target integration
    test and README wiring; build wrapper updates for the new HAL source.
  - Documentation updates (D-047, driver/README and target README updates).
- **Out of scope / explicitly deferred:**
  - I2C slave mode, 10-bit addressing, SMBus/PMBus, Hs-mode, dual-address,
    general call, DMA, interrupt/event callbacks, asynchronous APIs.
  - Configurable fast-mode duty cycle (backend uses the driver's fixed
    `I2C_FM_DUTY_2` setting for Fast mode) and clock-stretching timeout policy
    beyond the overall `timeout_ms` deadline.
  - Device protocol layers above byte/register transactions (sensors, EEPROM
    drivers, command protocols); the HAL provides only generic master
    transactions.
  - ESP32-S3 I2C backend, CMake STM32 target, and CMake host target changes
    beyond registering new tests/sources.
  - Any change to the M5-A TIM5 timebase, M5-B UART, M5-C SPI, BSP opaque-header
    decision (kept per D-020/D-021/D-046), or project composition root
    behavior.
- **Non-negotiable:** no framework header includes platform/vendor/RTOS
  headers; no dynamic allocation; no mutable global state; register access
  only in `Platform/**/Driver/` and `Platform/**/HAL/`; no tags/pushes/merge
  without the explicit authorization required by the maintainer and the
  pre-merge gate; never claim hardware/CI results without observed evidence.

## 3. Inputs and prerequisites

### 3.1 Rules and architecture read for P0

- [../../rules/README.md](../../rules/README.md),
  [../../rules/team-loop.md](../../rules/team-loop.md),
  [../../rules/architecture-rules.md](../../rules/architecture-rules.md),
  [../../rules/coding-rules.md](../../rules/coding-rules.md),
  [../../rules/build-rules.md](../../rules/build-rules.md),
  [../../rules/plan-rules.md](../../rules/plan-rules.md).
- [../../Documents/Architecture/01-system-architecture.md](../../Documents/Architecture/01-system-architecture.md)
  (dependency matrix, composition/ownership, BSP visibility).
- [../../Documents/Architecture/02-hardware-abstraction.md](../../Documents/Architecture/02-hardware-abstraction.md)
  (ops/handle anatomy, explicit `timeout_ms`, platform-private timebase helper,
  backend layout/visibility).
- [../../Documents/Architecture/04-execution-model.md](../../Documents/Architecture/04-execution-model.md)
  (HAL blocking transfer with `timeout_ms`: main/task allowed, ISR forbidden,
  one outstanding operation per handle, non-reentrant).
- [../../Documents/Architecture/05-architectural-decisions.md](../../Documents/Architecture/05-architectural-decisions.md):
  D-019 (panic hook), D-021/D-022 (GPIO identity/config), D-025/D-026
  (context-first ops, status mapping), D-028 (poll budgets, SysTick/TIM5
  ownership), D-031 (wire completion), D-039 (timebase/timeout), D-042
  (lifecycle), D-044 (conformance tiers), D-045 (UART pattern), D-046 (SPI
  contract/timeout/abort covenant/BSP visibility).
- [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md),
  [../../standards/error-handling.md](../../standards/error-handling.md),
  [../../standards/c-coding-standard.md](../../standards/c-coding-standard.md),
  [../../standards/c/formatting.md](../../standards/c/formatting.md),
  [../../standards/c/practices.md](../../standards/c/practices.md),
  [../../standards/c/checks.md](../../standards/c/checks.md),
  [../../standards/c/naming.md](../../standards/c/naming.md),
  [../../standards/git-workflow.md](../../standards/git-workflow.md),
  [../../Tools/build/README.md](../../Tools/build/README.md).

### 3.2 Existing code and hardware references reviewed

- `Framework/Inc/hal/hal_uart.h` and `hal_spi.h` — established portable
  ops/handle/config, timeout, status, validation, and abort/reconfigure docs.
- `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_uart.{h,c}` and
  `stm32f4_hal_spi.{h,c}` — instance tables, `ContextInit`, prevalidate/apply
  rollback, `stm32f4_hal_time.h`, `stm32f4_hal_status.h`, partial counts,
  abort-marking, dummy-buffer defensive patterns.
- `Platform/STM32/STM32F4/STM32F446RE/Driver/Inc/stm32f446xx_i2c_driver.h` and
  `Driver/Src/stm32f446xx_i2c_driver.c` (1161 lines):
  - Supports I2C1, I2C2, I2C3 on APB1; `I2C_PeripheralClockControl`,
    `I2C_Init`, `I2C_SlaveInit`, `I2C_DeInit`, `I2C_PeripheralControl`,
    `I2C_ManageAcking`, `I2C_ClearFlag`, `I2C_GenerateStopCondition`,
    `I2C_RegisterEventCallback`, `I2C_IsBusBusy`, blocking
    `I2C_MasterSendData`, `I2C_MasterReceiveData`, `I2C_MemWrite`,
    `I2C_MemRead`, IT `I2C_MasterSendDataIT`/`I2C_MasterReceiveDataIT`, slave
    helpers, event/error IRQ handling.
  - `I2C_Init` accepts only `I2C_SCL_SPEED_SM` (100 kHz), `FM2K` (200 kHz),
    `FM4K` (400 kHz), reads `RCC_GetPCLK1Value()`, programs CCR/TRISE/OAR1
    with PE cleared, and leaves PE cleared; no fixed-loop wait inside `Init`.
  - Blocking master APIs use `WaitForFlagSet(..., I2C_TIMEOUT_LOOPS)` where
    `I2C_TIMEOUT_LOOPS = 1000000U`; there is no `timeout_ms` timebase, and
    `I2C_MasterSendData`/`ReceiveData` do not wait for STOP/BUSY completion.
  - `i2c_abort_master` clears AF, sets STOP if MSL, restores ACK, but does not
    clear BERR/ARLO/OVR or wait for bus-free; `i2c_wait_addr` returns
    `STATUS_ERROR` on AF; private start/address helpers are not exported.
  - `I2C_SlaveInit`/IT paths and `Examples/05_i2c.c`, `06_i2c_irq.c`,
    `07_i2c_slave.c` show PB8/PB9 AF4 open-drain I2C1 wiring and slave
    protocol behavior usable by the target integration bench.
- UM1724 Rev 17 (NUCLEO-F446RE):
  - Table 19: Arduino D15=PB8 I2C1_SCL, D14=PB9 I2C1_SDA (SB51/SB56 ON and
    SB46/SB52 OFF for I2C on A4/A5; PB8/PB9 also directly on CN10 pins 3/5).
  - Table 29: CN10 pin 3 = PB8, pin 5 = PB9, pin 25 = PB10, pin 18 = PB11;
    I2C2 uses PB10 (SCL) / PB11 (SDA) AF4.
  - No on-board I2C slave exists; external 4.7 kOhm pull-ups to 3.3 V are
    required (matching existing example wiring comments).
- Existing host test patterns: `Tests/Unit/fake_hal_{uart,spi}.{h,c}`,
  `Tests/Unit/test_hal_{uart,spi}.c`, `Tests/Contract/{uart,spi}/`,
  `Tests/Platform/STM32F446RE/test_stm32f4_hal_{uart,spi}.c`,
  `Tests/Platform/STM32F446RE/test_{usart,spi}_driver.c`,
  `Tests/Integration/NUCLEO_F446RE/test_{uart,spi}.c`.

### 3.3 Maintainer decisions approved 2027-01-01

- **HAL API:** synchronous master-only contract with `init`, `configure`,
  `write`, `read`, and `write_read` (START + write + repeated START + read +
  STOP).
- **Scope/config:** master polling, 7-bit addressing only; `clock_hz` is
  maximum requested SCL mapped to the highest supported value <= request among
  {100 kHz, 200 kHz, 400 kHz}; slave, 10-bit, IT/DMA, SMBus deferred.
- **Driver seam/timeout:** platform-private TIM5 helper + minimal non-blocking
  driver primitives, preserving existing blocking/IT/slave APIs; timeout/error
  after transaction start marks instance unconfigured requiring
  `HAL_I2C_Configure()` before reuse.
- **Target bench:** NUCLEO-F446RE I2C1 master PB8/PB9 (CN10 pins 3/5) wired to
  I2C2 slave PB10/PB11 (CN10 pins 25/18) with 2 jumpers (SCL-SCL, SDA-SDA),
  common ground, and 2 external 4.7 kOhm pull-ups to 3.3 V; target test runs
  the I2C2 slave with the existing driver; only one I2C pin set is active at a
  time.

### 3.4 Environment prerequisites

- Clean task branch from `master` `69e8993`; STM32CubeIDE and Keil maintained
  builds via `Tools\build\build_project.bat`; host CMake/Ninja/CTest; Python
  style/naming/docs checks and tool self-tests.
- Baseline build from the unchanged tree before any source edit (BR-19); if
  baseline fails, stop and record blocker.
- Hardware wiring/flash only after code/tests are ready; use
  `Tools/hw/target.py` conservatively (validated `.hex`, `--confirm`, no
  option-byte/RDP/mass-erase); maintainer handles physical wiring/pull-ups.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, research, approval, baseline | Branch/plan committed; baseline recorded | Done |
| P1 | Portable HAL I2C contract, fake, unit/contract tests | Contract/unit/contract tests pass | Done |
| P2 | Driver review + non-blocking primitives + driver tests | Driver primitives tested; existing behavior preserved | Done |
| P3 | STM32F4 HAL I2C backend + BSP + backend tests/wrappers | Backend tests and maintained builds pass | Done |
| P4 | Target integration test, docs/D-047, hardware verification | Hardware evidence and checksum gates recorded | In progress |
| P5 | Review, audit, cleanup, pre-merge verification, merge | Audit PASS; exact-HEAD local/remote CI green; merged | Planned |

### Phase P0 — Task setup, research, approval, baseline

- **Objective:** Establish branch/plan, finish research and decisions, and
  record BR-19 baseline builds before editing.
- **Entry criteria:** Maintainer approved M5-D recommendations; working tree
  clean on `master` `69e8993`.
- **Work breakdown:**
  - [x] Create branch `feature/m5d-i2c` from `master`.
  - [x] Read rules, standards, architecture/decisions, existing I2C driver,
        examples, and UM1724 pin/pull-up references.
  - [x] Record maintainer decisions (section 3.3).
  - [x] Create this plan and update `plans/README.md`; commit plan first.
  - [x] Run baseline two-run clean builds for NUCLEO_F446RE in CubeIDE and
        Keil on the unchanged tree; record logs and checksums.
- **Deliverables:** Task branch; first plan commit; baseline evidence.
- **Evidence/verification:**
  - Plan commit: `5407f21` (`docs(plans): start M5-D I2C HAL task plan`);
    `check_docs.py`: 68 Markdown files, 540 relative links, 0 broken,
    0 plan-policy violations.
  - Baseline command:
    `EF_CUBEIDE_WORKSPACE='C:\Users\Welcome\AppData\Local\Temp\ef_cubeide_ws_NUCLEO_F446RE_270101'`
    then `cmd.exe //c "Tools\build\build_project.bat --product NUCLEO_F446RE
    --toolchain all --runs 2"` on unchanged tree `5407f21` -> exit 0.
  - CubeIDE runs 1/2 and 2/2: `0 errors, 0 warnings` and `CHECKSUM MATCH
    (content)`; Keil runs 1/2 and 2/2: `0 Error(s), 0 Warning(s)` and
    `CHECKSUM MATCH (content)`.
  - Baseline checksums: `cubeide NUCLEO_F446RE_26121700_7E48.hex xor16=7E48`,
    `cubeide NUCLEO_F446RE_26121700_1941.elf xor16=1941`,
    `keil NUCLEO_F446RE_26121700_7C70.hex xor16=7C70`,
    `keil NUCLEO_F446RE_26121700_90C9.axf xor16=90C9`.
  - Research notes recorded in section 3.2/3.3; `git ls-files` artifact check
    repeated on task start: no tracked binary/build artifacts.
- **Exit criteria:** Baseline builds pass 0 errors/0 warnings with recorded
  checksums; research/planning complete.
- **Rollback:** Remove only this new task branch if maintainer decides; do not
  touch other branches/plans.
- **Status:** Done

### Phase P1 — Portable HAL I2C contract, fake, unit/contract tests

- **Objective:** Add the portable contract and host test coverage before the
  platform backend.
- **Entry criteria:** P0 complete.
- **Work breakdown:**
  - [x] Add `Framework/Inc/hal/hal_i2c.h`:
    - types `HAL_I2C_Role_t` (master), `HAL_I2C_Addressing_t` (7-bit),
      `HAL_I2C_Config_t` (`clock_hz`, role, addressing, explicit padding);
    - `HAL_I2C_Ops_t` with `init`, `configure`, `write`, `read`,
      `write_read`;
    - handle `{ ops, context }`;
    - dispatch helpers `HAL_I2C_Init`, `HAL_I2C_Configure`, `HAL_I2C_Write`,
      `HAL_I2C_Read`, `HAL_I2C_WriteRead` validating NULLs, address <= 0x7F,
      pointer/length consistency, zero-length rules, and NULL ops ->
      `FW_STATUS_NOT_SUPPORTED`;
    - full Doxygen semantics: task-only/non-reentrant, timeout convention,
      partial count outputs, timeout/error abort + `HAL_I2C_Configure()`
      re-use covenant, status retvals.
  - [x] Add `Tests/Unit/fake_hal_i2c.{h,c}` with recording/fault injection for
        init/configure/write/read/write_read.
  - [x] Add `Tests/Unit/test_hal_i2c.c` covering every dispatch validation,
        zero-length rules, count propagation, status propagation, timeout/error
        cases, and NULL ops.
  - [x] Add `Tests/Contract/i2c/test_hal_i2c_contract.c` exercising shared
        conformance behavior against the fake ops (same staging rationale as
        D-045/D-046: backend conformance via platform stub tests plus target
        test).
  - [x] Register sources/tests in `Tests/Unit/CMakeLists.txt` and
        `Tests/Contract/CMakeLists.txt`; run style/naming checks and host
        build/CTest.
- **Deliverables:** `hal_i2c.h`, fake, unit tests, contract tests, CMake
  updates.
- **Evidence/verification:**
  - Code commit `0b0f940` (`feat(hal): add portable I2C HAL contract and
    tests`): adds `Framework/Inc/hal/hal_i2c.h`,
    `Tests/Unit/fake_hal_i2c.{h,c}`, `Tests/Unit/test_hal_i2c.c`,
    `Tests/Contract/i2c/test_hal_i2c_contract.c`, CMake registrations.
  - `check_c_style.py --fix` then `check_c_style.py`: `Checked 110 files: 0
    violation(s).`; `check_c_naming.py`: `Checked 110 files: 0 violation(s).`;
    `check_docs.py`: 68 Markdown files, 540 relative links, 0 broken,
    0 plan-policy violations.
  - Host CMake/CTest: `100% tests passed out of 22` including new
    `test_hal_i2c` and `test_hal_i2c_contract`.
  - Two-run CubeIDE/Keil builds at P1 tree: `0 errors, 0 warnings`, `CHECKSUM
    MATCH (content)` `7E48/1941` and `7C70/90C9` (firmware source set unchanged).
- **Exit criteria:** Contract compiles on host with warnings clean; all unit
  and contract tests pass; no platform/vendor includes in Framework.
- **Rollback:** Revert phase commits on task branch.
- **Status:** Done

### Phase P2 — Driver review + non-blocking primitives + driver tests

- **Objective:** Provide the minimal non-blocking STM32F446RE I2C driver seam
  needed by the HAL backend without changing existing driver API behavior.
- **Entry criteria:** P1 contract compiles/tests pass.
- **Work breakdown:**
  - [x] Review driver blocking master paths for HAL-relevant issues (bus-busy
        precheck, address NACK/AF handling, BERR/ARLO/OVR handling, STOP/BUSY
        completion, repeated start, 1-byte/last-two-byte receive ACK/STOP
        sequencing, flag clearing) and record findings in this plan.
  - [x] Add minimal public non-blocking driver primitives (names finalized
        during implementation, for example flag/status query, start/byte
        try/write, read data, address-flag clear, error-flag clear/abort,
        bus-free query), with input validation, Status_t returns, and complete
        header documentation; avoid exposing raw register access in HAL when a
        driver primitive is appropriate.
  - [x] Ensure existing `I2C_Init`, `I2C_MasterSendData`,
        `I2C_MasterReceiveData`, `I2C_MemWrite`, `I2C_MemRead`, IT/slave APIs
        retain their behavior and tests; make only minimal correctness fixes
        required by HAL needs and document them.
  - [x] Add/extend `Tests/Platform/STM32F446RE/test_i2c_driver.c` for new
        primitives: validation, flag/error behavior, START/byte/address-clear,
        abort/clear paths, timeout/error returns under stub registers, and
        compatibility cases.
  - [x] Update `Platform/STM32/STM32F446RE/Driver/README.md` if driver API
        docs are maintained there; update `Tests/Platform/CMakeLists.txt`.
- **Deliverables:** Driver header/source changes, driver host tests, README
  update if applicable.
- **Evidence/verification:**
  - **Driver review findings recorded:** `I2C_Init` validates config before
    clock/register access and has no fixed wait, so the HAL can prevalidate and
    call it after bus/free checks; existing blocking master APIs use fixed
    `I2C_TIMEOUT_LOOPS` and do not wait STOP/BUSY completion, so the HAL must
    use non-blocking primitives plus the TIM5 deadline and a bounded bus-free
    wait; blocking abort previously cleared only AF and did not clear
    BERR/ARLO/OVR, so `I2C_AbortMaster` now clears all error flags, issues STOP
    when MSL, and restores ACK; the driver has no BUSY precheck before START,
    so the HAL owns it through `I2C_IsBusBusy`; ADDR clear needs explicit
    SR1-then-SR2 reads and ACK handling for 1-byte receive stays in the HAL
    sequence.
  - **Added primitives:** `I2C_GetFlagStatus`, `I2C_GenerateStartCondition`,
    `I2C_ClearAddrFlag`, `I2C_TryWriteByte`, `I2C_TryReadByte`,
    `I2C_AbortMaster`; existing blocking paths share the start/addr-clear/
    abort primitives and keep fixed poll budgets and documented behavior.
  - Code commit `14c9240` (`feat(platform): add I2C non-blocking polling
    primitives`): driver header/source, `Driver/README.md`,
    `Tests/Platform/STM32F446RE/test_i2c_driver.c`,
    `Tests/Platform/CMakeLists.txt`.
  - `check_c_style.py`: `Checked 111 files: 0 violation(s).`;
    `check_c_naming.py`: `Checked 111 files: 0 violation(s).`;
    `check_docs.py`: 68 Markdown files / 540 links, 0 broken, 0 plan-policy
    violations.
  - Host CTest: `100% tests passed out of 23` including `test_i2c_driver`
    (validation paths; stub-driven HAL tests cover full flag/error sequences
    in P3). Note driver host tests only exercise validation because valid I2C
    instance pointers are MMIO addresses on the host; error/flag behavior is
    covered by HAL backend stub tests and target hardware.
  - CubeIDE/Keil two-run builds at P2 tree: `0 errors, 0 warnings`,
    `CHECKSUM MATCH (content)` `7E48/1941` and `7C70/90C9` (firmware output
    unchanged because I2C driver code is unreferenced/discarded by the current
    product image).
- **Exit criteria:** New primitives compile and pass host stub tests; existing
  I2C driver APIs/tests keep passing; no framework includes in driver.
- **Rollback:** Revert phase commits; baseline checksums from P0 remain.
- **Status:** Done

### Phase P3 — STM32F4 HAL I2C backend + BSP + backend tests/wrappers

- **Objective:** Implement the portable contract on STM32F446RE and expose
  board pin/instance identities.
- **Entry criteria:** P2 primitives available and tested.
- **Work breakdown:**
  - [x] Add `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_i2c.{h,c}`:
    - instance enum for I2C1..I2C3, context with driver handle/instance/flags;
    - `STM32F4_I2C_ContextInit` and exported `STM32F4_I2C_Ops`;
    - config mapping: master/7-bit validation, `clock_hz` -> highest supported
      <= request in {100k, 200k, 400k}, reject zero/too-low with
      `FW_STATUS_INVALID_PARAM`; own address fixed/zero-safe; ACK enabled for
      master receive;
    - init/configure prevalidation and rollback; apply-stage failure disables
      peripheral/unconfigured; active re-init BUSY;
    - write/read/write_read state machines with non-blocking driver primitives
      and TIM5-based timeout (0/FW_WAIT_FOREVER/finite wrap-safe; finite
      requires active timebase -> ERROR before hardware access);
    - bus-busy precheck before START -> BUSY without altering config; START,
      address, data phases, repeated START for write_read, STOP completion /
      bus-free wait on success;
    - NACK/AF, BERR/ARLO/OVR, time-source failure, timeout mapping; best-effort
      error clear/STOP on timeout/error; mark instance unconfigured requiring
      `HAL_I2C_Configure()` before reuse; partial counts semantics; zero-length
      no-op rules.
  - [x] Add `Tests/Platform/STM32F446RE/test_stm32f4_hal_i2c.c` with register/
        driver stubs and fake time harness covering validation, mapping,
        rollback, timeout/reconfigure rejection/recovery, NACK/error abort,
        busy-bus, write/read/write_read counts, zero-length, and isolation;
        register in `Tests/Platform/CMakeLists.txt`.
  - [x] Add BSP NUCLEO-F446RE I2C1 PB8/PB9 AF4 and I2C2 PB10/PB11 AF4 pin,
        AF, and instance getters in `bsp_nucleo_f446re.{h,c}`; update header
        comments with UM1724 CN10 pin references and pull-up/wiring note.
  - [x] Add `stm32f4_hal_i2c.c` to `Projects/NUCLEO_F446RE/Keil/NUCLEO_F446RE.uvprojx`
        and CubeIDE `.cproject` as required; do not alter product `main.c`.
  - [x] Run host CTest, style/naming checks, and two-run CubeIDE/Keil builds
        on the phase tree; record checksums.
- **Deliverables:** HAL backend header/source, backend host tests, BSP getters,
  build wrapper updates.
- **Evidence/verification:**
  - Supporting driver primitives commit `ee29e50`
    (`feat(platform): add I2C config validation and address primitives`):
    `I2C_ValidateConfig` extracted from `I2C_Init`, `I2C_SendAddress` EV5
    primitive shared with blocking/IT paths, validation tests, README update,
    and `hal_i2c.h` timeout-0 pre-start documentation clarification. Host
    CTest 23/23; two-run builds matched (CubeIDE 7E48 hex/376F elf; Keil
    7C70 hex/90C9 axf).
  - Backend commit `e89726e` (`feat(platform): add STM32F4 I2C HAL backend
    and BSP pin map`): `stm32f4_hal_i2c.h`, `stm32f4_hal_i2c.c`,
    `test_stm32f4_hal_i2c.c`, BSP I2C1/I2C2 getters, Keil HAL source entry,
    CMake test registration. CubeIDE discovers HAL sources from the linked
    `Platform/.../HAL` source entry; no `.cproject` edit needed for the HAL
    source. `main.c` untouched.
  - Backend behavior recorded in code/tests: `clock_hz` thresholds map
    100000/150000 -> 100 kHz, 200000/399999 -> 200 kHz, 400000/800000 ->
    400 kHz; `clock_hz < 100000` rejected; `I2C_ValidateConfig` prevalidation
    failure preserves active config; bus-busy precheck returns BUSY;
    apply-stage Init/ClearFlag/PE/ACK failures disable and unconfigure; ACK
    enabled after PE; TIM5-backed deadline loops; timeout-0 pre-start TIMEOUT
    with count 0 and config active; write/read/write_read success, partial
    timeout counts, NACK abort/unconfigured, and reconfigure recovery all
    covered by stub tests. Host `ctest --preset host --output-on-failure`
    24/24 passed.
  - `check_c_style.py` / `check_c_naming.py`: 114 files, 0 violations;
    `check_docs.py`: 68 Markdown files / 540 links, 0 broken, 0 plan-policy
    violations.
  - CubeIDE/Keil two-run builds at P3 tree: `0 errors, 0 warnings`,
    `CHECKSUM MATCH (content)`; CubeIDE `7E48` hex / `A904` elf; Keil `743C`
    hex / `A547` axf (backend source compiled in both toolchains; CubeIDE hex
    unchanged because unreferenced sections are discarded, Keil artifact
    includes its linked image change).
- **Exit criteria:** Backend compiles in both maintained toolchains; host tests
  pass; BSP pins match UM1724; no architecture/include violation.
- **Rollback:** Revert phase commits; return to P2 if driver seam insufficient.
- **Status:** Done

### Phase P4 — Target integration test, docs/D-047, hardware verification

- **Objective:** Prove the HAL + backend on NUCLEO-F446RE hardware and promote
  durable contract decisions.
- **Entry criteria:** P3 backend/BSP builds and host tests pass; maintainer
  wiring available.
- **Work breakdown:**
  - [ ] Add `Tests/Integration/NUCLEO_F446RE/test_i2c.c` using BSP I2C1 PB8/PB9
        as HAL master and a small I2C2 PB10/PB11 slave on the same board
        (existing driver slave/IRQ path) with address e.g. 0x3C; verify:
        write transaction, read transaction, repeated-start `write_read`
        register readback, NACK/nonexistent-address error mapping, a forced
        timeout/abort + `HAL_I2C_Configure` recovery, and bus-free/idle state;
        LD2 PASS/FAIL pattern (restore/use PA5 safely, no SPI conflict) and
        honest register/bus evidence.
  - [ ] Update `Tests/Integration/NUCLEO_F446RE/README.md` with I2C wiring:
        CN10 pin 3 (PB8 SCL) <-> pin 25 (PB10 SCL), CN10 pin 5 (PB9 SDA) <->
        pin 18 (PB11 SDA), common GND, 2x 4.7 kOhm pull-ups to 3.3 V; note
        only one I2C pin set active and PB8/PB9 Arduino routing solder
        bridges where relevant.
  - [ ] Update `.cproject`/`.uvprojx` via `Tools/build/select_active_source.py`
        or explicit wrapper edits so default main excludes `test_i2c.c` and
        tool can switch to test; verify XML validity.
  - [ ] Run hardware target test on connected NUCLEO-F446RE once maintainer
        confirms wiring; flash validated `.hex` with `Tools/hw/target.py
        flash ... --confirm`; capture LD2/register/timing evidence. If wiring
        or board is unavailable, record the blocker honestly and do not claim
        hardware pass; route through maintainer.
  - [ ] Add D-047 to `Documents/Architecture/05-architectural-decisions.md`
        covering contract API, scope/deferrals, clock mapping, driver seam,
        timeout/abort/reconfigure covenant, BSP wiring, target bench, and
        consistency with D-045/D-046; update any affected architecture/README
        docs if needed; run `check_docs.py`.
  - [ ] Run two-run CubeIDE/Keil builds on the final tree, capture checksum
        trailers, update plan evidence.
- **Deliverables:** Target test, README, D-047, wrapper updates, hardware
  evidence, final checksums.
- **Evidence/verification:** Host CTest; target test build/flash/log/register
  captures; LD2 observation; `checksum-compare.txt` and checksums; docs check.
- **Exit criteria:** Target test compiles, runs on hardware with documented
  PASS evidence (or explicit recorded blocker with owner/next action), docs
  check clean, maintained builds reproducible.
- **Rollback:** Revert phase commits/target test; hardware wiring is
  maintainer-owned; no persistent board changes beyond flashed test image.
- **Status:** Planned

### Phase P5 — Review, audit, cleanup, pre-merge verification, merge

- **Objective:** Close the task via independent review, audit, plan deletion,
  exact-HEAD local/remote verification, and merge/tag authorization.
- **Entry criteria:** P0-P4 complete with evidence.
- **Work breakdown:**
  - [ ] Independent review of full `master..HEAD` diff against the review
        checklist (`Documents/06-development-workflow.md` section 7), including
        layer includes, contract semantics, driver compatibility, ISR/task
        context, timeout/abort, counts, build files, docs, and tests.
  - [ ] Resolve all blocking findings or record deferral with owner/milestone;
        re-run affected checks/builds/hardware if changed.
  - [ ] Record audit traceability table criterion -> commit -> evidence and
        audit PASS (or RETURN and fix).
  - [ ] Commit plan audit record; then in a separate cleanup commit delete only
        `plans/270101_m5d-i2c/` and reset `plans/README.md`; ensure plan never
        enters `master`.
  - [ ] On exact cleanup HEAD run full local verification: style/naming/docs
        checks, Python tool self-tests, host CMake/CTest, CubeIDE/Keil two-run
        builds with checksum match; re-verify hardware if target code changed.
  - [ ] Push task branch; wait for remote GitHub Actions on exact cleanup HEAD
        to complete success in all jobs; record run ID/URL/jobs.
  - [ ] Merge `feature/m5d-i2c` into `master` with `--no-ff` only after local
        + remote pass; push `master`; do not delete branch.
  - [ ] Create annotated D-015 merge tag and, if Keil modelversion checksum
        changed vs `NUCLEO_F446RE_26121700_7C70`, D-017 project tag on merge
        commit; only with explicit maintainer authorization; verify remote refs
        and post-merge CI.
- **Deliverables:** Review/audit records; cleanup commit; local/remote
  verification evidence; merge commit; authorized tags; post-merge CI.
- **Evidence/verification:** Reviewer verdict; audit table; cleanup diff; local
  command outputs; remote run ID/URL/jobs; merge commit; tags and remote refs.
- **Exit criteria:** Audit PASS; local + remote CI green on exact pre-merge
  HEAD; merge complete; branch intact; plan absent from `master`; tags
  authorized/recorded.
- **Rollback:** Return to earlier phase on findings; never merge on failed
  gate; never rewrite shared history or delete branch.
- **Status:** Planned

## 5. Stage gates

Every phase passes the team loop:

```text
Task start -> Research -> Planning -> Implement -> Review -> Audit
           -> Plan cleanup -> Pre-merge verification (local + remote)
           -> Merge or formal close
```

Evidence is recorded in the relevant phase section. Before merging, local
verification and remote GitHub Actions CI on the exact task-branch HEAD to be
merged (including plan-cleanup commit) must pass; no local-only waiver is
planned unless recorded by the maintainer.

## 6. Deliverables and acceptance criteria

- **Deliverables:** `Framework/Inc/hal/hal_i2c.h`; fake/unit/contract tests;
  STM32F446RE I2C driver primitives + host tests + README; STM32F4 I2C HAL
  backend + stub tests; NUCLEO-F446RE BSP I2C1/I2C2 mapping; target
  integration test + README; D-047; build wrapper updates; review/audit/CI/merge
  evidence; authorized tags.
- **Acceptance criteria:**
  1. Contract exposes `init/configure/write/read/write_read`, 7-bit master
     scope, `clock_hz` max-request mapping to {100k,200k,400k}, zero-length
     semantics, `timeout_ms` convention, statuses, and timeout/error
     abort/reconfigure covenant; Framework has no platform/vendor/RTOS include.
  2. Fake + unit + contract tests cover validation, status/count propagation,
     zero-length, timeout/error paths, and NULL ops; registered in host CMake
     and passing.
  3. Driver non-blocking primitives are validated/documented/tested; existing
     blocking/IT/slave driver behavior remains compatible (existing tests
     pass); no register-level access outside `Platform/**/Driver/` or
     `Platform/**/HAL/`.
  4. STM32F4 backend validates configs pre-apply (old config retained on
     failure), rolls back apply failures, maps statuses/errors/bus-busy,
     enforces timeouts via active TIM5 helper, handles repeated START and
     one-byte/last-two-byte receive sequencing, marks unconfigured after
     timeout/error and supports recovery via `HAL_I2C_Configure`; stub tests
     cover mapping/rollback/timeouts/NACK/OVR/BUSY/partial counts/isolation.
  5. BSP exposes I2C1 PB8/PB9 AF4 and I2C2 PB10/PB11 AF4 pin/instance
     identities matching UM1724; build project lists updated so both toolchains
     compile the new platform source.
  6. Target integration test builds/flashes/runs on NUCLEO-F446RE with the
     documented wiring and captures real evidence for write, read, write_read,
     NACK/error, timeout/reconfigure, and LD2 status; if hardware unavailable,
     blocker recorded honestly with owner and next action, not claimed as pass.
  7. D-047 and affected README/driver docs updated; `check_docs.py` clean.
  8. BR-19 baseline recorded before first edit; final CubeIDE/Keil two-run
     builds show `CHECKSUM MATCH (content)` with 0 errors/warnings; real
     checksums in code commit trailers; independent review APPROVE; audit PASS;
     plan removed in separate cleanup commit; local + remote CI green on exact
     cleanup HEAD before `--no-ff` merge; branch retained; tags only with
     explicit maintainer authorization.
- **What must not happen:** framework include leaks, registering/keeping
  mutable global state, dynamic allocation, fixed-poll timeout replacing
  `timeout_ms`, breaking existing I2C driver APIs/tests, claimed hardware/CI
  results without evidence, plan entering `master`, branch deletion, history
  rewrite.

## 7. Evidence plan

- **Commands (expected):**
  - `python Tools/standards/check_c_style.py --fix` / `check_c_style.py`,
    `check_c_naming.py`, `Tools/check_docs.py`.
  - Python tool self-tests (`Tools/standards`, `Tools/build`, `Tools/hw`).
  - `cmake --preset host && cmake --build --preset host &&
    ctest --preset host --output-on-failure`.
  - `Tools\build\build_project.bat --product NUCLEO_F446RE --toolchain all
    --runs 2` before edits (BR-19) and on final/exact cleanup HEAD; record
    `Output/` manifests and checksums.
  - `python Tools/build/select_active_source.py test_i2c` (or equivalent) to
    select target test and verify wrappers; flash with
    `python Tools/hw/target.py flash <hex> --confirm`; observe LD2 and read
    registers with `python Tools/hw/target.py ...`.
  - `git ls-files | grep -E '\.(o|elf|hex|axf|map)$'` -> empty; `git diff
    --check`.
- **Hardware verification method:** Maintainer wires CN10 pins 3↔25 (SCL),
  5↔18 (SDA), common GND, 2x 4.7k pull-ups to 3.3 V; flash target test; observe
  LD2 PASS pattern and capture UART/debug/register/log evidence where
  available; record exact commands and outputs; stop on probe/target failure.
- **Documentation/link checks:** `python Tools/check_docs.py` after D-047/
  README/plan edits.
- **Artifacts:** Generated `Debug/`/`Output/` remain ignored; no binaries
  committed; plan directory removed only in cleanup commit.

## 8. Risks, rollback, and dependencies

- **Risks:**
  - I2C bus electrical/wiring issues (missing pull-ups, swapped SCL/SDA, no
    common ground) cause target failures; mitigated by UM1724 pin table,
    explicit wiring documentation, maintainer wiring confirmation, and
    register/bus evidence before claiming pass.
  - I2C protocol corner cases (1-byte read, last-two-byte NACK/STOP, BTF/ADDR
    clear sequences, repeated START, BUSY flag after STOP, NACK/AF, BERR/ARLO/
    OVR, clock stretching) may need careful stub tests and hardware
    verification; record driver review findings and keep timeout bounded.
  - Bus lockup after timeout/error: backend must clear error flags/issue
    best-effort STOP, wait bounded bus-free, and leave instance unconfigured
    requiring reconfigure; never hang indefinitely except explicit
    `FW_WAIT_FOREVER`.
  - Driver refactor may subtly change existing blocking/IT/slave paths; keep
    changes additive/minimal, preserve existing APIs/tests, and test both old
    and new primitives.
  - Struct padding/enum size differences across host GCC/CubeIDE GCC/Keil AC6
    (`-Wpadded`); verify config layout and build warnings on all toolchains.
  - Target test slave ISR conflicts or test-wrapper source-selection errors;
    validate with `select_active_source.py --show` and build both wrappers;
    restore default main selection after target test.
- **Rollback:** Revert individual phase commits on `feature/m5d-i2c`; baseline
  evidence remains in P0; never rewrite shared history or delete branches.
- **Dependencies:** Maintained CubeIDE/Keil, host CMake/Ninja/CTest, Python
  checks, GitHub Actions, NUCLEO-F446RE board + ST-LINK + wiring/pull-ups.
- **Decisions required before implementation:** Maintainer decisions in 3.3
  approved; no further architecture decision needed before P1. Tag creation
  requires explicit maintainer authorization after final checksums are known.

## 9. Plan maintenance and lifecycle

- This plan is the first commit of `feature/m5d-i2c`; implementation commits
  follow it.
- Plan starts with audit `PENDING`; phase status is updated at phase
  boundaries; final accepted state records audit `PASS` and evidence.
- After audit `PASS` and before merge, delete only this plan directory in a
  separate cleanup commit on the task branch; never delete another task's plan
  or the branch.
- Promote durable outcomes to official docs/decision log (D-047) before plan
  deletion; official docs must not link to this plan.

## 10. Audit record

- **Audit status:** PENDING
- **Findings / traceability:** to be completed at P5.
