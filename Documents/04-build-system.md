# 04 — Build System

- **Status:** Accepted strategy; CMake targets added in M4
- **Scope:** IDE projects, compilers, CMake, ESP-IDF, CI/CD
- **Normative rules:** [../rules/build-rules.md](../rules/build-rules.md)
- **Related:** [05-repository-layout.md](05-repository-layout.md),
  [09-project-creation-guide.md](09-project-creation-guide.md),
  [../standards/cmake-conventions.md](../standards/cmake-conventions.md)

## 1. Core decision

The source tree is independent of every build environment. STM32CubeIDE, Keil
µVision, CMake/Ninja, and ESP-IDF are ways to compile and debug the same
sources — not architectural dependencies.

A source file must not contain:

- `#ifdef __CC_ARM`, `#ifdef __GNUC__`, or vendor IDE switches in framework
  code (portable compiler abstractions belong in `common_compiler.h`).
- Paths that only exist in an IDE workspace.
- Assumptions about which files are in a project; the build graph decides.

## 2. Tool roles

| Tool               | Role                                                              |
| ------------------ | ----------------------------------------------------------------- |
| STM32CubeIDE       | Transitional STM32 IDE: baseline, flash, debug                    |
| Keil µVision       | Target STM32 IDE: build, flash, debug (planned)                   |
| ARM Compiler 6     | Compiler used by Keil (ARMClang)                                  |
| GCC Arm Embedded   | Compiler used by CMake cross builds and most CI                   |
| CMake              | Build-system generator and dependency model                       |
| Ninja              | Build executor used by CMake                                      |
| CTest              | Host unit test execution                                          |
| ESP-IDF            | ESP32 SDK, build environment, flash, monitor                      |
| GitHub Actions     | CI/CD orchestration (host static checks and CTest in M4)          |

One tool does not replace another: CMake generates build files; Ninja executes
them; the compiler compiles; the IDE debugs. ESP-IDF itself uses CMake
internally; the project does not wrap ESP-IDF in a competing build system.

**Maintained build environment:** an environment explicitly listed as supported
in the project configuration and verified by the maintained CI/build procedure.
Only maintained environments are subject to parity requirements.

- CubeIDE is the maintained STM32 environment during the transition.
- CMake is authoritative for the host test build from M4 and for the STM32
  target once M4-C is complete.
- Keil is the target IDE and becomes maintained when its project files and
  build verification exist.
- M4 does not require parity among CubeIDE, Keil, and CMake.

Keep three concepts separate:

| Concept                | Examples                                             |
| ---------------------- | ---------------------------------------------------- |
| IDE / project frontend | STM32CubeIDE, Keil µVision                           |
| Build system           | CMake (+ Ninja/CTest)                                |
| MCU SDK / toolchain    | CMSIS, STM32 device headers, ARM Compiler 6, GCC Arm |

Keil does not imply abandoning CMake. CMake can generate or integrate the IDE
project, or the IDE project can remain a frontend while CMake owns the
dependency model and CI.

## 3. Transition strategy

Current reality: the STM32F446RE drivers are being developed in STM32CubeIDE.
The target STM32 development environment is Keil µVision; CMake is the
long-term IDE-independent build system. These are not mutually exclusive: CMake
may generate or integrate with the IDE project, and IDE project files may remain
a frontend where required.

Stages:

| Stage     | STM32 environment          | Role                                                  |
| --------- | -------------------------- | ----------------------------------------------------- |
| Current   | STM32CubeIDE               | Transitional development and hardware verification     |
| Target    | Keil MDK / µVision         | Primary STM32 development environment                  |
| Long-term | CMake                      | IDE-independent build system and CI foundation         |
| ESP32     | ESP-IDF                    | Native ESP32-S3 SDK/build environment                  |

```text
STM32 project sources
        |
        +---- STM32CubeIDE (transitional maintained IDE)
        |       +---- compiler / flash / debug
        |
        +---- Keil MDK (target IDE, not yet maintained)
        |       +---- ARM Compiler 6
        |       +---- flash / debug
        |
        +---- CMake
                +---- Host build / tests (M4-A)
                +---- STM32 cross-build (M4-C)
                +---- ARM toolchain (GCC first, ARMClang optional)
                +---- Ninja
                +---- CI/CD
```

Rules for the transition:

1. IDE project files reference shared sources; they never contain a second copy
   of driver or framework code.
2. Every file added to the shared tree is added to each maintained build
   system, or the build fails visibly.
3. CMake becomes authoritative for the STM32 target when it can build the same
   commit that CubeIDE/Keil builds; this is M4-C, not M4. Until then, CubeIDE
   is the reference for hardware verification.
4. A known difference between two maintained build environments is a documented
   defect, not an accepted mystery. Non-maintained environments are not parity
   requirements.
5. Before changing code or build configuration under `Platform/`, `Framework/`,
   or `Projects/`, build the unchanged baseline in each affected maintained
   environment and record the result and checksums (BR-19).

## 4. STM32CubeIDE during the transition

CubeIDE is the current STM32F446RE build environment while the CMake STM32
build is not yet authoritative. It is used to keep the existing drivers
building and verifiable until CMake covers the target.

Guidelines:

- Track the `.project` and `.cproject` files when they are required to reopen
  the project. Do not track workspace-local `.metadata/`, `.settings/`, or
  generated `Debug/` intermediates and `Output/` artifacts.
- Prefer an Eclipse "linked folder" or source-entry strategy that points at
  `Framework/`, `Platform/`, and `BSP/` instead of copying files into the
  CubeIDE project.
- Add `Projects/<PRODUCT>/Src` to the C include paths (linked as `Src` in
  `.project`; `${workspace_loc:/${ProjName}/Src}` resolves through that link)
  and define `EF_EXPECTED_PROJECT_ID`. Never combine two include directories
  in one `<listOptionValue>`; each directory is its own include path entry.
- Generated startup/system files live under
  `Platform/STM32/STM32F4/STM32F446RE/`, not inside `Projects/`.
- CubeIDE-generated `Core/` code must not become a second framework. Product
  entry logic lives in `Projects/<PRODUCT>/Src/main.c`; other product source and
  configuration `.c`/`.h` files live in the same `Src/` directory; driver code
  lives under `Platform/`.
- The CubeIDE project may remain hardware-reference-only after CMake reaches
  parity.
- Complete local build commands for Git Bash, cmd.exe, PowerShell, and IDE GUI
  are maintained in [../Tools/build/README.md](../Tools/build/README.md).

## 5. Keil µVision

Keil is the target STM32 IDE (D-013). M1 adds a Keil verification project for
the imported baseline; M4-B turns it into the maintained environment and adds
build verification to CI or the documented release procedure. Until then it is
not a parity requirement.

- `.uvprojx` is tracked; `.uvoptx`, `.uvguix.*`, `Objects/`, `Listings/`,
  J-Link logs, and generated output are ignored.
- The Keil project references shared source files; it does not copy them.
- Add `..\..\..\Projects\<PRODUCT>\Src` to the C include paths and define
  `EF_EXPECTED_PROJECT_ID` for the selected product.
- ARM Compiler 6 is the expected compiler. GCC and ARMClang are separate
  toolchains with separate runtime libraries, linker behavior, and warnings.
- A Keil build proving the code compiles is not proof that the GCC/CMake build
  is equivalent, or vice versa.

## 6. CMake structure (host first; STM32 targets staged)

CMake mirrors the architecture as targets. The M4 host build provides
`framework_headers`, `framework_model_config`, a host build of
`framework_core`, `test_fakes`, and host test executables. The STM32
platform/BSP/application targets are added during the later build transition
(M4-C); they are not part of the M4 host build, and M4 does not require
CubeIDE/Keil/CMake parity.

Target model:

| Target                | Type        | Contents                                              | Public dependencies             |
| --------------------- | ----------- | ----------------------------------------------------- | ------------------------------- |
| `framework_headers`   | INTERFACE   | `Framework/Inc` public headers                        | none                            |
| `framework_model_config` | INTERFACE | Selected `Projects/<PROJECT>/Src` include + `EF_EXPECTED_PROJECT_ID` | none |
| `framework_core`      | STATIC      | `Framework/Src/{common,dev,mng,app}` implementations  | `framework_headers`, `framework_model_config` |
| `platform_stm32f4`    | STATIC      | STM32F4 drivers + HAL backends                        | `framework_headers`             |
| `bsp_nucleo_f446re`   | STATIC      | Board configuration                                   | `platform_stm32f4`, `framework_headers` |
| `app_nucleo_f446re`   | EXECUTABLE  | `Projects/NUCLEO_F446RE/Src/main.c` + linker script    | `framework_core`, `platform_stm32f4`, `bsp_nucleo_f446re` |
| `test_<module>`       | EXECUTABLE  | Host unit tests + fake HAL                            | `framework_core`, `test_fakes`  |

Dependency graph:

```text
M4 host path:
  framework_headers (INTERFACE) -----+
                                    +--> framework_core (STATIC) --> test_<unit>
  framework_model_config (INTERFACE)+          ^
                                               |
  test_fakes (STATIC) -------------------------+

M4-C target path (not part of M4 host build):
  framework_headers <-- platform_stm32f4 <-- bsp_nucleo_f446re <-- app_nucleo_f446re
```

Scope matters:

- `framework_headers` exposes `Framework/Inc` and has no implementation.
- `framework_core` links the headers publicly and must **not** receive platform
  include directories.
- Model configuration: `EF_PROJECT` is required and selects one
  `Projects/<PROJECT>/Src` directory; configure validates that both model
  headers exist there, parses the single `MODEL_PROJECT_ID` define, and
  supplies `framework_model_config` with the selected `Src` directory and
  `EF_EXPECTED_PROJECT_ID`. Only `framework_core` and test consumers linked
  through it receive this INTERFACE target; `framework_headers`, platform,
  BSP, and platform driver host tests never receive it. Host presets use
  `EF_PROJECT=HOST_TEST`.
- The M4 host build creates host-only STM32F446RE driver test executables that
  compile their required driver sources directly; the production
  `platform_stm32f4` target arrives in M4-C.
- `platform_stm32f4` links the headers, not the `framework_core`
  implementation. It gets the STM32F446RE
  `Platform/STM32/STM32F4/STM32F446RE/Driver/Inc` and its HAL directory
  privately.
- BSP and the composition root link the components; the composition root is the
  only target that links the platform, BSP, and framework implementation
  together.

The exact target list will evolve; the dependency direction will not. The
target model is implemented in stages, not all at M4. Details:
[../standards/cmake-conventions.md](../standards/cmake-conventions.md).

## 7. Toolchains

| Toolchain            | Status                  | Notes                                                       |
| -------------------- | ----------------------- | ----------------------------------------------------------- |
| `arm-none-eabi-gcc`  | Required for CMake CI   | Freely available; primary automation toolchain               |
| ARMClang (AC6)       | Optional parity target  | Matches Keil production; needs device support and scatter file |
| Host GCC             | Required for unit tests | Compiles framework code for the test runner                  |
| ESP-IDF toolchain    | Required for ESP32-S3   | Managed by ESP-IDF, not by the top-level CMake build          |

Parity is not assumed. GCC and ARMClang can produce different code size,
optimization behavior, warnings, and linker layout. Each must build, flash, and
pass its own hardware checks. Known differences are recorded in this document
or the
[decision log](Architecture/05-architectural-decisions.md).

Toolchain files live in `cmake/toolchains/`:

- `arm-none-eabi-gcc.cmake` — functional cross-toolchain definition.
- `armclang.cmake` — experimental placeholder; not validated yet.

### 7.1 STM32F446RE compiler/linker settings

The maintained STM32F446RE wrappers use the following embedded-C policy:

| Setting | CubeIDE (GCC) | Keil (ARM Compiler 6) |
| --- | --- | --- |
| Language standard | ISO C11 (`-std=c11`) | C11 (`v6Lang=5`) |
| Optimization | `-Og` | `-O1` (`Optim=2`) |
| Warnings | `-Wall -Wextra -Werror` plus the shared extra set | warning level 2 (`-Weverything` with Keil default suppressions) plus `-Wextra -Werror` and the shared extra set |
| Floating point | FPv4-SP-D16, `-mfloat-abi=hard`, `.fpu fpv4-sp-d16` startup | FPv4-SP-D16 hardware FPU, hard-float ABI |
| FPU runtime | `SCB_FPUEnable()` from `SystemInit()` sets CPACR CP10/CP11 full access with DSB/ISB | same platform call |
| `wchar_t` | 4 bytes | 4 bytes (`vShortWch=0`) |
| Enums | small | small |
| Sections | `-ffunction-sections -fdata-sections` + `--gc-sections` | no per-function sections (`OneElfS=0`); armlink removes unused whole sections/objects |
| LTO / `-Ofast` | off | off |
| C runtime | Newlib nano + nosys | Microlib |

Shared extra warning flags: `-Wshadow -Wundef -Wpointer-arith -Wcast-align
-Wcast-qual -Wsign-conversion -Wdouble-promotion -Wformat=2`. Both toolchains
also compile with `-fno-strict-aliasing` for conservative low-level register
and memory-overlay behavior under optimization. All maintained C sources,
integration tests, and examples compile cleanly under this policy. The
baseline integration test includes a mandatory T7 FPU smoke check to verify
CPACR/hard-float execution on hardware.

Deferred to a later build-configuration task:

- Separate release/debug profiles and LTO evaluation after the CMake transition
  or a dedicated release-profile decision.
- `-Wconversion`, `-Wstrict-prototypes`, and `-Wmissing-prototypes` for the GCC
  Newlib runtime wrappers after those wrappers are cleaned separately.
- Further stack/heap analysis and benchmark-driven optimization tuning.

The Cortex-M4 FPU is disabled at reset; `SCB_FPUEnable()` must run in
`SystemInit()` before any C code can execute a floating-point instruction.
Do not enable the hardware FPU in a wrapper without keeping that runtime path.
Both wrappers' source lists must include the platform `System/` source: the
GCC startup references `SystemInit` weakly, so an omitted System source can
still link while startup skips FPU enablement and the first floating-point
instruction faults to `Default_Handler` on the board.

## 8. ESP32-S3 and ESP-IDF

ESP32-S3 is built by ESP-IDF, which already uses CMake internally:

- The top-level `CMakeLists.txt` does **not** build ESP32 firmware.
- Framework sources are compiled as an ESP-IDF component (or source entries in
  the ESP-IDF project).
- `Platform/ESP32/ESP32S3/HAL/` implements the same HAL contracts using
  ESP-IDF APIs.
- `BSP/ESP32S3_BOARD/` contains board wiring.
- `Projects/ESP32S3_BOARD/ESP-IDF/` contains the IDF project configuration.
- `sdkconfig` is tracked; `sdkconfig.old`, `managed_components/`, and `build/`
  are ignored unless a specific decision says otherwise.

The framework must compile inside the IDF build without source changes. If it
requires special-casing, the HAL contract is wrong or the build integration is
wrong — fix that, do not fork the framework.

## 9. Configuration model

- Compile-time product configuration is the project-owned
  `Projects/<PRODUCT>/Src/model_defines.h` and `model_features.h` contract
  (D-016), validated by `Framework/Inc/common/model_defines_base.h` and
  `model_features_base.h`. Product source (including `main.c`) lives in the
  same `Src/` directory; `Examples/` stays outside `Src/`.
- Required values and feature flags are explicit; missing, invalid, or
  mismatched project configuration fails compilation with `#error`.
- Keil and CubeIDE project files add exactly `Projects/<PRODUCT>/Src` to the C
  include paths and define `EF_EXPECTED_PROJECT_ID` for that product.
- CMake uses the validated `EF_PROJECT` option; it adds the selected
  `Projects/<PROJECT>/Src` directory only to targets that consume model headers
  and supplies `EF_EXPECTED_PROJECT_ID` through target compile definitions.
- Platform and BSP targets never receive the project configuration include
  directory.
- Build platform configuration uses the explicit dimensions `PRODUCT`,
  `TARGET_MCU`, `TARGET_BOARD`, `EXECUTION_ENV`, `TOOLCHAIN`, and
  `FRAMEWORK_MODULES`, and validates supported combinations and required
  capabilities from the single build-visible capability source at
  configure/build time; the definitions are in
  [Architecture/01-system-architecture.md](Architecture/01-system-architecture.md#build-configuration)
  and D-043 in
  [Architecture/05-architectural-decisions.md](Architecture/05-architectural-decisions.md).
  Executable build targets that enforce these dimensions and capability checks
  are added by later build-configuration tasks.
- CPU flags, FPU selection, startup file, linker script, and memory layout
  belong to the platform/project target.
- No absolute paths in any build file. All paths are relative to the repository
  root or target directory.

## 10. Artifacts

Typical outputs per project: `.elf`, `.hex`, `.bin`, `.map`, and listing files.
All are build artifacts and are ignored by Git. If a release binary must be
archived, attach it to a release or CI artifact store, not to the source tree.

From M4, CI builds and runs the host test path. Firmware artifacts are archived
when a maintained firmware CI build exists (M4-C or later). From M10, checksum
manifests and reproducible-build comparison activate once that firmware build
exists. The canonical artifact for checksumming is the `.hex`; `.elf` and
`.map` are retained for debugging and traceability. The checksum algorithm and
HEX canonicalization are decided by OD-11; SHA-256 is the working candidate.

## 11. CI/CD plan

Activation is staged:

- **M4:** stages 1–2 (static checks and host tests). CubeIDE remains the STM32
  build environment.
- **M4-C (later):** stages 3 and 6–8 once a maintained CMake STM32 build exists.
- **M10:** checksum manifest, independent rebuild comparison, bootloader, and
  HIL gates.

Pipeline stages, in order:

1. **Static checks** — formatting check, forbidden-include scan, public header
   self-containment, dependency direction, and documentation link/plan-policy
   check (`Tools/check_docs.py`).
2. **Host unit tests** — GCC host build of `framework_core` + fakes, CTest.
3. **Firmware build pass 1 (M4-C)** — clean GCC Arm build for each supported
   board; collect `.hex`, `.elf`, and `.map`.
4. **Checksum pass 1 (M10)** — checksum of the canonical `.hex`, recorded in a
   manifest with commit, board, and toolchain versions.
   The algorithm and HEX canonicalization are decided by OD-11.
5. **Clean rebuild pass 2 (M10)** — independent clean build directory; recompute
   the checksums and compare with pass 1. A mismatch fails the pipeline.
6. **Optional ARMClang build** — parity check for maintained environments;
   failures are investigated, not ignored.
7. **Bootloader path (conditional, M10)** — build the bootloader and the
   application before merge, then build, checksum, and verify the merged image
   after merge. Retain all three artifact sets.
8. **Artifacts (M4-C)** — firmware images and test reports; checksum manifests
   are added at M10.
9. **Hardware-in-the-loop (M10 and later)** — flash and run integration tests on
   real boards.

The fixed checksum principle is: two independent clean builds must produce the
same canonical artifact checksum. Checksums prove integrity and build
reproducibility; they are not a signature. Bootloader merge offsets, overlap
checks, and boot verification are mandatory under
[../rules/build-rules.md](../rules/build-rules.md) (BR-15 and BR-16).

CI uses the same repository targets as local builds. No CI-only source
switches, no CI-only `#ifdef`s.

### 11.1 Host CI for users and agents

The M4 host CI workflow is `.github/workflows/host-tests.yml`. It runs on
GitHub-hosted `ubuntu-latest` runners for push and pull-request events using
standalone CMake/Ninja/GCC/Python; STM32CubeIDE and Keil are not needed. It
has two jobs:

- `static-checks`: runs `python3 Tools/standards/check_c_style.py`,
  `python3 Tools/standards/check_c_naming.py`, and
  `python3 Tools/check_docs.py`.
- `host-tests`: configures, builds, and runs the host CTest suite with
  `cmake --preset host`, `cmake --build --preset host`, and
  `ctest --preset host --output-on-failure`.

These commands are identical to local host verification (BR-13).

**Git SHA-256 repository note:** this repository uses Git's SHA-256 object
format. GitHub-hosted `actions/checkout` initializes the workspace with Git's
default SHA-1 format unless configured, which makes checkout fail with
`couldn't find remote ref <64-char-sha>`. Each workflow job therefore runs
`git config --global init.defaultObjectFormat sha256` before
`actions/checkout`. Keep this pre-step when editing workflow files. Local
clones/fetches with recent Git detect the remote object format automatically;
the repository must not be converted back to SHA-1.

**For users:**

- To enable remote CI, ensure the GitHub repository allows workflows under
  **Settings → Actions → General** (for example, allow all actions and
  reusable workflows, or GitHub-authored actions). Push the task branch or
  open a pull request, then inspect the workflow run and both jobs in the
  **Actions** tab. The workflow uses only `actions/checkout` pinned to the
  immutable `v7.0.1` commit `3d3c42e5aac5ba805825da76410c181273ba90b1`
  (Node.js 24) with `permissions: contents: read` and no secrets.
- To verify locally and offline, install standalone CMake/CTest >=3.22, Ninja,
  a host C compiler, and Python on PATH. Run the three static-check commands
  above and the three host preset commands above (or
  `python Tools/run_host_tests.py`, which delegates to the same preset
  commands). No network or IDE is required for host verification.
- GitHub Actions does not execute in local-only mode. Record CI as pending/not
  run unless a real GitHub workflow run succeeded; never treat local output as
  a GitHub Actions pass.
- Before merging a task branch into `master`, run local verification and, when
  remote CI is configured and branch push is authorized, push the task branch
  and wait until every required workflow job succeeds on the exact task-branch
  HEAD commit to be merged (including the plan-cleanup commit). Do not merge
  into `master` and use the master push as the first remote CI run; a
  local-only/offline merge without a remote run requires an explicit
  maintainer waiver recorded in the task plan.

**For agents:**

- Before committing or merging code/build changes, run the same local
  static-check and host preset commands and record their real output. Use
  `python Tools/run_host_tests.py` only as the compatibility wrapper for the
  same preset; do not reintroduce a separate compiler/test list.
- Do not add CI-only compiler flags, defines, source switches, or commands
  that differ from local verification. Do not weaken warnings or hide tool
  failures to make CI green.
- Changes to workflow files or CI trust boundaries require explicit maintainer
  approval. Do not push, open remote runs, or create tags unless authorized.
- Remove `build/host` before changing the host `CC` compiler (CMake caches
  the compiler in the build tree).
- If remote CI has not run, record it as pending/not run in the task evidence;
  if it ran, record the actual job result honestly.
- Before merging, push the task branch and wait for remote CI success on the
  exact task-branch HEAD to be merged (BR-20/TL-08); record run ID/URL and job
  results in the task plan. Do not treat a `master` push as the first remote
  verification; fix red runs on the task branch and re-verify there.

### 11.2 Local artifact staging (transition)

While CubeIDE and Keil are the maintained STM32 builds, each IDE writes
intermediates to its own `Debug/` directory, which also holds the
debug/flash-loadable ELF/AXF. A per-MCU `Build_<MCU>.bat` runs after the build
and stages versioned artifacts to the project's `Output/` directory for
distribution and release traceability (D-017). There is one build profile, not
a separate release configuration. Artifact names carry the project model
version and XOR-16 content checksum as
`<ARTIFACT_BASE>_<MODEL_VERSION>_<XOR16>.<ext>`; `build-info.json` has no
configuration-profile field and records `model_version` and per-toolchain
`modelversion_checksum`. Staging also writes a `checksums.xor16` manifest.
Checksum trailers omit configuration labels; release is traced by merge/project
tags, and the canonical per-project tag uses the Keil HEX checksum under D-017.
SHA-256 remains the M10 candidate and is not replaced by this local checksum.
The main batch owns device-specific naming and bootloader policy; shared
staging logic lives in `Tools/build/`.

This staging is local evidence for the transition. It does not activate the M10
reproducibility gate; M10 still requires two independent clean builds and a
failing mismatch check in the maintained CI pipeline.

## 12. Local prerequisites

For M4 host tests (standalone tools; no STM32CubeIDE or Keil required):

- CMake/CTest 3.22 or newer.
- Ninja.
- A host C compiler (GCC or Clang).
- Python 3 for the repository static-check tools.

For the later STM32 build transition (M4-C):

- GNU Arm Embedded toolchain (`arm-none-eabi-gcc`).
- Optional: Keil MDK with ARM Compiler 6.

Always available during the transition:

- STM32CubeIDE for STM32 hardware verification.
- ESP-IDF for ESP32-S3.

The M4 host CMake build provides `framework_headers`, `framework_core`,
`framework_model_config`, `test_fakes`, the unit tests, and host-only
STM32F446RE driver tests through the `host` preset. STM32 platform, BSP, and
application CMake targets remain part of M4-C.

## 13. Related documents

- [Architecture/01-system-architecture.md](Architecture/01-system-architecture.md) — layers, targets, build configuration dimensions.
- [Architecture/05-architectural-decisions.md](Architecture/05-architectural-decisions.md) — canonical decision log.
- [../rules/build-rules.md](../rules/build-rules.md) — mandatory build rules.
- [../standards/cmake-conventions.md](../standards/cmake-conventions.md) — CMake style.
- [05-repository-layout.md](05-repository-layout.md) — where build files live.
- [../rules/build-rules.md](../rules/build-rules.md) — checksum and bootloader
  artifact requirements.
- [08-roadmap.md](08-roadmap.md) — M4-A host build, M4-B Keil transition, and
  M4-C CMake STM32 target.
