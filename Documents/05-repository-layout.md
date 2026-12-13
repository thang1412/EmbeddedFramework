# 05 — Repository Layout

- **Status:** Accepted baseline
- **Scope:** Directory structure, file placement, naming
- **Related:** [01-architecture.md](01-architecture.md),
  [04-build-system.md](04-build-system.md),
  [../rules/build-rules.md](../rules/build-rules.md)

## 1. Full tree

```text
EmbeddedFramework/
├── README.md
├── AGENTS.md                      # Instructions for AI coding agents
├── CMakeLists.txt                 # Top-level CMake scaffolding
├── pyproject.toml                 # Python tooling project metadata
├── uv.lock                        # Python tooling lockfile
├── .clang-format
├── .editorconfig
├── .gitattributes
├── .gitignore
│
├── Framework/                     # Portable; must not include Platform/, CMSIS, vendor SDK
│   ├── Inc/
│   │   ├── app/                   # App_* public API
│   │   ├── common/                # FW_* types, status, compiler helpers, config
│   │   ├── dev/                   # Dev_* device APIs
│   │   ├── hal/                   # HAL interface contracts (headers only)
│   │   └── mng/                   # Mng_* manager APIs
│   └── Src/
│       ├── app/                   # Application implementation
│       ├── common/                # Common implementation
│       ├── dev/                   # Device implementation
│       └── mng/                   # Manager implementation
│
├── Platform/                      # Everything MCU-specific
│   ├── STM32/
│   │   ├── STM32F4/
│   │   │   ├── CMSIS/             # CMSIS device headers
│   │   │   ├── Driver/
│   │   │   │   ├── Inc/           # Register-level driver headers
│   │   │   │   └── Src/           # Register-level driver sources
│   │   │   ├── HAL/               # HAL backends + platform headers for binding
│   │   │   ├── Startup/           # Startup assembly, vector table
│   │   │   └── System/            # System clock/init support, linker scripts as needed
│   │   └── STM32G4/                # Same layout as STM32F4 (future)
│   │       ├── CMSIS/
│   │       ├── Driver/{Inc,Src}/
│   │       ├── HAL/
│   │       ├── Startup/
│   │       └── System/
│   └── ESP32/
│       └── ESP32S3/
│           ├── HAL/               # HAL backends implemented with ESP-IDF
│           └── System/            # ESP-IDF-specific system glue
│
├── BSP/                           # Board wiring and board-level initialization
│   ├── NUCLEO_F446RE/
│   ├── STM32G4_BOARD/             # Placeholder for the future board
│   └── ESP32S3_BOARD/             # Placeholder for the future board
│
├── Projects/                      # Entry point + build configuration per product
│   ├── NUCLEO_F446RE/
│   │   ├── main.c                 # Composition root
│   │   ├── CubeIDE/               # Transitional CubeIDE project files
│   │   ├── Keil/                  # Optional Keil project files
│   │   └── CMake/                 # CMake project target (executable, linker script)
│   └── ESP32S3_BOARD/
│       └── ESP-IDF/               # ESP-IDF project configuration
│
├── Tests/
│   ├── Unit/                      # Host tests + fake HAL implementations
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
    └── toolchains/
        ├── arm-none-eabi-gcc.cmake
        └── armclang.cmake         # Experimental placeholder
```

This is the **target layout**, not a snapshot of the bootstrap commit. Some
planned files (for example `Projects/NUCLEO_F446RE/main.c`, BSP sources, and
CMake target files) appear here before they exist. Directories created during
bootstrap contain `.gitkeep` so they survive in Git; remove a `.gitkeep` when
the directory has real files and the placeholder is no longer needed.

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

- `Driver/Inc` and `Driver/Src` — register-level drivers. Imported existing code
  goes here during M1.
- `HAL/` — HAL backend implementations plus any platform headers the BSP or
  composition root needs to bind an ops table and context. Those headers are
  never included by framework code. The backend includes the HAL interface and
  the MCU driver; it never includes Device, Manager, Application, or BSP code.
- `CMSIS/` — CMSIS device support.
- `Startup/` — startup assembly and vector table.
- `System/` — system initialization and, where conventional for the platform,
  linker scripts.

Adding a new MCU family means adding a sibling directory, not editing an
existing one.

### 2.3 `BSP/`

Board-specific pin maps, resource assignments, and board initialization. A BSP
directory should contain:

- `bsp_<board>.h` — board constants (`BSP_` prefix) and board init API.
- `bsp_<board>.c` — board initialization using the platform backend/HAL.

The BSP may know the MCU and board. It must not contain application logic,
protocol parsers, or product state machines. A second board using the same MCU
gets a new BSP directory.

### 2.4 `Projects/`

A project is a product build: entry point, composition, and build files. It may
contain:

- `main.c` — composition root.
- Product-specific `config.h` / configuration headers.
- `CubeIDE/`, `Keil/`, `CMake/`, or `ESP-IDF/` build projects.
- A linker script that is specific to the product (if not owned by the
  platform).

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
- `Tests/Integration/` — tests that require the board (drivers, timing,
  electrical behavior).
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
  architecture or rules. They are deleted after merge/formal close. Official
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
| New HAL contract                          | `Framework/Inc/hal/hal_<periph>.h`                          |
| STM32F4 HAL backend                       | `Platform/STM32/STM32F4/HAL/stm32f4_hal_<periph>.c`         |
| STM32F4 register-level driver             | `Platform/STM32/STM32F4/Driver/{Inc,Src}/`                  |
| Board pin map                             | `BSP/<BOARD>/bsp_<board>.h`                                 |
| Product entry point / backend binding     | `Projects/<PRODUCT>/main.c`                                 |
| CMake executable target                   | `Projects/<PRODUCT>/CMake/CMakeLists.txt`                    |
| Host fake                                 | `Tests/Unit/fakes/` (created when tests start)              |
| Dependency-check script                   | `Tools/`                                                    |
| Architecture rule / coding standard       | `rules/` or `standards/`                                    |
| Design rationale / decision               | `Documents/` or `Documents/07-decision-log.md`              |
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
| BSP                         | `bsp_<board>.{h,c}`                         | `bsp_nucleo_f446re.c`                        |
| Test                        | `test_<unit>.c`                             | `test_dev_led.c`                             |
| IDE/build project directory | Capitalized environment name                | `CubeIDE/`, `Keil/`, `CMake/`, `ESP-IDF/`    |

Directories use the existing capitalization:

- Layers: `Framework/`, `Platform/`, `BSP/`, `Projects/`, `Tests/`, `Tools/`,
  `Documents/`, `rules/`, `standards/`, `plans/`.
- MCU family: `STM32F4`, `STM32G4`, `ESP32S3`.
- Board: uppercase with underscores, e.g. `NUCLEO_F446RE`, `ESP32S3_BOARD`.

Do not rename imported driver files just to match a convention. Rename them
only when the module is refactored, and keep the rename in a separate commit.

## 5. Generated, vendor, and IDE files

| File kind                               | Policy                                                       |
| --------------------------------------- | ------------------------------------------------------------ |
| Build output (`.elf`, `.hex`, `.bin`, `.o`, `.map`, listings) | Ignored; never committed                      |
| Keil `.uvprojx`, CubeIDE `.project`/`.cproject` | Tracked when the project is maintained                |
| Keil `.uvoptx`, `.uvguix.*`, J-Link logs | Ignored (user/environment-local)                             |
| CubeIDE `.metadata/`, `.settings/`, `Debug/`, `Release/` | Ignored                              |
| ESP-IDF `sdkconfig`                     | Tracked                                                      |
| ESP-IDF `sdkconfig.old`, `managed_components/`, `build/` | Ignored                            |
| Vendor CMSIS/startup files              | Tracked deliberately under `Platform/`, with origin noted    |
| Generated code without a toolchain available in CI | Tracked only with a documented generation command     |
| Local editor/workspace files             | Ignored                                                      |

Never let an IDE project become the only place where a source file is listed.
The shared tree is the source of truth.

## 6. Related documents

- [../rules/build-rules.md](../rules/build-rules.md)
- [../standards/cmake-conventions.md](../standards/cmake-conventions.md)
- [../standards/git-workflow.md](../standards/git-workflow.md)
- [04-build-system.md](04-build-system.md)
- [08-roadmap.md](08-roadmap.md)
- [../rules/plan-rules.md](../rules/plan-rules.md)
