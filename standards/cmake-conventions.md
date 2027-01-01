# CMake Conventions

- **Minimum version:** 3.22
- **Language:** C11, extensions off
- **Mandatory rules:** [../rules/build-rules.md](../rules/build-rules.md)
- **Strategy:** [../Documents/04-build-system.md](../Documents/04-build-system.md)

## 1. Target model

CMake targets mirror the architecture. One target per layer boundary:

| Target                | Type       | Depends on                                      |
| --------------------- | ---------- | ----------------------------------------------- |
| `framework_headers`   | INTERFACE  | — (exposes `Framework/Inc` public headers)       |
| `framework_model_config` | INTERFACE | — (selected `Projects/<PROJECT>/Src` include and `EF_EXPECTED_PROJECT_ID`) |
| `framework_core`      | STATIC     | `framework_headers`, `framework_model_config`   |
| `platform_stm32f4`    | STATIC     | `framework_headers`                             |
| `bsp_nucleo_f446re`   | STATIC     | `platform_stm32f4`, `framework_headers`         |
| `app_nucleo_f446re`   | EXECUTABLE | `framework_core`, `platform_stm32f4`, `bsp_nucleo_f446re` |
| `test_fakes`          | STATIC     | `framework_headers` (host only)                 |
| `test_<unit>`         | EXECUTABLE | `framework_core`, `framework_headers`, `test_fakes` (host only) |

Rules:

- Framework public headers live in `framework_headers`; framework
  implementations live in `framework_core`.
- `framework_model_config` carries the selected project model include
  directory and `EF_EXPECTED_PROJECT_ID`; only framework/test targets consume
  it. It is never linked to `framework_headers`, platform targets, BSP
  targets, or platform driver host tests.
- Platform targets link `framework_headers`, not the `framework_core`
  implementation. They never link a BSP or a project.
- BSP targets link the platform and headers; they never link a device or
  application.
- Only the project executable links the framework implementation, platform, and
  BSP together as the composition root.
- Tests link `framework_core`, headers, and fakes; they do not link platform
  targets. Host platform driver tests compile their required driver sources
  directly in host-only test executables until the M4-C platform target exists;
  they receive no project model configuration.

Implementation is staged:

- **M4:** `framework_headers`, host `framework_core`, `test_fakes`, and test
  executables.
- **M4-C (later):** `platform_stm32f4`, `bsp_nucleo_f446re`, and
  `app_nucleo_f446re` for the STM32 CMake build.
- M4 does not require CubeIDE/Keil/CMake parity. CMake remains the build-system
  model; IDE projects may be frontends or transitional environments.

## 2. File layout

```text
CMakeLists.txt                          # top level: project, options, subdirectories
Framework/CMakeLists.txt                # framework_headers + framework_core
Platform/STM32/STM32F4/STM32F446RE/CMakeLists.txt  # platform_stm32f4 (M4-C)
BSP/NUCLEO_F446RE/CMakeLists.txt        # bsp_nucleo_f446re (M4-C)
Projects/NUCLEO_F446RE/CMake/CMakeLists.txt  # app_nucleo_f446re (M4-C)
Tests/Unit/CMakeLists.txt               # host unit tests + test_fakes
Tests/Contract/CMakeLists.txt           # shared port conformance tests
Tests/Platform/CMakeLists.txt           # host-only driver tests until M4-C
cmake/ef_warnings.cmake                 # target-scoped warning helper
cmake/toolchains/*.cmake                # toolchain definitions only
CMakePresets.json                       # host presets in M4; cross presets later
```

Targets are added to the top-level build only when their source exists. The
M4 host build provides `framework_headers`, `framework_core`,
`framework_model_config`, `test_fakes`, and host test executables; platform,
BSP, and application targets are added in M4-C.

## 3. Project definition

Top level:

```cmake
cmake_minimum_required(VERSION 3.22)

project(EmbeddedFramework
        VERSION 0.1.0
        DESCRIPTION "Portable embedded firmware framework"
        LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(EF_BUILD_TESTS "Build host unit tests" OFF)
```

Rules:

- `LANGUAGES C` only. Assembly, when needed, is added by the platform target
  with `enable_language(ASM)`.
- C++ is not part of the framework.
- Do not put CPU flags or linker scripts at top level.

## 4. Sources and includes

```cmake
add_library(framework_headers INTERFACE)
target_include_directories(framework_headers
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/Inc)

add_library(framework_core STATIC
    Src/common/common_status.c
    Src/dev/dev_led.c
    # Explicit list; no globbing.
)
target_link_libraries(framework_core
    PUBLIC
        framework_headers
        framework_model_config)
```

Rules:

- **No `file(GLOB ...)`** for production sources. A new file must be added
  explicitly, so the build cannot silently miss it.
- `framework_headers` owns the public include path; `framework_core` links it
  publicly.
- Platform driver headers are PRIVATE to the platform target.
- Platform HAL public headers (ops table declarations) may be PUBLIC so BSP and
  the composition root can bind them.
- Platform targets link `framework_headers`, never `framework_core`.
- BSP include directory is PUBLIC to the BSP target.
- Never expose `Platform/` include directories to framework targets.
- No relative include paths with `../` in source; the target contract provides
  include directories.

## 5. Compile options and warnings

Use target-scoped options; the helper lives in `cmake/ef_warnings.cmake`:

```cmake
function(ef_enable_warnings target)
    target_compile_options(${target} PRIVATE
        $<$<C_COMPILER_ID:GNU,Clang>:-Wall>
        $<$<C_COMPILER_ID:GNU,Clang>:-Wextra>
        $<$<C_COMPILER_ID:GNU,Clang>:-Wpedantic>
        $<$<C_COMPILER_ID:GNU,Clang>:-Werror>)
    target_compile_options(${target} PRIVATE
        $<$<C_COMPILER_ID:ARMClang>:-Wall>
        $<$<C_COMPILER_ID:ARMClang>:-Wextra>)
endfunction()
```

The M4 host profile matches the existing host test runner: C11 with
`-Wall -Wextra -Wpedantic -Werror` under GCC/Clang. The D-033 target-only extra
warning set is not enabled in the host build by default.

Rules:

- Apply `ef_enable_warnings()` to framework, platform, BSP, and project
  targets. Third-party vendor files may keep a documented exception until
  adapted; project-owned drivers use the same warning profile as framework code.
- Do not globally set `CMAKE_C_FLAGS`, per-configuration flag variables, or
  similar.
- Target-specific CPU, FPU, and ABI flags belong to the platform target:

```cmake
target_compile_options(platform_stm32f4 PUBLIC
    -mcpu=cortex-m4
    -mthumb
    -mfpu=fpv4-sp-d16
    -mfloat-abi=hard)
```

- `PUBLIC` is used when the executable must compile with the same CPU/ABI flags;
  `PRIVATE` when the flag only affects the library's own sources.

## 6. Link options and linker scripts

- Linker scripts, startup files, and `-T` options belong to the project
  executable or the platform target, never to the toolchain file.
- Use `target_link_options()` and `target_link_libraries()`, not global linker
  flags.
- The map file is a build artifact and is not committed.
- The executable target declares its memory layout and startup code explicitly.

## 7. Toolchains

- M4 host tests use the host compiler. Cross toolchains apply from M4-C, when
  the STM32 CMake target is implemented.
- Toolchain files live in `cmake/toolchains/`.
- Select one at configure time with `CMAKE_TOOLCHAIN_FILE`; never set the
  toolchain inside `CMakeLists.txt`.
- The toolchain file selects compilers and system name. It does not know the
  board, CPU, linker script, or project.
- `arm-none-eabi-gcc.cmake` is the required CMake toolchain.
- `armclang.cmake` is experimental until the CMake STM32 transition (M4-C)
  proves parity.
- `CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY` is required for bare-metal
  compiler checks because there is no default linker script.

## 8. Presets and build directories

`CMakePresets.json` defines at least:

| Preset | Purpose                                   | Stage       |
| ------ | ----------------------------------------- | ----------- |
| `host` | Host tests, `EF_BUILD_TESTS=ON`, `EF_PROJECT=HOST_TEST`, Ninja | M4 |
| `f446` | NUCLEO-F446RE cross build                 | M4-C later  |

There is one build configuration per target; releases are traced by tag rather
than a separate build configuration. M4 requires only the host preset. The
cross preset is added when the CMake STM32 target is completed; CubeIDE remains
the STM32 build environment until then.

The host preset uses schema version 3 (compatible with CMake 3.22+), binary
directory `build/host`, and `CMAKE_EXPORT_COMPILE_COMMANDS=ON`. Canonical local
and CI commands are:

```sh
cmake --preset host
cmake --build --preset host
ctest --preset host --output-on-failure
```

- Build directories follow `build/<preset>/` and are ignored by Git.
- Presets do not contain absolute machine paths.
- CI uses the same presets as local development (BR-13).

## 9. Tests

```cmake
if(EF_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    add_subdirectory(Tests/Unit)
    add_subdirectory(Tests/Contract)
    add_subdirectory(Tests/Platform)
endif()
```

Rules:

- Unit tests are host-only. A cross build never compiles them.
- One executable per test unit (`test_dev_led`, `test_common`, ...).
- Register each with `add_test(NAME <name> COMMAND <target>)`.
- Unit tests link `framework_core`, `framework_headers`, and `test_fakes`; no
  platform target.
- `Tests/Contract/CMakeLists.txt` builds host-only shared port conformance
  tests from `Tests/Contract/<port>/`; they link `framework_headers` and only
  the host-runnable backend sources they exercise, with no project model
  configuration.
- `Tests/Platform/CMakeLists.txt` builds host-only STM32F446RE driver test
  executables with explicit driver sources and a private `Driver/Inc` include
  directory; they receive no project model configuration and no production
  platform target dependency. Their required `-Wno-int-to-pointer-cast`
  exception is target-scoped and documented.
- Test executables use the host compiler, not the cross compiler.
- No test source is added to production targets.

The four architecture test tiers are Unit (`Tests/Unit/`), Contract
(`Tests/Contract/`), Platform (`Tests/Platform/`), and Integration
(`Tests/Integration/<BOARD>/`); see
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md#quality-gates)
and PR-09 in [../rules/production-rules.md](../rules/production-rules.md).
Contract test executables are added to CMake when real shared conformance
tests land; a backend is claimed supported only after its contract suite
passes.

## 10. ESP-IDF exception

ESP32-S3 is not built by this CMake project. The framework sources are consumed
by an ESP-IDF component under
`Projects/ESP32S3_BOARD/ESP-IDF/`. The top-level CMake file must not attempt to
configure or wrap ESP-IDF.

## 11. Project model configuration

- The top-level `EF_PROJECT` cache string is required and selects one
  directory under `Projects/`; configure resolves `Projects/<PROJECT>/Src/`
  and fails when `EF_PROJECT` is empty, contains invalid characters, or lacks
  `Src/model_defines.h` or `Src/model_features.h`.
- Expose the selected `Projects/<PROJECT>/Src/` directory and the matching
  compile definition through the `framework_model_config` INTERFACE target;
  never use global `include_directories()`. Only `framework_core` and test
  consumers linked through it receive the configuration; `framework_headers`,
  platform, BSP, and platform driver host test targets never receive it.
- Extract `MODEL_PROJECT_ID` from the selected `model_defines.h` (exactly one
  `#define` match; reject missing/malformed/duplicate values) and supply
  `EF_EXPECTED_PROJECT_ID` as the target compile definition matching the
  project header's `MODEL_PROJECT_ID`.
- Presets pass `EF_PROJECT=NUCLEO_F446RE` for the STM32F446RE cross build and
  `EF_PROJECT=HOST_TEST` for host tests; each build directory holds one
  selected project configuration.

## 12. Build platform configuration and capability validation

This section is a documentation requirement; CMake/IDE implementation belongs
to M4-C and follow-up build-configuration tasks. Current `EF_PROJECT` and
model-header handling (section 11) is unchanged.

Build platform configuration uses these explicit dimensions:

| Dimension           | Meaning                                                                 |
| ------------------- | ----------------------------------------------------------------------- |
| `PRODUCT`           | Product under `Projects/<PRODUCT>/` (model configuration, composition root, artifacts) |
| `TARGET_MCU`        | MCU family/device, for example `STM32F446RE`                            |
| `TARGET_BOARD`      | Board/BSP identity, for example `NUCLEO_F446RE`                         |
| `EXECUTION_ENV`     | Execution environment/OS backend, for example `BareMetal`, `FreeRTOS`, `TizenRT` |
| `TOOLCHAIN`         | Toolchain selection, for example `arm-none-eabi-gcc`, `armclang`, host  |
| `FRAMEWORK_MODULES` | Explicit framework module set compiled into the target                  |

Rules (D-043, PR-07,
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md)
sections 2.4 and 4.4,
[../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
section 4):

- Configuration MUST select the concrete Hardware HAL backend, OS backend, and
  framework modules explicitly through these named dimensions, not through
  incidental compiler macros or environment `#ifdef`s (BR-05, CR-20).
- Configure/build MUST validate supported combinations and the product's
  required capability set early, failing with a clear diagnostic at
  configure/build time instead of producing a runtime surprise. For example, a
  TizenRT target must match an approved board/port; ESP32-S3 TizenRT is
  rejected unless explicitly validated.
- Validation MUST consume the single build-visible capability header/mask that
  also derives the runtime `OS_Capabilities_t` descriptor (D-040); no
  hand-maintained duplicate build-time capability list is allowed.
- Each maintained product/target MUST document its dimension values and
  required capability set.
- Product model configuration remains the D-016/AR-17 contract. Platform, HAL
  backend, BSP, and MCU driver targets MUST NOT include project model headers
  or receive the project configuration include path.
- Framework logic MUST NOT use `#ifdef` on MCU, RTOS, or execution environment.

## 13. Anti-patterns

| Anti-pattern                                     | Why                                                         |
| ------------------------------------------------ | ----------------------------------------------------------- |
| `file(GLOB ...)` for sources                     | New files silently missed; build not reproducible            |
| `include_directories()` / `link_directories()`   | Global scope leaks across layer boundaries                  |
| `set(CMAKE_C_FLAGS "...")`                       | Applies to every target and both toolchains unexpectedly    |
| Hardcoded absolute drive paths                   | Breaks other machines and CI                                |
| Platform include dirs on `framework_core`        | Defeats architecture enforcement                            |
| Adding platform sources directly to the app      | Bypasses the platform target and its dependency contract    |
| Linking `platform_stm32f4` to `framework_core`   | Inverts the boundary; platform needs headers, not implementations |
| Putting linker scripts in the toolchain file     | Toolchain is reusable; board layout is project-specific     |
| Building tests in a cross build                  | Cannot execute; wrong compiler and runtime                  |
| Duplicating source lists in IDE and CMake        | Drift; one copy is always stale                             |
| Global project-config include path               | Leaks project configuration to platform/BSP targets         |
| Multiple `Projects/<PRODUCT>/Src` directories on one include path | Ambiguous selection; wrong model config may compile |
| Incidental compiler macros or `#ifdef STM32`/`#ifdef FREERTOS` selecting framework behavior | Framework must stay environment-independent; configuration is explicit (BR-05, D-043) |
| Hand-maintained duplicate build-time capability list | Drifts from the runtime descriptor; consume the single build-visible capability source (D-040, D-043) |

## 14. Review checklist

- [ ] New files are in the correct layer target.
- [ ] Target include visibility matches the dependency matrix.
- [ ] No global include/link/flag settings.
- [ ] No globbed sources.
- [ ] C11 with extensions off.
- [ ] Warnings applied; third-party exceptions documented.
- [ ] Platform settings are target-scoped.
- [ ] Tests are host-only and registered with CTest.
- [ ] Build works from a clean directory with a preset.
- [ ] IDE projects list the same shared source files.
- [ ] One `EF_PROJECT` config directory is scoped to model-config consumers;
      platform/BSP do not receive it; `EF_EXPECTED_PROJECT_ID` matches.
- [ ] Build platform configuration dimensions and required capability set are
      explicit and validated early against the single build-visible capability
      source (section 12).
- [ ] Contract tests gate backend-support claims (PR-09).
