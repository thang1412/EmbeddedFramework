# STM32F446RE Driver Hardening Task Plan

- **Plan ID:** `261220_driver-hardening`
- **Task:** Harden the STM32F446RE MCU driver layer, driver status contract, and related HAL status mapping without changing the framework architecture.
- **Status:** Active — P0 research and contract decisions pending
- **Owner:** maintainer
- **Task branch:** `fix/driver-hardening`
- **Stable trunk:** `master`
- **Started:** 2026-12-20
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

This plan is the first commit of the `fix/driver-hardening` task branch.
Implementation commits follow it.

## 1. Goal and success definition

Deliver a driver layer that is safe for framework layers to consume:

- Every driver API validates its public boundary and returns an unambiguous
  status; blocking operations and stateful interrupt operations do not conflate
  invalid arguments with busy or success.
- Driver statuses translate to `FW_Status_t` explicitly at platform HAL
  boundaries; no future status is silently collapsed by a catch-all default.
- Known functional defects in GPIO/EXTI/lock, TIM, DMA, USART, I2C, SPI, ADC,
  CRC, RCC, PWR, and common driver primitives are fixed or explicitly deferred
  by a recorded decision.
- Driver documentation matches behavior; comments describe current/future
  behavior without plan/phase/step references.
- Host/tool/style/docs checks pass; both maintained toolchains build clean with
  0 errors and 0 warnings and reproduce checksums; changed hardware behavior
  is verified on the board with a separate integration test, not `main.c`.
- Audit PASS is recorded; the task plan is removed before merge and the branch
  is left to the user.

## 2. Scope and non-goals

In scope:

- `Platform/STM32/STM32F4/STM32F446RE/Driver/**`: all STM32F446RE driver
  headers and sources.
- Platform HAL status mapping helpers that translate driver `Status_t` to
  `FW_Status_t`, and HAL boundary behavior related to those statuses.
- Driver API contract documentation, coding-standard compliance in driver
  files, and driver-focused host or target tests.
- `Tests/Unit/**` host tests/fakes where a defect can be tested without
  register access, and `Tests/Integration/NUCLEO_F446RE/**` target tests for
  behavior that needs hardware.
- `Documents/07-decision-log.md`, relevant architecture/HAL docs, and
  standards updates required by driver contract decisions.
- `Tools/run_host_tests.py` only if new host tests require runner changes.

Out of scope:

- New framework HAL contracts or Manager/Application modules.
- Full UART/SPI/I2C/TIM/DMA HAL interfaces; only the driver contracts and
  status semantics needed for future HAL adapters are hardened here.
- RTOS integration, system timebase service, logging service, CMake host
  build migration, Keil transition, or bootloader work.
- Board hardware changes, pinout changes, or new peripheral examples.
- Using `Projects/NUCLEO-F446RE/Src/main.c` as a test harness.

Explicitly deferred:

- Full HAL peripheral expansion (M4 work) and CMake/CTest host build.
- Any driver API change that affects a future portable HAL contract must be
  recorded as a decision and kept backward-compatible within this task unless
  a breaking change is explicitly approved.

## 3. Inputs and prerequisites

- Merged `master` at `dfc4539` (M3 GPIO vertical slice merged; task plan
  removed from trunk).
- Baseline evidence from `master` `dfc4539` on 2026-12-20:
  - CubeIDE clean build: 0 errors, 0 warnings; text 5748, data 0, bss 1568;
    `NUCLEO_F446RE_26121700_4F3C.hex` (`4F3C`),
    `NUCLEO_F446RE_26121700_E287.elf` (`E287`); `CHECKSUM MATCH (content)`;
    `build-info.json` `dirty: false`.
  - Keil clean rebuild: 0 errors, 0 warnings; Code 7242, RO-data 598,
    RW-data 0, ZI-data 1032; `NUCLEO_F446RE_26121700_4F03.hex` (`4F03`),
    `NUCLEO_F446RE_26121700_603C.axf` (`603C`); `CHECKSUM MATCH (content)`;
    `build-info.json` `dirty: false`.
  - Host tests: `python Tools/run_host_tests.py` → 5/5 PASS
    (`common`, `common_assert_disabled`, `hal_gpio`, `dev_led`,
    `dev_button`); docs check: 59 Markdown files, 264 links, 0 broken/0
    plan-policy violations.
- NUCLEO-F446RE board, ST-LINK, CubeIDE GNU Arm toolchain, Keil MDK ARM
  Compiler 6, host GCC, Python 3.
- Reference documents: RM0390 (STM32F446 reference manual), RM0090 (DMA/GPIO
  related chapters), repository driver headers/comments, and the M3 review
  findings listed in section 8.
- Rules/standards: `AGENTS.md`, `rules/architecture-rules.md`,
  `rules/coding-rules.md`, `standards/c-coding-standard.md`,
  `standards/error-handling.md`, `standards/hal-api-standard.md`, and
  `Tools/build/README.md`.
- Known constraint: M3 merged baseline must remain buildable; `main.c` stays
  the minimal product composition root; driver changes must not introduce
  framework/platform include violations.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, review backlog, contract decisions | Plan/branch/baseline and decisions recorded | Planned |
| P1 | Driver status/common/GPIO hardening | Status contract + common/GPIO defects fixed and tested | Planned |
| P2 | High-impact peripheral hardening | TIM/DMA/USART/I2C defects fixed and verified | Planned |
| P3 | Remaining driver/API cleanup | SPI/ADC/CRC/RCC/PWR/docs cleanup complete | Planned |
| P4 | Verification, audit, and close | Evidence complete; audit PASS; cleanup/merge/tags | Planned |

### Phase P0 — Task setup, review backlog, and contract decisions

- **Objective:** freeze the finding backlog and make the contract decisions
  required before editing driver code.
- **Entry criteria:** M3 merged on `master`; clean baseline recorded.
- **Work breakdown:**
  - [x] Create `fix/driver-hardening` branch from `master`; commit this plan
    first.
  - [x] Record BR-19 baseline builds/checksums on `dfc4539`.
  - [ ] Read driver sources, headers, RM0390/RM0090 relevant chapters, and
    existing tests; confirm each backlog finding.
  - [ ] Record maintainer decisions for:
        - driver `Status_t` and busy/IT-state contract (extend `Status_t` with
          `STATUS_BUSY`, or define a strict adapter contract between driver
          state codes and `FW_Status_t`);
        - `DMA_Start`/`DMA_PeripheralTransfer` address semantics for
          memory-to-peripheral direction;
        - `SPI_EVENT_TX_CMPLT` timing versus `BSY` (wait for BSY or separate
          TX-empty/TX-done event);
        - validation convention for `EnorDi`, pin state, and register helper
          bounds;
        - compiler-extension handling for `__weak`, inline asm, and mutable
          driver callback/critical-section state;
        - whether HAL status mapper changes are explicit-case mappings with a
          documented fallback and compile-time enum coverage.
  - [ ] Promote accepted API/architecture decisions to
    `Documents/07-decision-log.md` and update relevant official docs before
    implementation.
- **Deliverables:** branch, plan, baseline record, confirmed finding list,
  decision-log entries for contract decisions.
- **Evidence/verification:** `git log`, baseline build metadata/checksums,
  host/docs baseline outputs, decision-log entries.
- **Exit criteria:** all P0 decisions recorded; no blocking unknown remains;
  finding-to-phase mapping agreed.
- **Status:** In progress — branch/plan/baseline done; research/decisions pending.

### Phase P1 — Driver status, common primitives, and GPIO hardening

- **Objective:** make the shared driver contract and the GPIO backend safe for
  current and future framework consumers.
- **Entry criteria:** P0 contract decisions recorded.
- **Work breakdown (IDs refer to section 8):**
  - [ ] **DRV-01 Status/busy contract:** implement the approved contract for
    `Status_t`, blocking versus IT APIs, and explicit `FW_Status_t` mapping.
    Update `stm32f4_gpio_map_status()` and `stm32f4_clock_map_status()` to map
    every documented status explicitly; document any fallback. Preserve
    `FW_STATUS_TIMEOUT` and propagate `FW_STATUS_BUSY` where applicable.
  - [ ] **DRV-02 IT status conflation:** correct USART/SPI/I2C IT entry APIs
    that return `uint8_t` state codes, return busy for NULL/invalid input, or
    return READY for rejected requests. Either return `Status_t` with an
    explicit busy path or expose a documented status + state query contract.
  - [ ] **DRV-03 Common primitives:** validate `Pos < 32` in `PeriEnable` and
    related bit helpers; reject `FlagName == 0` in `WaitForFlagSet/Reset`;
    use direct write + barrier for NVIC ISER/ICER; verify or correct
    `SysTick_Init`/`SysTick_DelayMs` contract and document timebase ownership;
    fix `PeriphDeInitAll` scope/documentation (AHB2/AHB3 and LPEN registers);
    replace fragile critical-section nesting state or justify it; handle
    compiler extensions per coding rules.
  - [ ] **DRV-04 GPIO EXTI ownership/lifecycle:** only clear an EXTI line and
    its callback when the current port owns the line (`EXTICR`); release
    EXTI triggers/mask/mux when a pin leaves an interrupt mode; make
    `GPIO_PinConfigGet()` check `EXTICR`/`IMR`; clear port callbacks on
    `GPIO_DeInit`; avoid clearing another port's line in `GPIO_PinDeInit`.
  - [ ] **DRV-05 GPIO LCKR:** implement the reference-manual lock sequence for
    the complete selected pin mask in one sequence, with the required
    read-backs and `LCKK` verification; ensure multi-pin lock cannot report a
    false success.
  - [ ] **DRV-06 GPIO API hardening:** validate port pointers against
    GPIOA..GPIOH; validate `GPIO_PinWrite` state; replace RMW on `SWIER` with
    an appropriate write; document non-atomic toggle behavior or make it safe;
    justify or remove mutable callback table state; align header claims.
  - [ ] **HAL mapping check:** verify `stm32f4_hal_gpio` backend still maps
    portable config/pin/state correctly and has explicit status coverage;
    add tests where feasible.
- **Deliverables:** driver contract and common/GPIO fixes, updated headers/docs,
  tests/evidence for fixed behavior.
- **Evidence/verification:** host tests for pure helpers if added; ARM GCC
  syntax/`-Wpadded`; target build; hardware integration test where needed.
- **Exit criteria:** P1 findings resolved or explicitly deferred with owner
  and next milestone; no regression in M3 GPIO tests/demo build.
- **Status:** Planned.

### Phase P2 — High-impact peripheral hardening (TIM, DMA, USART, I2C)

- **Objective:** fix defects in peripherals that framework HAL layers and
  integration tests will consume next.
- **Entry criteria:** P1 status contract in place (or approved compatible
  contract); baseline still green.
- **Work breakdown:**
  - [ ] **DRV-07 TIM:** enforce 16-bit versus 32-bit ARR/CCR/PSC bounds by
    timer instance (TIM2/TIM5 32-bit; other timers 16-bit); load prescaler/
    auto-reload with an update event after configuration (or document and
    enforce required sequence); invoke `TIM_UpdateEventCallback()` from an
    update-event IRQ handler or remove the dead contract; clear stale
    CCMR/CCER/SMCR/DIER state on init; keep docs accurate.
  - [ ] **DRV-08 DMA:** make `DMA_Start` direction-aware and consistent with
    `DMA_PeripheralTransfer` (PAR is the peripheral side, M0AR is memory;
    source/destination interpretation must not reverse MEM_TO_PERIPH); bound
    NDTR to 16-bit `0xFFFF`; verify memory-to-memory/PFCTRL requirements
    against RM0090; decide whether interrupt enables are configurable or
    document the fixed mask; make rc_w1 clear writes unambiguous; update
    header contract.
  - [ ] **DRV-09 USART:** enforce BRR mantissa range and correct rounding
    carry for OVER8=0/1; reject unrepresentable baud rates; require UE=0 for
    BRR programming or document/enforce; fix error IRQ ordering/clearing so
    RXNE DR reads do not silently hide ORE/PE/FE/NE and EIE-only flags do not
    storm; apply approved IT busy/invalid status contract; verify with
    reference vectors and board test.
  - [ ] **DRV-10 I2C:** handle address NACK/AF in blocking master paths with
    STOP/cleanup; reject out-of-range SCL speeds and compute CCR in 32 bits
    before narrowing/validation; ensure re-init disables PE before protected
    register writes; apply IT busy/invalid contract; verify timeout cleanup.
- **Deliverables:** TIM/DMA/USART/I2C fixes, updated headers, tests/evidence.
- **Evidence/verification:** host tests where logic is portable; target build
  and board check for each changed behavior; no regression in M2 clock/USART
  baseline or M3 GPIO integration test.
- **Exit criteria:** P2 findings resolved or explicitly deferred; all changed
  peripherals build clean in both toolchains and have verification evidence.
- **Status:** Planned.

### Phase P3 — Remaining peripherals, validation, and documentation cleanup

- **Objective:** close lower-severity defects and remove misleading driver
  documentation/contract drift.
- **Entry criteria:** P1/P2 complete or their contract decisions stable.
- **Work breakdown:**
  - [ ] **DRV-11 SPI:** resolve `SPI_EVENT_TX_CMPLT` timing versus `BSY`
    per decision; correct flag-clear documentation/behavior; ensure IT status
    contract and error paths are unambiguous; verify `SPI_SendData` BSY
    requirement is documented and tested/covered.
  - [ ] **DRV-12 ADC:** clear stale SQR1/SQR2/SQR3 and configuration fields on
    re-init; handle or restrict JEOC interrupt enable/flag/callback; ensure
    IRQ enable checks and OVR/EOC clearing order are correct.
  - [ ] **DRV-13 CRC:** verify byte-wise CRC against RM0390 reference vectors;
    fix 8-bit calculation/access method if the current 32-bit store does not
    process one byte as documented; add a host- or target-verifiable vector
    check.
  - [ ] **DRV-14 RCC/PWR:** resolve RCC PLL exact-division restriction or
    document valid hardware range; guard `PLLM == 0` in clock read-back;
    validate LSE/LSI `EnorDi` and disable waits; restore or document
    `SLEEPDEEP`/`SLEEPONEXIT` after Stop; use direct write for PWR rc_w1
    clear bits; align any-bit flag documentation.
  - [ ] **DRV-15 Cross-driver hygiene:** make validation conventions consistent
    where agreed; fix false/misleading header claims; remove phase/plan
    references from driver comments; justify or remove mutable global state;
    update affected official docs/decision log; ensure no framework layer
    gains a platform include.
- **Deliverables:** remaining driver fixes and docs; updated decision log.
- **Evidence/verification:** build/test/style/docs checks; board verification
  for changed peripherals; reference-vector evidence for CRC/USART.
- **Exit criteria:** all findings resolved or explicitly deferred; docs match
  current code; no unresolved blocking item.
- **Status:** Planned.

### Phase P4 — Verification, audit, and close

- **Objective:** prove the hardening against the baseline and close the task
  cleanly.
- **Entry criteria:** P1–P3 exit criteria met.
- **Work breakdown:**
  - [ ] Run targeted host tests, tool test suites, style/formatter checks,
    docs checks, and whitespace checks.
  - [ ] Build maintained project in CubeIDE and Keil twice per toolchain from
    a clean tree; require 0 errors/0 warnings and
    `CHECKSUM MATCH (content)` on the second run; record sizes/checksums.
  - [ ] Run target integration tests (separate test source under
    `Tests/Integration/NUCLEO_F446RE/`, not `Src/main.c`) and record
    hardware evidence for every changed observable behavior.
  - [ ] Confirm no regression in M2 clock/USART baseline and M3 GPIO tests;
    restore product `main.c` as the default active source after test runs.
  - [ ] Complete solo self-review/audit record against section 6 criteria;
    record findings/deferrals and update phase statuses.
  - [ ] Record D-015 checksum trailers on code/build commits; after audit PASS
    delete only this task's plan in a separate cleanup commit on the task
    branch; merge `--no-ff` after maintainer authorization and create
    authorized annotated tags on the merge commit; leave branch to the user.
- **Deliverables:** verification evidence, audit record, cleanup commit,
  merged branch, authorized tags.
- **Evidence/verification:** commands/logs, artifact manifests, hardware
  observations, audit record.
- **Exit criteria:** audit PASS, plan removed before merge, merge/tag records
  complete, branch untouched.
- **Status:** Planned.

## 5. Stage gates

Every phase follows:

```text
Research -> Planning -> Implement -> Review -> Audit
```

- Plan first: this plan is committed before any implementation commit.
- Each finding must be recorded as resolved or explicitly deferred with an
  owner and next milestone.
- Implementation remains within driver/HAL-test/docs scope; architecture or
  HAL contract changes require a decision-log entry and maintainer approval.
- Target verification uses dedicated integration test sources; product
  `Projects/NUCLEO_F446RE/Src/main.c` stays the minimal composition root.
- Audit PASS is required before plan cleanup and merge; never mark a phase
  Done without evidence.

## 6. Deliverables and acceptance criteria

Deliverables:

- Hardened STM32F446RE driver headers/sources and related HAL status mappers.
- Driver status/API contract decisions recorded in the decision log.
- Updated driver documentation and affected official docs.
- Host tests and target integration tests for changed behavior.
- Clean CubeIDE and Keil builds with reproducible checksums.
- Hardware verification evidence for changed target behavior.
- Completed audit record; plan cleanup commit before merge.

Acceptance criteria:

1. Every finding in section 8 is fixed or explicitly deferred by recorded
   decision with owner/next milestone.
2. Driver APIs validate public boundaries and never return generic success for
   rejected input; busy, invalid-parameter, timeout, and unsupported cases have
   unambiguous mappings where the API supports them.
3. Platform HAL status mappers explicitly handle every driver status; no
   silent catch-all collapse of a new/unknown status.
4. GPIO EXTI ownership/lifecycle and LCKR behavior match RM0390; no cross-port
   EXTI corruption or false lock success.
5. TIM/DMA/USART/I2C defects in P2 are fixed or explicitly deferred with
   hardware/RM evidence.
6. Remaining driver docs match behavior; no plan/phase/step/legacy references
   in driver or official code/comments.
7. Framework layering remains intact: no platform/vendor headers in
   `Framework/`, no vendor types in framework headers, no new global mutable
   state without justification.
8. Host/tool/style/docs/whitespace checks pass; CubeIDE and Keil clean builds
   produce 0 errors/0 warnings and matching second-build checksums.
9. Target verification evidence is recorded using separate integration test
   sources; product `main.c` is not used as a test harness.
10. Audit record is complete and the plan is removed in a separate cleanup
    commit on the task branch before merge; branch is left to the user and
    tags are created only when authorized.

What must not happen:

- Adding new framework architecture or broad HAL contracts without an
  approved decision.
- Hiding unresolved driver defects by weakening tests or dropping statuses
  (for example collapsing BUSY/TIMEOUT into ERROR without a documented reason).
- Putting test logic back into `Projects/NUCLEO_F446RE/Src/main.c`.
- Committing generated build artifacts, binaries, logs, or machine-specific
  paths.
- Merging the plan into `master` or deleting another task's plan/branch.

## 7. Evidence plan

- Baseline record: merged `master` `dfc4539` builds/checksums and host/docs
  checks in section 3.
- Per phase: host tests (`python Tools/run_host_tests.py`), tool test suites
  (`Tools/standards`, `Tools/build`, `Tools/logic_sr`), style checks
  (`Tools/standards/check_c_style.py`), `Tools/check_docs.py`, and
  `git diff --check`.
- Target builds: two clean CubeIDE builds and two clean Keil rebuilds per
  final state; record logs, sizes, `Output/checksums.xor16`, and
  `checksum-compare.txt` (`CHECKSUM MATCH (content)`).
- Hardware: separate integration test under
  `Tests/Integration/NUCLEO_F446RE/` selected as the active application
  source; record observed behavior and restore `Src/main.c` default
  afterward. Do not record hardware results that were not observed.
- Decisions: entries in `Documents/07-decision-log.md` before the affected
  implementation phase; official docs updated in the same change as code.
- Closeout: D-015 checksum trailers on code/build commits; cleanup commit;
  merge `--no-ff`; authorized annotated merge/project tags.

## 8. Review finding backlog (source)

Severity is a review estimate; implementers must confirm each finding against
RM0390/RM0090 and current code before fixing. Line references are to merged
master at task start.

| ID | Severity | Area / file | Finding summary | Target phase |
| -- | -------- | ----------- | --------------- | ------------ |
| DRV-01 | High | `stm32f446xx.h`, HAL status maps | `Status_t` lacks BUSY/parameter detail; HAL mappers use catch-all default to ERROR and cannot represent BUSY; status contract must be explicit. | P1 |
| DRV-02 | High | USART/SPI/I2C IT APIs | IT start APIs return `uint8_t` state codes, return BUSY for NULL arguments, and can return READY for rejected input; busy/invalid/success conflated. | P1/P2 |
| DRV-03 | High | `stm32f446xx_common_driver.c/.h` | `PeriEnable` shifts without `Pos < 32` validation; `WaitForFlag*` accept zero mask; NVIC ISER/ICER uses RMW; SysTick docs conflict with implementation; `PeriphDeInitAll` omits AHB2/AHB3/LPEN; critical-section nesting/global state and compiler extensions need review. | P1 |
| DRV-04 | High | `stm32f446xx_gpio_driver.c` | `GPIO_PinDeInit` clears EXTI line/callback regardless of owning port; `PinConfigSet` leaves EXTI armed when leaving IT mode; `PinConfigGet` infers EXTI without checking EXTICR/IMR; `GPIO_DeInit` leaves callbacks for the port. | P1 |
| DRV-05 | High | `stm32f446xx_gpio_driver.c` | `GPIO_PinLockMultiple` repeats per-pin sequence without all-pin mask and required dual read-back; multi-pin lock can falsely report success. | P1 |
| DRV-06 | Medium | `stm32f446xx_gpio_driver.c/.h` | APIs accept arbitrary port pointers and treat unknown ports as GPIOA for EXTI; `PinWrite` accepts any state; `SWIERTrigger` uses RMW; toggle RMW/ISR risk and callback global need documentation/justification. | P1 |
| DRV-07 | High | `stm32f446xx_tim_driver.c/.h` | Assumes every timer has 32-bit ARR/CCR (only TIM2/TIM5 do); no period/pulse bounds; PSC preload not loaded before first cycle; `TIM_UpdateEventCallback` never invoked; init leaves stale register state. | P2 |
| DRV-08 | High | `stm32f446xx_dma_driver.c/.h` | `DMA_Start` stores source in PAR/dest in M0AR, reversing MEM_TO_PERIPH versus hardware and vs `DMA_PeripheralTransfer`; NDTR not bounded to 16-bit; M2M/PFCTRL and interrupt-enable policy need review. | P2 |
| DRV-09 | High | `stm32f446xx_usart_driver.c/.h` | BRR mantissa overflow/rounding carry not checked; invalid baud returns OK; error IRQ ordering lets RXNE DR read clear ORE/PE/FE/NE before callbacks; EIE-only flags not cleared; IT status conflation. | P2 |
| DRV-10 | High | `stm32f446xx_i2c_driver.c/.h` | Blocking address phase ignores AF/NACK and leaves no STOP cleanup; speed upper bound/CCR narrowing issues; re-init/PE and IT status contract need review. | P2 |
| DRV-11 | Medium | `stm32f446xx_spi_driver.c/.h` | `SPI_EVENT_TX_CMPLT` fires at last DR write before BSY clears (documented but risky); flag-clear behavior/docs and IT status contract. | P3 |
| DRV-12 | Medium | `stm32f446xx_adc_driver.c/.h` | Re-init does not reset SQR/control state; JEOC enable has no IRQ event/clear path; IRQ enable checks and OVR/EOC order need review. | P3 |
| DRV-13 | Medium | `stm32f446xx_crc_driver.c/.h` | `CRC_CalculateBuffer8` writes bytes as 32-bit words; verify/fix against RM0390 reference vector. | P3 |
| DRV-14 | Medium | `stm32f446xx_rcc_driver.c/.h`, `stm32f446xx_pwr_driver.c/.h` | PLL exact-divisibility restriction and `PLLM==0` read-back guard; LSE/LSI validation/disable waits; Stop leaves SLEEPDEEP/SLEEPONEXIT; PWR rc_w1 RMW and flag semantics docs. | P3 |
| DRV-15 | Low/Medium | All driver headers/sources | False/misleading doc claims (TIM 32-bit, CRC byte, GPIO LCKR, DMA source/dest, flag any/every); inconsistent `EnorDi` validation; mutable globals and unguarded compiler extensions; plan/phase wording in comments; missing driver-level tests. | P1/P3 |

## 9. Risks, rollback, and dependencies

- **Risk:** Driver changes can regress M2 clock/USART baseline or M3 GPIO
  backend. Mitigation: baseline builds/tests recorded; phase-by-phase
  verification; retain M2/M3 integration tests; rebuild both toolchains after
  every changed state.
- **Risk:** RM behavior assumptions (CRC byte access, DMA M2M flow control,
  USART/I2C timing) could be wrong. Mitigation: cite RM0390/RM0090 and verify
  on hardware/reference vectors before changing behavior.
- **Risk:** Driver API changes may affect future HAL design. Mitigation:
  P0 contract decisions and decision-log entries before code; keep portable
  wrappers backward-compatible unless approved.
- **Risk:** Scope creep into M4 HAL work. Mitigation: explicit out-of-scope
  list and finding backlog; defer new features to later tasks.
- **Rollback:** Driver changes are isolated under `Platform/**/Driver/**`,
  platform HAL status maps, tests, and docs; revert individual commits in
  reverse phase order if a phase fails audit. Do not alter M3 merged tags or
  branch history.
- **Dependencies:** M3 merged master `dfc4539`; NUCLEO-F446RE board/probe and
  both toolchains for verification; maintainer decisions for P0 contract
  items; maintainer authorization for tag creation.

## 10. Plan maintenance and lifecycle

- This plan is created before work starts and is the first commit of
  `fix/driver-hardening`.
- Update phase statuses only at phase boundaries and record evidence as work
  completes; audit record starts `PENDING`.
- Promote durable decisions to official docs or the decision log before plan
  cleanup. Official docs must not link to this plan.
- Delete only this task's plan in a separate cleanup commit on the task
  branch before merging into `master`; the plan must not enter the trunk.
- Leave branch deletion to the user. Do not create tags without maintainer
  authorization.

## 11. Audit record

- Date: pending
- Auditor: pending
- Review type: solo self-review planned; independent review not performed
- OD decisions / contract decisions: pending
- P1 status/common/GPIO evidence: pending
- P2 TIM/DMA/USART/I2C evidence: pending
- P3 remaining driver/docs evidence: pending
- Host/tool/style/docs checks: pending
- CubeIDE build evidence: pending
- Keil build evidence: pending
- Target integration/hardware evidence: pending
- Documentation/decision-log updates: pending
- Commit/tag state: pending
- Result: **PENDING**
