# 07 — Decision Log

Architecture decisions that constrain future work. Each entry records the
context, the decision, and the consequences. Update this file when a decision
changes; do not silently contradict it in code.

Open questions are tracked in the active plan under `plans/`, not here. An open
question becomes a decision entry once it is accepted.

| ID    | Decision                                                                  | Status   | Date       |
| ----- | ------------------------------------------------------------------------- | -------- | ---------- |
| D-001 | Layered, portable architecture                                            | Accepted | 2026-12-13 |
| D-002 | Interface + backend + binding HAL with function pointers                  | Accepted | 2026-12-13 |
| D-003 | Build-system independence; CMake is the long-term system                  | Accepted | 2026-12-13 |
| D-004 | IDE roles during the transition                                           | Accepted | 2026-12-13 |
| D-005 | C11, static allocation by default                                         | Accepted | 2026-12-13 |
| D-006 | Layer-prefixed naming and type ownership                                  | Accepted | 2026-12-13 |
| D-007 | Repository layout and platform isolation                                  | Accepted | 2026-12-13 |
| D-008 | ESP-IDF remains the ESP32-S3 build environment                            | Accepted | 2026-12-13 |
| D-009 | Host unit tests through fake HAL ops                                      | Accepted | 2026-12-13 |
| D-010 | Start with NUCLEO-F446RE; migrate drivers incrementally                   | Accepted | 2026-12-13 |
| D-011 | Documentation and code identifiers in English                             | Accepted | 2026-12-13 |
| D-012 | Task plans are ephemeral; official docs are plan-agnostic                 | Accepted | 2026-12-13 |
| D-013 | STM32 toolchain direction: CubeIDE → Keil, CMake long-term                | Accepted | 2026-12-13 |
| D-014 | Trunk branch is `master`                                                  | Accepted | 2026-12-13 |
| D-015 | Code commits and merge tags record checksums                              | Accepted | 2026-12-17 |
| D-016 | Project-owned model configuration headers consumed by Framework           | Accepted | 2026-12-17 |
| D-017 | Project Src layout, model-versioned artifacts, and per-project merge tags | Accepted | 2026-12-17 |
| D-018 | Framework-wide status type `FW_Status_t`                                  | Accepted | 2026-12-19 |
| D-019 | Common assertion and panic hook boundary                                  | Accepted | 2026-12-19 |
| D-020 | NUCLEO-F446RE 168 MHz HSE bypass clock baseline                           | Accepted | 2026-12-19 |
| D-021 | GPIO pin identity: opaque `HAL_GPIO_Pin_t` struct                         | Accepted | 2026-12-20 |
| D-022 | GPIO configuration: explicit per-pin config struct                        | Accepted | 2026-12-20 |
| D-023 | M3 timebase/logging scope: defer contracts                                | Accepted | 2026-12-20 |
| D-024 | Bare-metal superloop runtime model (OD-05)                                | Accepted | 2026-12-20 |
| D-025 | HAL ops receive backend context, not the handle                           | Accepted | 2026-12-20 |
| D-026 | Driver status taxonomy and explicit HAL status mapping                    | Accepted | 2026-12-20 |
| D-027 | Driver callback context, ownership, and ISR contract                      | Accepted | 2026-12-20 |
| D-028 | Driver poll budgets and SysTick ownership                                 | Accepted | 2026-12-20 |
| D-029 | Driver validation and compiler-abstraction boundary                       | Accepted | 2026-12-20 |
| D-030 | Host-compiled platform driver tests live under Tests/Platform             | Accepted | 2026-12-20 |
| D-031 | Peripheral driver semantics: DMA, SPI, TIM, CRC, RCC, PWR             | Accepted | 2026-12-20 |
| D-032 | STM32F446RE build-setting hardening deferred                              | Accepted | 2026-12-20 |
| D-033 | STM32F446RE build policy: C11, warnings-as-errors, -Og/-O1, hardware FPU  | Accepted | 2026-12-20 |
| D-034 | Variable storage-linkage prefixes and scope policy                        | Accepted | 2026-12-20 |
| D-035 | M4-A host CMake build, target model, and host CI gate                     | Accepted | 2026-12-20 |
| D-036 | SHA-256 Git repositories require SHA-256 init before GitHub checkout      | Accepted | 2026-12-30 |
| D-037 | MCU platform and execution environment are separate portability axes      | Proposed | 2026-12-30 |
| D-038 | OS Interface boundary, runtime services, and update/recovery hardening     | Proposed | 2026-12-30 |
| D-039 | Platform timebase backend, timeout convention, and OS-interface boundary   | Proposed | 2026-12-31 |

## D-001 — Layered, portable architecture

**Context.** The framework must support STM32F446RE, STM32G4, and ESP32-S3
without maintaining separate application codebases.

**Decision.** Use the layer model Application → Manager → Device → HAL
Interface → Platform backend → MCU driver, with BSP and Projects providing
board and product composition. Dependencies are one-way.

**Consequences.**

- Framework code never includes platform or vendor headers.
- A new MCU requires new platform code, a BSP, and a project — not a new
  application.
- Every layer boundary needs an explicit API and documentation.
- Enforced by build include scope and review; CI checks are planned.

See [01-architecture.md](01-architecture.md) and
[02-layer-dependencies.md](02-layer-dependencies.md).

## D-002 — Interface + backend + binding HAL

**Context.** HAL implementations must be replaceable per MCU and mockable in
host tests, including multiple peripheral instances.

**Decision.** HAL contracts live in `Framework/Inc/hal/` as an ops table plus a
`{ ops, context }` handle. Backends provide `const` ops tables; the composition
root binds them before initialization. Inline dispatch helpers validate the
handle and return a framework status.

**Consequences.**

- One indirect call per HAL operation; acceptable at a hardware boundary.
- No dynamic registration or global lookup.
- Function pointers are not used for private helpers or trivial functions.
- Every HAL contract needs a fake ops table for host tests.

See [03-hal-design.md](03-hal-design.md).

## D-003 — Build-system independence and CMake

**Context.** Keil, STM32CubeIDE, and CMake can all build embedded C, but only
one build system should be the long-term source of truth.

**Decision.** Source code and the repository layout are independent of any IDE.
CMake + Ninja is the unified long-term build system; CTest runs host tests.
STM32CubeIDE and Keil are environments, not dependencies. ESP-IDF remains the
native build environment for ESP32-S3.

**Consequences.**

- No IDE-only source assumptions and no absolute paths in build files.
- Every maintained build must compile the same source tree.
- Compiler parity (GCC vs ARMClang) is verified, never assumed.
- CMake scaffolding exists before its first target.

See [04-build-system.md](04-build-system.md).

## D-004 — IDE roles during the transition

**Context.** The existing STM32F446RE drivers are developed in STM32CubeIDE;
the architecture proposal also names Keil µVision as a build/debug environment.

**Decision.** STM32CubeIDE is the transitional STM32 environment and is used to
verify imported drivers on hardware. Keil is the target STM32 IDE. Neither is
an architectural dependency. CMake remains the long-term build system.

**Consequences.**

- `Projects/NUCLEO_F446RE/CubeIDE/` and `Projects/NUCLEO_F446RE/Keil/` may
  coexist.
- IDE project files reference shared sources; they never contain copies.
- A file added to the shared tree must be added to each maintained build.
- Known differences between maintained environments are tracked, not ignored.

## D-005 — C11 and static allocation

**Context.** Embedded projects often acquire hidden heap usage, constructor
magic, and compiler extensions that complicate portability and certification.

**Decision.** Use C11. Do not use dynamic allocation in framework or platform
code by default. Initialize explicitly; use fixed-size storage; use compiler
extensions only through `common_compiler.h` with a portable fallback.

**Consequences.**

- All object storage is caller-provided or static with a documented lifetime.
- APIs that would need allocation must take caller-provided buffers.
- An exception requires a decision-log entry and a platform allocator design.

See [../rules/coding-rules.md](../rules/coding-rules.md).

## D-006 — Layer-prefixed naming and type ownership

**Context.** Multi-layer C projects become unreadable when every module defines
its own `Status_t`, `Handle`, or `Init` symbol.

**Decision.** Use layer prefixes: `App_`, `Mng_`, `Dev_`, `HAL_`, `BSP_`, and
`FW_` for Common. Platform backends use an MCU-family prefix (`STM32F4_`).
Each type has exactly one owning layer. The framework-wide status type is
`FW_Status_t` (D-018).

**Consequences.**

- No per-module status enums and no duplicate portable types.
- Backend ops tables are exported constants; their internal functions stay
  `static`.
- Existing driver names are normalized only when that module is refactored.

See [../standards/c-coding-standard.md](../standards/c-coding-standard.md) and
[02-layer-dependencies.md](02-layer-dependencies.md).

## D-007 — Repository layout and platform isolation

**Context.** The framework must physically separate portable code from MCU
implementation, while keeping board and product configuration identifiable.

**Decision.** Use `Framework/`, `Platform/<VENDOR>/<FAMILY>/`, `BSP/<BOARD>/`,
`Projects/<PRODUCT>/`, `Tests/`, `Tools/`, `Documents/`, `rules/`, and
`standards/` as defined in [05-repository-layout.md](05-repository-layout.md).
HAL interfaces live in `Framework/Inc/hal/`; HAL implementations live under
`Platform/**/HAL/`.

**Consequences.**

- Include-directory scoping can mechanically enforce layer boundaries.
- A new MCU adds a sibling directory instead of editing existing platform code.
- `Projects/` contains entry points and build files, not reusable logic.

## D-008 — ESP-IDF remains the ESP32-S3 build environment

**Context.** ESP-IDF already provides a CMake-based build system, toolchain,
flashing, and monitoring for ESP32-S3.

**Decision.** Do not replace ESP-IDF with the repository's top-level CMake
build. Framework sources compile as an ESP-IDF component; the ESP32 HAL backend
uses ESP-IDF APIs.

**Consequences.**

- The top-level CMake build targets STM32 boards only.
- ESP32 build files live under `Projects/ESP32S3_BOARD/ESP-IDF/`.
- The framework must compile inside ESP-IDF without source changes; if it does
  not, the HAL contract or integration is wrong.

## D-009 — Host unit tests through fake HAL ops

**Context.** Hardware-dependent tests are slow, hard to run in CI, and cannot
cover edge cases reliably.

**Decision.** Unit-test framework logic on the host by binding fake HAL ops
tables. Production code contains no test-only `#ifdef`s. Target integration
tests cover hardware behavior separately.

**Consequences.**

- Every HAL contract must be fakeable with a normal ops table.
- Tests are deterministic: no sleeps or target headers.
- Hardware timing and electrical behavior remain covered by target tests, not
  host tests.

## D-010 — First target and incremental migration

**Context.** The existing STM32F446RE driver code works and represents real
investment; a full rewrite would delay the architecture and risk regressions.

**Decision.** Start with NUCLEO-F446RE. Import drivers first (behavior
preserving), tag a baseline, then refactor one module at a time in the agreed
order: Common, RCC, GPIO, USART, SPI, I2C, TIM, DMA, ADC, CRC/PWR.

**Consequences.**

- The repository gains a working hardware baseline before abstraction work.
- A move commit never mixes in behavioral changes.
- Porting a second MCU waits until the GPIO vertical slice and build path are
  stable.

See [06-development-workflow.md](06-development-workflow.md) and the active
plan under `plans/`.

## D-011 — Documentation and identifiers in English

**Context.** The maintainers communicate in Vietnamese, but the codebase,
toolchains, and future collaborators benefit from a single language for
identifiers and technical documentation.

**Decision.** README, `AGENTS.md`, `Documents/`, `rules/`, `standards/`,
`plans/`, code identifiers, and code comments are written in English.
Discussions may happen in Vietnamese; a conclusion that matters is recorded in
English in the repository.

**Consequences.**

- Mixed-language comments are avoided in source files.
- Vietnamese explanations belong in review discussion or chat, with the
  durable outcome written into the English docs.
- This can be revisited if the project becomes internal-only; changing it
  requires a new decision entry.

## D-012 — Task plans are ephemeral; official docs are plan-agnostic

**Context.** Plans are working documents that change as a task progresses and
are discarded before the branch is merged into the trunk (or at formal close).
Linking to them from architecture docs, rules, or standards creates stale
references and mismatches.

**Decision.** Each task creates its branch and its own detailed, phase-based
plan under `plans/` before work starts. The plan is the first commit of the task
branch; implementation commits follow. The plan is scoped to that task and is
deleted in a separate cleanup commit on the task branch before merge (or at
formal close); the plan must not enter the trunk. Only the plan created for
that task is deleted; another task's plan is never touched. Branch deletion is
left to the user. Official files must not link to or name specific plan files;
durable outcomes are promoted to official docs or this decision log.

**Consequences.**

- Official docs remain valid when plans are renamed or deleted.
- Every task has a traceable plan and audit record while it is active.
- Plan deletion is part of task closure and requires audit PASS plus merge or
  formal-close approval; it happens on the task branch before the merge commit.
- Workflow rules live in
  [../rules/plan-rules.md](../rules/plan-rules.md) and
  [../rules/team-loop.md](../rules/team-loop.md).

## D-013 — STM32 toolchain direction: CubeIDE → Keil, CMake long-term

**Context.** The STM32F446RE drivers are developed and verified in
STM32CubeIDE. Keil µVision is the target STM32 build/debug environment, while
CMake is the long-term IDE-independent build system. These roles must remain
distinct so the IDE of record and M4 exit criteria stay unambiguous.

**Decision.**

| Stage     | STM32 environment  | Role                                                                      |
| --------- | ------------------ | ------------------------------------------------------------------------- |
| Current   | STM32CubeIDE       | Transitional environment for driver development and hardware verification |
| Target    | Keil MDK / µVision | Primary STM32 development environment                                     |
| Long-term | CMake              | IDE-independent build system for standardization and CI                   |
| ESP32     | ESP-IDF            | Native ESP32-S3 SDK/build environment                                     |

Keil does not replace CMake. The project may keep CMake as the standard build
system and integrate Keil through an appropriate CMake generator/toolchain, or
maintain Keil project files as a build frontend where needed.

M4 scope is adjusted accordingly:

- Host build with CMake for unit tests.
- STM32 continues to build with CubeIDE during the transition.
- Prepare the structure for the later Keil transition.
- Do not require CubeIDE, Keil, and CMake parity in M4.
- The CMake STM32 target is completed later, when the build-flow transition
  starts.

**Consequences.**

- Build rules distinguish IDE/project configuration, build system, and MCU
  SDK/toolchain as separate concepts.
- M4 is a host-test/build-transition preparation milestone, not a full
  three-way build parity milestone.
- The IDE of record is defined here; no separate open decision is required.
- Keil becomes a maintained environment only when its project files and build
  verification are added; until then it is the target, not a parity
  requirement.

## D-014 — Trunk branch is `master`

**Context.** The repository has a bootstrap branch `Initial` and a `master`
branch. The maintainer's Git standard uses `master` as the trunk branch.

**Decision.** `master` is the stable trunk. `Initial` merges into `master`; it
is not renamed to `main`. Future task branches start from `master`. The
`Initial` branch remains until the user decides to delete it.

**Consequences.**

- `master` must always build; task branches are short-lived and merge back into
  `master`.
- Branch deletion remains the user's decision.
- The bootstrap plan records `Initial` as temporary and `master` as the stable
  trunk.

## D-015 — Code commits and merge tags record checksums

**Context.** Firmware artifacts are not committed, but a code change must be
traceable to a buildable artifact. The repository already has a local
post-build pipeline that stages artifacts and computes content checksums. The
maintainer requires the checksum to travel with the commit and with the merge
tag, so a later checkout can be matched to its build output.

**Decision.** A commit that changes code or maintained build configuration
records one `Checksum:` trailer per maintained toolchain, using the artifact
content checksum produced by the per-MCU `Build_<MCU>.bat`. Documentation-only
and comment-only commits are exempt. Every merge into `master` creates an
annotated tag on the merge commit after the merge; the tag message contains the
same checksum evidence for the merged source. Tag creation still requires
maintainer authorization.

The local checksum is XOR-16 over raw file content and is part of the artifact
filename. It is not the M10 reproducibility algorithm: SHA-256 remains the
working candidate for OD-11, and the M10 gate still requires independent clean
builds and recorded manifests.

**Consequences.**

- A code commit is not considered verified until its build checksums are
  recorded; a missing build blocks the commit rather than being fabricated.
- The commit message carries toolchain, artifact name, algorithm, and checksum;
  build configuration stays in `build-info.json`, not in the checksum trailer
  or artifact filename.
- A merge into `master` is not complete until the annotated checksum tag is
  created with authorization.
- Checksums are integrity/reproducibility evidence, not signatures.

## D-016 — Project-owned model configuration headers consumed by Framework

**Context.** Products need compile-time version values, capability counts, and
feature flags without editing IDE project defines or duplicating framework
source. The maintainer selected a base-header-plus-project-override model: the
framework defines and validates the contract, while each project supplies its
complete values.

**Decision.** Framework code may include only the selected project's
`model_defines.h` and `model_features.h`. Base headers
`Framework/Inc/common/model_defines_base.h` and `model_features_base.h` declare
the required macro contract and validate completeness, value ranges, boolean
flags, and project identity with compile-time `#error` checks. Required project
values have no silent defaults. Each project header defines its values (and
feature flags) then includes the corresponding base header.

Each maintained build target must select exactly one
`Projects/<PRODUCT>/Src/` configuration include directory and define
`EF_EXPECTED_PROJECT_ID`; the project header's `MODEL_PROJECT_ID` must match
it. Platform, HAL backend, and
BSP targets must not include the project configuration headers or receive that
include directory. Host tests use an explicit host configuration such as
`Projects/HOST_TEST/Src/`. Framework code must not branch on project or board names;
it may use only the defined `MODEL_*` values and `MODEL_FEATURE_*` flags.

**Consequences.**

- AR-01/AR-13 gain a narrow exception limited to these two configuration
  headers; AR-17 defines the contract. AR-02 is unchanged: model headers remain
  portable configuration and must not include platform or vendor headers.
- BR-05 treats the model contract and `EF_EXPECTED_PROJECT_ID` as the named,
  controlled configuration interface.
- Every product, including future MCU projects, provides complete
  `model_defines.h` and `model_features.h` under `Projects/<PRODUCT>/Src/`;
  adding a required macro causes existing projects to fail compilation until
  updated.
- Build systems must add exactly one project configuration include directory
  for targets that consume the headers and must validate the expected project
  identity. CMake validates `EF_PROJECT` at configure time when supplied.
- Model values are compiled into firmware; changing them changes artifact
  content and checksum evidence.

## D-017 — Project Src layout, model-versioned artifacts, and per-project merge tags

**Context.** Product source and configuration must have one predictable home
inside a project; earlier paths at project root were ambiguous against build
wrappers and examples. Firmware artifacts must identify the compiled model
version without recording a build-configuration profile in filenames, because
there is one build configuration and merge tags identify released builds. Regressions from
editing code without rebuilding the unchanged baseline require a workflow
gate. The maintainer requested per-project tags when a project's
modelversion checksum changes.

**Decision.**

- Product-owned source and configuration files — `main.c`, `model_defines.h`,
  `model_features.h`, and future product `.c`/`.h` files — live under
  `Projects/<PRODUCT>/Src/`. `Examples/`, `CubeIDE/`, `Keil/`, and `CMake/`
  remain siblings of `Src/`. Build include paths and CMake configuration
  resolution target `Projects/<PRODUCT>/Src/`; IDE wrappers link or reference
  that directory explicitly.
- Staged firmware artifact names use
  `<ARTIFACT_BASE>_<MODEL_VERSION>_<XOR16>.<ext>`. `MODEL_VERSION` is the
  eight packed-BCD digits `YYMMDDBB` from `Src/model_defines.h`
  (`MODEL_VERSION_YEAR`, `MONTH`, `DAY`, `BUILD`). There is one build
  configuration; the toolchain `Debug/` directory holds intermediates and the
  image loaded for debugging/flashing, while `Output/` holds versioned
  artifacts for distribution and tag-traceable release. No configuration-profile
  label is recorded in artifact names, checksum trailers, or `build-info.json`.
- Each toolchain's `build-info.json` records `model_version` and its
  `modelversion_checksum` token `<MODEL_VERSION>_<HEX_XOR16>` (for example
  `26121700_340B` for CubeIDE and `26121700_064B` for Keil). The canonical
  project checksum used for merge tags is the Keil build's token, because Keil
  is the target STM32 toolchain and the future Keil + Makefile workflow keeps
  Keil as the tag authority; one project tag is sufficient.
- On merge into `master`, every maintained project whose Keil
  `modelversion_checksum` changed since its previous project tag gets one
  annotated tag named
  `<ARTIFACT_BASE>_<MODEL_VERSION>_<KEIL_HEX_XOR16>` on the merge commit (for
  example `NUCLEO_F446RE_26121700_064B`); its message carries the checksum
  trailers. CubeIDE builds are recorded in commit trailers as transitional
  verification but do not create a separate project tag. This supplements the
  checksum-evidence merge tag required by D-015 and still requires maintainer
  authorization.
- Before modifying code or build configuration under `Platform/`, `Framework/`,
  or `Projects/`, verify the unchanged baseline: build each affected maintained
  project in its maintained toolchain(s), confirm the baseline status and
  checksums, and record them. If the baseline fails, stop and record the
  blocker before editing.

**Consequences.**

- `<PRODUCT>` model headers are no longer at project root; CubeIDE links
  `Src` via `.project`, Keil includes `Projects\<PRODUCT>\Src`, and CMake
  resolves `Projects/<PROJECT>/Src`.
- `stage_artifacts.py` fails when the model header or a valid `MODEL_VERSION_*`
  field is missing rather than silently omitting the version.
- A code change that breaks the baseline is detected before edits start; the
  baseline build evidence is part of the task record.
- Per-project tags make each project's model-version/checksum history
  traceable from a merge commit; `Debug/` remains the local flash/debug image
  directory and `Output/` the versioned distribution directory. Keil is the
  single tag authority.

## D-018 — Framework-wide status type `FW_Status_t`

**Context.** OD-02 required one status type for every framework layer before
the Common foundation and the first HAL contracts could be written. Early
sketches used per-module or `HAL_Status_t` names, which would multiply error
types across layers.

**Decision.** Define `FW_Status_t` once in
`Framework/Inc/common/common_status.h` with the ordered values `FW_STATUS_OK`,
`FW_STATUS_ERROR`, `FW_STATUS_INVALID_PARAM`, `FW_STATUS_NOT_SUPPORTED`,
`FW_STATUS_BUSY`, and `FW_STATUS_TIMEOUT`. Every framework layer returns and
consumes this type. No HAL interface or other module defines a private status
enum with the same meanings. Vendor and MCU-driver `Status_t` values are
mapped to `FW_Status_t` at the platform HAL boundary.

**Consequences.**

- OD-02 is resolved; the meanings in
  [../standards/error-handling.md](../standards/error-handling.md) are
  normative.
- MCU drivers remain free of Framework headers and keep their register-level
  `Status_t`; only platform HAL backends translate it.
- New statuses require a Common change and intentional review of every
  switch/handler.

## D-019 — Common assertion and panic hook boundary

**Context.** M2-A needs `common_assert.h` for internal invariants while OD-04
also covers timebase and logging hooks that have no consumer until later
peripherals. Framework code must not call `printf`, `abort()`, or `exit()`,
and older maintained compilers must not need unguarded extensions.

**Decision.**

- `Framework/Inc/common/common_assert.h` provides `FW_ASSERT(condition)`.
  Assertions are enabled by default through the explicit configuration macro
  `FW_ASSERT_ENABLED` (default `1U`, validated to be `0` or `1`); `NDEBUG` and
  `DEBUG` are not used to select framework behavior. A target may define
  `FW_ASSERT_ENABLED` as a documented target option.
- When enabled, `FW_ASSERT` evaluates the condition once and calls
  `FW_Panic(const char *file, uint32_t line)` on failure. The panic hook is
  provided by the platform or project; framework code declares the contract
  only. Disabled assertions compile to a no-op and do not evaluate the
  condition.
- Assertions check internal programming invariants only. Public API parameters
  are still validated and return `FW_Status_t`; an assertion does not replace
  a documented return path.
- Timebase and logging hooks remain open under OD-04 for the first concrete
  consumer; no concrete timebase/logging API or implementation is added in
  M2-A.

**Consequences.**

- Host tests can provide a recording `FW_Panic` implementation.
- Target firmware that uses `FW_ASSERT` must provide a platform/project
  `FW_Panic` implementation; framework code stays stdio-free and
  allocation-free.
- OD-04 remains open only for timebase and logging.

## D-020 — NUCLEO-F446RE 168 MHz HSE bypass clock baseline

**Context.** M2-B requires explicit, failure-reporting clock initialization for
NUCLEO-F446RE. NUCLEO-F446RE MB1136 C-02 and later boards do not populate the
HSE crystal by default; the ST-LINK MCO supplies an 8 MHz clock to OSC_IN in
HSE bypass mode (UM1724). The STM32F446RE main PLL accepts a 1-2 MHz VCO input
and 100-432 MHz VCO output; 168 MHz is the highest SYSCLK without overdrive.
APB1 and APB2 must stay at or below 45 MHz and 90 MHz; 5 flash wait states are
required above 150 MHz at VDD 2.7-3.6 V (RM0390).

**Decision.**

- Provide the platform clock API in
  `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_clock.{h,c}`:
  `FW_Status_t STM32F4_ClockInit(const STM32F4_ClockConfig_t *config)`.
  The API validates all limits, allows only a non-overdrive configuration up
  to 168 MHz, requires SYSCLK on HSI and no peripheral clock enabled, and
  returns a framework status.
- The NUCLEO-F446RE clock configuration is owned by the BSP in
  `BSP/NUCLEO_F446RE/bsp_nucleo_f446re.{h,c}`: 8 MHz HSE in bypass mode,
  PLLM=4, PLLN=168, PLLP=2 (VCO 336 MHz), PLLQ=7 (48 MHz domain), AHB /1,
  APB1 /4 (42 MHz), APB2 /2 (84 MHz), flash latency 5, prefetch and
  instruction/data caches enabled. No overdrive mode is used.
- The composition root and target integration test call the platform clock API
  explicitly after reset and before enabling any peripheral clock; `SystemInit`
  keeps the reset clock tree unchanged.
- Failure handling never silently falls back to HSI: the API returns
  `FW_STATUS_TIMEOUT` or `FW_STATUS_ERROR` and performs a best-effort rollback
  to the documented safe state: SYSCLK/HCLK on HSI 16 MHz, PLL and HSE off,
  HSE bypass cleared, AHB/APB prescalers /1, flash latency 0, caches/prefetch
  off, and peripheral clock enable registers untouched. It does not retry
  automatically; the caller may retry from the restored state.
- The RCC driver is extended for HSE bypass selection, PLLQ configuration,
  PLL VCO/SYSCLK validation, PLL-running rejection, and bounded poll limits
  for oscillator/PLL/switch waits. The driver keeps its legacy `Status_t`;
  the platform HAL maps it to `FW_Status_t`.

**Consequences.**

- NUCLEO-F446RE firmware boots at 168 MHz and verifies SYSCLK, HCLK, PCLK1,
  and PCLK2 by read-back; the baseline test T3 expectations and README table
  change with the code.
- Board revision and solder-bridge configuration must match the ST-LINK MCO
  bypass path (MB1136 C-02+); boards without HSE report the timeout failure
  state explicitly instead of silently running on HSI.
- 48 MHz USB/SDIO/RNG domain is valid through PLLQ=7; overdrive and 180 MHz
  remain out of M2 scope.
- Future boards supply their own clock configuration without changing the
  platform validation and rollback path.

## D-021 — GPIO pin identity: opaque `HAL_GPIO_Pin_t` struct

**Context.** M3 needs a portable GPIO pin identity that works for STM32F4
ports A-H and for the ESP32-S3 GPIO matrix without exposing MCU register or
pin encodings in framework headers. Raw integer pin values leak the MCU
encoding; a bit-packed ID needs shared encoding rules.

**Decision.** Define `HAL_GPIO_Pin_t` as an opaque value struct with two
`uint16_t` fields, `port` and `pin`. Only the platform backend and BSP
construct or interpret the fields; Device, Manager, and Application code store
and pass the value opaquely. Framework code never inspects the fields or
compares raw hardware numbers. The STM32F4 backend owns the mapping from
port ID to `GPIOA`..`GPIOH`; BSP pin constants use the platform port IDs.

**Consequences.**

- OD-01 is resolved; no raw `uint32_t` pin values or STM32 pin enums appear in
  framework public APIs.
- `HAL_GPIO_Pin_t` is 4 bytes with no implicit padding and remains suitable for
  ESP32-S3 (`port = 0`, `pin = 0..48`) and future ports.
- Adding a backend requires its own port-ID mapping; upper layers unchanged.

## D-022 — GPIO configuration: explicit per-pin config struct

**Context.** STM32 GPIO configuration requires mode, pull, speed, output type,
and alternate-function fields per pin. Hiding configuration in the backend
context makes it invisible to BSP/test code and prevents multiple pins with
different configurations on one port.

**Decision.** Define portable `HAL_GPIO_Config_t` passed explicitly to
`HAL_GPIO_Configure(handle, pin, config)`:

- `HAL_GPIO_Mode_t`: `INPUT=0`, `OUTPUT`, `ALTERNATE`, `ANALOG`.
- `HAL_GPIO_Pull_t`: `NONE=0`, `UP`, `DOWN`.
- `HAL_GPIO_Speed_t`: `LOW=0`, `MEDIUM`, `HIGH`, `VERY_HIGH`.
- `HAL_GPIO_OutputType_t`: `PUSH_PULL=0`, `OPEN_DRAIN`.
- `uint8_t alternate_function` (0..15; used only for `ALTERNATE` mode).

`HAL_GPIO_Init()` initializes the backend/port instance (for STM32F4 it
enables the port clock); `HAL_GPIO_Configure()` applies one pin's configuration
without hidden state. Unsupported combinations return
`FW_STATUS_NOT_SUPPORTED` or `FW_STATUS_INVALID_PARAM` as documented per
backend. One handle can configure multiple pins of its port.

**Consequences.**

- OD-03 is resolved; `configure` is required in ops, dispatch, STM32F4
  backend, and fake implementation.
- Configuration values remain portable enums/scalars, never register bits; BSP
  owns board-specific values.
- Host tests can exercise configuration and status behavior without hardware.

## D-023 — M3 timebase/logging scope: defer contracts

**Context.** OD-04 covers timebase, logging, and assertion hooks. D-019
settled assertion/panic. `Dev_Button` needs deterministic time for debounce,
but no framework logging implementation exists and no second timebase consumer
exists yet.

**Decision.** M3 introduces no HAL timebase or logging contract.
`Dev_Button_Process(&button, current_time_ms)` receives the timestamp from the
application/composition root; host tests inject deterministic timestamps. The
framework remains free of `printf`/stdio, and diagnostics stay in projects or
tooling. A timebase or logging contract is reconsidered when multiple consumers
require it.

**Consequences.**

- OD-04 is resolved for M3; no hidden MCU timer or tick dependency in device
  code.
- `Dev_Button` debounce is deterministic and testable on the host.
- Logging remains outside framework code; no `printf`/stdio.

## D-024 — Bare-metal superloop runtime model (OD-05)

**Context.** OD-05 leaves RTOS adoption open. M3 validates the architecture with
one peripheral, and a future RTOS port must not force device rewrites.

**Decision.** M3 uses a bare-metal superloop (clock/GPIO/device initialization
then repeated application/device processing). No RTOS dependency or RTOS
abstraction layer is added in M3. Framework APIs document task/ISR context,
blocking behavior, and ISR-safety where applicable, keeping interfaces
RTOS-friendly; a future RTOS port is an implementation detail of platform and
manager layers.

**Consequences.**

- OD-05 is resolved for M3; APIs remain portable to a later RTOS integration.
- No scheduler, task creation, or dynamic allocation is introduced.
- Target demo uses a bounded superloop with explicit timing supplied to
  `Dev_Button_Process`.

## D-025 — HAL ops receive backend context, not the handle

**Context.** `standards/hal-api-standard.md` and `Documents/03-hal-design.md`
require every HAL ops entry to take `void *context` first and state that the
handle is not passed to the backend. The merged GPIO HAL passed
`HAL_GPIO_Handle_t *` to its ops entries and returned `NOT_SUPPORTED` for a NULL
ops table, contradicting the standard and making backends depend on the handle
layout.

**Decision.** Every HAL ops entry takes `void *context` as its first parameter.
The inline dispatcher validates the handle and non-NULL ops table and returns
`FW_STATUS_INVALID_PARAM` for either; a NULL op entry returns
`FW_STATUS_NOT_SUPPORTED`. Backends receive only the bound context from
`handle->context`. Existing definitions, backends, fakes, and tests are aligned
with this contract before new HAL interfaces are added.

**Consequences.**

- The normative HAL standard and design document remain the single source of
  truth for the ops signature.
- Platform backends and host fakes cannot mutate or depend on the handle; all
  per-instance state lives in the context.
- A NULL ops table is an invalid handle binding, not an unsupported operation.

## D-026 — Driver status taxonomy and explicit HAL status mapping

**Context.** The imported driver `Status_t` only distinguishes `OK`, `ERROR`,
and `TIMEOUT`. HAL consumers also need to distinguish invalid input, an
unsupported hardware request, and a resource that is busy. Interrupt start
APIs additionally returned a previous state code, conflating invalid input and
busy state with success. Platform HAL backends duplicated catch-all mappers
that collapsed every non-timeout failure to `FW_STATUS_ERROR`.

**Decision.** Append driver status values without changing existing numeric
values: `STATUS_OK = 0`, `STATUS_ERROR = 1`, `STATUS_TIMEOUT = 2`,
`STATUS_BUSY = 3`, `STATUS_INVALID_PARAM = 4`, `STATUS_NOT_SUPPORTED = 5`.
Driver APIs validate their public boundary and use the status matching the
outcome; `STATUS_ERROR` is reserved for hardware or driver failure without a
more specific result. Driver interrupt-start APIs return `Status_t`; busy state
is reported as `STATUS_BUSY`, not as a previous state code. Platform HAL
backends translate driver status through one shared STM32F4 mapping helper with
an explicit case per status and a documented fallback.

**Consequences.**

- No framework status is silently lost at the platform boundary; `BUSY`,
  `INVALID_PARAM`, and `NOT_SUPPORTED` propagate one-to-one.
- Existing driver validation sites are classified during hardening rather than
  left as `STATUS_ERROR` for every rejected argument.
- A new driver status value requires updating the shared mapper; the switch is
  written so the compiler warns on an unhandled enum value.

## D-027 — Driver callback context, ownership, and ISR contract

**Context.** Async driver callbacks use weak global functions without user
context, and GPIO uses a global per-pin callback table without ownership
tracking. Multiple instances, callback replacement, and EXTI line ownership
are therefore ambiguous; task and ISR share mutable handle fields without an
explicit synchronization contract.

**Decision.** Asynchronous driver entry points accept a per-instance callback
registration with a `void *user_context` first parameter. The weak callback
remains the fallback when no instance callback is registered for compatibility
with existing driver examples. A registered callback runs in ISR context, must
be short and ISR-safe, and must defer application work; it never runs in task
context from the driver. Handles are caller-owned and task-context objects
unless a function explicitly documents ISR-safety. State shared between task
and ISR is updated under a critical section using the documented single-writer
protocol. GPIO EXTI lines are MCU-wide resources: a port owns a line only when
its `EXTICR` field selects that port and the line is configured; deinit and
reconfiguration release only lines owned by the port, and the callback table
is updated under a critical section.

**Consequences.**

- Two peripherals can use the same driver without sharing a callback target.
- Every callback can recover its owner context without a global lookup.
- GPIO deinit cannot clear another port's EXTI configuration or callback.
- Upper HAL adapters can defer ISR work to a task or manager layer.

## D-028 — Driver poll budgets and SysTick ownership

**Context.** Blocking driver waits use named loop-count constants such as
`USART_TIMEOUT_LOOPS`; these are CPU-speed-dependent poll budgets, not
milliseconds. `SysTick_Init` and the delay helpers reprogram and stop the
Cortex-M SysTick timer, so the driver cannot be treated as a general system
timebase. The HAL standard requires `timeout_ms` semantics for HAL operations
and forbids hiding timeouts in backend constants.

**Decision.** Driver blocking APIs keep explicit bounded poll budgets until a
platform monotonic timebase exists; every public wait documents its budget unit
and returns `STATUS_TIMEOUT` when the budget expires. The SysTick helpers are a
low-level startup/integration-test facility owned exclusively by their caller;
they are not a timebase contract and must not run concurrently with a future
HAL timebase or RTOS tick. HAL contracts that need `timeout_ms` are introduced
only after the platform timebase contract exists; their backends convert the
timeout through that timebase rather than passing a hidden driver loop count.
A proposed clarification for a HAL timebase implemented on a separate timer
(not SysTick) is recorded in D-039; once accepted it supersedes the broad
concurrency sentence while keeping SysTick helpers exclusive to SysTick.

**Consequences.**

- A host or target caller can reason about bounded waits without assuming a
  millisecond value.
- The future timebase decision owns deadline conversion; adding blocking HAL
  interfaces before it would violate the HAL timeout rule.
- SysTick ownership is explicit and documented in the driver contract.

## D-029 — Driver validation and compiler-abstraction boundary

**Context.** The imported driver uses GCC/Clang attributes and inline assembly,
has mixed validation conventions (`enable` accepts any nonzero value, some
shifts are unvalidated), and has mutable nesting state for critical sections.
The MCU Driver layer cannot include Framework Common headers, so it needs a
platform-local compiler abstraction documented separately from framework
`common_compiler.h`.

**Decision.** Driver public APIs validate ports, pins, instances, ranges,
pointers, and mode arguments before register access; `enable` arguments accept
only `ENABLE` or `DISABLE`; a rejected argument returns `STATUS_INVALID_PARAM`
and an unsupported hardware configuration returns `STATUS_NOT_SUPPORTED`.
Compiler extensions are confined to the platform compiler header, guarded for
the maintained GCC and ARMClang toolchains, and documented as a deliberate
platform-layer exception to C11 strictness. Critical-section nesting state is
private, documented, and protected by the PRIMASK protocol; host tests may
rename the symbols at compile time when the host libc exposes the same names.

**Consequences.**

- Platform/driver code uses standard `uint8_t`/`bool` types directly; upper framework layers keep named enums/macros for portable values.
- Invalid input does not silently disable or enable hardware.
- Host and target builds remain portable across the maintained toolchains
  without undefined shifts or unguarded extensions.
- The compiler boundary is visible in one platform header rather than scattered
  through driver code.

## D-030 — Host-compiled platform driver tests live under Tests/Platform

**Context.** `Tests/Unit/` is reserved for host tests of portable framework
code and explicitly forbids target headers. Driver helpers and register-local
logic need native host tests, as do future STM32 platform adapters; placing
them in `Tests/Unit/` would violate that rule.

**Decision.** Add `Tests/Platform/` for host-compiled platform tests. Such tests
may include platform driver headers and use local register structures or
stubs, but must not include production `Projects/<PRODUCT>/Src/main.c`, device
or application code, or require hardware. They are run by the repository host
test runner with the same warning-as-error policy, and target-only behavior
remains covered by `Tests/Integration/<BOARD>/`.

**Consequences.**

- The no-target-header rule for `Tests/Unit/` remains intact.
- Platform driver logic gains a native regression path independent of the
  board build.
- CMake integration for `Tests/Platform/` follows when the host build owns
  test discovery.

## D-031 — Peripheral driver semantics: DMA, SPI, TIM, CRC, RCC, PWR

**Context.** Hardening the peripheral drivers exposed behavioural ambiguities
that upper HAL adapters would otherwise inherit: DMA source/destination versus
hardware register roles, the SPI transmit-complete timing point, timer width by
instance, the CRC byte API versus hardware word-only data register, the RCC PLL
exact-division check, and PWR register clear/sleep restoration.

**Decision.**

- `DMA_Start` takes logical source and destination addresses and maps them to
  hardware roles from the configured direction: `PAR` is the peripheral side
  and `M0AR` the memory side for peripheral requests; for memory-to-memory
  `PAR` is the source and `M0AR` the destination. `NDTR` length is 1..0xFFFF.
  A clear-all flag operation touches only the selected stream's flag bits.
- `SPI_EVENT_TX_CMPLT` means the last frame was handed to the SPI data
  register (transmit buffer empty); it does not mean the wire is idle. A
  consumer disabling the peripheral polls `SPI_BUSY_FLAG`/BSY first.
- TIM2 and TIM5 accept 16-bit or 32-bit ARR/CCR values up to 0xFFFFFFFF;
  all other STM32F446 timers limit ARR/CCR to 0xFFFF. PSC is 16-bit on every
  instance. TIM init clears stale configuration and emits an update event to
  load PSC/ARR before the counter is enabled.
- `CRC_CalculateBuffer8` computes the byte stream in software with the fixed
  STM32F446 CRC-32/MPEG-2 polynomial (0x04C11DB7, reset seed 0xFFFFFFFF,
  MSB-first); the hardware data register remains word-oriented and is used by
  `CRC_Calculate`/`CRC_CalculateBuffer`.
- The RCC driver accepts non-exact integer PLL ratios within the published VCO
  and SYSCLK ranges; the platform clock API deliberately requires exact
  integer ratios so its frequency read-back is exact. RCC clock read-back
  returns 0 for a zero PLLM field rather than dividing by zero.
- PWR rc_w1 flag clears preserve configuration bits with a direct write and
  acknowledge only the requested flag; Stop mode saves and restores the changed
  `SLEEPDEEP`/`SLEEPONEXIT` bits after wakeup.

**Consequences.**

- HAL adapters can map logical transfer requests without silently reversing
  DMA addresses and can understand SPI completion timing without guessing.
- Timer limits and CRC byte results are deterministic and host-testable where
  they are pure calculations.
- Clock policy is split explicitly: driver-level hardware flexibility, HAL
  clock API exact-division verification.

## D-032 — STM32F446RE build-setting hardening deferred

**Context.** Reviewing the maintained STM32F446RE CubeIDE and Keil wrappers
found differing language/warning baselines, an FPU/ABI split (CubeIDE
soft-float, Keil hardware FPv4-SP hard-float without a CPACR enable), a
`wchar_t` width difference, and `-O0`/LTO choices that predate the driver
hardening. Changing these settings alters ABI, code generation, and checksums,
so folding them into the driver task would mix scope and invalidate its
hardware evidence.

**Decision.** Keep the current CubeIDE and Keil compile/link settings unchanged
for the driver-hardening task. Record the current settings and deferred
improvements in `Documents/04-build-system.md` section 7.1. A future
build-configuration task owns C11/warning alignment, FPU/ABI and CPACR
selection, optimization/LTO evaluation, and `wchar` consistency, with its own
baseline builds, checksums, and hardware revalidation.

**Consequences.**

- The driver-hardening change set stays focused and its hardware evidence
  remains valid.
- The latent Keil hardware-FPU/CPACR issue and the toolchain warning/ABI
  differences remain visible in durable documentation instead of being lost.
- The future build-setting task must record its chosen FPU policy and re-run
  the board verification after changing compiler or linker options.

## D-033 — STM32F446RE build policy: C11, warnings-as-errors, -Og/-O1, hardware FPU

**Context.** The maintained CubeIDE and Keil wrappers used different language,
warning, optimization, and floating-point ABIs. Keil selected single-precision
hardware FPU with a hard-float ABI while CubeIDE used soft-float, and the
platform did not enable CPACR after reset; hardware FP instructions would
therefore be latent HardFault faults. Research also showed that strict C11 plus
the shared warning flags pass on target sources, and that `-Og`/`-O1` give a
better debug-size balance than `-O0` without enabling fast-math or LTO.

**Decision.** Both maintained STM32F446RE wrappers use ISO C11, warning-as-error
coverage (CubeIDE `-Wall -Wextra -Werror`; Keil warning level 2, which maps to
`-Weverything` with the toolchain's default suppressions, plus `-Wextra
-Werror`) with the shared extra set (`-Wshadow -Wundef -Wpointer-arith
-Wcast-align -Wcast-qual -Wsign-conversion -Wdouble-promotion -Wformat=2`),
`-fno-strict-aliasing` in both toolchains, CubeIDE `-Og`, Keil `-O1`
(`Optim=2`), hardware single-precision FPU (FPv4-SP-D16) with a hard-float ABI,
and 4-byte `wchar_t` (`vShortWch=0` in Keil). `SystemInit()` calls `SCB_FPUEnable()`, which sets CPACR CP10/CP11 full
access and completes with DSB/ISB before any C code can execute an FP
instruction. LTO and `-Ofast` remain off. The details are recorded in
`Documents/04-build-system.md` section 7.1.

**Consequences.**

- Both toolchains compile the same portable C11 sources with the same warning
  policy, including integration tests and examples.
- Hardware floating point is consistent and safe to use on STM32F446RE; the
  baseline integration test's mandatory T7 check exercises it on the board.
  Both wrappers must keep the platform `System/` source in their build source
  lists because the GCC startup's weak `SystemInit` reference can otherwise
  link without enabling CPACR.
- CubeIDE and Keil no longer expose different `wchar_t` widths or soft/hard
  floating-point calling conventions.
- Separate release profiles, LTO, and additional warning families remain a
  future build-configuration task with their own hardware and checksum
  verification.

## D-034 — Variable storage-linkage prefixes and scope policy

**Context.** File-scope variables were named inconsistently: Platform Driver
and Examples used `static ... g_...` names even when internal to one file,
BSP used lowercase static names, and Framework `app`/`dev` currently hold no
file-scope variables (per-instance state is in caller-owned handles). The
maintainer selected `sAppLedData`/`gAppLed` style names to make linkage
obvious and support debugger live observation. The naming standard previously
prohibited Hungarian notation and listed public variables as
`PREFIX_lower_snake`, so the relationship had to be decided explicitly.

**Decision.** In Framework `app`/`dev` and new code:

- File-scope `static` data objects use `s` + `PascalCase` (`sAppLedData`,
  `sAppLedConfig`).
- External-linkage data objects use `g` + `PascalCase` (`gAppLed`), defined
  once in a `.c` file and declared `extern` in the owning header; avoid
  mutable globals unless ownership/lifetime is justified (CR-03).
- Function-local `static` variables and automatic locals/parameters use
  `lower_snake_case`. Automatic contexts such as `ctx` remain breakpoint
  observations; function-local statics are for private single-function state,
  not primary live-watch state.
- Missing global debug visibility is handled by choosing file-scope `s...`
  state or a documented snapshot/accessor, not by promoting every local or
  using `volatile` as a debugger/synchronization tool (CR-08).
- `s`/`g` are the only permitted variable prefix letters and are not type
  Hungarian prefixes; type/unit prefixes such as `pHandle`/`u32Count` remain
  forbidden. Compile-time constants, enumerators, and macros remain
  `SCREAMING_SNAKE_CASE`; exported ops tables keep `PREFIX_Peripheral_Ops`.
- Existing non-conforming names across project-owned C sources, headers,
  tests, examples, and example file names are migrated mechanically in the
  same task as a behavior-preserving refactor. Hardware register-map field
  names in `stm32f446xx.h`, vendor runtime wrappers, and the exported
  `PREFIX_Peripheral_Ops` table pattern remain explicit exceptions. Automated
  naming lint is deferred.

**Consequences.**

- Linkage and lifetime are visible at the declaration and in debugger watch
  windows; `s...` symbols can be observed live without making them exported.
- No current Framework `app`/`dev` file-scope state needs migration; future
  modules and ESP32-S3 app/dev code must follow the policy.
- The naming standard and C practices now document the rule, including the
  explicit exception to the former no-Hungarian line and the scope/debug
  guidance. The policy does not change synchronization or runtime behavior.

## D-035 — M4-A host CMake build, target model, and host CI gate

**Context.** The top-level CMake file was bootstrap scaffolding only, while
host tests were compiled by a Python script with a duplicated test list. M4-A
requires CMake/CTest to own the host build without making host development
depend on STM32CubeIDE or Keil, while keeping project model configuration
isolated from platform/BSP targets (D-016/BR-12) and preserving the
host-compiled STM32F446RE driver tests from D-030.

**Decision.**

- The M4-A host build is CMake 3.22+ with Ninja and CTest through the `host`
  preset (`EF_BUILD_TESTS=ON`, `EF_PROJECT=HOST_TEST`,
  `CMAKE_EXPORT_COMPILE_COMMANDS=ON`, `build/host`). Maintained host
  prerequisites are standalone CMake/CTest, Ninja, a host C compiler, and
  Python on PATH; STM32CubeIDE and Keil are not host-build dependencies.
- Host targets are `framework_headers` (INTERFACE, `Framework/Inc`),
  `framework_model_config` (INTERFACE, selected `Projects/<PROJECT>/Src`
  include and extracted `EF_EXPECTED_PROJECT_ID`), `framework_core` (STATIC,
  explicit framework sources, links both publicly), `test_fakes` (STATIC), host
  unit test executables, and host-only STM32F446RE driver test executables.
- `EF_PROJECT` is required and validated; configure requires exactly one
  well-formed `MODEL_PROJECT_ID` definition in the selected model header.
  Only `framework_core` and test consumers linked through it receive the
  project configuration; `framework_headers`, platform, BSP, and platform
  driver host tests never receive the project include directory or expected
  ID.
- Host warnings use the standard target-scoped `ef_enable_warnings` profile
  (`-Wall -Wextra -Wpedantic -Werror` for GCC/Clang; ARMClang rule per CMake
  conventions). Platform driver host tests compile their required driver
  sources directly with a private `Driver/Inc` include directory and a
  target-scoped `-Wno-int-to-pointer-cast` exception, without creating the
  production `platform_stm32f4` target before M4-C.
- `Tools/run_host_tests.py` is a compatibility wrapper around the three preset
  commands and owns no separate compiler or test list. `.github/workflows/host-tests.yml`
  runs existing static checks and the same host preset commands on push and
  pull requests; remote and local-only usage rules for users and agents are
  documented in `Documents/04-build-system.md` section 11.1.

**Consequences.**

- Host tests run from a clean checkout with `cmake --preset host`,
  `cmake --build --preset host`, and `ctest --preset host --output-on-failure`
  without an IDE or vendor SDK.
- CMake target visibility mechanically enforces the framework/project
  configuration boundary and leaves platform/BSP targets free of project
  configuration.
- CI and local verification use identical commands; no CI-only flags or source
  switches are permitted, and remote GitHub Actions status must be recorded
  honestly when local-only/offline.
- STM32 firmware builds remain on the maintained IDE wrappers in M4; CMake
  STM32 platform/BSP/application targets and Keil+Makefile workflow remain
  later build-transition work (M4-B/M4-C and beyond).

## D-036 — SHA-256 Git repositories require SHA-256 init before GitHub checkout

**Context.** The repository uses Git's SHA-256 object format. The M4-A `Host
tests` workflow failed in both jobs at `actions/checkout@v4.4.0` with
`couldn't find remote ref <64-character commit hash>` (exit 128).
`actions/checkout` runs `git init` without an object format; on a runner whose
Git defaults to SHA-1 this creates a SHA-1 repository, and fetching a SHA-256
commit/refspec fails. Local probes confirmed the exact failure with default
`git init` and successful fetch/checkout after initializing with
`init.defaultObjectFormat=sha256`.

**Decision.** Every GitHub Actions job in this repository configures
`git config --global init.defaultObjectFormat sha256` (and prints Git version
and the configured value) before invoking `actions/checkout`. Workflow edits
must preserve this pre-step while the repository remains SHA-256. The
repository is not converted back to SHA-1. Users and agents must not remove the
SHA-256 configuration when editing CI.

**Consequences.**

- GitHub-hosted checkout initializes a SHA-256 workspace and can fetch 64-char
  commit hashes; both static-check and host-test jobs can run.
- Any workflow job that needs the repository must keep the pre-checkout
  configuration; custom checkout alternatives must explicitly use SHA-256.
- Local tooling remains compatible with SHA-256 and never depends on a
  specific IDE/vendor toolchain.

## D-037 — MCU platform and execution environment are separate portability axes

**Status:** Proposed — pending explicit approval; do not merge while official
files present proposed decisions as accepted.

**Context.** EmbeddedFramework targets a production Portable Embedded Software
Platform: application logic is hardware-independent and OS-independent, while
platform-specific implementation stays outside `Framework/`. Portability has two
independent axes: hardware platform (MCU/SoC, platform drivers, HAL backend,
startup/system/linker, BSP) and execution environment (bare-metal superloop,
vendor SDK/RTOS combination such as ESP-IDF/FreeRTOS, TizenRT, or another
RTOS). Treating an RTOS or vendor SDK as another MCU HAL backend would leak
execution-environment concepts into hardware contracts; deferring OS
abstraction entirely leaves Application/Manager/Device without a portable
execution-service contract once RTOS support is required. Upstream TizenRT
support lists ESP32-DevKitC, ESP-WROVER-KIT, STM32F407-DISC1,
STM32F429I-DISCO, STM32L4R9AI-DISCO, ARTIK, i.MX RT, and QEMU targets
(verified 2026-12-30); no official ESP32-S3 target is listed.

**Decision.**

- The architecture is guided by five principles: hardware independence,
  OS independence, explicit composition, capability-driven behavior, and
  production contracts (behavior, error, ownership, lifecycle, concurrency,
  blocking, and timeout rules documented and tested for every public API).
- Framework defines two independent port families: Hardware HAL Interface for
  peripheral hardware access and OS Interface for execution services
  (Task/Executor, Time, Sync, Event, Queue, Timer, Critical Section, and
  capability declaration). OS Interface is not a layer between Device and
  HAL; Application/Manager/Device may depend on OS Interface contracts as
  approved by the architecture baseline and dependency matrix. Both ports
  depend only on Common; hardware and OS backends implement them independently.
- Framework code never includes `Platform/`, CMSIS, STM32, ESP-IDF, vendor SDK
  headers, or RTOS/execution-environment SDK headers (for example FreeRTOS,
  TizenRT). Hardware backends live under `Platform/<VENDOR>/<FAMILY>/<MCU>/`;
  OS adapters live under `Platform/OS/<Environment>/`. When a vendor SDK
  requires hardware and OS integration together, an isolated
  `Platform/Integrations/<SDK>/` adapter may depend on both; architectural
  independence does not require that every vendor SDK source compile unchanged
  across environments.
- Bare-metal is an official OS backend with explicit capability declarations
  and semantics: cooperative superloop/executor where supported; operations
  that are unsupported return `FW_STATUS_NOT_SUPPORTED`; RTOS task semantics
  are never silently imitated. RTOS backends (FreeRTOS, TizenRT, or another
  environment) implement the same OS Interface behavior contracts.
- OS Interface abstracts behavior required by framework consumers, not the
  vendor API surface. Contracts are introduced only for concrete consumers,
  use static allocation by default, and follow the family ops/handle/testing
  discipline. OS Interface is a first-class architecture port; its contracts,
  naming/prefix, module set, capability mechanism, and target layout are
  formalized by the separate architecture baseline milestone (M4-D) before OS
  Interface/M7/M9 implementation.
- This decision evolves and supersedes the D-024 wording that a future RTOS
  port is only an implementation detail of platform/manager layers: OS
  Interface is now a first-class port with bare-metal as an official backend.
  The bare-metal cooperative superloop remains the baseline, and the explicit
  timestamp parameter option for devices (D-023) remains valid alongside OS
  Interface Time. The M4-D ADR/decision crosswalk records this mapping.
- TizenRT remains a separate execution-environment compatibility evaluation
  (M9-C) on an upstream-supported board/emulator or maintainer-approved port;
  scope and board support are fixed by OD-13, and ESP32-S3 support is not
  assumed. TizenRT vendor code is provenance-managed separately and is never
  copied into `Framework/`.

**Consequences.**

- Application/Manager/Device logic can run on bare-metal or an RTOS without
  source changes; hardware and execution-environment changes stay in
  Platform/BSP/Project composition.
- Roadmap M9 is split into second-MCU port, OS-backend portability/conformance,
  and TizenRT compatibility evaluation; porting reports separate
  hardware-platform, execution-environment, and framework-interface changes.
- A new MCU port still changes only `Platform/`, `BSP/`, and `Projects/`; an
  OS/environment port must not force Application/Manager/Device API changes
  beyond accepted architecture feedback.
- Dependency rules, repository layout (`Framework/Inc/os/`,
  `Platform/OS/...`), build configuration/capability validation, contract
  testing, and the five Architecture documents are updated by the separate
  architecture baseline milestone; no speculative OS wrapper or RTOS/SDK
  integration directory is created before that baseline approves it.

## D-038 — OS Interface boundary, cooperative runtime services, and update/recovery hardening

**Status:** Proposed — pending explicit approval; do not merge while official
files present proposed decisions as accepted.

**Context.** Product reference firmware shows a cooperative single-loop
runtime with bounded event handling, ISR-produced deferred work, periodic
timer jobs, watchdog refresh gated on liveness, a software stall deadline that
resets through the watchdog, and resumable verified update/activation state
machines. EmbeddedFramework now treats OS Interface as a first-class port
(D-037), so generic execution mechanisms belong to OS backends rather than to
Manager code; M5 needed a platform timebase before `timeout_ms` HAL contracts;
M7 manager scope was vague; and M10 focused on build/checksum mechanics without
update/recovery behavior. Project-specific constants, slot tables, and product
state machines must not be copied into the framework.

**Decision.**

- M5 is split: M5-A delivers the platform hardware timebase backend and its
  integration behind the OS Interface Time contract and bare-metal backend
  (D-039: STM32F446RE TIM5 free-running 1 MHz + overflow design; the public OS
  Interface Time contract shape, prefix, and location are finalized by the
  architecture baseline before P1); M5-B/C/D USART/SPI/I2C use the shared
  `timeout_ms` convention through OS Interface/Common contracts.
- M6 includes the watchdog and reset-cause foundation after CRC/PWR, with
  explicit `NOT_SUPPORTED` behavior where hardware lacks a feature; M6 remains
  the timing/analog/peripheral milestone.
- OS Interface owns execution mechanisms: Time/delay, Critical Section,
  Task/Executor (bare-metal may support a cooperative executor or report
  `NOT_SUPPORTED` for independent tasks), Sync (mutex/semaphore), Event,
  Queue, software Timer, and capability declaration. Adapters live under
  `Platform/OS/<Environment>/` and are verified by shared contract/conformance
  tests.
- M7 is split: M7-A Manager runtime services provide policy and coordination
  above OS Interface and M6 contracts: system lifecycle/safe-state, watchdog
  supervision (refresh gated on liveness, software stall/safe-state/reset
  policy, documented `NOT_SUPPORTED` degradation), and deferred-work / sequence
  / periodic-job orchestration policy built on OS Interface queues, timers,
  events, and critical sections. M6 exposes watchdog/reset-cause through a
  Device API or Common contract (or an approved narrow injected service);
  Manager code does not include HAL Interface, HAL backends, MCU
  drivers/registers, or RTOS/SDK headers, does not duplicate a generic event
  queue or cooperative scheduler, and records its concrete time/sync seam in
  the M7-A task plan after the architecture baseline approves the Manager
  dependency on OS Interface. M7-B provides system/communication/device
  managers.
- M10 adds update/recovery design requirements: verify image integrity before
  activation, persistent checkpoint/resume where background/resumable update
  is supported, fail-safe activation or documented foreground bootloader
  fallback, explicit reset-cause/watchdog transition handling, and per-target
  timeout/cancel/retry/fallback for multi-target products. Per-MCU update
  strategy is decided under OD-14; OD-14 must assign ownership of flash/NVM
  driver/HAL, integrity/CRC, and reset-cause primitives (M6 supplies CRC/PWR
  and watchdog/reset-cause; flash/NVM ownership is assigned to M6 or a
  pre-M10 task); flash capabilities (for example dual-image support) are never
  assumed.
- The separate architecture baseline milestone formalizes the five principles,
  target layers/repository layout, OS Interface architecture, execution model,
  ADR/decision crosswalk, and production/test requirements before OS
  Interface, M7-A, or M9-B implementation. Reference patterns are design inputs
  only; exact contracts, capacities, timer resources, scheduling policies, and
  flash/update state machines require task-plan decisions and approval.

**Consequences.**

- Clear responsibility split: Hardware HAL = peripheral access; OS Interface =
  execution mechanisms and backend semantics; Manager M7-A = coordination and
  policy; Project = composition.
- M5 depends on M4-A then M5-A; M6 includes watchdog/reset-cause; M7-A depends
  on M5-A, M6, and the approved OS Interface contracts/architecture baseline;
  M9-B validates non-bare-metal OS backends; M10 depends on OD-14 and the
  M4-C firmware CI build.
- D-028 is unblocked once M5-A lands; its timer ownership decision is recorded
  in D-039 and preserved by M6 TIM HAL.
- The framework requires no RTOS and no dynamic allocation by default; OS,
  watchdog, and update mechanisms remain explicit contracts rather than hidden
  behavior.

## D-039 — Platform timebase backend, timeout convention, and OS-interface boundary

**Status:** Proposed — pending explicit approval; do not implement or merge
while official files present this decision as accepted.

**Context.** D-028 requires a platform monotonic timebase before HAL
`timeout_ms` contracts and reserves SysTick helpers for caller-owned
delay/startup use. D-037 makes OS Interface Time the upper-layer execution-time
contract while keeping hardware timebase implementation in the platform layer.
On STM32F446RE, prescaler `PSC` is 16-bit on every timer (a direct 1 kHz
TIM2/TIM5 counter from 84 MHz is impossible), while a 1 ms update ISR loses
elapsed time when interrupt-masked update events coalesce (for example during
flash erase/program).

**Decision.**

- OS Interface Time is the public time/delay contract for Application, Manager,
  and Device; upper layers do not call a hardware timebase handle directly.
  The hardware timebase is a platform detail consumed by the bare-metal OS
  backend or platform services; `HAL_Timebase` may remain a low-level
  platform/HAL contract behind that backend or be private to the platform, as
  fixed by the architecture baseline. The public OS Interface Time header,
  prefix, and module layout are finalized before P1; the time semantics below
  are fixed now.
- Time semantics: 32-bit milliseconds, origin 0 at successful initialization,
  monotonic modulo 2^32 ms (~49.7 days); standard handle/ops/dispatch and
  `FW_Status_t` validation (output written only on success; `INVALID_PARAM` for
  invalid handle/ops/output, `NOT_SUPPORTED` for missing op, `BUSY` on active
  re-init, `ERROR` before init or unsupported clock). Initialization is
  task-context once after clock initialization; time read is task/ISR-safe,
  non-blocking, read-reentrant, and briefly masks interrupts.
- Add `Framework/Inc/common/common_time.h` with `FW_WAIT_FOREVER` (`UINT32_MAX`)
  and wrap-safe `FW_TimeElapsedMs` / `FW_TimeReached` helpers. Framework-wide
  `timeout_ms` convention: `0` = attempt/check once without waiting,
  `UINT32_MAX` = wait indefinitely, finite values `< UINT32_MAX` use
  unsigned-modulo elapsed comparison; update the HAL API and error-handling
  standards accordingly.
- Reserve **TIM5** on STM32F446RE as the hardware timebase: 32-bit free-running
  1 MHz (`PSC` derived dynamically from read-back PCLK1/APB1 prescaler/DCKCFGR.
  TIMPRE; baseline 84 MHz -> `PSC=83`; reject unsupported clocks),
  `ARR=0xFFFFFFFF`, update interrupt on 32-bit counter overflow (~71.58 min)
  extending a 32-bit overflow word to 64-bit microseconds; public milliseconds
  are `(uint32_t)(time_us / 1000U)`. The context is caller-owned static storage
  in the composition root plus one documented backend active-context pointer
  for the fixed vector (`sActiveContext`, CR-03/D-027), protected by critical
  section; failed init rolls back and clears it; reads snapshot overflow and
  counter coherently under the critical section. M6 TIM HAL reserves TIM5;
  TIM2/TIM6/TIM7 remain available subject to their allocation rules.
- Clarify D-028: SysTick helpers remain exclusive to SysTick and must not run
  concurrently with an RTOS tick or a timebase implementation that owns
  SysTick. A hardware timebase on a separate timer (TIM5) may coexist with
  SysTick helpers when documented, so target tests may use `SysTick_DelayMs` as
  an independent reference and existing integration tests remain valid.
- Update `rules/architecture-rules.md` AR-02 to name RTOS/execution-environment
  SDK headers explicitly as forbidden in `Framework/`; the architecture
  baseline updates AR-01/dependency rules for OS Interface and the target
  layout. Record the concrete timebase/timer/SysTick decision in the M5-A
  implementation record.

**Consequences.**

- M5-B/C/D HAL contracts use one tested `timeout_ms`/deadline convention;
  Application/Manager/Device use OS Interface Time rather than hardware
  timebase handles.
- FreeRTOS/TizenRT OS backends may supply Time from native ticks/time; the
  STM32F446RE TIM5 backend serves the bare-metal OS path and platform services.
- M6 TIM HAL must reserve TIM5; platform docs and tests document the singleton
  active context, clock/TIMPRE validation, and no per-millisecond ISR time
  loss on STM32F446RE.
- D-028's SysTick exclusivity is narrowed to SysTick ownership/RTOS tick; the
  acceptance of D-039 updates D-028 wording accordingly; M5-A plan/research
  align its public contract with the architecture baseline before P1.
