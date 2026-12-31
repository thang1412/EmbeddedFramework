# EmbeddedFramework

A portable embedded firmware framework written in C11. The same application,
manager, and device code runs on multiple MCUs without knowing which vendor
silicon, IDE, or build system is underneath.

**Status:** early development. Current phase, gate status, active branch, and
next task are tracked in the active task plan under [plans/](plans/). This
README describes the stable structure, goals, and roadmap. The first reference
board is **NUCLEO-F446RE**.

## Goals

- **Portable by contract.** Framework layers depend on MCU-agnostic HAL
  interfaces, never on STM32/ESP32 headers.
- **Explicit composition.** Project entry points bind a platform backend to a
  HAL handle. Devices receive handles and stay backend-agnostic.
- **Build-system independent.** Source code does not know whether it is built by
  STM32CubeIDE, Keil µVision, CMake/Ninja, or ESP-IDF.
- **Testable.** Function-pointer HAL contracts allow host unit tests with fake
  backends, without `#ifdef TEST` in production sources.
- **Predictable runtime.** C11, static allocation by default, explicit
  initialization, no hidden global state.

## Architecture

```text
+------------------------------------------------------------+
| Application      App_*      product logic, state machines   |
+------------------------------------------------------------+
| Manager          Mng_*      system / communication / device |
+------------------------------------------------------------+
| Device           Dev_*      LED, button, sensor, display    |
+------------------------------------------------------------+
| HAL Interface    HAL_*      MCU-agnostic hardware contracts |
| OS Interface     (prefix TBD) execution-service contracts   |
+----------------+----------------+--------------------------+
| STM32F4        | STM32G4        | ESP32-S3                 |
| HAL backend    | HAL backend    | HAL backend              |
| + MCU driver   | + MCU driver   | + ESP-IDF glue           |
+----------------+----------------+--------------------------+
| Bare-metal OS backend | FreeRTOS OS backend | TizenRT OS backend |
+----------------+----------------+--------------------------+
        ^ board wiring and configuration: BSP/
        ^ entry point and build configuration: Projects/
```

Hardware HAL Interface and OS Interface are independent ports. Dependency
direction is strictly one-way:

| Layer                   | May depend on                     |
| ----------------------- | --------------------------------- |
| Application             | Manager, Device API, OS Interface |
| Manager                 | Device API, OS Interface, Common  |
| Device                  | HAL Interface, OS Interface, Common |
| HAL Interface           | Common                            |
| OS Interface            | Common                            |
| OS backend adapter      | OS Interface, Common              |
| MCU HAL implementation  | HAL Interface, MCU Driver         |
| MCU Driver              | CMSIS, MCU registers              |
| BSP                     | MCU HAL, board configuration      |

The reverse direction is forbidden. `app.c` must never include
`stm32f446xx_gpio_driver.h`, a FreeRTOS/TizenRT header, or a vendor SDK
header, and framework headers must never expose MCU types, register addresses,
or RTOS APIs. Exact OS Interface module names, prefixes, and capability rules
are finalized by the architecture baseline milestone; existing naming
conventions (`HAL_*`, `FW_*`, `FW_STATUS_NOT_SUPPORTED`) remain in force.

## Repository layout

```text
EmbeddedFramework/
├── README.md
├── AGENTS.md               # Instructions for AI coding agents
├── Framework/              # Portable code: no MCU or platform headers
│   ├── CMakeLists.txt      # framework_headers + framework_core targets
│   ├── Inc/{app,dev,mng,hal,common}/
│   └── Src/{app,dev,mng,common}/
├── Platform/               # Platform-specific implementation
│   ├── THIRD_PARTY.md      # Vendor/CMSIS/startup/linker/runtime provenance
│   ├── Common/Runtime/{GCC/Newlib,ARMClang/Retarget}/
│   ├── CMSIS/Core/Include/
│   ├── CMSIS/Device/ST/STM32F4xx/{Include,Source}/
│   ├── STM32/STM32F4/Common/
│   ├── STM32/STM32F4/STM32F446RE/{Driver,HAL,Startup/{GCC,ARMClang},System,Linker/{GCC,ARMClang}}/
│   ├── STM32/STM32G4/Common/
│   └── ESP32/ESP32S3/{HAL,System}/
├── BSP/                    # Board pin maps and board initialization
├── Projects/               # Entry point + build configuration per product
├── Tests/{Unit,Platform,Integration}/  # Unit/Platform have host CMakeLists
├── .github/workflows/      # Host static checks + CTest workflow
├── Tools/                  # Host-side scripts and utilities
├── Documents/              # Architecture, dependencies, build, decisions
├── rules/                  # Mandatory project rules
├── standards/              # Coding, HAL, error, CMake, Git standards
├── cmake/                  # ef_warnings.cmake + toolchain files
├── CMakePresets.json       # Host preset (Ninja, EF_PROJECT=HOST_TEST)
├── CMakeLists.txt          # Unified build entry point
├── pyproject.toml          # Python tooling project metadata
├── uv.lock                 # Python tooling lockfile
└── plans/                  # Living plans, one dated folder per plan
```

`Framework/Inc/hal/` is the MCU-agnostic interface. `Platform/**/HAL/` is the
framework-owned backend that implements it on top of the MCU driver; it is not
the vendor ST HAL. Imported vendor, CMSIS, startup, linker, and runtime files are
recorded in [Platform/THIRD_PARTY.md](Platform/THIRD_PARTY.md). `Projects/`
contains only the entry point and build configuration of a product; no
framework logic.

## Build environments

| Environment        | Role                                                        |
| ------------------ | ----------------------------------------------------------- |
| STM32CubeIDE       | Transitional STM32 development, flash, debug                 |
| Keil µVision       | Target STM32 IDE, build, flash, debug                        |
| CMake + Ninja      | Long-term IDE-independent build system                       |
| GCC Arm / ARMClang | Toolchains; GCC first, ARMClang parity later                 |
| CTest              | Host unit test execution                                     |
| ESP-IDF            | ESP32-S3 SDK and build environment                           |
| GitHub Actions     | CI/CD orchestration                                          |

CubeIDE is the bridge, Keil is the target STM32 environment, and CMake is the
long-term build system. They consume the same source tree and are not
architectural dependencies. M4 adds the CMake host-test path while STM32 stays
on CubeIDE; it does not require CubeIDE/Keil/CMake parity. See
[Documents/04-build-system.md](Documents/04-build-system.md).

## Documentation

- [AGENTS.md](AGENTS.md) — operational instructions for coding agents.
- [plans/](plans/) — transient task plans; the active task plan owns execution
  status and evidence.
- [Documents/08-roadmap.md](Documents/08-roadmap.md) — stable M0–M10 roadmap.
- [Documents/09-project-creation-guide.md](Documents/09-project-creation-guide.md) —
  creating CubeIDE/Keil project wrappers and platform ports.
- [Documents/10-vendor-low-level-setup.md](Documents/10-vendor-low-level-setup.md) —
  choosing and validating vendor startup, linker, CMSIS, and runtime files.
- [Documents/README.md](Documents/README.md) — architecture and design docs.
- [rules/README.md](rules/README.md) — mandatory project rules, including the
  team loop.
- [standards/README.md](standards/README.md) — coding and process standards.

Suggested reading order for a new contributor:

1. [Documents/01-architecture.md](Documents/01-architecture.md)
2. [Documents/02-layer-dependencies.md](Documents/02-layer-dependencies.md)
3. [Documents/03-hal-design.md](Documents/03-hal-design.md)
4. [Documents/08-roadmap.md](Documents/08-roadmap.md)
5. [rules/README.md](rules/README.md)
6. [standards/README.md](standards/README.md)
7. [Documents/06-development-workflow.md](Documents/06-development-workflow.md)

## Roadmap snapshot

| Phase | Outcome                                              |
| ----- | ---------------------------------------------------- |
| M0    | Repository bootstrap, docs, rules, build scaffolding |
| M1    | Import and baseline STM32F446RE drivers              |
| M2    | Common foundation + RCC clock baseline               |
| M3    | GPIO vertical slice: HAL + backend + BSP + devices   |
| M4    | Host test harness + build-transition preparation     |
| M5    | Platform timebase + USART, SPI, I2C                  |
| M6    | TIM, DMA, ADC, CRC/PWR, watchdog/reset-cause         |
| M7    | Manager layer (runtime services + managers)          |
| M8    | Application layer and integration tests              |
| M9    | Second MCU port + execution-environment portability  |
| M10   | CI/CD checksums, bootloader/OTA pipeline, docs hardening |

Milestone definitions and exit criteria live in
[Documents/08-roadmap.md](Documents/08-roadmap.md). Current execution status
lives in the active task plan under [plans/](plans/).

## Getting started

There is no application firmware CMake target yet (M4-C); the M4 host CMake
test path is available with standalone tools (no IDE required):

```sh
cmake --preset host
cmake --build --preset host
ctest --preset host --output-on-failure
```

Prerequisites:

- Git.
- Host tests: standalone CMake/CTest 3.22+, Ninja, a host C compiler (GCC or
  Clang), and Python 3 for static checks.
- STM32 target work: STM32CubeIDE (transitional) or Keil MDK with Arm
  Compiler 6; CMake 3.22+ with Ninja and GNU Arm Embedded
  (`arm-none-eabi-gcc`) for the later M4-C CMake STM32 target.
- A NUCLEO-F446RE board and a debug probe (the on-board ST-LINK is sufficient)
  for hardware verification.

## Contributing

1. Read [rules/](rules/README.md) and [standards/](standards/README.md).
2. Work on a short-lived `feature/`, `fix/`, `refactor/`, `docs/`, or `test/`
   branch. Keep the trunk buildable.
3. Commits follow Conventional Commits; see
   [standards/git-workflow.md](standards/git-workflow.md).
4. Every module change must keep the target build and relevant host tests
   green, and update the affected docs.

## License

Not decided yet. Tracked as an open decision in the active plan under
[plans/](plans/) before the repository is published or shared externally.
