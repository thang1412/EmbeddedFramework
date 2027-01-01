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
+------------------------------+-----------------------------+
| Hardware HAL Interface       | OS Interface                |
| HAL_* peripheral contracts   | execution-service contracts |
+------------------------------+-----------------------------+
| MCU platform backends        | OS backend adapters         |
| STM32F4 / STM32G4 / ESP32-S3 | Bare-metal / FreeRTOS /     |
| + MCU drivers / vendor SDK   | TizenRT / other environments|
+------------------------------+-----------------------------+
        ^ board wiring and configuration: BSP/
        ^ entry point, binding, and build configuration: Projects/
```

Hardware HAL Interface and OS Interface are independent ports; neither depends
on the other, and both depend only on Common. Dependency direction is strictly
one-way: upper layers depend on contracts and never on backends, MCU headers,
or RTOS/SDK headers. The complete allowed and forbidden include matrix for
every layer, backend, BSP, composition root, and test tier is in the
[system architecture document](Documents/Architecture/01-system-architecture.md#dependency-matrix).

The reverse direction is forbidden. `app.c` must never include
`stm32f446xx_gpio_driver.h`, a FreeRTOS/TizenRT header, or a vendor SDK
header, and framework headers must never expose MCU types, register addresses,
or RTOS APIs. OS Interface contracts use the `OS_*` prefix and follow the
conventions in
[03-os-abstraction.md](Documents/Architecture/03-os-abstraction.md); headers
are planned under `Framework/Inc/os/`. Existing naming conventions (`HAL_*`,
`FW_*`, `FW_STATUS_NOT_SUPPORTED`) remain in force.

## Repository layout

```text
EmbeddedFramework/
├── README.md
├── AGENTS.md               # Instructions for AI coding agents
├── Framework/              # Portable code: no MCU or platform headers
│   ├── CMakeLists.txt      # framework_headers + framework_core targets
│   ├── Inc/{app,dev,mng,hal,common}/
│   ├── Inc/os/             # planned: OS Interface contracts (OS_*)
│   └── Src/{app,dev,mng,common}/
├── Platform/               # Platform-specific implementation
│   ├── THIRD_PARTY.md      # Vendor/CMSIS/startup/linker/runtime provenance
│   ├── Common/Runtime/{GCC/Newlib,ARMClang/Retarget}/
│   ├── CMSIS/Core/Include/
│   ├── CMSIS/Device/ST/STM32F4xx/{Include,Source}/
│   ├── STM32/STM32F4/Common/
│   ├── STM32/STM32F4/STM32F446RE/{Driver,HAL,Startup/{GCC,ARMClang},System,Linker/{GCC,ARMClang}}/
│   ├── STM32/STM32G4/Common/
│   ├── ESP32/ESP32S3/{HAL,System}/
│   ├── OS/                 # planned: OS backend adapters (BareMetal, RTOS)
│   └── Integrations/       # planned: isolated hardware + vendor SDK glue
├── BSP/                    # Board pin maps and board initialization
├── Projects/               # Entry point + build configuration per product
├── Tests/{Unit,Contract,Platform,Integration}/  # Contract planned; Unit/Platform have host CMakeLists
├── .github/workflows/      # Host static checks + CTest workflow
├── Tools/                  # Host-side scripts and utilities
├── Documents/              # Architecture (Architecture/), build, layout, workflow, roadmap
├── rules/                  # Mandatory project rules
├── standards/              # Coding, HAL, error, CMake, Git standards
├── cmake/                  # ef_warnings.cmake + toolchain files
├── CMakePresets.json       # Host preset (Ninja, EF_PROJECT=HOST_TEST)
├── CMakeLists.txt          # Unified build entry point
├── pyproject.toml          # Python tooling project metadata
├── uv.lock                 # Python tooling lockfile
└── plans/                  # Living plans, one dated folder per plan
```

`Framework/Inc/hal/` is the MCU-agnostic hardware interface. `Platform/**/HAL/`
is the framework-owned backend that implements it on top of the MCU driver; it
is not the vendor ST HAL. Planned `Framework/Inc/os/` holds OS Interface
contracts, `Platform/OS/` holds OS backend adapters, and `Platform/Integrations/`
holds isolated SDK glue; these directories are target layout only and are
created when implementation adds real content. `Tests/Contract/` is likewise a
planned target for shared port conformance suites. Imported vendor, CMSIS,
startup, linker, and runtime files are recorded in
[Platform/THIRD_PARTY.md](Platform/THIRD_PARTY.md). `Projects/` contains only
the entry point and build configuration of a product; no framework logic.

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
- [Documents/Architecture/](Documents/Architecture/) — canonical production
  architecture set:
  [01-system-architecture.md](Documents/Architecture/01-system-architecture.md),
  [02-hardware-abstraction.md](Documents/Architecture/02-hardware-abstraction.md),
  [03-os-abstraction.md](Documents/Architecture/03-os-abstraction.md),
  [04-execution-model.md](Documents/Architecture/04-execution-model.md), and
  [05-architectural-decisions.md](Documents/Architecture/05-architectural-decisions.md)
  (canonical decision log and ADR crosswalk).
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

1. [Documents/Architecture/01-system-architecture.md](Documents/Architecture/01-system-architecture.md)
2. [Documents/Architecture/02-hardware-abstraction.md](Documents/Architecture/02-hardware-abstraction.md)
3. [Documents/Architecture/03-os-abstraction.md](Documents/Architecture/03-os-abstraction.md)
4. [Documents/Architecture/04-execution-model.md](Documents/Architecture/04-execution-model.md)
5. [Documents/Architecture/05-architectural-decisions.md](Documents/Architecture/05-architectural-decisions.md)
6. [Documents/08-roadmap.md](Documents/08-roadmap.md)
7. [rules/README.md](rules/README.md)
8. [standards/README.md](standards/README.md)
9. [Documents/06-development-workflow.md](Documents/06-development-workflow.md)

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
