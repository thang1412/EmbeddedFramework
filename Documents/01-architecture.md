# 01 — Architecture

- **Status:** Accepted baseline
- **Scope:** All firmware products built from this repository
- **Normative rules:** [../rules/architecture-rules.md](../rules/architecture-rules.md)
- **Related:** [02-layer-dependencies.md](02-layer-dependencies.md),
  [03-hal-design.md](03-hal-design.md), [07-decision-log.md](07-decision-log.md)

## 1. Purpose

This document defines the layer model of EmbeddedFramework, the responsibility
of each layer, how a product is composed at boot, and which parts of the system
are allowed to know about a specific MCU.

The architecture has one central property:

> Framework code (Application, Manager, Device, HAL Interface, Common) is
> independent of the MCU, its vendor SDK, the IDE, and the build system.

Everything else follows from that property.

## 2. Architectural drivers

| Driver                     | Consequence                                                                 |
| -------------------------- | --------------------------------------------------------------------------- |
| Multi-MCU portability      | Hardware contracts in `Framework/Inc/hal`, implementations under `Platform/` |
| Build-system independence  | No IDE/vendor symbol in source; CMake is the long-term build system          |
| Testability                | Function-pointer HAL contracts can be replaced by host fakes                 |
| Incremental migration      | Existing STM32F446RE drivers are imported, then refactored module by module  |
| Predictable resource usage | C11, static allocation by default, no hidden initialization or threads       |
| Execution-environment independence | No RTOS/SDK symbols in framework; hardware HAL and optional OS abstraction stay separate; TizenRT is an environment, not a HAL backend |
| Long-term maintainability  | One-way dependencies, small public APIs, documented decisions                |

Non-goals for the initial phase:

- Covering every peripheral on every MCU.
- Replacing an RTOS or the vendor SDK.
- Binary compatibility between compilers.
- Supporting dynamic module loading.

## 3. System context

The repository produces reusable **framework** code and concrete **products**.

```text
Product (Projects/NUCLEO_F446RE)
   |
   +-- Application  (product behavior)
   +-- Manager      (coordination services)
   +-- Device       (reusable component drivers)
   +-- BSP          (board wiring for NUCLEO-F446RE)
   +-- Platform     (STM32F4 HAL backend + drivers)
   |
   +-- Build files (CubeIDE / Keil / CMake)
```

A different product may reuse the same framework and platform with a different
BSP, a different set of devices, and a different application.

## 4. Layers and responsibilities

| Layer                      | Location                     | Responsibility                                                                 | Must not contain                            |
| -------------------------- | ---------------------------- | ------------------------------------------------------------------------------ | ------------------------------------------- |
| Application                | `Framework/{Inc,Src}/app/`   | Product behavior, state machines, policy, user-visible logic                   | Hardware access, register access, vendor types |
| Manager                    | `Framework/{Inc,Src}/mng/`   | System lifecycle, communication protocols, device management, coordination     | Register access, direct platform calls      |
| Device                     | `Framework/{Inc,Src}/dev/`   | Reusable component logic (LED, button, sensor, display) over HAL contracts     | MCU headers, BSP headers, product policy    |
| HAL Interface              | `Framework/Inc/hal/`         | MCU-agnostic contracts: types, ops tables, handles, dispatch helpers           | Implementations, MCU assumptions, register access |
| MCU HAL implementation     | `Platform/**/HAL/`           | Implement HAL ops for one MCU family, translate HAL calls to the MCU driver    | Application/device logic                    |
| MCU Driver                 | `Platform/**/Driver/`        | Register-level peripheral drivers, CMSIS integration                           | Framework types beyond the HAL boundary     |
| Startup / System           | `Platform/**/{Startup,System}/` | Reset handler, vector table, system clock and board startup                 | Product behavior                            |
| BSP                        | `BSP/<BOARD>/`               | Board pin map, board resource assignment, board initialization                 | Product logic, application state machines   |
| Project / composition root | `Projects/<PRODUCT>/Src/`    | `main.c`, backend binding, device wiring, build configuration, model headers   | Framework logic, reusable drivers           |
| Tests                      | `Tests/`                     | Host unit tests with fake HAL, target integration tests                        | Production logic                            |
| Tools                      | `Tools/`                     | Host-side scripts (dependency checks, flashing helpers, CI utilities)          | Firmware code                               |

Layer rules in one sentence:

- **Application** decides *what the product does*.
- **Manager** coordinates *when and in which order* framework services run.
- **Device** knows *how a component behaves*.
- **HAL Interface** defines *what hardware must provide*.
- **Platform** knows *how the MCU provides it*.
- **BSP** knows *which pins and resources the board uses*.
- **Projects** know *which pieces this product combines*.

Execution environments (bare-metal superloop, ESP-IDF/FreeRTOS, TizenRT, or
another RTOS/SDK combination) are not layers in the Application → Manager →
Device → HAL Interface → Common chain. They are selected by Platform/Projects
alongside the MCU platform and never change framework contracts. Hardware HAL
and any future OS abstraction are separate contract families; an RTOS is not
an MCU HAL backend (D-037).

`Platform/**/HAL/` is framework-owned adaptation code. It implements the
contracts in `Framework/Inc/hal/` on top of the MCU driver; it is not the
vendor ST HAL. Vendor SDK/HAL code, CMSIS, startup, linker, and runtime files
are third-party material: they keep their own identity and are recorded in
[../Platform/THIRD_PARTY.md](../Platform/THIRD_PARTY.md).

## 5. Dependency direction

Allowed dependencies:

| Layer                  | May depend on                    |
| ---------------------- | -------------------------------- |
| Application            | Manager, Device API, Common*     |
| Manager                | Device API, Common               |
| Device                 | HAL Interface, Common            |
| HAL Interface          | Common                           |
| MCU HAL implementation | HAL Interface, MCU Driver        |
| MCU Driver             | CMSIS, MCU registers             |
| BSP                    | MCU HAL, board configuration     |
| Project                | Any layer, as composition root   |

\* Common is a dependency-free foundation; any layer may use its types
directly. The table above focuses on layer APIs, not on the base types every
layer needs.

The reverse direction is forbidden:

- Framework must not include `Platform/` or vendor headers.
- Device must not include BSP headers; board details are passed in as
  parameters by the composition root.
- Application must not call platform backend functions or touch registers.
- Platform must not call Device, Manager, or Application code.

**Project configuration exception (D-016 / AR-17).** Framework code may include
only the selected project's `model_defines.h` and `model_features.h` headers as
compile-time configuration. These headers contain portable scalar `MODEL_*`
values and `MODEL_FEATURE_*` flags validated by base headers under
`Framework/Inc/common/`; they are not logic and must not expose platform types,
pins, or registers. Platform and BSP do not receive the project configuration
include path.

Details, examples, and enforcement: [02-layer-dependencies.md](02-layer-dependencies.md).

## 6. Composition and boot flow

The project entry point is the **composition root**. It is the only place that
knows both the concrete platform backend and the concrete board.

```text
Reset
  |
  v
Startup / vector table            Platform/**/Startup/
  |
  v
main()                            Projects/<PRODUCT>/Src/main.c
  |
  +-> 1. Platform_Init()          clocks and low-level platform setup
  +-> 2. Bind HAL handles         ops = &STM32F4_<Periph>_Ops, context = ...
  +-> 3. HAL_<Periph>_Init()      initialize each bound handle
  +-> 4. BSP_Init()               board pin map / board-level setup
  +-> 5. Device init              Dev_<X>_Init(&dev, handle, BSP pin)
  +-> 6. Manager init             Mng_<X>_Init(...)
  +-> 7. App init                 App_Init(...)
  |
  v
Superloop
  +-> App_Process()
  +-> Mng_Process()
  +-> device processing (polling or event-driven)
```

Responsibilities at composition time:

- **Project** creates handles, binds backend ops, orders initialization, and
  wires devices to board resources.
- **BSP** supplies board constants (pin identities, clock references, board
  capabilities) and board-level initialization helpers. It does not create
  product state.
- **Device** receives its HAL handle and pin identity through `*_Init`. It never
  constructs a backend handle and never reaches for a global.
- **Manager** and **Application** receive already-initialized dependencies. They
  never bind a backend.

Initialization is explicit and ordered. There is no constructor magic, no lazy
singleton, and no hidden global state.

## 7. Runtime and concurrency model

The first target is a bare-metal superloop. The API design must remain
RTOS-friendly:

- Framework APIs are classified as **task-context**, **ISR-safe**, or
  **ISR-only**, and this is documented per function.
- ISRs perform the minimum work: acknowledge hardware, capture data, signal
  deferred processing. They do not block, allocate, log, or call application
  state machines.
- Blocking behavior, timeouts, and callback contexts are explicit in the API
  contract.
- Shared mutable data is protected by a documented critical section or atomic
  access. `volatile` is used for hardware/ISR-visible flags, not as a
  general-purpose synchronization tool.
- Device logic receives time through explicit parameters (D-023); a HAL
  timebase contract can be introduced when multiple consumers need it. Vendor
  tick symbols never appear in framework code.
- Dynamic allocation is forbidden by default; see
  [../rules/coding-rules.md](../rules/coding-rules.md).

OD-05 is resolved by D-024: the current model is a bare-metal superloop with
RTOS-friendly interfaces. A future RTOS port must be an implementation detail
of the platform/manager layers, not a change to every device.

Cooperative runtime services (bounded event queue, periodic scheduler/time
service on the platform timebase, deferred ISR dispatch, and watchdog
supervision) are planned as Manager-layer services in M7-A (D-038). They
preserve the single-threaded run-to-completion model, avoid dynamic
allocation, and use explicit task/ISR contracts; they do not introduce an RTOS
dependency. OS abstraction contracts are separate and deferred to M9-B
(D-037).

## 8. Portability and reuse

| Layer                  | STM32F446RE | STM32G4 | ESP32-S3 | Notes                                                   |
| ---------------------- | ----------- | ------- | -------- | ------------------------------------------------------- |
| Application            | Shared      | Shared  | Shared   | No hardware knowledge                                   |
| Manager                | Shared      | Shared  | Shared   | May gain platform capabilities through Common contracts |
| Device                 | Shared*     | Shared* | Shared*  | Shared when hardware semantics and protocol match       |
| HAL Interface          | Shared      | Shared  | Shared   | The contract is the portability boundary                |
| HAL implementation     | Own         | Own     | Own      | One backend per MCU family                              |
| MCU Driver             | Own         | Own     | Own      | Register-level and vendor-specific                      |
| Startup / System       | Own         | Own     | Own      | Reset, vectors, startup clocks                          |
| BSP                    | Own         | Own     | Own      | Board wiring differs even on the same MCU               |

\* Device code is reusable only if the hardware behaves equivalently. A device
that depends on exact timing, voltage, or bus quirks may need configuration or
a platform-specific implementation.

Portability is evaluated on two independent axes (D-037): hardware platform
(MCU/SoC, platform HAL/drivers, startup/linker, BSP) and execution environment
(bare-metal superloop, ESP-IDF/FreeRTOS, TizenRT, or another RTOS/SDK). TizenRT
is an execution environment/platform SDK selection, not an MCU HAL backend;
environment integration stays outside `Framework/` and is selected by the
project. The bare-metal superloop remains the baseline; any OS abstraction
contracts for task/synchronization/queue/timer primitives are introduced only
when a concrete second environment requires them (M9-B) and remain separate
from hardware HAL contracts.

The same proof rule applies to platform code: same CPU core, vendor, or product
family is not enough. Code moves to `Common/` only after it is tested and shown
compatible across targets.

Porting to a new MCU requires:

1. CMSIS / vendor SDK integration.
2. Register-level drivers needed by the HAL backends.
3. HAL backend implementations for the supported contracts.
4. Startup, system, and linker configuration.
5. A BSP for the target board.
6. A project entry point and build configuration.

It must **not** require changes to Application, Manager, or Device code. If a
port forces such a change, the HAL contract was incomplete; record the change
as architecture feedback and update the interface deliberately.

Compile-time product configuration follows D-016: project-owned
`Projects/<PRODUCT>/Src/model_defines.h` and `model_features.h` implement the
validated base contract under `Framework/Inc/common/`. Framework code selects behavior only through the
defined `MODEL_*` values and `MODEL_FEATURE_*` flags, never through project or
board names; platform and BSP targets do not consume the project configuration.

## 9. Error and initialization model

- Fallible operations return a framework status; they do not silently succeed.
- Public APIs validate their arguments at the boundary.
- Initialization is explicit, and failure is propagated to the composition
  root. The composition root decides whether to retry, degrade, or halt.
- `NOT_SUPPORTED` is a valid, explicit result for operations a backend cannot
  implement. It is never disguised as success.
- Common provides the assertion macro and panic hook contract (`FW_ASSERT`
  and `FW_Panic`, D-019); fatal paths must be explicit and documented.

## 10. Testability

Two test levels are part of the architecture:

| Level            | Runs on        | Uses                                        | Verifies                                      |
| ---------------- | -------------- | ------------------------------------------- | --------------------------------------------- |
| Unit             | Host           | Framework code + fake HAL ops               | Device logic, managers, protocol parsers      |
| Integration      | Target hardware| Framework + real platform HAL + BSP         | Timing, electrical behavior, driver integration |
| HIL (future)     | CI + hardware  | Automated flashing and test harness         | Regression on real boards                     |

Production sources must not contain `#ifdef TEST`. Substitution happens through
the HAL ops table and the composition root, not through conditional
compilation.

## 11. Invariants

These invariants are architecture acceptance criteria:

1. No file under `Framework/` includes a platform, CMSIS, or vendor header.
2. No public framework header exposes an MCU-specific type, register address,
   or vendor constant.
3. Only the composition root binds a concrete backend to a HAL handle.
4. Device code receives dependencies explicitly; it does not use singletons.
5. No hidden initialization and no dynamic allocation by default.
6. Every fallible public API returns a status; errors are not swallowed.
7. Every HAL contract can be replaced by a fake in a host test.
8. Every layer's public headers are self-contained and include what they use.
9. Build files contain no absolute paths and no dependency on IDE metadata.
10. A new MCU port changes only `Platform/`, `BSP/`, and `Projects/` unless an
    interface deficiency is explicitly accepted.
11. Framework code contains no RTOS/SDK/execution-environment calls or headers;
    execution-environment integration stays in Platform/Projects behind an
    approved contract (D-037).

## 12. Related documents

- [02-layer-dependencies.md](02-layer-dependencies.md) — detailed include rules.
- [03-hal-design.md](03-hal-design.md) — function-pointer HAL mechanics.
- [04-build-system.md](04-build-system.md) — IDE, compiler, CMake, ESP-IDF.
- [05-repository-layout.md](05-repository-layout.md) — where code lives.
- [06-development-workflow.md](06-development-workflow.md) — how modules migrate.
- [../rules/architecture-rules.md](../rules/architecture-rules.md) — mandatory rules.
