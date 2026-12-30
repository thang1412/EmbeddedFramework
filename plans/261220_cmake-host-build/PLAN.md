# M4-A Host CMake Build and CTest Task Plan

- **Plan ID:** `261220_cmake-host-build`
- **Task:** Deliver the M4-A host CMake/Ninja build and CTest execution path for framework code, fake HAL, unit tests, and platform driver host tests, including presets, target-scoped warning profiles, compatibility tooling, static-check CI, and documentation, without changing STM32 firmware behavior.
- **Status:** Active — P1-P3 implemented; P4 verified and review PASS; cleanup/merge pending
- **Owner:** maintainer
- **Task branch:** `feature/cmake-host-build` (from `master` `7e54522`)
- **Stable trunk:** `master` (SHA-256 object format; baseline commit `7e54522`)
- **Started:** 2026-12-20
- **Research expanded:** 2026-12-30
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

Make the host build authoritative through CMake/CTest for the M4-A stage:

- From a clean checkout and clean build directory, `cmake --preset host`
  configures the host build, `cmake --build --preset host` builds all host
  targets with the enforced warning profile, and `ctest --preset host
  --output-on-failure` runs the complete host suite (currently 8 tests: 5 unit
  and 3 STM32F446RE driver host tests) with all tests passing.
- The CMake target model mirrors the architecture: `framework_headers`,
  `framework_core`, a project-model configuration interface target
  (`framework_model_config`), `test_fakes`, unit-test executables, and
  host-only platform driver test executables. Framework targets cannot see
  platform include directories; platform targets/driver host tests cannot see
  the selected project configuration include directory.
- `EF_PROJECT=HOST_TEST` selects the validated project configuration and
  supplies `EF_EXPECTED_PROJECT_ID` through target compile definitions without
  duplicating the identifier in CMake files.
- Existing local invocation `python Tools/run_host_tests.py` delegates to the
  same CMake preset/build/CTest commands (no duplicate compiler/test-list
  logic), and CI runs existing static checks plus the same host commands.
- CubeIDE and Keil STM32 builds remain unchanged and still produce the same
  firmware HEX checksums; docs and decision log describe the durable M4-A
  build contract.

## 2. Scope and non-goals

In scope:

- Finalize top-level `CMakeLists.txt` project selection/validation and add a
  reusable target-scoped warning helper (`cmake/ef_warnings.cmake`).
- Add `Framework/CMakeLists.txt` with `framework_headers`, host
  `framework_core`, and the project model configuration target
  `framework_model_config`.
- Add `Tests/Unit/CMakeLists.txt` with `test_fakes` and the five existing unit
  tests, including `FW_ASSERT_ENABLED=0` for
  `test_common_assert_disabled`.
- Add `Tests/Platform/CMakeLists.txt` with host-only targets for the three
  existing STM32F446RE driver tests, compiling the needed driver sources
  directly without creating the production `platform_stm32f4` target
  (M4-C), and preserving the existing GCC `-Wno-int-to-pointer-cast`
  exception only where driver register helpers require it.
- Add `CMakePresets.json` with `host` configure/build/test presets using Ninja,
  `build/host`, `EF_BUILD_TESTS=ON`, and `EF_PROJECT=HOST_TEST`; no absolute
  paths.
- Convert `Tools/run_host_tests.py` into a compatibility wrapper around the
  host preset commands; update documentation references.
- Add a GitHub Actions workflow (subject to maintainer CI approval) that runs
  existing static checks (`check_c_style.py`, `check_c_naming.py`,
  `check_docs.py`) and the host CMake/CTest commands on push/pull requests.
- Update `Documents/04-build-system.md`, `standards/cmake-conventions.md`,
  `Tools/README.md`, `Platform/STM32/STM32F4/STM32F446RE/Driver/README.md` as
  needed, and record the durable M4-A build decisions in
  `Documents/07-decision-log.md` (entry D-035).
- Provide CI/CD operating guidance for both users and agents
  (`Documents/04-build-system.md` section 11.1, `AGENTS.md`,
  `Tools/README.md`, `README.md`), covering remote GitHub Actions and
  local-only/offline verification.
- Verify host tests from a clean build directory, verify CMake project-config
  validation and include isolation, verify clean-checkout portability on a
  different path/machine simulation (path with spaces, no `.git`/CubeIDE/Keil
  dependency, case-sensitive path safety), and re-run the maintained
  CubeIDE/Keil baseline/final builds per BR-19.

Out of scope / deferred:

- Production CMake STM32 targets (`platform_stm32f4`, `bsp_nucleo_f446re`,
  `app_nucleo_f446re`), cross toolchain/ARMClang parity, firmware CMake
  artifacts, and STM32 CMake linker/startup integration (M4-C).
- Making Keil the maintained STM32 build environment and replacing CubeIDE
  (M4-B); the existing `Projects/NUCLEO_F446RE/Keil/` verification project is
  retained unchanged.
- Additional release profiles, LTO, coverage reports, CTest dashboards, or
  hardware/HIL automation.
- Enabling the D-033 target-only extra warning set in the host build for this
  task (research found a pre-existing shadow warning in `test_dev_button.c`;
  see section 4.5). The base host profile from
  `standards/cmake-conventions.md` is used unless the maintainer expands scope.
- New architecture static analyzers beyond existing automated checks (include
  graph extraction, full public-header self-containment checker); these
  remain a separate tooling follow-up. Existing `check_c_style.py` CST-05
  already rejects forbidden Framework includes.
- Peripheral HAL expansion (M5), application logic, and ESP32-S3/ESP-IDF work.
- Making the host build depend on STM32CubeIDE, Keil, or an IDE-bundled CMake;
  Keil remains the target STM32 IDE and future Keil+Makefile transition is a
  separate build task (M4-B/M4-C and later), not part of this host preset.

## 3. Inputs, prerequisites, and baseline

- Governing documents:
  - [Documents/08-roadmap.md](../../Documents/08-roadmap.md) M4-A scope and exit
    criteria; [Documents/04-build-system.md](../../Documents/04-build-system.md)
    sections 6, 7, 9, 11, 12;
    [standards/cmake-conventions.md](../../standards/cmake-conventions.md);
    [rules/build-rules.md](../../rules/build-rules.md) BR-01..BR-19;
    [Documents/02-layer-dependencies.md](../../Documents/02-layer-dependencies.md);
    [Documents/07-decision-log.md](../../Documents/07-decision-log.md) D-016,
    D-030, D-033, D-034.
- Existing implementation inputs:
  - Top-level CMake scaffolding and `cmake/toolchains/*.cmake`.
  - `Framework/Inc/{common,hal,dev}` and
    `Framework/Src/dev/{dev_button.c,dev_led.c}`.
  - `Projects/HOST_TEST/Src/model_defines.h` (`MODEL_PROJECT_ID=0x484F5354U`)
    and `model_features.h`.
  - `Tests/Unit/` (5 test programs plus `fake_hal_gpio.{c,h}`) and
    `Tests/Platform/STM32F446RE/` (3 driver host tests).
  - `Tools/run_host_tests.py`, `Tools/README.md`, and existing Python checkers.
- Current verified baseline on `master` `7e54522` (SHA-256 repository; working
  tree clean):
  - `Tools/standards` 83 tests OK; `Tools/build` 51 tests OK; host runner
    8/8 PASS; `Tools/logic_sr` 19 tests OK.
  - `check_c_style.py` 71 files/0 violations; `check_c_naming.py` 71/0;
    `check_docs.py` 60 Markdown files/272 links, 0 broken/plan-policy
    violations; `git diff --check` clean.
  - Clean two-run CubeIDE build 0 errors/0 warnings
    (`3A40.hex`/`9110.elf`); clean two-run Keil build 0 errors/0 warnings
    (`414E.hex`/`ECF0.axf`); `Output/checksum-compare.txt` reports
    `CHECKSUM MATCH (content)` for both.
- Toolchain/environment prerequisites:
  - Standalone host tools are installed and visible on PATH: CMake/CTest
    4.5.2 and Ninja 1.13.2 (Scoop shims under the user profile), host GCC
    15.2.0 (MSYS2 UCRT64), and Python 3.12. `cmake`/`ctest`/`ninja` resolve to
    standalone installations, not STM32CubeIDE plugin directories.
  - The host build must be independent of STM32CubeIDE and Keil. The
    maintained local prerequisite is a standalone installation of CMake/CTest
    >=3.22, Ninja, host GCC (or Clang), and Python on PATH. On a machine
    without STM32CubeIDE these standalone tools are sufficient for host
    configure/build/CTest.
  - On the current workstation only CubeIDE bundled CMake/CTest 4.3.1 and
    Ninja 1.13.2 were found; they may be used only as a temporary local
    fallback for probing/verification until standalone tools are installed.
    They are not a maintained dependency and must never be required or
    referenced by repository files, presets, wrapper code, CI, or durable
    documentation. Install standalone tools before P1 verification; request
    maintainer permission if installation is needed.
  - `CMakePresets.json` schema must remain compatible with the documented
    minimum CMake 3.22 (schema version 3) while working with newer CMake
    releases (including 4.3.1).
- CI:
  - Repository remote is GitHub (`origin`); `.github/workflows/` does not
    exist yet. Adding a workflow changes CI trust boundaries, so P3 requires
    explicit maintainer approval before committing workflow files.
- No new roadmap decision-number conflicts; D-035 is the next decision-log
  slot after D-034.

## 4. Research findings and design constraints

This section records the concrete research used to design the phases and
avoid surprises during implementation.

### 4.1 Current repository and toolchain observations

- Repository object format is `sha256`; `git rev-parse --short HEAD` yields a
  short SHA-256 prefix and `git describe` works. Build/staging tooling reads
  full Git hashes from `rev-parse HEAD`, so no Git-format change is needed for
  this task.
- Working tree is clean on branch `feature/cmake-host-build`; the existing
  task plan commit is `294c3b7`.
- Standalone host tools are now installed and visible on PATH: CMake/CTest
  4.5.2 and Ninja 1.13.2 via Scoop shims, host GCC 15.2.0 via MSYS2 UCRT64,
  and Python 3.12. `where.exe`/`command -v` resolve to standalone locations,
  not STM32CubeIDE plugin directories.
- Earlier CubeIDE-bundled CMake/CTest 4.3.1 and Ninja 1.13.2 were used only
  to probe a scratch CMake project with preset schema version 3,
  `cmakeMinimumRequired` 3.22, Ninja, `-std=c11 -Wall -Wextra -Wpedantic
  -Werror`, configure/build/test presets, and
  `CMAKE_EXPORT_COMPILE_COMMANDS=ON`; configure, build, compile_commands
  generation, and CTest all succeeded. This proved compatibility with
  CMake 3.22+ schema and modern CMake/Ninja, but CubeIDE is not a dependency
  of the host build. Any machine without CubeIDE/Keil can run host
  CMake/CTest using standalone CMake/Ninja/host compiler/Python only.

### 4.2 Existing CMake scaffolding

`CMakeLists.txt` currently provides only scaffolding:

- `project(EmbeddedFramework VERSION 0.1.0 LANGUAGES C)` with C11 standard
  required and extensions off.
- `option(EF_BUILD_TESTS "Build host unit tests" OFF)` and cache string
  `EF_PROJECT`.
- If `EF_PROJECT` is non-empty, validates the directory name regex
  `^[A-Za-z0-9_]+$` and checks both `Src/model_defines.h` and
  `Src/model_features.h`; it does **not** yet fail when `EF_PROJECT` is
  empty, extract `MODEL_PROJECT_ID`, create a configuration target, or add
  any targets/subdirectories.
- Commented placeholders for `Framework`, platform/BSP/project, and
  `Tests/Unit`; `enable_testing()` is present when `EF_BUILD_TESTS` is on but
  no tests exist.
- `cmake/toolchains/arm-none-eabi-gcc.cmake` is functional; `armclang.cmake`
  is explicitly experimental; both are out of scope for M4-A host targets.
- Missing files to create: `cmake/ef_warnings.cmake`, `Framework/CMakeLists.txt`,
  `Tests/Unit/CMakeLists.txt`, `Tests/Platform/CMakeLists.txt`,
  `CMakePresets.json`, and `.github/workflows/*.yml`.

### 4.3 Source and host-test inventory

| Layer / target | Current files | Expected CMake target |
| -------------- | ------------- | --------------------- |
| Framework headers | `Framework/Inc/common/*.h`, `hal/hal_gpio.h`, `dev/dev_led.h`, `dev/dev_button.h` | `framework_headers` INTERFACE, include `Framework/Inc` |
| Framework implementation | `Framework/Src/dev/dev_led.c`, `dev_button.c` (no common/app/mng `.c` yet) | `framework_core` STATIC, explicit sources only |
| Project model config | `Projects/HOST_TEST/Src/model_defines.h`, `model_features.h` | `framework_model_config` INTERFACE, project include + `EF_EXPECTED_PROJECT_ID` |
| Fake HAL | `Tests/Unit/fake_hal_gpio.c`, `fake_hal_gpio.h` | `test_fakes` STATIC, PUBLIC include `Tests/Unit`, link `framework_headers` |
| Unit tests | `test_common.c`, `test_common_assert_disabled.c`, `test_hal_gpio.c`, `test_dev_led.c`, `test_dev_button.c` | 5 executables under `Tests/Unit/CMakeLists.txt` |
| Platform driver host tests | `Tests/Platform/STM32F446RE/test_common_driver.c`, `test_crc_driver.c`, `test_usart_driver.c` | 3 host-only executables under `Tests/Platform/CMakeLists.txt` |

Test-specific requirements confirmed by inspection and compilation probes:

- `test_common.c`: includes common headers; defines `FW_Panic`; no extra
  compile definitions or fakes required, but follows the common test link
  contract.
- `test_common_assert_disabled.c`: requires `FW_ASSERT_ENABLED=0` as a
  target-private compile definition. The disabled `FW_ASSERT` macro must not
  evaluate its condition.
- `test_hal_gpio.c`: includes `fake_hal_gpio.h` and uses `test_fakes`.
- `test_dev_led.c` and `test_dev_button.c`: need `framework_core` (for
  `dev_led.c`/`dev_button.c`) and `test_fakes`.
- `test_common_driver.c`: compiles `stm32f446xx_common_driver.c`; local stub
  `RCC_GetHCLKValue()`.
- `test_crc_driver.c`: compiles `stm32f446xx_crc_driver.c` plus
  `stm32f446xx_common_driver.c`; local stub `RCC_GetHCLKValue()`.
- `test_usart_driver.c`: compiles `stm32f446xx_usart_driver.c` plus
  `stm32f446xx_common_driver.c`; local stubs `RCC_GetHCLKValue()`,
  `RCC_GetPCLK1Value()`, `RCC_GetPCLK2Value()`.
- Existing `Tools/run_host_tests.py` passes `-std=c11 -Wall -Wextra -Werror
  -pedantic -I Framework/Inc`; adds platform driver include directory and
  `-Wno-int-to-pointer-cast` for platform tests; builds each test in a
  temporary directory; prints one PASS line per test and exits nonzero on
  failure. It currently owns a duplicated hardcoded test list.
- No test source includes platform headers except `Tests/Platform/**`; no
  framework source includes platform or project model headers yet, but the
  model-config target contract must be ready for future consumers.

### 4.4 Project model configuration contract

`Projects/HOST_TEST/Src/model_defines.h` contains:

```c
#define MODEL_PROJECT_ID		0x484F5354U
```

and includes `common/model_defines_base.h`; `model_features.h` includes
`model_defines.h` and `model_features_base.h`. The base headers require:

- `EF_EXPECTED_PROJECT_ID` from the build target;
- every required `MODEL_*` and `MODEL_FEATURE_*` value;
- compile-time equality between `MODEL_PROJECT_ID` and
  `EF_EXPECTED_PROJECT_ID`.

Design constraints:

- Top-level CMake must require and validate `EF_PROJECT` before adding
  framework/test targets. Recommended behavior: fail when `EF_PROJECT` is
  empty, contains invalid characters, names a missing directory, lacks either
  model header, or does not expose exactly one parseable
  `#define MODEL_PROJECT_ID <literal>` value. This is consistent with
  `standards/cmake-conventions.md` section 11 and D-016.
- Extract `MODEL_PROJECT_ID` from the selected `model_defines.h` rather than
  duplicating `0x484F5354U` in CMake files. Match a line anchored to
  `#define` (ignore the documentation comment block mentioning the macro);
  accept a hexadecimal/decimal integer literal with optional `U` suffix and
  pass the literal as the compile definition value.
- Create an INTERFACE `framework_model_config` target carrying:
  - `target_include_directories(INTERFACE "${EF_PROJECT_DIR}")`;
  - `target_compile_definitions(INTERFACE "EF_EXPECTED_PROJECT_ID=${EF_EXPECTED_PROJECT_ID}")`.
- Link `framework_model_config` **PUBLIC** from `framework_core` only.
  `framework_headers` must not carry the project include directory or
  compile definition, because platform/BSP targets later link
  `framework_headers` and are forbidden from receiving project configuration
  (D-016/BR-12). Unit tests inherit the config target transitively through
  `framework_core`; test fakes stay on `framework_headers` only; platform
  driver host tests receive neither project include nor
  `EF_EXPECTED_PROJECT_ID`.
- A malformed/missing/duplicate `MODEL_PROJECT_ID` or a mismatched expected ID
  must fail visibly (configure error for parse failures, compile `#error` for
  the contract check). Negative validation is part of P1 evidence.

### 4.5 Warning-profile findings

- Probe with current host runner flags (`-std=c11 -Wall -Wextra -Werror
  -pedantic`) passes all 8 existing host tests with GCC 15.2.0.
- Adding the D-033 shared extra target warning set (`-Wshadow -Wundef
  -Wpointer-arith -Wcast-align -Wcast-qual -Wsign-conversion
  -Wdouble-promotion -Wformat=2 -fno-strict-aliasing`) passes 7/8 tests and
  fails `Tests/Unit/test_dev_button.c:280` with `-Werror=shadow` because local
  `FW_Status_t st` in an inner block shadows outer `st` at line 48. This is
  pre-existing test style, not a CMake defect.
- Decision for M4-A: implement the documented `ef_enable_warnings()` profile
  from `standards/cmake-conventions.md` (GNU/Clang `-Wall -Wextra -Wpedantic
  -Werror`; ARMClang `-Wall -Wextra`) applied PRIVATE to framework, fakes,
  tests, and platform host-test targets. Do not silently add the extra D-033
  target set in this task; record the shadow finding as a follow-up note (a
  future test cleanup can enable additional flags deliberately). Do not
  weaken `-Werror` to hide warnings.
- Platform driver host tests genuinely require
  `-Wno-int-to-pointer-cast`: without it, `stm32f446xx_common_driver.h`'s
  `bit_band()` cast `return (__vo uint32_t *)(base + offset);` fails under
  GCC 15 with `-Werror=int-to-pointer-cast` on the 64-bit host. Scope the
  suppression only to the three platform driver host-test targets (document
  why in CMake comment); never apply it to framework/unit targets.

### 4.6 Tooling, CI, and documentation gaps

- `Tools/run_host_tests.py` docstring already says CMake/CTest will own the
  host test build from M4. The wrapper should remove the duplicated compiler
  and test list rather than keeping two sources of truth.
- Documentation currently contains stale statements such as "current bootstrap
  has only `CMakeLists.txt` scaffolding ... no target builds yet"
  (`Documents/04-build-system.md` section 12) and references to running
  `python Tools/run_host_tests.py` as the manual compiler driver
  (`Tools/README.md`, `Platform/STM32/STM32F4/STM32F446RE/Driver/README.md`).
  Update them after implementation without adding live task status to
  official docs (RP-10).
- No `.github/workflows` exists. GitHub remote is configured; workflow
  addition requires maintainer approval because it changes CI trust
  boundaries. CI must run the same commands as local builds (BR-13); do not
  add CI-only defines/flags/sources.
- Existing static checks available for CI: `Tools/standards/check_c_style.py`
  (includes CST-05 forbidden Framework include scan), `check_c_naming.py`,
  and `Tools/check_docs.py`. Checker self-tests (`Tools/standards`
  unittest discovery) are 83 tests and fast; include them as optional extra
  validation if desired, but the required M4-A static gate is the three repo
  checks.
- CI operating modes to document and verify:
  - **Remote-connected:** after the workflow is committed and pushed to
    GitHub (branch or PR), GitHub Actions on `ubuntu-latest` checks out the
    commit with `actions/checkout@v4` (requires GitHub network access), then
    runs static checks and host CMake/CTest. Actions must be enabled in repo
    settings; workflow uses `permissions: contents: read` and no secrets.
    The first real run must be inspected in the Actions tab; local Windows
    success does not prove the Ubuntu runner run passed.
  - **Local-only / offline:** the workflow file is inert when not pushed and
    GitHub Actions is unavailable; host build/tests and static checks still
    run locally with standalone tools and have no runtime network dependency.
    Run the exact same static-check and CMake/CTest commands locally and
    record CI execution as not run/pending rather than claiming a CI pass.
- `CMakePresets.json` and workflow YAML/JSON must follow repository
  formatting: LF, 2-space indentation, final newline (`.editorconfig`,
  `.gitattributes`).
- `build/` is already ignored by `.gitignore`; preset binary dir
  `build/host` must remain uncommitted. No generated build files/logs/binary
  artifacts may be committed.

### 4.7 Design decisions fixed by this plan

1. Target names: `framework_headers`, `framework_core`,
   `framework_model_config`, `test_fakes`, plus the test targets listed below.
2. Host warning helper: `cmake/ef_warnings.cmake` with
   `ef_enable_warnings(<target>)`, matching the standard base profile.
3. Host preset name: `host`; configure/build/test presets provide the three
   canonical commands (CMake 3.22-compatible schema version 3, Ninja,
   `build/host`, `EF_BUILD_TESTS=ON`, `EF_PROJECT=HOST_TEST`,
   `CMAKE_EXPORT_COMPILE_COMMANDS=ON`).
4. Platform driver host tests are host-only test executables that compile
   the specific driver sources directly; no production `platform_stm32f4`
   target is created until M4-C. This is the D-030 follow-up integration.
5. `Tools/run_host_tests.py` remains as a compatibility wrapper delegating to
   the preset commands; it is not a second build implementation.
6. CI workflow `.github/workflows/host-tests.yml` (name finalized in P3) is
   gated on maintainer approval and runs existing static checks plus the host
   preset commands.
7. Record D-035 in the decision log and update CMake conventions/documentation
   so the target/config/preset contract is durable (RP-05/RP-08).

## 5. Target implementation blueprint

This section gives the concrete expected structure for the implementing agent;
CMake syntax may be adjusted if equivalent, but visibility, names, sources,
and commands must match the contract.

### 5.1 Root `CMakeLists.txt`

Expected responsibilities:

- Keep project identity/version/C11 settings and existing options.
- Always require a valid `EF_PROJECT` (fail with actionable messages) before
  creating targets.
- Resolve `EF_PROJECT_DIR` to `${CMAKE_CURRENT_SOURCE_DIR}/Projects/${EF_PROJECT}/Src`;
  validate both model headers.
- Parse exactly one `#define MODEL_PROJECT_ID` literal from
  `model_defines.h`, store `EF_EXPECTED_PROJECT_ID`, and fail on zero/multiple
  matches or malformed value.
- Include `cmake/ef_warnings.cmake`.
- Define `framework_model_config` INTERFACE target with project include dir
  and `EF_EXPECTED_PROJECT_ID` compile definition.
- Add `add_subdirectory(Framework)`.
- When `EF_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING`, call `enable_testing()`
  and add `Tests/Unit` and `Tests/Platform`. Cross builds must never compile
  host tests.
- No global `include_directories`, `link_directories`, `CMAKE_C_FLAGS`, or
  source globbing; no machine-specific paths.

### 5.2 `Framework/CMakeLists.txt`

- `framework_headers` INTERFACE exposing `${PROJECT_SOURCE_DIR}/Framework/Inc`
  only.
- `framework_core` STATIC with explicit sources:
  `Src/dev/dev_button.c`, `Src/dev/dev_led.c` (add future implementation files
  explicitly; no glob).
- `target_link_libraries(framework_core PUBLIC framework_headers framework_model_config)`.
- `ef_enable_warnings(framework_core)`.

### 5.3 `cmake/ef_warnings.cmake`

Recommended target-scoped helper matching `standards/cmake-conventions.md`:

```cmake
function(ef_enable_warnings target)
    target_compile_options(${target} PRIVATE
        $<$<C_COMPILER_ID:GNU,Clang>:-Wall>
        $<$<C_COMPILER_ID:GNU,Clang>:-Wextra>
        $<$<C_COMPILER_ID:GNU,Clang>:-Wpedantic>
        $<$<C_COMPILER_ID:GNU,Clang>:-Werror>
        $<$<C_COMPILER_ID:ARMClang>:-Wall>
        $<$<C_COMPILER_ID:ARMClang>:-Wextra>)
endfunction()
```

Targets must call this after creation; no global compile flags.

### 5.4 `Tests/Unit/CMakeLists.txt`

- `test_fakes` STATIC from `fake_hal_gpio.c`; PUBLIC include
  `${CMAKE_CURRENT_SOURCE_DIR}`; PUBLIC link `framework_headers`;
  `ef_enable_warnings(test_fakes)`.
- Unit test executables, CTest names equal target names:

| Target / CTest name | Source | Links | Extra definitions |
| --- | --- | --- | --- |
| `test_common` | `test_common.c` | `framework_core`, `framework_headers`, `test_fakes` | none |
| `test_common_assert_disabled` | `test_common_assert_disabled.c` | same | `FW_ASSERT_ENABLED=0` PRIVATE |
| `test_hal_gpio` | `test_hal_gpio.c` | same | none |
| `test_dev_led` | `test_dev_led.c` | same | none |
| `test_dev_button` | `test_dev_button.c` | same | none |

- Apply `ef_enable_warnings` to each executable; use explicit source lists;
  `add_test(NAME <target> COMMAND <target>)` for each.

### 5.5 `Tests/Platform/CMakeLists.txt`

Host-only targets; no production platform target and no project-model
configuration:

| Target / CTest name | Test source | Additional driver sources | Private include dir | Scoped exception |
| --- | --- | --- | --- | --- |
| `test_common_driver` | `Tests/Platform/STM32F446RE/test_common_driver.c` | `Platform/.../Driver/Src/stm32f446xx_common_driver.c` | `Platform/.../Driver/Inc` | `-Wno-int-to-pointer-cast` GNU/Clang |
| `test_crc_driver` | `Tests/Platform/STM32F446RE/test_crc_driver.c` | common + `stm32f446xx_crc_driver.c` | same | same |
| `test_usart_driver` | `Tests/Platform/STM32F446RE/test_usart_driver.c` | common + `stm32f446xx_usart_driver.c` | same | same |

- Use a local helper function or explicit blocks to avoid accidental global
  settings; every test uses explicit driver source lists and `ef_enable_warnings`.
- Do not link `framework_core`, `framework_model_config`, or result in
  `Projects/HOST_TEST/Src`/`EF_EXPECTED_PROJECT_ID` on these targets.
- Register each with CTest under its target name.

### 5.6 `CMakePresets.json`

Required shape (schema version 3, compatible with CMake 3.22+ and verified
with available CMake 4.3.1/Ninja 1.13.2):

```json
{
  "version": 3,
  "cmakeMinimumRequired": {"major": 3, "minor": 22, "patch": 0},
  "configurePresets": [
    {
      "name": "host",
      "displayName": "Host unit tests",
      "generator": "Ninja",
      "binaryDir": "${sourceDir}/build/host",
      "cacheVariables": {
        "EF_BUILD_TESTS": "ON",
        "EF_PROJECT": "HOST_TEST",
        "CMAKE_EXPORT_COMPILE_COMMANDS": "ON"
      }
    }
  ],
  "buildPresets": [{"name": "host", "configurePreset": "host"}],
  "testPresets": [
    {
      "name": "host",
      "configurePreset": "host",
      "output": {"outputOnFailure": true}
    }
  ]
}
```

No absolute paths; `build/` is ignored; no workflow presets requiring CMake
>3.22.

### 5.7 `Tools/run_host_tests.py` wrapper

- Remove the hardcoded `TESTS`, compiler flags, and compiler invocation logic.
- Find `cmake` and `ctest` on PATH with clear failure if missing; ensure
  `ninja` is available to CMake (document prerequisite). Run from repository
  root with the canonical commands:
  1. `cmake --preset host`
  2. `cmake --build --preset host`
  3. `ctest --preset host --output-on-failure`
- Stop and return the failing command's exit code; forward output; document
  clean-configure behavior when changing `CC` compiler (CMake caches the
  compiler in `build/host`, so remove `build/host` when intentionally changing
  `CC`).
- Keep CLI simple (no arguments required); update file docstring and
  `Tools/README.md` / `Platform/.../Driver/README.md` references.

### 5.8 CI workflow

Recommended `.github/workflows/host-tests.yml` once approved:

```yaml
name: Host tests

on:
  push:
  pull_request:

permissions:
  contents: read

jobs:
  static-checks:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - run: python3 Tools/standards/check_c_style.py
      - run: python3 Tools/standards/check_c_naming.py
      - run: python3 Tools/check_docs.py

  host-tests:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Show host toolchain
        run: |
          cmake --version
          ctest --version
          ninja --version
          gcc --version
          python3 --version
      - run: cmake --preset host
      - run: cmake --build --preset host
      - run: ctest --preset host --output-on-failure
```

- Confirm ubuntu-latest provides CMake >=3.22, Ninja, GCC, Python 3; the
  tool-version listing step makes the runner environment visible, and an
  explicit install step is added only if the runner image lacks a required
  tool. No CI-only source/define changes; commands must match local commands
  exactly (BR-13). Actual GitHub Actions execution is recorded only after a
  push/PR on a network-connected remote; local-only validation runs the same
  commands locally and records CI as pending/not run, never as passed.

### 5.9 Documentation and decisions to update

- `Documents/04-build-system.md`: section 6 target model (add
  `framework_model_config`, host target notes), section 11 CI host workflow
  scope, section 12 replace stale bootstrap-only statement with stable host
  CMake build description and prerequisites; no live task status (RP-10).
- `standards/cmake-conventions.md`: add `framework_model_config` to target
  model, `Tests/Platform/CMakeLists.txt` and `cmake/ef_warnings.cmake` to
  layout, host preset/test target names, `EF_EXPECTED_PROJECT_ID` extracted
  from selected model header, platform driver host-test integration until
  M4-C.
- `Documents/07-decision-log.md`: add D-035 with context/decision/consequences
  for host CMake target model, project config target, platform driver
  host-test integration, presets/commands, and CI host gate. D-033/D-034
  remain unchanged.
- `Tools/README.md`, `Platform/STM32/STM32F4/STM32F446RE/Driver/README.md`,
  `AGENTS.md`, `README.md`, and any other stale host-test/CI references;
  check `Documents/02-layer-dependencies.md`,
  `Documents/05-repository-layout.md`,
  `Documents/06-development-workflow.md`, and
  `Documents/09-project-creation-guide.md` for factual statements made stale
  by host CMake targets and CI landing.
- `Documents/04-build-system.md` section 11.1 and `AGENTS.md` must provide the
  remote/local CI procedure for both users and agents (commands, Actions
  settings, pending/not-run rule, no CI-only switches).
- Run `python Tools/check_docs.py` after edits; no official-to-plan links.

## 6. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, research, and baseline record | Plan committed; constraints and baseline recorded | Done |
| P1 | CMake target model, presets, and warning helper | Configure/build host libraries/targets from clean tree; config validation and include isolation verified | Done (audit PASS) |
| P2 | Host test targets, CTest, wrapper, and local docs | CTest runs all 8 host tests; wrapper delegates cleanly; docs updated | Done (audit PASS) |
| P3 | CI workflow, static checks, and durable decisions | Approved CI workflow reviewed; docs/decision log updated; static checks green | Done (audit PASS) |
| P4 | Verification, review, audit, cleanup, and merge | Full suite and clean CubeIDE/Keil builds pass; review/audit PASS; plan removed before merge | In progress (audit PASS; cleanup/merge pending) |

### Phase P0 — Task setup and research

- **Objective:** establish scope, constraints, and baseline before
  implementation.
- **Entry criteria:** `master` clean at `7e54522`; format-checker task merged.
- **Work breakdown:**
  - [x] Read roadmap M4-A, build rules, CMake conventions, architecture and
    decision log; inspect current CMake scaffolding and toolchain files.
  - [x] Inventory framework sources, host tests, fake HAL, HOST_TEST model
    configuration, and existing checker/CI expectations.
  - [x] Probe warning profiles and CMake preset/tool behavior with bundled
    CMake/Ninja; record findings in section 4.
  - [x] Create task branch and commit this plan first; expand plan with
    research findings on 2026-12-30.
- **Deliverables:** detailed plan/STAGES and active plans index entry.
- **Evidence/verification:** repository/standard inspection, warning probe,
  CMake preset scratch experiment, baseline results in section 3.
- **Exit criteria:** scope, target model, test list, prerequisites, and
  verification criteria are explicit.
- **Status:** Done.

### Phase P1 — CMake target model, host presets, and warning profile

- **Objective:** implement the host library/config target model and clean
  configure/build path.
- **Entry criteria:** P0 exit criteria met; CMake/Ninja available on PATH (or
  blocker recorded); BR-19 baseline CubeIDE/Keil builds captured from the
  unchanged tree before editing build files under `Framework/`.
- **Work breakdown:**
  - [x] Verify standalone CMake/CTest >=3.22, Ninja, host GCC/Clang, and Python
    are on PATH (not relying on STM32CubeIDE); record versions or blocker.
    Standalone Scoop CMake/CTest 4.5.2, Ninja 1.13.2, MSYS2 GCC 15.2.0,
    Python 3.12 verified.
  - [x] Run the unchanged CubeIDE and Keil baseline builds and record logs,
    zero-warning baseline, and checksums before editing `Framework/` build
    configuration (BR-19): CubeIDE 0/0 `3A40.hex`/`9110.elf`; Keil 0/0
    `414E.hex`/`ECF0.axf`, both `CHECKSUM MATCH (content)`.
  - [x] Update top-level `CMakeLists.txt` per section 5.1: require/validate
    `EF_PROJECT`, extract `MODEL_PROJECT_ID`, create `framework_model_config`,
    include `cmake/ef_warnings.cmake`, add `Framework`, add host-only test
    subdirectories when `EF_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING`, remove
    scaffold-only comments; keep C11/extensions-off and no global flags.
  - [x] Add `cmake/ef_warnings.cmake` per section 5.3; target-scoped only.
  - [x] Add `Framework/CMakeLists.txt` per section 5.2 with explicit current
    source list; apply warnings; verify framework target include visibility.
  - [x] Add `CMakePresets.json` per section 5.6; verify clean configure/build
    with available standalone CMake/Ninja; verify schema version 3 and no
    absolute paths.
  - [x] Run negative configuration/contract checks per section 8: missing or
    invalid `EF_PROJECT`, missing model files, malformed/missing/duplicate
    `MODEL_PROJECT_ID`, mismatched expected ID, and `EF_BUILD_TESTS=OFF`
    behavior. Verify compile commands have only expected includes/definitions
    and no `Platform/` include on framework targets.
- **Deliverables:** updated top-level CMake, warning module,
  `Framework/CMakeLists.txt`, `CMakePresets.json`.
- **Evidence/verification:** configure/build output, compile-command/isolated
  include checks, negative configure checks, baseline build logs/checksums.
- **Exit criteria:** host CMake configure/build target model works from a
  clean build directory with correct visibility and project configuration.
- **Rollback:** revert the CMake/preset/warning commits; no firmware source
  changes.
- **Status:** Done — audit PASS; target model, presets, validation, and
  isolation verified (`532dc8e`, review hardening `88f8232`).

### Phase P2 — Host tests, CTest, wrapper, and local docs

- **Objective:** migrate all host tests to CTest and keep one repeatable local
  command.
- **Entry criteria:** P1 exit criteria met.
- **Work breakdown:**
  - [x] Add `Tests/Unit/CMakeLists.txt` per section 5.4: `test_fakes` and five
    unit test executables/CTests; explicit sources; `FW_ASSERT_ENABLED=0`
    private to `test_common_assert_disabled`; warnings on every target.
  - [x] Add `Tests/Platform/CMakeLists.txt` per section 5.5: three host-only
    driver test executables/CTests with exact driver source lists, private
    `Driver/Inc` include, target-scoped `-Wno-int-to-pointer-cast` exception,
    no framework/config/linkage to platform production target.
  - [x] Convert `Tools/run_host_tests.py` to the compatibility wrapper per
    section 5.7; remove duplicated test list/compiler logic; make missing
    `cmake`/`ctest` errors actionable; return real exit status.
  - [x] Update `Tools/README.md`, `Platform/STM32/STM32F4/STM32F446RE/Driver/README.md`,
    and other command references for the preset/CTest/wrapper behavior.
  - [x] Verify from a clean `build/host`: configure/build/CTest finds exactly
    8 tests and all pass twice; wrapper exits 0 and returns nonzero on a
    configured failing test; verify compile commands for unit tests,
    `test_common_assert_disabled`, fakes, and platform tests; check no
    glob/global flags/absolute paths; `python Tools/check_docs.py` passes.
- **Deliverables:** `Tests/Unit/CMakeLists.txt`,
  `Tests/Platform/CMakeLists.txt`, wrapper, local docs updates.
- **Evidence/verification:** `cmake --preset host`, `cmake --build --preset
  host`, `ctest --preset host --output-on-failure` output; wrapper output;
  compile-command isolation checks; `python Tools/check_docs.py`.
- **Exit criteria:** all existing host tests run via CTest from a clean build
  directory and pass; local wrapper delegates cleanly; docs match behavior.
- **Rollback:** revert test-CMake/wrapper/docs commits; keep P1 library build
  if independently valid.
- **Status:** Done — audit PASS; 8/8 CTest, wrapper, isolation, and local docs
  verified (`e44a538`, docs `94ca837`/`a6adec0`).

### Phase P3 — CI workflow, static checks, and durable decisions

- **Objective:** wire the host path into CI and record the stable build
  contract.
- **Entry criteria:** P2 exit criteria met; maintainer approves adding a CI
  workflow/trust boundary change.
- **Work breakdown:**
  - [x] With maintainer approval (repository Actions enabled and continuation
    instructed), add `.github/workflows/host-tests.yml` per section 5.8;
    verify runner tool prerequisites, YAML review, LF/2-space formatting,
    least-privilege permissions, pinned `actions/checkout` SHA, timeouts, and
    exact parity with local commands.
  - [x] Update `Documents/04-build-system.md` (including section 11.1 user and
    agent CI guide), `standards/cmake-conventions.md`, `AGENTS.md`,
    `Tools/README.md`, `README.md`, driver README, and stale references per
    section 5.9; keep official docs free of live status and plan links.
  - [x] Add D-035 to `Documents/07-decision-log.md` per section 5.9.
  - [x] Run local equivalents of every workflow command; record actual GitHub
    Actions execution pending push/PR (do not claim a CI run passed).
- **Deliverables:** approved CI workflow, updated docs/standards, D-035.
- **Evidence/verification:** workflow review, local reproduction of every
  workflow command, `python Tools/check_docs.py`, `git diff --check`;
  confirm no absolute paths or CI-only source switches.
- **Exit criteria:** CI configuration and durable documentation are reviewed
  and consistent with local behavior; CI execution status is recorded as
  pending external GitHub run if not yet pushed.
- **Rollback:** revert CI/docs/decision commits; no firmware source changes.
- **Status:** Done — audit PASS; workflow, guides, docs, D-035 verified
  (`039e8a7`, hardening `88f8232`, docs `94ca837`/`a6adec0`); GitHub Actions
  execution pending push/PR.

### Phase P4 — Verification, review, audit, cleanup, and merge

- **Objective:** prove the host CMake path and close the task cleanly.
- **Entry criteria:** P3 exit criteria met (or CI explicitly deferred by
  maintainer with recorded approval); implementation commits complete.
- **Work breakdown:**
  - [x] Run full verification per section 8: clean CMake host configure/build/
    CTest twice (remove `build/host` between runs), wrapper,
    `Tools/standards` tests, `Tools/build` tests, `Tools/logic_sr` tests,
    style and naming checkers, `Tools/check_docs.py`, `git diff --check`.
  - [x] Re-run clean two-run CubeIDE and Keil target builds in both maintained
    toolchains per BR-19/D-015; record zero-error/zero-warning results and
    artifact checksums; confirm firmware HEX checksums unchanged (expected
    `3A40` CubeIDE and `414E` Keil) since no firmware source behavior changes.
  - [x] Perform separate review-agent/solo self-review against rules,
    standards, target visibility, CI trust boundary, and tests; fix findings.
  - [x] Verify portable clean-checkout build at another path with spaces,
    restricted PATH excluding CubeIDE/Keil, no `.git`, and case-sensitive path
    safety; fixed discovered Git tree casing defect.
  - [x] Record audit PASS in this plan; update phase statuses/evidence;
    promote durable outcomes to official docs/decision log.
  - [ ] Delete only this task's plan directory in a separate cleanup commit on
    the task branch and reset the plans index; merge `--no-ff` into `master`
    with checksum trailers after verification; leave branch intact; create
    tags only with explicit maintainer authorization.
- **Deliverables:** verification/audit record, cleanup commit, merge commit.
- **Evidence/verification:** command logs, checksums, review findings/status,
  `git diff --check`, clean status report.
- **Exit criteria:** acceptance criteria pass, audit PASS, plan removed from
  branch before merge, branch untouched, no vendor files changed.
- **Rollback:** revert implementation commits before audit; after merge follow
  normal history policy (no history rewrite without maintainer authorization).
- **Status:** In progress — audit PASS; cleanup and merge pending.

## 7. Stage gates

```text
Research (P0) -> Planning (P0 plan) -> Implement (P1-P3) -> Review -> Audit -> Cleanup -> Merge
```

- No phase is marked Done without evidence and its exit criteria.
- P3 cannot start without maintainer approval for the CI workflow change.
- The plan is updated only at phase boundaries; all findings are resolved or
  explicitly deferred with owner and milestone in this plan.

## 8. Deliverables, acceptance criteria, and evidence matrix

Deliverables:

- `Framework/CMakeLists.txt`, `Tests/Unit/CMakeLists.txt`,
  `Tests/Platform/CMakeLists.txt`, `CMakePresets.json`,
  `cmake/ef_warnings.cmake`.
- Updated top-level `CMakeLists.txt` and `Tools/run_host_tests.py` wrapper.
- `.github/workflows/host-tests.yml` (only after maintainer CI approval).
- Updated build/CMake/tool docs and D-035 decision entry.

Acceptance criteria (with verification reference):

1. **Clean host path.** From clean checkout and clean `build/host`:
   `cmake --preset host`, `cmake --build --preset host`, and
   `ctest --preset host --output-on-failure` succeed; CTest discovers and
   passes all 8 existing host tests (5 unit + 3 platform driver host tests).
2. **Target hygiene.** Explicit source lists, C11 with extensions off,
   target-scoped warnings, no global include/link/compile flags, no globbing,
   no absolute paths; verify by source review and compile commands.
3. **Project configuration.** `EF_PROJECT` required/validated; missing/invalid
   project or model headers fail clearly; selected model include dir and
   `EF_EXPECTED_PROJECT_ID` reach only framework/test consumers, never
   platform driver host tests or future platform/BSP targets; malformed or
   mismatched ID fails visibly.
4. **Include isolation.** Framework targets/tests cannot see `Platform/`
   include directories; platform driver tests do not see
   `Projects/HOST_TEST/Src` or `EF_EXPECTED_PROJECT_ID`; compile-command
   inspection proves both.
5. **Single local command.** `python Tools/run_host_tests.py` delegates to the
   preset/CTest path, returns real pass/fail status, and shares commands with
   CI (BR-13).
6. **CI gate.** If approved, workflow runs existing static checks and host
   CMake/CTest on push/PR with no CI-only source/behavior changes; local
   commands pass; remote GitHub execution is verified on first push/PR or
   recorded as pending/not run in local-only mode; never claim a CI pass
   without an actual GitHub run.
7. **Documentation.** `Documents/04-build-system.md`,
   `standards/cmake-conventions.md`, `Tools/README.md`, driver README, and
   `Documents/07-decision-log.md` (D-035) updated; `Tools/check_docs.py`
   passes; no official-to-plan links/live status.
8. **Regression/checksums.** All existing repository tests/checks pass;
   CubeIDE and Keil maintained builds remain clean in both toolchains with
   unchanged firmware HEX checksums (`3A40`/`414E` expected); no vendor files
   touched; commit checksum trailers recorded per D-015/BR-18.

What must not happen:

- Implementing production STM32 CMake platform/BSP/app targets or ARMClang
  cross parity early (M4-C).
- Changing Framework/Platform/Projects function behavior to make host tests
  build; hardware/build source changes are out of scope.
- Adding CI-only flags/defines/source switches, hiding warnings, using globs,
  global CMake flags, absolute paths, or hardcoded local tool paths in repo
  files.
- Enabling D-033 extra host warnings without explicitly handling the
  pre-existing `test_dev_button.c` shadow warning; do not weaken `-Werror`.
- Committing build output (`build/`, binaries, logs), vendor changes, or a
  task plan into `master`; deleting another task's plan or branch; creating
  tags without explicit authorization.

### 8.1 Concrete verification matrix

| Check | Command / method | Expected evidence |
| --- | --- | --- |
| Clean configure | `rm -rf build/host && cmake --preset host` | Exit 0; compiler GCC/Clang detected; targets generated |
| Clean build | `cmake --build --preset host` | Exit 0; zero warnings/errors |
| CTest suite | `ctest --preset host --output-on-failure` | 8/8 tests pass; names/commands visible |
| Repeat clean build | Remove `build/host`; repeat configure/build/test | Same 8 pass; deterministic |
| Wrapper | `python Tools/run_host_tests.py` | Runs same commands; exit 0; nonzero propagation verified separately |
| Missing EF_PROJECT | `cmake -S . -B build/neg-no-project -G Ninja -DEF_BUILD_TESTS=ON` | Fatal error names EF_PROJECT requirement |
| Invalid EF_PROJECT | `-DEF_PROJECT=../HOST_TEST` or invalid characters | Fatal validation error |
| Missing project/model files | `-DEF_PROJECT=NO_SUCH_PROJECT`; temp copy missing model header | Fatal missing directory/header error |
| Malformed/missing ID | Temp copy with missing/duplicate/malformed `MODEL_PROJECT_ID` | Fatal parse error before targets |
| Mismatch ID | Temp copy/header with wrong ID or compile override | Compile `#error` from `model_defines_base.h` |
| Tests disabled | `cmake -S . -B build/neg-no-tests -G Ninja -DEF_PROJECT=HOST_TEST -DEF_BUILD_TESTS=OFF` | Configure/build framework library only; no test targets |
| Framework isolation | Parse `build/host/compile_commands.json` | `framework_core`: Framework/Inc + Projects/HOST_TEST/Src + EF define; no Platform/ |
| Unit/test visibility | Parse compile commands | Unit tests get config through framework_core; `test_common_assert_disabled` has `FW_ASSERT_ENABLED=0`; `test_fakes` no project config |
| Platform test isolation | Parse compile commands | Driver test commands have `Driver/Inc` and `-Wno-int-to-pointer-cast`; no project include/EF define/Framework/Platform target link |
| Static/tool suites | `python -m unittest discover -s Tools/standards -p "test_*.py"`; `python -m unittest discover -s Tools/build -p "test_*.py"`; `python Tools/logic_sr/test_logic_sr.py` | 83 OK; 51 OK; 19 OK (record actual counts after changes) |
| Style/naming/docs | `python Tools/standards/check_c_style.py`; `check_c_naming.py`; `python Tools/check_docs.py`; `git diff --check` | 0 violations; docs 0 broken/plan-policy; clean |
| CubeIDE/Keil baseline+final | `python Tools/build/build_project.py --product NUCLEO_F446RE --runs 2 --require-clean` | 0 errors/0 warnings; `CHECKSUM MATCH (content)`; HEX `3A40`/`414E`; commit trailers |
| Tool independence | Inspect repo/docs/workflow for CubeIDE/Keil/absolute tool paths; verify `command -v cmake ctest ninja` resolves standalone installs | No repo dependency on STM32CubeIDE/Keil for host tests; standalone tools documented |
| Offline/local mode | Run static checks + presets/CTest with no remote push; inspect repo tools for network calls | Local checks/host tests pass; no network dependency in build/tests; CI recorded as pending/not run |
| Portable clean checkout | `git archive HEAD` extracted under a path with spaces, no `.git`, PATH filtered to standalone tools only (no CubeIDE/Keil): static checks, presets/CTest, wrapper from another cwd | 0 violations; 8/8 CTest; wrapper exits 0; case-sensitive paths lowercase |
| Other-machine prerequisites | Verify `command -v cmake ctest ninja gcc` resolves standalone installs and docs list CMake/CTest, Ninja, host compiler, Python only | No CubeIDE/Keil/local-path dependency in repo, presets, wrapper, or CI |
| CI workflow | YAML review; local mirror of all commands; push/PR status on remote | Reviewed workflow + tool-version step; local pass; external GitHub CI verified or recorded pending honestly |

## 9. Risks, rollback, and dependencies

- **Standalone host toolchain risk (mitigated):** the host build must not
  depend on STM32CubeIDE or Keil. Standalone Scoop CMake/CTest 4.5.2, Ninja
  1.13.2, MSYS2 GCC 15.2.0, and Python 3.12 are installed and documented as
  prerequisites for any machine; CubeIDE-bundled tools are never required or
  referenced by repo/presets/CI. The wrapper reports a clear missing-tool
  error; remaining risk is documented machine setup on other hosts.
- **Preset compatibility:** use schema version 3 valid at CMake 3.22 and
  verified with available CMake 4.3.1; avoid workflow presets or newer
  features.
- **Platform test integration risk:** compiling driver sources directly in
  host-only test executables must not leak project config or create a
  premature platform target; target-scoped include dirs, explicit source
  lists, and compile-command review mitigate this. D-030/D-035 record the
  temporary host-test integration until M4-C.
- **Warning profile risk:** host base profile matches existing tests; enabling
  D-033 extra flags exposes `test_dev_button.c` shadow warning; keep base
  profile documented, do not hide warnings, and do not expand scope without
  maintainer approval.
- **Driver cast exception risk:** `-Wno-int-to-pointer-cast` is required for
  host driver tests on 64-bit; unrestricted application would mask real
  framework warnings, so keep it target-scoped and documented.
- **CI trust boundary and remote risk:** workflow addition was approved by
  the maintainer (Actions enabled and continuation instructed). Remote GitHub
  Actions needs network access and runner tool availability; `actions/checkout`
  is pinned to a full commit SHA. Local-only mode cannot execute GitHub
  Actions, so run identical commands locally and record remote CI as
  pending/not run. Never claim a GitHub run passed without inspecting an
  actual Actions result.
- **Repository SHA-256 state:** commit hashes/refs are SHA-256; tooling build
  verification already works, but commit trailers/checksum evidence must use
  actual clean-build outputs and never fabricated values.
- **Rollback:** revert CMake/preset/test/wrapper/docs/CI commits; build
  directory `build/` is ignored and disposable; no firmware source/runtime
  behavior changes; maintained CubeIDE/Keil builds remain usable throughout.
- **Dependencies:** `master` `7e54522`; existing checkers; host GCC/Python;
  CMake/Ninja; CI maintainer approval; M4-C/M4-B remain later milestones.

## 10. Plan maintenance and lifecycle

- Created before implementation on `feature/cmake-host-build`; plan commit is
  the first commit of the branch; research/blueprint expansion is a docs-only
  plan update.
- Status and audit are updated only at phase boundaries with evidence.
- Durable build rules/decisions are promoted to official docs and
  `Documents/07-decision-log.md` before cleanup.
- After audit PASS and maintainer merge/close approval, delete only this plan
  directory in a separate cleanup commit on the task branch; never delete
  another task's plan or branch; use `--no-ff` merge; tags only with explicit
  authorization.

## 11. Audit record

- Date: 2026-12-20 (research expanded 2026-12-30; implementation/audit 2026-12-30)
- Auditor: solo self-review by author plus separate review-agent pass (not an
  independent human review)
- Review type: separate review-agent review of `025a828..94ca837` plus follow-up
  fixes; all concrete findings resolved: plan/index status synchronized (this
  audit commit); CMake conventions sample updated to link
  `framework_model_config`; stale M4/CI/layout/teardown statements aligned in
  `Documents/02`, `04`, `05`, `06`, `09`, `README.md`, and `AGENTS.md`; CI
  `actions/checkout` pinned to full SHA `11d5960a326750d5838078e36cf38b85af677262`
  (`v4.4.0`) with `timeout-minutes: 10`; framework/platform CMake paths made
  current-source-relative for subproject safety. No blocking functional
  defects found.
- Rule/test evidence: standalone host tools verified on PATH (CMake/CTest
  4.5.2, Ninja 1.13.2, GCC 15.2.0, Python 3.12; no CubeIDE/Keil dependency).
  `cmake --preset host`, `cmake --build --preset host`, and `ctest --preset
  host --output-on-failure` pass 8/8 from a clean `build/host` twice; wrapper
  passes and reports missing tools by name (exit 1) and propagates a failing
  CTest (exit 8 in a temporary copy). Compile-command inspection confirms:
  `framework_core` gets `Framework/Inc` + `Projects/HOST_TEST/Src` +
  `EF_EXPECTED_PROJECT_ID=0x484F5354U` and no `Platform/`; `test_fakes` gets no
  project config; unit tests inherit config and only
  `test_common_assert_disabled` gets private `FW_ASSERT_ENABLED=0`; platform
  driver tests get only `Driver/Inc` and target-scoped
  `-Wno-int-to-pointer-cast`, with no project config or framework link.
  Validation failures verified for missing/invalid `EF_PROJECT`, missing
  project/model headers, missing/duplicate/malformed `MODEL_PROJECT_ID`,
  mismatch `#error`, and `EF_BUILD_TESTS=OFF` framework-only build. Portability
  verified from a clean `git archive HEAD` at a path with spaces, no `.git`,
  PATH filtered to standalone tools only: static checks 71/0 and 71/0, docs 0
  broken, host build/CTest 8/8, wrapper from another cwd 8/8. This uncovered
  and fixed a case-sensitive checkout defect: Git tree entries for
  `03_isr.c`, `04_spi.c`, `05_i2c.c`, `08_usart.c` were uppercase; commit
  `25d6143` normalizes them (R100, content unchanged) so Linux checkouts pass
  CST-03 and NAM-01. Review-agent also verified trailing-comment/tab/CRLF
  model-header parsing and `EF_PROJECT=NUCLEO_F446RE` framework build.
- Repository verification evidence: `Tools/standards` 83 tests OK;
  `Tools/build` 51 tests OK; `Tools/logic_sr` 19 tests OK; host CTest 8/8;
  `check_c_style.py` 71/0; `check_c_naming.py` 71/0; `check_docs.py` 62
  Markdown/287 links, 0 broken/0 plan-policy; `git diff --check` clean.
  Baseline before edits and final after commits: CubeIDE 0 errors/0 warnings
  `3A40.hex`/`9110.elf` and Keil 0 errors/0 warnings `414E.hex`/`ECF0.axf`,
  both `CHECKSUM MATCH (content)` on two clean runs; HEX unchanged from
  baseline. CI workflow added with static-check + host-test jobs, least
  privilege (`contents: read`), pinned checkout SHA, and tool-version step;
  local mirror of all commands passes; actual GitHub Actions execution is
  pending push/PR and is recorded as not yet run. User and agent CI guidance
  added in `Documents/04-build-system.md` section 11.1, `AGENTS.md`,
  `Tools/README.md`, and `README.md`; D-035 records durable decisions.
- Commit/tag state: plan commits `294c3b7`/`9e563f2`/`8dbe7f7`/`025a828`;
  path-casing fix `25d6143`; implementation `532dc8e`/`e44a538`/`039e8a7`;
  docs `94ca837`; review fixes `88f8232`/`a6adec0`; audit update and
  cleanup/merge pending; no tags created; branch left intact.
- Result: **PASS** — M4-A host build, tests, presets, wrapper, CI workflow,
  portability checks, and user/agent documentation verified; cleanup and
  merge follow.
