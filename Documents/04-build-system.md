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
| GitHub Actions     | CI/CD orchestration (planned)                                     |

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

CMake mirrors the architecture as targets. In M4 only the host-test path is
required: `framework_headers`, a host build of `framework_core`, `test_fakes`,
and test executables. The STM32 platform/BSP/application targets are scaffolded
and completed during the later build transition (M4-C); M4 does not require
CubeIDE/Keil/CMake parity.

Target model:

| Target                | Type        | Contents                                              | Public dependencies             |
| --------------------- | ----------- | ----------------------------------------------------- | ------------------------------- |
| `framework_headers`   | INTERFACE   | `Framework/Inc` public headers                        | none                            |
| `framework_core`      | STATIC      | `Framework/Src/{common,dev,mng,app}` implementations  | `framework_headers`             |
| `platform_stm32f4`    | STATIC      | STM32F4 drivers + HAL backends                        | `framework_headers`             |
| `bsp_nucleo_f446re`   | STATIC      | Board configuration                                   | `platform_stm32f4`, `framework_headers` |
| `app_nucleo_f446re`   | EXECUTABLE  | `Projects/NUCLEO_F446RE/Src/main.c` + linker script    | `framework_core`, `platform_stm32f4`, `bsp_nucleo_f446re` |
| `test_<module>`       | EXECUTABLE  | Host unit tests + fake HAL                            | `framework_core`, `test_fakes`  |

Dependency graph:

```text
                framework_headers (INTERFACE)
                  ^                 ^
                  |                 |
        framework_core       platform_stm32f4
                  ^                 ^
                  |                 |
                  +---- bsp --------+
                          ^
                          |
                 app_nucleo_f446re
```

Scope matters:

- `framework_headers` exposes `Framework/Inc` and has no implementation.
- `framework_core` links the headers publicly and must **not** receive platform
  include directories.
- Model configuration: `EF_PROJECT` selects one `Projects/<PROJECT>/Src`
  directory; configure validates that both model headers exist there. The
  selected `Src` directory is exposed only to framework/test targets that
  consume model headers, together with the documented
  `EF_EXPECTED_PROJECT_ID` compile definition. Platform and
  BSP targets never receive it. Host presets use `EF_PROJECT=HOST_TEST`.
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
or the decision log.

Toolchain files live in `cmake/toolchains/`:

- `arm-none-eabi-gcc.cmake` — functional cross-toolchain definition.
- `armclang.cmake` — experimental placeholder; not validated yet.

### 7.1 Current STM32F446RE compiler/linker settings and deferred hardening

The maintained STM32F446RE wrappers currently use:

| Setting | CubeIDE (GCC) | Keil (ARM Compiler 6) |
| --- | --- | --- |
| Language standard | GNU11 (`-std=gnu11`) | GNU11 (`v6Lang=6`) |
| Optimization | `-O0` | `-O0` (`Optim=1`) |
| Warnings | `-Wall` | warning level 2 |
| Floating point | FPU none, `-mfloat-abi=soft` | FPv4-SP-D16 hardware FPU, hard-float ABI |
| `wchar_t` | 4 bytes | 2 bytes (`vShortWch=1`) |
| Sections | `-ffunction-sections -fdata-sections` + `--gc-sections` | AC6 function sections + armlink unused-section removal |
| C runtime | Newlib nano + nosys | Microlib |

These settings are intentionally unchanged by the driver-hardening work. The
following improvements are deferred to a future build-configuration task
because they change ABI, code generation, or warning policy and require fresh
baseline builds, checksums, and hardware verification:

1. **FPU/ABI alignment and CPACR.** Keil currently selects hardware FPU with a
   hard-float ABI, while CubeIDE is soft-float. The platform `SystemInit()` does
   not yet enable CPACR CP10/CP11; the current sources contain no floating-point
   operations, so this is latent. The future task must choose either hardware
   FPU in both toolchains with a proper CPACR enable (DSB/ISB) or soft-float in
   both, record that decision, and revalidate the board tests.
2. **C standard and warnings.** Host tests already use
   `-std=c11 -Wall -Wextra -Werror`; target builds still use GNU11 and a lower
   warning baseline. Target-source checks with strict C11 plus
   `-Wall -Wextra -Werror` pass on both maintained toolchains. Before enabling
   `-Werror` globally, clean up the existing example warnings and the GCC
   runtime wrappers; keep exhaustive switches without a `default` per D-025 and
   evaluate the common warning set deliberately.
3. **Optimization and LTO.** Keep `-O0` while timing and checksum baselines
   depend on it. A later task may evaluate `-Og`/`-O1` for debugging and
   `-Os`/`-Oz` or `-O2` for release, and LTO only after map/weak-symbol and
   reproducibility checks. Avoid `-Ofast` unless its semantics are explicitly
   accepted.
4. **ABI details.** Align `wchar_t` if wide-character support is ever needed;
   keep short enums consistent across toolchains; consider
   `-fno-strict-aliasing` only if optimized builds expose type-punning; verify
   dead-section removal in the map files.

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

### 11.1 Local artifact staging (transition)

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

For M4 host tests:

- CMake 3.22 or newer.
- Ninja.
- A host C compiler (GCC or Clang).

For the later STM32 build transition (M4-C):

- GNU Arm Embedded toolchain (`arm-none-eabi-gcc`).
- Optional: Keil MDK with ARM Compiler 6.

Always available during the transition:

- STM32CubeIDE for STM32 hardware verification.
- ESP-IDF for ESP32-S3.

The current bootstrap has only `CMakeLists.txt` scaffolding and toolchain
definitions; no target builds yet.

## 13. Related documents

- [../rules/build-rules.md](../rules/build-rules.md) — mandatory build rules.
- [../standards/cmake-conventions.md](../standards/cmake-conventions.md) — CMake style.
- [05-repository-layout.md](05-repository-layout.md) — where build files live.
- [../rules/build-rules.md](../rules/build-rules.md) — checksum and bootloader
  artifact requirements.
- [08-roadmap.md](08-roadmap.md) — M4-A host build, M4-B Keil transition, and
  M4-C CMake STM32 target.
