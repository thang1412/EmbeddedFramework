# 08 — Roadmap

- **Status:** Accepted baseline
- **Scope:** Long-term milestone sequence from repository bootstrap to multi-MCU support
- **Related:** [01-architecture.md](01-architecture.md),
  [04-build-system.md](04-build-system.md),
  [07-decision-log.md](07-decision-log.md),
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
| M4  | Host test harness and build-transition preparation            | M3                |
| M5  | Communication modules (USART, SPI, I2C)                       | M4-A              |
| M6  | Timing and analog modules (TIM, DMA, ADC, CRC/PWR)            | M5                |
| M7  | Manager layer                                                 | M3–M6             |
| M8  | Application layer and integration tests                       | M7                |
| M9  | Second MCU port                                               | M8, OD-08         |
| M10 | CI/CD, checksums, bootloader, and documentation hardening     | M4-C, M8          |

Status is tracked in the active task plan. This table defines order and
dependencies only.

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

**Exit criteria for M4-A:**

- Host tests run from a clean checkout via CTest.
- CubeIDE still builds and flashes the STM32 firmware.
- Framework targets cannot see platform include directories.
- No requirement for CubeIDE/Keil/CMake parity in this stage.
- The Keil transition structure and CMake STM32 target plan are documented.

## 8. M5 — Communication modules

**Order:** USART → SPI → I2C.

**Scope per module:** existing driver review, HAL contract, STM32F4 backend, BSP
update, target verification, host tests for protocol/device logic, docs, audit.

**Exit criteria:** each module meets the per-module definition of done in this
roadmap's quality gates, including error-path behavior.

## 9. M6 — Timing and analog modules

**Order:** TIM → DMA → ADC → CRC/PWR.

**Scope:** timebase/PWM/input capture, DMA resource ownership, ADC acquisition,
and the remaining peripheral drivers.

**Exit criteria:** each module meets the quality gates; DMA contract exposes
only consumer needs; CRC image checksums are not confused with hardware CRC.

## 10. M7 — Manager layer

**Goal:** add device-agnostic coordination services above Device.

**Scope:** system manager, communication manager, device manager; static
resource limits; host tests with fake devices.

**Exit criteria:** manager APIs are device-agnostic and platform-blind;
initialization failures propagate; registration cannot silently exceed static
capacity; host tests pass.

## 11. M8 — Application layer and integration tests

**Goal:** build the first real product behavior and prove the whole stack on
target.

**Scope:** application state machine, error/safe-state policy, integration test
programs, composition root wiring.

**Exit criteria:** no application file includes platform/HAL backend/vendor
headers; target integration scenarios pass; safe-state behavior is tested;
audit passes.

## 12. M9 — Second MCU port

**Goal:** validate portability by running Application, Manager, Device, and HAL
interfaces on a second MCU with only Platform/BSP/Project changes.

**Scope:** choose ESP32-S3 or STM32G4 (OD-08); implement required HAL backends,
BSP, project, and target tests; record every framework change forced by the
port.

**Exit criteria:** shared code remains shared, or each interface change is
accepted as architecture feedback; host tests pass unchanged; porting report
exists.

## 13. M10 — CI/CD, checksums, bootloader, and documentation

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

**Exit criteria:** checksum mismatch fails CI; bootloader artifacts are complete
and verified; static analysis, docs, coverage, architecture checks, and HIL run
and archive evidence.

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
[07-decision-log.md](07-decision-log.md). They are not execution status and do
not belong to a task plan.

| ID    | Decision                                         | Working direction                                       | Needed by |
| ----- | ------------------------------------------------ | -------------------------------------------------------- | --------- |
| OD-01 | GPIO pin representation                         | Opaque `HAL_GPIO_Pin_t`; compare struct vs encoded ID    | M3        |
| OD-03 | GPIO init/configuration semantics                | Explicit config struct; no hidden context config         | M3        |
| OD-04 | Timebase and logging hooks                      | Small Common hooks; assertion/panic settled by D-019; no direct `printf` in framework | M3 |
| OD-05 | RTOS adoption                                    | Bare-metal superloop first; ISR-safe APIs from day one   | M3        |
| OD-07 | License                                          | Decide before external publication                       | M10       |
| OD-08 | Second port: ESP32-S3 vs STM32G4                 | Decide from the next product requirement                 | M9        |
| OD-10 | ARMClang parity in CI                            | GCC required; ARMClang optional, documented gaps         | M4-C      |
| OD-11 | Checksum algorithm and HEX normalization         | SHA-256 working candidate; define canonicalization       | M10       |
| OD-12 | Bootloader merge tool and flash offsets          | `srec_cat` or `Tools/` script; single source of offsets  | M10       |

OD-02 was resolved by D-018 and the assertion/panic part of OD-04 by D-019 in
[07-decision-log.md](07-decision-log.md).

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
