# 01 — System Architecture

- **Status:** Accepted baseline
- **Scope:** Purpose, guiding principles, layers and ports, authoritative
  dependency matrix, composition, portability, layout, and quality gates for
  every product
- **Normative rules:** [../../rules/architecture-rules.md](../../rules/architecture-rules.md),
  [../../rules/coding-rules.md](../../rules/coding-rules.md),
  [../../rules/build-rules.md](../../rules/build-rules.md)
- **Related:** [02-hardware-abstraction.md](02-hardware-abstraction.md),
  [03-os-abstraction.md](03-os-abstraction.md),
  [04-execution-model.md](04-execution-model.md),
  [05-architectural-decisions.md](05-architectural-decisions.md)

## 1. Purpose and system context

EmbeddedFramework implements a **Portable Embedded Software Platform**: one
C11 framework whose Application, Manager, and Device code is independent of the
MCU, its vendor SDK, the IDE, the build system, and the RTOS or execution
environment, while platform-specific implementation stays outside
`Framework/` and is selected at composition (D-037).

The architecture has one central property:

> Framework code (Application, Manager, Device, Hardware HAL Interface, OS
> Interface, Common) is independent of the MCU, its vendor SDK, the IDE, the
> build system, and the RTOS or execution environment. Everything else follows
> from that property.

System context:

```text
Product (Projects/<PRODUCT>/)
  ├── Application   App_*   product behavior and state machines
  ├── Manager       Mng_*   lifecycle, coordination, runtime policy
  ├── Device        Dev_*   reusable component logic over port contracts
  ├── Hardware HAL Interface (HAL_*)  +  OS Interface (OS_*)
  │        ▲ platform hardware backends    ▲ platform OS backends
  │        │ Platform/<VENDOR>/.../HAL/    │ Platform/OS/<ENV>/
  ├── BSP/<BOARD>/  board wiring, pin map, resource assignment
  └── build files   CubeIDE / Keil / CMake / ESP-IDF
```

Platform hardware backends and platform OS backends are selected independently.
`Platform/Integrations/<SDK>/` holds isolated vendor SDK glue only when a
vendor couples hardware and OS services. A different product may reuse the
same framework and platform with a different BSP, device set, execution
environment, and application.

Where each concern belongs:

| Concern                                              | Owner                          |
| ---------------------------------------------------- | ------------------------------ |
| Product behavior, state machines, user-visible policy | Application                   |
| Lifecycle, coordination, protocols, runtime policy    | Manager                       |
| Reusable component behavior over contracts           | Device                        |
| Peripheral contract                                  | Hardware HAL Interface        |
| Execution-service contract and mechanisms            | OS Interface                  |
| Portable foundation, status, assert, timeout helpers  | Common                        |
| MCU-specific drivers and HAL implementation          | Platform hardware backends    |
| OS/execution-environment implementation              | Platform OS backends          |
| Hardware + vendor SDK coupling glue                  | Platform/Integrations/<SDK>/  |
| Board wiring, pin map, resource assignment           | BSP                           |
| Backend binding, initialization order, entry point   | Project composition root      |

Non-goals for the platform:

- Covering every peripheral on every MCU.
- Replacing an RTOS or the vendor SDK.
- Binary compatibility between compilers.
- Dynamic module loading.

## 2. Five guiding principles

### 2.1 Hardware independence

Application, Manager, Device, and all framework code are independent of the
MCU, vendor SDK, registers, and board. Hardware is reached only through
Hardware HAL Interface contracts with portable, opaque resource identities and
explicit configuration (D-021, D-022). No file under `Framework/` includes
`Platform/`, CMSIS, STM32, ESP32, vendor SDK, or RTOS/SDK headers; register
access is confined to `Platform/**/Driver/` and `Platform/**/HAL/`. No
MCU-specific type, register value, pin enum, IRQ number, or vendor status
appears in a framework public header. The port contract and backend mechanics
are defined in [02-hardware-abstraction.md](02-hardware-abstraction.md).

### 2.2 OS independence

Framework code is independent of the execution environment. Hardware HAL
Interface and OS Interface are two independent ports; OS Interface is not a
layer between Device and Hardware HAL. Application, Manager, and Device use
Hardware HAL Interface for peripheral access and OS Interface for execution
services. OS Interface defines behavior required by framework consumers, not a
vendor RTOS API surface, and contains no `#ifdef` on MCU, RTOS, or execution
environment. Bare-metal is an official OS backend; FreeRTOS, TizenRT, or
another approved environment is a `Platform/OS/<ENV>/` adapter implementing
the same contracts. OS Interface contracts, modules, and capability rules are
defined in [03-os-abstraction.md](03-os-abstraction.md).

### 2.3 Explicit composition

The project entry point `Projects/<PRODUCT>/Src/main.c` is the only
composition root. It binds concrete backends to Hardware HAL and OS Interface
handles, orders initialization, wires devices/managers/application, and starts
the execution environment. Binding happens once before initialization and is
immutable afterwards. Devices receive handles and resources as parameters;
they never construct a backend handle, use a global lookup, or include BSP
headers. There are no hidden constructors, lazy singletons, or dynamic
registration. Initialization failures propagate to the composition root, which
decides whether to retry, degrade, or halt.

### 2.4 Capability-driven behavior

Backends declare what they support; callers discover limits explicitly. For OS
backends, each backend declares its capability mask from shared
`OS_CAPABILITY_*` constants in one build-visible source per build, and the
runtime `OS_Capabilities_t` descriptor is derived from that same source. The
generic bare-metal adapter composes its mask from the single platform provider
capability leaf header selected by the build (the provider owns the leaf
header; no MCU-specific `#ifdef` appears in framework or OS adapter headers).
Unsupported operations have a NULL ops entry or return
`FW_STATUS_NOT_SUPPORTED`, never a silent fallback or fake success; bare-metal
never imitates RTOS task semantics. Contract tests verify every declared
capability bit against actual ops behavior. Build configuration selects and
validates supported combinations early (a clear configure/build diagnostic and
nonzero configure/build result, not a runtime surprise).

<a id="build-configuration"></a>

Build configuration dimensions:

| Dimension           | Purpose                                                     |
| ------------------- | ----------------------------------------------------------- |
| `PRODUCT`           | Selects product composition root, model configuration, and build files |
| `TARGET_MCU`        | Selects platform hardware backend and startup/system/linker |
| `TARGET_BOARD`      | Selects BSP and board resource map                          |
| `EXECUTION_ENV`     | Selects OS backend (bare-metal, FreeRTOS, TizenRT, other approved) |
| `TOOLCHAIN`         | Selects compiler and toolchain invocation                  |
| `FRAMEWORK_MODULES` | Selects modules/capability requirements explicitly          |

Rules:

- Supported combinations and capability masks are validated at configure/build
  time. For example, a TizenRT target must match an approved target/board
  decision; ESP32-S3 TizenRT is rejected unless explicitly validated.
- Validation consumes the single build-visible capability source (for
  bare-metal, the selected provider leaf header derived through
  `os_baremetal_capabilities.h`); there is no hand-maintained duplicate build
  capability list.
- Product model configuration remains D-016/AR-17: each project supplies a
  complete `model_defines.h` and `model_features.h`; `EF_PROJECT` selects one
  project configuration directory.
- Framework behavior is never selected by incidental macros such as `DEBUG`,
  `USE_HAL_DRIVER`, or IDE-defined symbols (BR-05, BR-12, CR-20). Compile-time
  compatibility macros belong to platform/build targets only.
- Capability model details are in
  [03-os-abstraction.md](03-os-abstraction.md) section 4; build environment
  details are in [../04-build-system.md](../04-build-system.md).

### 2.5 Production contracts

Every public API documents and tests its contract. A framework API without a
complete contract is not production-ready.

| Contract attribute   | Requirement                                                  |
| -------------------- | ------------------------------------------------------------ |
| Behavior and errors  | Behavior, validation, every reachable `FW_Status_t`, and output-on-success rules are documented |
| Ownership and life   | Handle, context, buffer, and callback `user_context` ownership and lifetime are explicit; storage is caller-provided or static |
| Lifecycle            | Preconditions, initialization order, re-initialization policy, and failure state are documented |
| Context              | Every API states Main/Task/ISR context, blocking behavior, reentrancy, and thread safety |
| Timeouts             | Waiting operations take explicit `timeout_ms`; no hidden timeout constants |
| Memory and diagnostics | No dynamic allocation by default; no `printf`/stdio in framework code |
| Verification         | Unit, Contract, Platform, and Integration evidence per section 9; a backend is supported only after its contract suite passes |
| Traceability         | Third-party and vendor files are provenance-tracked; build configuration is named |

The production requirements PR-01..PR-12 and their mapping to existing
architecture, coding, build, and documentation rules are indexed in
`rules/production-rules.md`. Cross-cutting rules live in
[../../rules/coding-rules.md](../../rules/coding-rules.md) and
[../../standards/error-handling.md](../../standards/error-handling.md).

## 3. Layers, ports, and adapters

### 3.1 Layered plus ports-and-adapters model

```text
+-----------------------------------------------------------------+
| Application    App_*    product behavior, state machines        |
+-----------------------------------------------------------------+
| Manager        Mng_*    coordination, runtime policy            |
+-----------------------------------------------------------------+
| Device         Dev_*    reusable component logic                |
+----------------------------+------------------------------------+
|                            | uses               | uses          |
|              +-------------v-----------+  +-----v----------------+
|              | Hardware HAL Interface  |  | OS Interface         |
|              | HAL_* port contracts    |  | OS_* contracts       |
|              +-------------^-----------+  +-----^----------------+
|                            | implements         | implements     |
|              +-------------+-----------+  +-----+----------------+
|              | Platform hardware       |  | Platform OS backends |
|              | backends + MCU drivers  |  | BareMetal/FreeRTOS/  |
|              | Platform/**/HAL/        |  | TizenRT/...          |
|              +-------------------------+  +----------------------+
| Common (FW_*) is the dependency-free foundation under all rows.  |
+-----------------------------------------------------------------+
  BSP/<BOARD>/ = board wiring; Projects/<PRODUCT>/Src/main.c = composition root
  Platform/Integrations/<SDK>/ = isolated hardware + vendor SDK/OS glue
```

Ports and adapters:

- **Application, Manager, Device** contain portable behavior over port
  contracts. They know neither the MCU nor the RTOS/SDK.
- **Hardware HAL Interface** (`Framework/Inc/hal/`) is the peripheral port. It
  declares portable types, ops tables, handles, and inline dispatch helpers.
  It is headers-only; there is no `Framework/Src/hal/`.
- **OS Interface** (`Framework/Inc/os/`) is the execution-services port. It
  declares portable contracts for Lifecycle, Time, Critical Section,
  Task/Executor, Sync, Event, Queue, Timer, and capability using the `OS_*`
  prefix and flat `os_<module>.h` headers. It is headers-only; there is no
  `Framework/Src/os/`.
- **Common** (`Framework/Inc/common/`) owns `FW_Status_t`, the assertion/panic
  contract, compiler abstraction, timeout helpers, and model configuration
  base headers. It depends on no other layer.
- **Platform hardware backends** (`Platform/<VENDOR>/<FAMILY>/<MCU>/HAL/`)
  are framework-owned adaptation code that implements Hardware HAL Interface
  contracts over the register-level MCU Driver. They are not the vendor ST HAL.
- **Platform OS backends** (`Platform/OS/<ENV>/`) implement OS Interface for
  one execution environment. `Platform/OS/BareMetal/` is the MCU-independent
  official bare-metal adapter; FreeRTOS, TizenRT, and other approved
  environments are separate adapters implementing the same contracts.
- **Platform bare-metal primitive providers** supply MCU-specific primitives
  that the generic bare-metal adapter must not contain: a portable time source
  (for example the STM32F446RE TIM5 hardware timebase, D-039) and low-level
  critical-section callbacks. They implement approved injected contract
  headers owned by `Platform/OS/BareMetal/` and are bound by the composition
  root; they are not exposed to upper layers as public HAL contracts.
- **Platform/Integrations/<SDK>/** is isolated glue for vendor SDKs that
  couple hardware and OS services (for example ESP-IDF). It may include both
  platform and vendor SDK headers; SDK types never leak into `Framework/`.
- **MCU Driver** (`Platform/**/Driver/`) contains register-level drivers and
  CMSIS/device integration. It never includes framework headers.
- **Startup/System** (`Platform/**/{Startup,System}/`) owns reset/vector
  tables and system/clock startup.
- **BSP** (`BSP/<BOARD>/`) knows the board and MCU: pin maps, resource
  assignment, board initialization.
- **Project** (`Projects/<PRODUCT>/Src/`) is the composition root and owns
  product source/configuration (`main.c`, model headers). It contains no
  reusable framework or driver logic.
- **Tests** (`Tests/{Unit,Contract,Platform,Integration}/`) verify each tier in
  section 9 and never contain production logic.

Layer rules in one sentence:

- **Application** decides *what the product does*.
- **Manager** coordinates *when and in which order* framework services run,
  and owns runtime policy.
- **Device** knows *how a component behaves* over port contracts.
- **Hardware HAL Interface** defines *what hardware must provide*.
- **OS Interface** defines *what execution services must provide*.
- **Common** provides *portable foundation types and helpers*.
- **Platform** knows *how the MCU, execution environment, or SDK provides it*.
- **BSP** knows *which pins and resources the board uses*.
- **Projects** know *which pieces this product combines*.

### 3.2 Role boundaries

| Role | Location (target layout) | Responsibility | Must not contain |
| ---- | ------------------------ | -------------- | ---------------- |
| Application | `Framework/{Inc,Src}/app/` | Product behavior, state machines, policy | Hardware/register access, HAL Interface, BSP or platform headers, vendor/RTOS types |
| Manager | `Framework/{Inc,Src}/mng/` | Lifecycle, coordination, protocols, runtime policy | HAL Interface, HAL backends, MCU drivers/registers, BSP headers, RTOS/SDK headers, duplicated OS mechanisms |
| Device | `Framework/{Inc,Src}/dev/` | Component logic (LED, button, sensor, display) over HAL/OS contracts | MCU headers, BSP headers, Platform headers, product policy |
| Hardware HAL Interface | `Framework/Inc/hal/` | Peripheral types, ops tables, handles, dispatch helpers | Implementations, MCU assumptions, register access |
| OS Interface | `Framework/Inc/os/` | Execution-service types, ops tables, handles, dispatch helpers, capability contract | RTOS/SDK APIs, hardware access, policy decisions |
| Common | `Framework/Inc/common/` | `FW_Status_t`, assert/panic contract, compiler/timeout helpers, model config base | Dependencies on other layers or platform headers |
| Platform hardware backend | `Platform/<VENDOR>/<FAMILY>/<MCU>/HAL/` | HAL ops implementations over the MCU Driver; binding headers | Application/device/manager/BSP logic, OS Interface use |
| MCU Driver | `Platform/**/Driver/` | Register-level peripheral drivers, CMSIS integration | Framework types and headers |
| Startup/System | `Platform/**/{Startup,System}/` | Reset handler, vector table, system clock startup | Product behavior |
| Platform OS backend | `Platform/OS/<ENV>/` | OS Interface implementation for BareMetal, FreeRTOS, TizenRT, other approved environment | Device/Manager/Application/BSP logic; SDK headers in public headers |
| Platform bare-metal primitive provider | Platform runtime under `Platform/<VENDOR>/<FAMILY>/<MCU>/` | Injected time-source and critical-section primitive callbacks | Framework upper-layer APIs or a public HAL timebase contract |
| Platform Integrations | `Platform/Integrations/<SDK>/` | Isolated hardware + vendor SDK/OS glue | Device/Manager/Application policy logic; SDK types in Framework APIs |
| BSP | `BSP/<BOARD>/` | Board pin map, resource assignment, board initialization | Product logic, protocol logic, application state machines |
| Project | `Projects/<PRODUCT>/Src/` | `main.c` composition root, binding, wiring, model headers, build configuration | Framework logic, reusable drivers, protocol parsers |
| Tests | `Tests/` | Unit, Contract, Platform, and Integration/HIL verification | Production logic; production `main.c` |
| Tools | `Tools/` | Host-side scripts (static checks, documents, CI utilities) | Firmware code |

### 3.3 Hardware and OS backend independence

Hardware backends do not implement or require an RTOS, and OS adapters do not
depend on a specific MCU family. Both implement ports that depend only on
Common; the composition root combines a hardware backend and an OS backend for
a product. The generic bare-metal adapter stays MCU-independent through the
injected primitive seams described in
[03-os-abstraction.md](03-os-abstraction.md) section 5 and
[04-execution-model.md](04-execution-model.md). When a vendor SDK requires
hardware and OS services together, `Platform/Integrations/<SDK>/` holds that
coupling in isolation. OS Interface ownership of mechanisms versus Manager
ownership of policy is defined in
[03-os-abstraction.md](03-os-abstraction.md) section 7.

## 4. Portability axes and reuse

### 4.1 Two independent axes

Portability is evaluated on two independent axes (D-037):

- **Hardware platform:** MCU/SoC family and device, register-level drivers,
  framework HAL backends, startup/system/linker, and board BSP.
- **Execution environment:** bare-metal superloop, vendor SDK/RTOS combination
  (for example ESP-IDF/FreeRTOS), TizenRT, or another RTOS/environment selected
  by the project.

The same application logic must survive a change on either axis without source
changes. Changing an execution environment is not an MCU HAL change, and
changing an MCU is not an OS backend change.

### 4.2 Portability matrix

| Element | STM32F446RE | STM32G4 | ESP32-S3 | Notes |
| ------- | ----------- | ------- | -------- | ----- |
| Application | Shared | Shared | Shared | No hardware or OS knowledge |
| Manager | Shared | Shared | Shared | Policy through Device API, OS Interface, Common |
| Device | Shared* | Shared* | Shared* | Shared when hardware semantics and protocol match |
| Hardware HAL Interface | Shared | Shared | Shared | Hardware portability boundary |
| OS Interface | Shared | Shared | Shared | Execution-environment portability boundary |
| Common | Shared | Shared | Shared | Dependency-free foundation |
| HAL implementation | Own | Own | Own | One backend per MCU family |
| MCU Driver | Own | Own | Own | Register-level and vendor-specific |
| Startup/System/Linker | Own | Own | Own | Reset, vectors, clocks, memory layout |
| OS backend adapter | BareMetal (shared) | BareMetal (shared) | BareMetal / ESP-IDF/FreeRTOS (approved) | One adapter per environment, independent of MCU |
| Platform bare-metal primitive provider | Own | Own | Own | Time-source and critical-section callbacks |
| Platform/Integrations/<SDK> | As needed | As needed | ESP-IDF/other approved SDK | Isolated glue only |
| BSP | Own | Own | Own | Board wiring differs even on the same MCU |

\* Device code is reusable only if the hardware behaves equivalently. A device
that depends on exact timing, voltage, or bus quirks may need configuration or
a platform-specific implementation.

### 4.3 Porting rules

Porting to a new MCU requires:

1. Vendor SDK/CMSIS integration recorded in `Platform/THIRD_PARTY.md`.
2. Register-level drivers needed by the HAL backends.
3. HAL backend implementations for the supported contracts.
4. Startup, system, and linker configuration.
5. A BSP for the target board.
6. A project entry point and build configuration.

It must not require changes to Application, Manager, or Device code. If a port
forces such a change, the HAL contract was incomplete: record the change as
architecture feedback and update the interface deliberately with a decision
entry.

Porting to a new execution environment requires an OS Interface backend under
`Platform/OS/<ENV>/` (or isolated `Platform/Integrations/<SDK>/` glue) that
passes the shared contract suite. It must not require changes to Application,
Manager, or Device code beyond accepted architecture feedback.

The same proof rule applies to shared code: same CPU core, vendor, or product
family is not enough. Code moves to `Platform/Common/` or a family `Common/`
directory only after it is tested and shown compatible across targets (AR-15).

### 4.4 Project model configuration (D-016 / AR-17)

Every framework layer may include only the selected project's
`model_defines.h` and `model_features.h` as portable compile-time
configuration. These headers contain scalar `MODEL_*` values and
`MODEL_FEATURE_*` flags validated by base headers under
`Framework/Inc/common/`; they are not logic and must not expose platform types,
pins, or registers. Platform, HAL backend, BSP, MCU driver, and OS backend
targets must not include them or receive the project configuration include
directory. Public framework interface headers remain Common-only; model
configuration is consumed by framework implementation code. Build target
scoping is defined in
[../../standards/cmake-conventions.md](../../standards/cmake-conventions.md)
section 11.

## 5. Dependency matrix

<a id="dependency-matrix"></a>

This is the **single authoritative dependency matrix** for the repository
(D-040). Other documents link here instead of duplicating rows. Rows may
include headers from cells marked Allowed. An include in a Forbidden cell is
an architecture violation even if the compiler accepts it.

| Role | Allowed includes | Forbidden includes |
| ---- | ---------------- | ------------------ |
| Application (`Framework/{Inc,Src}/app/`) | Manager API (`mng/`), Device API (`dev/`), OS Interface (`os/`), Common, selected project model configuration headers (D-016/AR-17) | Hardware HAL Interface (`hal/`), HAL/platform backends, MCU drivers/registers/CMSIS, BSP headers, Platform headers, RTOS/SDK headers, any other Projects header |
| Manager (`Framework/{Inc,Src}/mng/`) | Device API (`dev/`), OS Interface (`os/`), Common, selected project model configuration headers (D-016/AR-17) | Hardware HAL Interface (`hal/`), HAL/platform backends, MCU drivers/registers/CMSIS, BSP headers, Platform headers, Application, RTOS/SDK headers |
| Device (`Framework/{Inc,Src}/dev/`) | Hardware HAL Interface (`hal/`), OS Interface (`os/`), Common, selected project model configuration headers (D-016/AR-17) | Manager, Application, BSP headers, Platform headers, HAL backends, MCU drivers/registers/CMSIS, RTOS/SDK headers |
| Hardware HAL Interface (`Framework/Inc/hal/`) | Common only | Everything else: OS Interface, Platform, BSP, vendor/MCU/CMSIS headers, RTOS/SDK headers |
| OS Interface (`Framework/Inc/os/`) | Common only | Hardware HAL Interface, Platform, BSP, vendor/MCU/CMSIS headers, RTOS/SDK headers |
| Common (`Framework/Inc/common/`, `Framework/Src/common/`) | C standard library headers (`stdint.h`, `stddef.h`, `stdbool.h`), own headers, selected project model configuration headers (D-016/AR-17) for implementation | Every other Framework layer (Application, Manager, Device, Hardware HAL Interface, OS Interface), Platform, BSP, vendor/MCU/CMSIS headers, RTOS/SDK headers, any other Projects header |
| Platform hardware backend (`Platform/<VENDOR>/<FAMILY>/<MCU>/HAL/`) | Hardware HAL Interface, MCU Driver, Common, its own private headers, platform binding headers it owns, platform-private timebase/clock helper headers owned by the same MCU platform (for example the provider timebase helper) | Device, Manager, Application, BSP, Project, OS Interface, RTOS/SDK headers, project model configuration |
| MCU Driver (`Platform/**/Driver/`) | CMSIS/device headers, MCU registers, its own headers | Every Framework layer (Common, Hardware HAL Interface, OS Interface, Device, Manager, Application), BSP, RTOS/SDK headers, project model configuration |
| Platform Startup/System (`Platform/**/{Startup,System}/`) | MCU device/CMSIS headers, platform driver and system headers, linker symbols and vector table | Every Framework layer, BSP, Projects, RTOS/SDK headers, project model configuration |
| Platform OS backend — generic BareMetal (`Platform/OS/BareMetal/`) | OS Interface, Common, its own headers (including `os_baremetal_capabilities.h` derived from the selected provider capability leaf header), its own injected contract headers `os_time_baremetal.h` and `os_critical_baremetal.h` | Hardware HAL Interface, MCU drivers/registers/CMSIS, Platform hardware headers, RTOS/SDK headers, Device, Manager, Application, BSP, Project, project model configuration |
| Platform OS backend — public headers (`Platform/OS/<RTOS>/Inc/`, for example FreeRTOS or TizenRT) | OS Interface, Common, own non-SDK declarations (ops tables, contexts, capability header) | RTOS/SDK headers and types, Hardware HAL Interface, MCU drivers/registers/CMSIS, Platform hardware headers, Device, Manager, Application, BSP, Project, project model configuration |
| Platform OS backend — private `.c` (`Platform/OS/<RTOS>/Src/`) | OS Interface, Common, own headers, required RTOS/SDK headers | Hardware HAL Interface, MCU drivers/registers/CMSIS, Platform hardware headers, Device, Manager, Application, BSP, Project, project model configuration; SDK types or macros in public headers |
| Platform bare-metal primitive provider (platform runtime, for example STM32 TIM5 timebase and critical-section provider) | Platform driver/clock headers, its own platform header and platform-private timebase/clock helper headers (for its own platform HAL backends), its build-visible provider capability leaf header, approved injected source contract header(s) (`os_time_baremetal.h`, `os_critical_baremetal.h`), Common types | Device, Manager, Application, BSP, Project; Framework OS Interface public headers (`Framework/Inc/os/`) and Hardware HAL Interface contracts beyond the approved injected contract types; RTOS/SDK headers; project model configuration |
| Platform/Integrations/<SDK> | Hardware platform/provider headers, RTOS/SDK headers, OS Interface and Common headers as needed for isolated glue | Device, Manager, Application headers and framework policy logic, BSP, Project; SDK types exposed through Framework public headers; project model configuration |
| BSP (`BSP/<BOARD>/`) | Hardware HAL Interface, platform hardware backend binding headers and platform clock/HAL headers, Common, board configuration owned by the BSP | Device, Manager, Application, OS Interface, Platform OS backends, RTOS/SDK headers, project model configuration, product behavior |
| Project composition root (`Projects/<PRODUCT>/Src/`) | Any layer/backend header it wires: Hardware HAL Interface, OS Interface, platform hardware backend binding headers, Platform OS backend and injected contract headers, BSP, Device, Manager, Application, Common, its own model headers and build configuration | Reusable drivers, protocol parsers, business logic, or state machines in `main.c`; backend binding outside the composition root; project model configuration include path exposed to platform/BSP targets |
| Tests (`Tests/{Unit,Contract,Platform,Integration}/`) | Code under test through public APIs, fakes, test framework. Unit: framework headers and fake HAL/OS ops only. Contract: port interface headers, fakes, and backend/injected headers under test. Platform: platform driver/backend headers and local register stubs. Integration: target project, platform, BSP, and test harness | Production `Projects/<PRODUCT>/Src/main.c`; `#ifdef TEST` or test hooks in production code; test flags that alter production behavior (AR-14) |

Matrix notes:

- **Manager boundary.** Manager may use OS Interface contracts but never
  includes Hardware HAL Interface, HAL backends, MCU drivers/registers, BSP
  headers, or RTOS/SDK headers. Hardware capabilities needed by Manager (for
  example watchdog and reset-cause supervision) are exposed through a
  Device-layer service API (`Dev_Watchdog`, `Dev_ResetCause`, or one
  `Dev_System` service) or an approved Common contract; a narrow alternative
  requires an approved injected service recorded in the decision log
  (D-038, D-040). Manager owns lifecycle, coordination, and policy; generic
  time, critical-section, executor, sync, event, queue, timer, and capability
  mechanisms belong to OS Interface and are not reimplemented in Manager.
- **OS Interface boundary.** Application, Manager, and Device use execution
  services only through OS Interface contracts. OS Interface headers include
  Common only and never Hardware HAL Interface, Platform, vendor/MCU/CMSIS, or
  RTOS/SDK headers. Hardware HAL Interface and OS Interface must not depend on
  each other.
- **Generic bare-metal adapter.** `Platform/OS/BareMetal/` may include OS
  Interface, Common, its own injected contract headers
  (`os_time_baremetal.h`, `os_critical_baremetal.h`), and the selected
  platform provider capability leaf header (capability bits only) through
  `os_baremetal_capabilities.h`, but not Hardware HAL Interface, MCU drivers
  or registers, Platform hardware headers, or RTOS/SDK headers. It receives
  time-source and critical-section callbacks and context by injection from the
  composition root.
- **Platform bare-metal primitive provider.** The provider (for example the
  STM32F446RE TIM5 timebase and critical-section callbacks) may include
  platform driver/clock headers, its own platform header (including its
  build-visible provider capability leaf header), the approved injected source
  contract header(s), and Common types. It must not include Device, Manager,
  Application, BSP, or Project headers, Framework OS Interface public headers,
  or Hardware HAL Interface contracts beyond the approved injected contract
  types. It is platform-private and not exposed to upper layers as a public
  HAL timebase API. Its platform-private timebase/clock helper header is
  visible only to its own platform HAL backends and is not part of the
  approved injected contract types visible to Framework or OS adapters.
- **Platform hardware backend time source.** A platform hardware backend
  obtains monotonic time needed for `timeout_ms` from a platform-private
  timebase/clock helper owned by the same MCU platform (for example the same
  provider timebase helper) and Common types, computing deadlines with Common
  `FW_TimeElapsedMs`/`FW_TimeReached` helpers. It must not include or call OS
  Interface contracts or RTOS/SDK APIs directly.
- **RTOS/SDK header visibility.** `Platform/OS/<RTOS>/` public headers include
  only OS Interface, Common, and the adapter's own non-SDK declarations.
  Private `.c` files (and private adapter headers) may include the required
  RTOS/SDK headers. No SDK header, type, handle, macro, or error code crosses
  into a public header or `Framework/`.
- **Integration adapters.** `Platform/Integrations/<SDK>/` is the only place
  where isolated glue may combine hardware platform/provider headers and
  vendor SDK/RTOS headers. It contains no Device/Manager/Application policy
  logic and must not create a path for SDK headers into `Framework/`.
- **Project model configuration (D-016/AR-17).** Framework implementation may
  include only the selected project's `model_defines.h` and
  `model_features.h`; no other header or logic under `Projects/` may be
  included from `Framework/`. Platform, MCU driver, HAL backend, BSP, and OS
  backend code must not include them or receive the project configuration
  include directory.
- **Third-party platform files.** Vendor SDK, CMSIS, startup, linker, and
  runtime files remain third-party material recorded in
  [../../Platform/THIRD_PARTY.md](../../Platform/THIRD_PARTY.md). They keep
  their upstream style but may not leak MCU headers into `Framework/`.

### 5.1 Enforcement

Dependencies are enforced in three layers of defense:

1. **Build graph.** CMake target include scoping mirrors this matrix
   (`framework_headers`, `framework_model_config`, `framework_core`, platform,
   BSP, and project targets). Platform targets link `framework_headers`, not
   `framework_core`; only the project executable links framework, platform,
   and BSP together. Framework targets never receive platform include
   directories. See
   [../../standards/cmake-conventions.md](../../standards/cmake-conventions.md).
2. **Static checks and CI.** Forbidden-include scans over `Framework/`
   (STM32, CMSIS, ESP, `Driver/`, RTOS/SDK headers), include-graph extraction,
   and public-header self-containment checks run with the host static checks
   and CI pipeline defined in [../04-build-system.md](../04-build-system.md).
3. **Review.** Every change that adds a cross-layer dependency is checked
   against this matrix; a new dependency not listed here requires a
   decision-log entry (AR-13). There are no standing exceptions.

### 5.2 Common violations and fixes

| Violation | Fix |
| --------- | --- |
| Device includes a BSP header for a pin | Pass the portable identity through `Dev_*_Init` |
| HAL header includes `stm32f446xx.h` | Move platform types behind `void *context` or an opaque portable type |
| Application calls a platform backend function | Call the HAL/Device API; bind the backend only in `main.c` |
| Manager includes a driver or HAL header | Expose the capability through a Device API or Common contract |
| Device reads a global handle | Receive the handle as an initialization parameter |
| BSP contains a product state machine | Move behavior to Application; keep BSP to board wiring |
| Two modules define a status type | Use the single Common `FW_Status_t` |
| Header requires another header to be included first | Make the header self-contained (AR-08) |
| Framework includes a FreeRTOS/TizenRT/ESP-IDF header | Move the code into `Platform/OS/<ENV>/` or `Platform/Integrations/<SDK>/` behind an approved contract |

## 6. Composition root and initialization

### 6.1 Boot flow

```text
Reset
  |
  v
Startup / vector table              Platform/**/Startup/
  |
  v
main()                              Projects/<PRODUCT>/Src/main.c
  |
  +-> 1. Platform_Init()            clocks and low-level platform setup
  +-> 2. Bind HAL and OS handles    ops/context assigned before any handle init;
  |                                 bind static bare-metal provider contexts/
  |                                 callbacks (pure assignment; no activation)
  +-> 3. OS_Lifecycle_Prepare()     prepare OS backend/kernel; scheduler NOT started;
  |                                 does not establish Time origin or init objects
  +-> 4. Init bound handles         HAL_<Periph>_Init(), OS Time init (Time origin 0,
  |                                 activates injected time source), OS task/queue/
  |                                 timer/critical object init as needed
  +-> 5. BSP_Init()                 board pin map and board-level setup
  +-> 6. Device init                Dev_<X>_Init(&dev, hal_handle, os_handle, BSP resource)
  +-> 7. Manager init               Mng_<X>_Init(...) with initialized dependencies
  +-> 8. App init                   App_Init(...)
  +-> 9. OS_Lifecycle_Start()       start scheduler/executor or enter cooperative loop
  |
  v
Main/Task execution
  +-> App_Process()
  +-> Mng_Process()
  +-> device processing (polling, event-driven, or OS task/executor)
      ISR: short acknowledge/capture/signal -> OS Interface event/queue -> deferred work
```

Rules:

- Initialization order is fixed: Platform_Init; bind Hardware HAL and OS
  Interface handles plus injected bare-metal provider contexts and callbacks;
  `OS_Lifecycle_Prepare`; initialize bound handles/resources; BSP_Init; Device
  init; Manager init; App init; `OS_Lifecycle_Start` last.
- Binding precedes every handle initialization. Binding is pure static
  assignment of `ops`/`context` (including injected bare-metal provider
  contexts and callbacks) with no activation. `OS_Lifecycle_Prepare()`
  prepares OS backend/kernel state only; it does not start the scheduler,
  block, establish the OS Time origin, or initialize per-handle OS objects.
- OS Time origin 0 is established at successful OS Time handle initialization,
  not in `OS_Lifecycle_Prepare()`. Injected seams are bound in step 2 and
  initialized/activated through adapter/source initialization during bound
  handle/resource initialization in step 4.
- `OS_Lifecycle_Start()` (or the cooperative Main loop it enters) is a
  distinct step after all initialization. Nothing blocks before execution
  start except documented early platform clock setup.
- Initialization is explicit and ordered. There is no constructor magic, lazy
  singleton, or hidden global state (CR-14).
- Every fallible init returns `FW_Status_t`; failure is propagated to the
  composition root, which decides retry, degrade, or halt.
- Hardware timebase initialization is part of platform/OS resource
  initialization (injected adapter/source init during step 4); upper layers
  never initialize or call a hardware timebase handle directly.

### 6.2 Composition responsibilities

- **Project** declares static backend contexts and handles, binds ops tables
  and contexts, orders initialization, starts the execution environment, and
  wires devices to board and execution resources. It may use OS/Device APIs
  only for composition; product logic belongs in Application/Manager.
- **BSP** supplies board constants (pin identities, clock references, board
  capabilities) and board initialization helpers. It does not create product
  state.
- **Device** receives its Hardware HAL and OS Interface handles and board
  resources through `*_Init`. It never constructs a backend handle and never
  reaches for a global.
- **Manager** and **Application** receive already-initialized Device, OS, or
  HAL-dependent dependencies. They never bind a backend directly.

### 6.3 Handle binding invariant

1. Every Hardware HAL and OS Interface handle has the form
   `{ const <ops>_Ops_t *ops; void *context; }` and is caller-owned; storage is
   static or caller-provided, never dynamically allocated.
2. `ops` and `context` are assigned by the composition root before the handle
   is initialized and are never changed afterwards. Rebinding a live handle is
   undefined behavior.
3. Ops tables are `const`, shared, and immutable; per-instance state lives in
   the backend-owned context. The framework treats context as `void *` and
   never inspects it.
4. No global lookup or name-based registry exists. Registration means
   assigning an ops table and context to a handle.
5. Both port families are bound and initialized explicitly. An OS Interface
   handle and a Hardware HAL handle are independent; one is never substituted
   for the other.
6. The composition root also binds the injected bare-metal primitive seam
   before initialization: it declares the static adapter and provider
   contexts, assigns the injected time-source and critical-section
   callbacks/context (pure assignment, no activation), and binds the public OS
   handles (for example `{ &OS_BareMetal_Time_Ops, &sOsTimeContext }` and the
   lifecycle handle). Source/primitive activation happens through adapter/source
   initialization during handle initialization, not during binding.
7. Device, Manager, and Application code never references an ops table or
   backend symbol.

## 7. Runtime and execution model overview

The execution model defines three contexts (D-027, D-042):

- **Main context:** reset/initialization and the bare-metal cooperative
  superloop. Work runs to completion; an operation may only yield according to
  its documented contract.
- **Task context:** RTOS tasks or cooperative executor units. Task-context APIs
  may block or take locks only where documented.
- **ISR context:** hardware interrupt handlers. ISRs acknowledge hardware,
  capture data, and signal deferred processing; they never block, allocate,
  log, or run application state machines.

Runtime rules:

- The bare-metal cooperative superloop is the baseline; bare-metal supports a
  cooperative executor where approved and reports `FW_STATUS_NOT_SUPPORTED`
  for independent task semantics it cannot provide.
- RTOS environments provide native tasks, synchronization, events, queues, and
  software timers behind the same OS Interface contracts.
- Deferred ISR work is posted to OS Interface event/queue primitives; Manager
  runtime policy coordinates deferred-work order and job sequencing without
  duplicating the primitive mechanisms.
- OS Interface Time is the upper-layer time contract: 32-bit milliseconds,
  monotonic modulo 2^32, origin 0 at successful OS Time handle initialization
  (not in `OS_Lifecycle_Prepare`). The hardware timebase and RTOS tick mapping
  stay behind OS backend/platform implementations; time read is task- and
  ISR-safe and non-blocking when the backend declares it. Explicit timestamp
  parameters for devices (D-023) remain valid alongside OS Interface Time.
- Timeout convention: `timeout_ms = 0` attempts/checks once without waiting;
  `FW_WAIT_FOREVER` (`UINT32_MAX`) waits indefinitely; finite values use
  wrap-safe unsigned elapsed comparison.

Detailed context/blocking matrices, cooperative executor and RTOS lifecycles,
deferred ISR flows, timebase/timeout rules, and watchdog/reset/update policy
boundaries are defined in
[04-execution-model.md](04-execution-model.md). OS mechanism versus Manager
policy boundaries are defined in
[03-os-abstraction.md](03-os-abstraction.md) section 7.

## 8. Target repository layout and naming

### 8.1 Target layout overview

This is the target layout for the production architecture. Directories are
created when their implementation adds real content; the architecture baseline
creates no empty placeholder directories. Placement rules and the complete
tree are in [../05-repository-layout.md](../05-repository-layout.md).

```text
Framework/
├── Inc/
│   ├── app/ dev/ mng/        App_*, Dev_*, Mng_* public APIs
│   ├── common/               FW_* foundation, status, assert, timeout helpers
│   ├── hal/                  Hardware HAL Interface contracts (hal_<periph>.h)
│   └── os/                   OS Interface contracts (os_<module>.h), planned
└── Src/{app,common,dev,mng}/ Framework implementations (no Src/hal or Src/os)
Platform/
├── <VENDOR>/<FAMILY>/<MCU>/
│   ├── Driver/{Inc,Src}/     register-level drivers
│   ├── HAL/                  Hardware HAL backends and binding headers
│   ├── Startup/ System/ Linker/
├── OS/
│   ├── BareMetal/{Inc,Src}/  generic bare-metal OS backend + injected contracts
│   └── <ENV>/{Inc,Src}/      FreeRTOS, TizenRT, other approved OS backends
└── Integrations/<SDK>/       isolated hardware + vendor SDK/OS glue
BSP/<BOARD>/                  board constants and board initialization
Projects/<PRODUCT>/Src/       main.c composition root, model_defines.h, model_features.h
Tests/
├── Unit/                     host framework tests + fake HAL/OS ops
├── Contract/                 shared port conformance suites, planned
├── Platform/                 host-compiled platform driver/backend tests
└── Integration/<BOARD>/      target board/OS integration and HIL tests
```

### 8.2 Header organization and visibility

| Kind | Location | Visibility |
| ---- | -------- | ---------- |
| Framework public headers | `Framework/Inc/<layer>/` | Public contract; included only as the matrix allows |
| Framework private headers | `Framework/Src/<layer>/` beside the `.c` file | Module-private; never included outside the module |
| Hardware HAL interface headers | `Framework/Inc/hal/` | Public contract; Common-only includes |
| OS Interface headers | `Framework/Inc/os/` | Public contract; Common-only includes |
| Platform driver headers | `Platform/**/Driver/Inc/` | Platform-private; never included by `Framework/` |
| Platform HAL backend headers | `Platform/**/HAL/` | Binding headers for BSP and composition root; never Framework upper layers |
| Platform OS adapter headers | `Platform/OS/<ENV>/Inc/` | Binding headers for composition root; never Framework upper layers |
| Injected bare-metal contract headers | `Platform/OS/BareMetal/Inc/` | Composition root and platform primitive provider; never Framework |
| BSP headers | `BSP/<BOARD>/` | Composition root and BSP only |
| Project model configuration headers | `Projects/<PRODUCT>/Src/` | Selected project model configuration only (D-016/AR-17) |

Every public header is self-contained: it compiles alone, includes what it
uses, has a unique guard, and does not rely on include order (AR-08).

### 8.3 Type ownership and naming

Each type has exactly one owner; another layer's types are never redefined.

| Prefix | Owner | Examples |
| ------ | ----- | -------- |
| `FW_` | Common | `FW_Status_t`, `FW_WAIT_FOREVER`, `FW_ASSERT` |
| `HAL_` | Hardware HAL Interface | `HAL_GPIO_Pin_t`, `HAL_GPIO_Ops_t`, `HAL_GPIO_Handle_t` |
| `OS_` | OS Interface | `OS_Time_Ops_t`, `OS_Time_Handle_t`, `OS_Lifecycle_Ops_t`, `OS_Capabilities_t`, `OS_CAPABILITY_*` |
| `Dev_` | Device | `Dev_LED_t`, `Dev_Button_t` |
| `Mng_` | Manager | `Mng_System_t`, `Mng_Comm_t` |
| `App_` | Application | `App_Context_t`, `App_State_t` |
| `BSP_` | BSP | `BSP_LED_STATUS_PIN`, `BSP_Init` |
| `MODEL_` / `MODEL_FEATURE_` | Project model configuration | `MODEL_LED_COUNT`, `MODEL_FEATURE_USART_LOG` |
| `STM32F4_`, `STM32G4_`, `ESP32S3_` | Platform backends | `STM32F4_GPIO_Ops`, backend-private types |
| Driver-specific | MCU Driver | Imported register-level driver API |

Rules:

- Public function and type names carry a layer prefix (CR-16). Exported HAL
  ops tables use `<PLATFORM>_<Periph>_Ops`; exported OS ops tables use
  `OS_<Backend>_<Module>_Ops` and capability descriptors use
  `OS_<Backend>_Capabilities`.
- A public HAL header uses only `FW_*` and `HAL_*` types; an OS Interface
  header uses only `FW_*` and `OS_*` types; a Device public header uses only
  `FW_*`, `HAL_*`, `OS_*`, and `Dev_*` types.
- A public API never exposes a typedef whose definition requires a platform
  header.
- Status is not redefined per module: there is one `FW_Status_t`.
- Existing accepted naming (`HAL_*`, `FW_*`, `Dev_*`, `Mng_*`, `App_*`,
  `BSP_*`, `MODEL_*`, `FW_STATUS_NOT_SUPPORTED`) remains unchanged. Full
  conventions are in
  [../../standards/c/naming.md](../../standards/c/naming.md).

## 9. Quality gates and test levels

<a id="quality-gates"></a>

Four test tiers are part of the architecture:

| Tier | Location | Runs on | Uses | Verifies |
| ---- | -------- | ------- | ---- | -------- |
| Unit | `Tests/Unit/` | Host | Framework code + fake Hardware HAL and OS Interface ops | Device/manager/application logic, parsers, error paths, deterministic time; no sleeps or target headers |
| Contract | `Tests/Contract/` | Host and each backend | Shared conformance suite per Hardware HAL or OS port + fake and every backend | Handle/ops/status validation, `NOT_SUPPORTED` for NULL ops, capability bits versus ops behavior, timeout and wrap rules, ownership/static storage, init/failure states, documented context rules |
| Platform | `Tests/Platform/` | Host | Platform drivers and backends; local register structures or stubs | Driver helpers, register-local logic, platform HAL helpers; no production `main.c`, device/application logic, or hardware |
| Integration/HIL | `Tests/Integration/<BOARD>/` | Target board / CI + hardware | Framework + real platform HAL/OS backend + BSP + project | Timing, interrupts, electrical behavior, resource contention, reset/recovery, OS integration, HIL scenarios |

Rules:

- Production sources must not contain `#ifdef TEST`, test-only functions, or
  test-only dependencies. Substitution happens through ops tables and the
  composition root (AR-11, AR-14).
- Every Hardware HAL and OS Interface contract ships with fake ops for host
  tests and a shared contract suite. A backend is claimed supported only after
  its contract suite passes.
- Contract tests verify declared capability bits against actual ops behavior:
  a declared bit maps to supported behavior; a cleared bit maps to a NULL ops
  entry or `FW_STATUS_NOT_SUPPORTED`.
- Host verification uses the CMake/CTest path; CI runs the same commands as
  local development (BR-13). See [../04-build-system.md](../04-build-system.md)
  and [../../standards/cmake-conventions.md](../../standards/cmake-conventions.md).
- Milestone sequencing and per-module quality gates (interface reviewed before
  backend code, BSP/project updated, target verification, host/contract tests,
  docs and decision log updated, audit) are defined in
  [../08-roadmap.md](../08-roadmap.md).

## 10. Architecture invariants

These invariants are architecture acceptance criteria:

1. No file under `Framework/` includes `Platform/`, CMSIS, STM32, ESP32,
   vendor SDK, or RTOS/execution-environment headers.
2. No framework public header exposes an MCU-specific type, register address,
   pin/IRQ/DMA enum, vendor status/type, or RTOS/SDK type.
3. Hardware HAL Interface and OS Interface are independent ports; neither
   depends on the other; both depend only on Common.
4. Only the composition root binds a concrete backend to a Hardware HAL or OS
   Interface handle, before initialization; both port families are bound and
   initialized explicitly and binding is immutable afterwards.
5. Device code receives dependencies explicitly; it does not use singletons or
   global lookups.
6. No hidden initialization and no dynamic allocation by default; storage is
   caller-provided or static with documented lifetime.
7. Every fallible public API returns a status; errors are not swallowed;
   initialization failure leaves a documented state.
8. Capability limits are explicit: unsupported operations are NULL or return
   `FW_STATUS_NOT_SUPPORTED`; there is no `#ifdef` on MCU/RTOS in framework
   code and no silent fallback.
9. Every public API documents behavior, error contract, ownership/lifetime,
   lifecycle, Main/Task/ISR context, blocking, thread safety, and timeout
   rules.
10. Every port contract can be replaced by a fake in a host test; a backend is
    supported only after its contract suite passes; production code has no
    test hooks.
11. Public headers are self-contained; build files contain no absolute paths;
    build include visibility mirrors the dependency matrix.
12. A new MCU port changes only `Platform/`, `BSP/`, and `Projects/`; a new
    execution environment changes `Platform/OS/` (or
    `Platform/Integrations/<SDK>/`) unless an interface deficiency is
    explicitly accepted as architecture feedback.
13. Manager coordinates policy above OS Interface mechanisms and never
    includes Hardware HAL Interface, backends, MCU drivers/registers, or
    RTOS/SDK headers.

## 11. Related documents

- [02-hardware-abstraction.md](02-hardware-abstraction.md) — Hardware HAL
  Interface contract anatomy, binding, resource identity, timeouts, ISR rules,
  and backends.
- [03-os-abstraction.md](03-os-abstraction.md) — OS Interface modules,
  capability model, bare-metal injected seams, RTOS backend header rules, and
  mechanism/policy boundary.
- [04-execution-model.md](04-execution-model.md) — Main/Task/ISR contexts,
  blocking matrix, initialization lifecycle, cooperative and RTOS models,
  deferred ISR flow, and timebase/timeout rules.
- [05-architectural-decisions.md](05-architectural-decisions.md) — full
  decision log and ADR-01..12 crosswalk.
- [../05-repository-layout.md](../05-repository-layout.md) — complete target
  layout and placement rules.
- [../08-roadmap.md](../08-roadmap.md) — stable milestone sequence,
  dependencies, exit criteria, and open decisions.
- [../04-build-system.md](../04-build-system.md) — build environments, CMake
  target model, host tests, and CI.
- [../../rules/architecture-rules.md](../../rules/architecture-rules.md) —
  mandatory architecture rules AR-01..AR-17.
- [../../standards/hal-api-standard.md](../../standards/hal-api-standard.md) —
  HAL API style and checklist.
- [../../standards/error-handling.md](../../standards/error-handling.md) —
  framework status, validation, propagation, and timeout rules.
- [../../standards/cmake-conventions.md](../../standards/cmake-conventions.md) —
  target model, include scoping, and tests.
