# 05 — Repository Layout

- **Status:** Accepted baseline
- **Scope:** Directory structure, file placement, naming
- **Related:** [Architecture/01-system-architecture.md](Architecture/01-system-architecture.md),
  [Architecture/03-os-abstraction.md](Architecture/03-os-abstraction.md),
  [04-build-system.md](04-build-system.md),
  [../rules/build-rules.md](../rules/build-rules.md)

## 1. Full tree

```text
EmbeddedFramework/
├── README.md
├── AGENTS.md                      # Instructions for AI coding agents
├── CMakeLists.txt                 # Top-level CMake build entry point
├── CMakePresets.json              # Host CMake preset (M4; cross presets later)
├── .github/
│   └── workflows/
│       └── host-tests.yml         # Static checks + host CTest workflow
├── pyproject.toml                 # Python tooling project metadata
├── uv.lock                        # Python tooling lockfile
├── .clang-format
├── .editorconfig
├── .gitattributes
├── .gitignore
│
├── Framework/                     # Portable; must not include Platform/, CMSIS, vendor SDK
│   ├── CMakeLists.txt             # framework_headers + framework_core targets
│   ├── Inc/
│   │   ├── app/                   # App_* public API
│   │   ├── common/                # FW_* types, status, compiler helpers, model config base
│   │   ├── dev/                   # Dev_* device APIs
│   │   ├── hal/                   # HAL interface contracts (headers only)
│   │   ├── mng/                   # Mng_* manager APIs
│   │   └── os/                    # OS Interface contracts (OS_*)
│   └── Src/
│       ├── app/                   # Application implementation
│       ├── common/                # Common implementation
│       ├── dev/                   # Device implementation
│       └── mng/                   # Manager implementation
│
├── Platform/                      # Platform-specific implementation
│   ├── THIRD_PARTY.md             # Vendor/CMSIS/startup/linker/runtime provenance
│   ├── Common/
│   │   └── Runtime/
│   │       ├── GCC/Newlib/        # GCC syscalls + sysmem
│   │       └── ARMClang/Retarget/ # ARMClang retarget (populated per decision)
│   ├── CMSIS/
│   │   ├── Core/Include/          # ARM CMSIS Core
│   │   └── Device/ST/STM32F4xx/
│   │       ├── Include/           # ST device/system headers
│   │       └── Source/            # Optional ST system source
│   ├── STM32/
│   │   ├── STM32F4/
│   │   │   ├── Common/            # Only proven-shared F4 code
│   │   │   └── STM32F446RE/       # One directory per MCU
│   │   │       ├── Driver/{Inc,Src}/  # Driver + device header
│   │   │       ├── HAL/           # Framework HAL backend, not vendor ST HAL
│   │   │       ├── Startup/{GCC,ARMClang}/  # Startup + vector table per compiler
│   │   │       ├── System/        # Clock/system init
│   │   │       └── Linker/{GCC,ARMClang}/   # .ld / .sct per toolchain
│   │   └── STM32G4/
│   │       └── Common/            # Shared G4 support; MCU dirs added later
│   ├── ESP32/
│   │   └── ESP32S3/
│   │       ├── HAL/               # HAL backends implemented with ESP-IDF
│   │       └── System/            # ESP-IDF-specific system glue
│   ├── OS/                        # OS backend adapters
│   │   ├── BareMetal/{Inc,Src}/   # Generic bare-metal adapter + injected contracts
│   │   └── <ENV>/{Inc,Src}/       # FreeRTOS, TizenRT, other approved backends (future)
│   └── Integrations/<SDK>/        # Isolated hardware + vendor SDK glue (planned)
│
├── BSP/                           # Board wiring and board-level initialization
│   ├── NUCLEO_F446RE/
│   ├── STM32G4_BOARD/             # Placeholder for the future board
│   └── ESP32S3_BOARD/             # Placeholder for the future board
│
├── Projects/                      # Entry point + build configuration per product
│   ├── NUCLEO_F446RE/
│   │   ├── Src/                   # Product source and configuration
│   │   │   ├── main.c             # Composition root
│   │   │   ├── model_defines.h    # Project model values (validated)
│   │   │   └── model_features.h   # Project feature flags (validated)
│   │   ├── Examples/              # Hardware examples
│   │   ├── CubeIDE/               # Transitional CubeIDE project files
│   │   ├── Keil/                  # Target Keil project files
│   │   └── CMake/                 # CMake project target (executable, linker script)
│   ├── HOST_TEST/
│   │   └── Src/
│   │       ├── main.c             # Host-test entry placeholder
│   │       ├── model_defines.h    # Host test model values
│   │       └── model_features.h   # Host test feature flags
│   └── ESP32S3_BOARD/
│       └── ESP-IDF/               # ESP-IDF project configuration
│
├── Tests/
│   ├── Unit/                      # Portable host tests + fake HAL implementations
│   │   └── CMakeLists.txt         # test_fakes + unit test executables
│   ├── Contract/                  # Shared port conformance suites (Tests/Contract/<port>/)
│   ├── Platform/                  # Host-compiled platform driver tests
│   │   └── CMakeLists.txt         # host-only STM32F446RE driver tests
│   └── Integration/               # Target/hardware test programs
│
├── Tools/                         # Host-side scripts (dependency checks, CI helpers)
│
├── Documents/                     # Architecture and engineering docs (this directory)
├── rules/                         # Mandatory project rules
├── standards/                     # Coding, HAL, error, CMake, Git standards
│
├── plans/                         # Plan template + dated task plans
│
└── cmake/
    ├── ef_warnings.cmake          # Target-scoped warning helper
    └── toolchains/
        ├── arm-none-eabi-gcc.cmake
        └── armclang.cmake         # Experimental placeholder
```

This is the **target layout**, not a snapshot of the bootstrap commit. The M4
host CMake files and test CMake files exist now; later platform/BSP/project
CMake targets and some BSP sources appear here before they exist. Planned OS
Interface, OS backend, integration, and contract-test directories are created
when implementation adds real content, not as empty placeholders. Directories
created during bootstrap contain `.gitkeep` so they survive in Git; remove a
`.gitkeep` when the directory has real files and the placeholder is no longer
needed.

## 2. Directory responsibilities

### 2.1 `Framework/`

The only portable code in the repository. Nothing here may include:

- `Platform/` headers, CMSIS, STM32 or ESP-IDF headers.
- IDE-generated headers.
- BSP headers (except the composition root, which is not here).

`Framework/Inc/hal/` is headers-only by design: the HAL contract and inline
dispatch helpers. There is no `Framework/Src/hal/`; platform backends provide
the implementations. This keeps the interface free of hidden state.

Public headers live under `Framework/Inc/<layer>/`. Private headers live beside
their `.c` file under `Framework/Src/<layer>/` and are never included by other
modules.

### 2.2 `Platform/`

One directory per MCU family. Everything that knows register names, vendor
headers, or vendor SDK calls belongs here.

The platform has three levels:

- `Platform/Common/` — portable runtime/support proven across targets;
- `Platform/CMSIS/` — CMSIS Core and ST device support, split by owner;
- `Platform/<VENDOR>/<FAMILY>/<MCU>/` — actual MCU implementation.

A family directory has:

- `Common/` — only code proven compatible across that family.
- `<MCU>/` — one directory per exact MCU. The first is `STM32F446RE`.

An MCU directory owns:

- `Driver/{Inc,Src}/` — register-level drivers and the device header.
- `HAL/` — framework HAL backend implementations plus platform headers used for
  binding.
- `Startup/{GCC,ARMClang}/` — startup and vector table for this MCU, by
  compiler.
- `System/` — clock/system initialization for this MCU.
- `Linker/{GCC,ARMClang}/` — memory layout for this MCU (`.ld` for GCC, `.sct`
  for ARMClang/Keil).

`HAL/` is framework-owned adaptation code that implements the contracts in
`Framework/Inc/hal/` using the MCU driver. It is **not** a copy of the vendor ST
STM32 HAL. If vendor ST HAL is ever introduced, it is third-party code recorded
in `Platform/THIRD_PARTY.md` and kept in its own directory; it does not replace
the framework backend.

OS Interface public headers live flat under `Framework/Inc/os/` as
`os_<module>.h` with the `OS_*` prefix, and OS backend adapters live under
`Platform/OS/<Environment>/{Inc,Src}/` (bare-metal, FreeRTOS, TizenRT, other
approved environments); see
[Architecture/03-os-abstraction.md](Architecture/03-os-abstraction.md) and
D-040. OS adapters are distinct from MCU platform code and are never part of
`Framework/` (D-037); isolated SDK-coupled hardware/OS glue lives under
`Platform/Integrations/<SDK>/` when approved. No OS Interface, OS backend, or
integration directory is created before implementation adds real content.

`Platform/CMSIS/Core/Include/` holds ARM CMSIS Core. `Platform/CMSIS/Device/ST/`
holds ST device/system support, with include and source files separated. The two
are separate because their owner, version, and license differ. The current
F446RE baseline uses its own device header under `Driver/Inc/`; no CMSIS Core
or ST CMSIS Device file is imported.

`Platform/Common/Runtime/GCC/Newlib/` holds GCC/Newlib `syscalls.c` and
`sysmem.c`. `Platform/Common/Runtime/ARMClang/Retarget/` is reserved for a
portable ARMClang retarget if P4 proves one; otherwise the retarget stays in the
Keil project. Runtime is shared only while its heap and retarget behavior is
proven compatible; a per-MCU override is allowed. Keil runtime is a separate
decision and must not reuse the newlib files automatically. GCC/Newlib never
implies ARMClang/Keil compatibility.

Every imported vendor, CMSIS, startup, linker, or runtime file is recorded in
`Platform/THIRD_PARTY.md` in the same change, with source, version, and
modifications.

Do not share a startup, linker, device header, or system file between two MCUs
by accident. Promote code to `Common/` only when compatibility is proven, not
merely because the MCUs share a CPU core or product family (AR-15). Adding a
new MCU adds a sibling directory; it does not edit the first MCU.

### 2.3 `BSP/`

Board-specific pin maps, resource assignments, and board initialization. A BSP
directory should contain:

- `bsp_<board>.h` — board constants (`BSP_` prefix) and board init API.
- `bsp_<board>.c` — board initialization using the platform backend/HAL.

The BSP may know the MCU and board. It must not contain application logic,
protocol parsers, or product state machines. A second board using the same MCU
gets a new BSP directory.

### 2.4 `Projects/`

A project is a product build: entry point, composition, and build files. Its
`Src/` directory owns product source and configuration:

- `Src/main.c` — composition root.
- `Src/model_defines.h` and `Src/model_features.h` — complete compile-time
  model configuration validated by `Framework/Inc/common/model_*_base.h`
  (D-016).
- Other product-specific `.c`, `.h`, and configuration files in `Src/`.
- `CubeIDE/`, `Keil/`, `CMake/`, or `ESP-IDF/` build projects as siblings of
  `Src/`, not parents of source files.
- A linker script that is specific to the product (if not owned by the
  platform).
- `Examples/` — optional hardware examples, kept outside `Src/`.

It must not contain:

- A second copy of framework, device, or platform source.
- Reusable drivers (those belong in `Framework/Src/dev/` or `Platform/`).
- More than thin wiring logic in `main.c`.

`CubeIDE/` is the transitional STM32 environment and must stay buildable while
it is listed as maintained. `Keil/` is the target STM32 IDE (D-013). CMake
remains the long-term build system; M4 adds the host-test path while STM32 stays
on CubeIDE, with no three-way parity requirement.

### 2.5 `Tests/`

- `Tests/Unit/` — host-compiled tests. Include fake HAL ops tables and the test
  framework. No target headers.
- `Tests/Contract/` — shared port conformance suites for HAL and OS backends
  under `Tests/Contract/<port>/`. A backend is marked supported only after
  passing its contract suite; executable tests arrive with implementation
  tasks (the OS Time suite is `Tests/Contract/os_time/`).
- `Tests/Integration/` — tests that require the board (drivers, timing,
  electrical behavior), under `Tests/Integration/<BOARD>/` as flat
  `<test>.c` files that define `main()`. Any other `.c` file in that directory
  without `main()` is a helper compiled with the active test.
- `Tests/Platform/` — host-compiled tests for platform code (MCU drivers and
  platform HAL helpers). They may include platform headers and use local
  register structures or stubs, but must not include production `main.c`,
  device/application logic, or require hardware.
- `Tests/` must not include production `main.c`.
- Production sources must not contain test-only conditional compilation.

### 2.6 `Tools/`

Host-side utilities: dependency/include scanners, documentation checks, flash
helpers, CI scripts, code generators. Python tools use the repository-level
`pyproject.toml`/`uv.lock` and run through `uv run` where available. Tools may
know the repository layout; firmware may not depend on tools at runtime.

### 2.7 `Documents/`, `rules/`, `standards/`, `plans/`

- `Documents/` explains architecture, decisions, and rationale.
- `rules/` contains mandatory constraints (MUST/MUST NOT), including the team
  loop.
- `standards/` contains detailed conventions (how to write code and changes).
- `plans/` contains a plan template and dated task-plan directories. A task
  plan is detailed phase by phase, includes stage gates and evidence, and is the
  first commit of the task. Plans schedule work; they do not override
  architecture or rules. They are deleted in a separate cleanup commit on the
  task branch before merge, or at formal close. Official
  files must not link to or name specific plan files; see
  [../rules/plan-rules.md](../rules/plan-rules.md).

When a rule conflicts with a document, the rule wins until both are corrected.

### 2.8 `cmake/toolchains/`

Toolchain definitions selected with `-DCMAKE_TOOLCHAIN_FILE=...`. CPU flags,
FPU, linker scripts, and startup files belong to platform/project targets, not
to the toolchain file.

## 3. Where does this file go?

| You are adding...                         | Location                                                    |
| ----------------------------------------- | ----------------------------------------------------------- |
| Portable device (LED, button, sensor)     | `Framework/Inc/dev/dev_<x>.h`, `Framework/Src/dev/dev_<x>.c` |
| Device logic test                         | `Tests/Unit/test_dev_<x>.c`                                 |
| Platform driver host test                 | `Tests/Platform/<MCU>/test_<driver>.c`                      |
| New HAL contract                          | `Framework/Inc/hal/hal_<periph>.h`                          |
| OS Interface contract                     | `Framework/Inc/os/os_<module>.h`                            |
| OS backend adapter                        | `Platform/OS/<Environment>/{Inc,Src}/`                      |
| SDK integration glue                      | `Platform/Integrations/<SDK>/`                              |
| Shared port conformance test              | `Tests/Contract/<port>/`                                    |
| STM32F4 HAL backend                       | `Platform/STM32/STM32F4/<MCU>/HAL/<mcu>_hal_<periph>.c`     |
| STM32F4 register-level driver             | `Platform/STM32/STM32F4/<MCU>/Driver/{Inc,Src}/`            |
| GCC startup/linker                        | `Platform/STM32/STM32F4/<MCU>/{Startup,Linker}/GCC/`         |
| GCC/Newlib runtime                        | `Platform/Common/Runtime/GCC/Newlib/`                        |
| ARMClang startup/scatter                  | `Platform/STM32/STM32F4/<MCU>/{Startup,Linker}/ARMClang/`    |
| ARMClang runtime/retarget                 | `Platform/Common/Runtime/ARMClang/Retarget/` or the Keil project |
| CMSIS Core                                | `Platform/CMSIS/Core/Include/`                              |
| CMSIS Device (ST)                         | `Platform/CMSIS/Device/ST/<family>/{Include,Source}/`       |
| Vendor ST HAL (only if decided)           | A recorded third-party directory; never silently in `HAL/`   |
| Board hardware example                    | `Projects/<PRODUCT>/Examples/`                              |
| Target integration test                   | `Tests/Integration/<BOARD>/<test>.c`                        |
| Board pin map                             | `BSP/<BOARD>/bsp_<board>.h`                                 |
| Product entry point / backend binding     | `Projects/<PRODUCT>/Src/main.c`                             |
| Product model configuration               | `Projects/<PRODUCT>/Src/model_defines.h`, `model_features.h` |
| Other product source/configuration        | `Projects/<PRODUCT>/Src/`                                   |
| CMake executable target                   | `Projects/<PRODUCT>/CMake/CMakeLists.txt`                    |
| Host fake                                 | `Tests/Unit/fakes/` (created when tests start)              |
| Dependency-check script                   | `Tools/`                                                    |
| Architecture rule / coding standard       | `rules/` or `standards/`                                    |
| Design rationale / decision               | `Documents/` or `Documents/Architecture/05-architectural-decisions.md` |
| Execution plan / phase detail             | `plans/` (dated plan directory)                             |
| Driver inventory / baseline record        | Active plan under `plans/`                                  |

## 4. File naming

| Kind                        | Convention                                  | Example                                      |
| --------------------------- | ------------------------------------------- | -------------------------------------------- |
| HAL interface               | `hal_<peripheral>.h`                        | `hal_gpio.h`, `hal_uart.h`                   |
| Device                      | `dev_<component>.{h,c}`                     | `dev_led.c`, `dev_button.c`                  |
| Manager                     | `mng_<service>.{h,c}`                       | `mng_system.c`                               |
| Application                 | `app_<module>.{h,c}`                        | `app_main.c`                                 |
| Common                      | `common_<topic>.{h,c}`                      | `common_status.h`                            |
| STM32F4 HAL backend         | `stm32f4_hal_<peripheral>.c`                | `stm32f4_hal_gpio.c`                         |
| Platform driver             | Preserve imported driver name               | `stm32f446xx_gpio_driver.c`                  |
| Startup                     | `startup_<device>.s`                        | `startup_stm32f446retx.s`                    |
| Linker / scatter            | `<device>_<region>.ld` / `<device>.sct`     | `STM32F446RETX_FLASH.ld`                     |
| GCC/Newlib runtime          | Preserve `syscalls.c`, `sysmem.c`           | `Platform/Common/Runtime/GCC/Newlib/syscalls.c` |
| ARMClang runtime/retarget   | Descriptive; decide in P4                   | `Platform/Common/Runtime/ARMClang/Retarget/` |
| BSP                         | `bsp_<board>.{h,c}`                         | `bsp_nucleo_f446re.c`                        |
| Test                        | `test_<unit>.c`                             | `test_dev_led.c`                             |
| IDE/build project directory | Capitalized environment name                | `CubeIDE/`, `Keil/`, `CMake/`, `ESP-IDF/`    |

Directories use the existing capitalization:

- Layers: `Framework/`, `Platform/`, `BSP/`, `Projects/`, `Tests/`, `Tools/`,
  `Documents/`, `rules/`, `standards/`, `plans/`.
- Platform common: `Platform/Common/`, `Platform/CMSIS/Core/`,
  `Platform/CMSIS/Device/`.
- MCU family: `STM32F4`, `STM32G4`, `ESP32S3`.
- Exact MCU: uppercase part number, e.g. `STM32F446RE`, `STM32G407VE`.
- Board: uppercase with underscores, e.g. `NUCLEO_F446RE`, `ESP32S3_BOARD`.

Do not rename imported driver files just to match a convention. Rename them
only when the module is refactored, and keep the rename in a separate commit.

## 5. Generated, vendor, and IDE files

| File kind                               | Policy                                                       |
| --------------------------------------- | ------------------------------------------------------------ |
| Build output (`.elf`, `.hex`, `.bin`, `.o`, `.map`, listings) | Ignored; never committed                      |
| Keil `.uvprojx`, CubeIDE `.project`/`.cproject` | Tracked when the project is maintained                |
| Keil `.uvoptx`, `.uvguix.*`, J-Link logs | Ignored (user/environment-local)                             |
| CubeIDE `.metadata/`, `.settings/`, `Debug/`, `Output/`  | Ignored                              |
| ESP-IDF `sdkconfig`                     | Tracked                                                      |
| ESP-IDF `sdkconfig.old`, `managed_components/`, `build/` | Ignored                            |
| Vendor CMSIS/startup/linker/runtime files | Tracked deliberately under `Platform/`, with origin recorded in `Platform/THIRD_PARTY.md` |
| Generated code without a toolchain available in CI | Tracked only with a documented generation command     |
| Local editor/workspace files             | Ignored                                                      |

Never let an IDE project become the only place where a source file is listed.
The shared tree is the source of truth.

## 6. Related documents

- [Architecture/01-system-architecture.md](Architecture/01-system-architecture.md)
- [Architecture/03-os-abstraction.md](Architecture/03-os-abstraction.md)
- [../rules/build-rules.md](../rules/build-rules.md)
- [../Platform/THIRD_PARTY.md](../Platform/THIRD_PARTY.md)
- [../standards/cmake-conventions.md](../standards/cmake-conventions.md)
- [../standards/git-workflow.md](../standards/git-workflow.md)
- [04-build-system.md](04-build-system.md)
- [08-roadmap.md](08-roadmap.md)
- [../rules/plan-rules.md](../rules/plan-rules.md)
