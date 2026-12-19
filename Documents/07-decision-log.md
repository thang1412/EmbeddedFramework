# 07 — Decision Log

Architecture decisions that constrain future work. Each entry records the
context, the decision, and the consequences. Update this file when a decision
changes; do not silently contradict it in code.

Open questions are tracked in the active plan under `plans/`, not here. An open
question becomes a decision entry once it is accepted.

| ID    | Decision                                              | Status   | Date       |
| ----- | ----------------------------------------------------- | -------- | ---------- |
| D-001 | Layered, portable architecture                        | Accepted | 2026-12-13 |
| D-002 | Interface + backend + binding HAL with function pointers | Accepted | 2026-12-13 |
| D-003 | Build-system independence; CMake is the long-term system | Accepted | 2026-12-13 |
| D-004 | IDE roles during the transition                       | Accepted | 2026-12-13 |
| D-005 | C11, static allocation by default                     | Accepted | 2026-12-13 |
| D-006 | Layer-prefixed naming and type ownership              | Accepted | 2026-12-13 |
| D-007 | Repository layout and platform isolation              | Accepted | 2026-12-13 |
| D-008 | ESP-IDF remains the ESP32-S3 build environment        | Accepted | 2026-12-13 |
| D-009 | Host unit tests through fake HAL ops                  | Accepted | 2026-12-13 |
| D-010 | Start with NUCLEO-F446RE; migrate drivers incrementally | Accepted | 2026-12-13 |
| D-011 | Documentation and code identifiers in English         | Accepted | 2026-12-13 |
| D-012 | Task plans are ephemeral; official docs are plan-agnostic | Accepted | 2026-12-13 |
| D-013 | STM32 toolchain direction: CubeIDE → Keil, CMake long-term | Accepted | 2026-12-13 |
| D-014 | Trunk branch is `master`                               | Accepted | 2026-12-13 |
| D-016 | Project-owned model configuration headers consumed by Framework | Accepted | 2026-12-17 |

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
Each type has exactly one owning layer. The final name of the framework-wide
status type is reviewed in M2 (OD-02); `FW_Status_t` is the working name.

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
are discarded when the work is merged or formally closed. Linking to them from
architecture docs, rules, or standards creates stale references and mismatches.

**Decision.** Each task creates its branch and its own detailed, phase-based
plan under `plans/` before work starts. The plan is the first commit of the task
branch; implementation commits follow. The plan is scoped to that task and is
deleted after the task's work is merged or formally closed, in a separate
cleanup commit. Only the plan created for that task is deleted; another task's
plan is never touched. Branch deletion is left to the user. Official files must
not link to or name specific plan files; durable outcomes are promoted to
official docs or this decision log.

**Consequences.**

- Official docs remain valid when plans are renamed or deleted.
- Every task has a traceable plan and audit record while it is active.
- Plan deletion is part of task closure and requires merge or formal-close
  evidence.
- Workflow rules live in
  [../rules/plan-rules.md](../rules/plan-rules.md) and
  [../rules/team-loop.md](../rules/team-loop.md).

## D-013 — STM32 toolchain direction: CubeIDE → Keil, CMake long-term

**Context.** The STM32F446RE drivers are developed and verified in
STM32CubeIDE. Keil µVision is the target STM32 build/debug environment, while
CMake is the long-term IDE-independent build system. These roles must remain
distinct so the IDE of record and M4 exit criteria stay unambiguous.

**Decision.**

| Stage     | STM32 environment              | Role                                                                 |
| --------- | ------------------------------ | -------------------------------------------------------------------- |
| Current   | STM32CubeIDE                   | Transitional environment for driver development and hardware verification |
| Target    | Keil MDK / µVision             | Primary STM32 development environment                                |
| Long-term | CMake                          | IDE-independent build system for standardization and CI               |
| ESP32     | ESP-IDF                        | Native ESP32-S3 SDK/build environment                                |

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
