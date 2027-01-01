# Architecture Rules

Mandatory. See
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md),
[../Documents/Architecture/02-hardware-abstraction.md](../Documents/Architecture/02-hardware-abstraction.md),
and
[../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
for rationale and examples.

## AR-01 — Dependencies flow one way

Application → Manager → Device → Hardware HAL Interface → Common. Application,
Manager, and Device may also depend on OS Interface contracts (execution
services), which depend only on Common and are parallel to Hardware HAL
Interface, not between Device and HAL. Platform hardware backends depend on
Hardware HAL Interface, the MCU Driver, Common, and platform-private helpers
owned by the same MCU platform (for example the provider timebase helper);
Platform OS adapters depend on OS Interface and Common. BSP depends on the MCU
HAL and board configuration. Projects compose any layer as the composition
root.

Manager MUST NOT include Hardware HAL Interface, HAL backends, MCU
drivers/registers, BSP headers, or RTOS/SDK headers; it uses Device API
services for hardware capabilities and OS Interface for execution services.
The generic bare-metal OS adapter may include only OS Interface, Common, its
own approved injected contract headers, and the selected provider capability
leaf header (capability bits only). Platform bare-metal primitive providers may
include platform driver/clock headers, their own platform header (including
their build-visible capability leaf header), approved injected contract
headers, and Common types. Platform hardware backends MUST NOT include or call
OS Interface contracts or RTOS/SDK APIs directly. Platform OS backend public
headers MUST NOT expose RTOS/SDK headers or types; RTOS/SDK headers are
confined to private `.c` files and private adapter headers. Platform
`Integrations/<SDK>/` glue is the only place where isolated vendor SDK coupling
may combine hardware provider and RTOS/SDK headers.

The reverse direction is forbidden. No cyclic dependencies between modules;
Hardware HAL and OS Interface must not depend on each other.

The single authoritative dependency matrix is
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md#dependency-matrix).
An include not allowed by that matrix is an architecture violation.

**Exception (D-016):** framework layers may include the selected project's
`model_defines.h` and `model_features.h` configuration headers only, as defined
in AR-17. No other header or logic under `Projects/` may be included from
`Framework/`.

**Check:** include graph, target link graph, review.

## AR-02 — Framework code must not include platform or vendor headers

No file under `Framework/` may include `Platform/`, CMSIS, STM32, ESP-IDF,
any vendor SDK header, or any RTOS/execution-environment SDK header (for
example FreeRTOS or TizenRT). This includes headers included transitively from
public framework headers. Platform OS adapter public headers MUST NOT include
RTOS/SDK headers or expose SDK types; see
[../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
section 6.

Project model configuration headers (`model_defines.h`, `model_features.h`) are
portable configuration contracts, not platform or vendor headers; they are
permitted only under AR-17 and must not expose MCU, platform, or vendor types.

**Check:** forbidden-include scan; CMake include scoping when available.

## AR-03 — No MCU-specific type or constant in a framework public API

Public framework headers must not expose:

- Vendor handle or register types (`GPIO_TypeDef`, `UART_HandleTypeDef`, ...).
- Port/pin/IRQ/DMA enum values from an MCU family.
- Register addresses, bit masks, clock-tree constants.
- Vendor status codes.
- RTOS/execution-environment SDK or vendor API types, handles, status codes, or
  macros (for example FreeRTOS or TizenRT types).

Use portable types and opaque context (`void *`) instead.

## AR-04 — Register access is confined to the platform layer

Only `Platform/**/Driver/` and `Platform/**/HAL/` may access peripheral
registers or MCU vendor SDK calls; RTOS/SDK calls are confined to
`Platform/OS/<Environment>/` private sources and `Platform/Integrations/<SDK>/`
glue. Application, Manager, and Device MUST NOT touch registers, CMSIS
intrinsics for peripherals, or NVIC configuration.

## AR-05 — Devices receive dependencies explicitly

A device MUST receive its Hardware HAL handles and OS Interface handles
together with portable resource identities explicitly through an initialization
function. It MUST NOT:

- Reach for a global singleton handle.
- Construct a backend handle itself.
- Include BSP headers to discover a pin.
- Include an application or manager header.

## AR-06 — BSP contains board wiring, not product behavior

`BSP/` may define board constants, pin maps, and board initialization. It MUST
NOT contain application state machines, protocol logic, or policy decisions.
A BSP may know the board and MCU; it must not know the product.

## AR-07 — Projects contain composition, not reusable logic

`Projects/<PRODUCT>/Src/main.c` is the composition root. It may order
initialization, bind backends, inject dependencies, and run the main loop. It
MUST NOT contain reusable drivers, protocol parsers, or business logic.
`Projects/<PRODUCT>/Src/model_defines.h` and `model_features.h` are compile-time
configuration values, not reusable logic; they follow AR-17. Product source and
configuration `.c`/`.h` files other than examples live under
`Projects/<PRODUCT>/Src/`; `Examples/` stays outside `Src/`.

## AR-08 — Public headers are self-contained

Every public header:

- Compiles when included alone.
- Includes every header it uses.
- Does not depend on include order.
- Has a unique header guard.
- Does not expose internal implementation details.

## AR-09 — Hardware HAL and OS Interface binding happens once, at the composition root

Every Hardware HAL and OS Interface handle's `ops` and `context` are assigned
at the composition root before initialization and are not changed afterward.
The injected bare-metal provider contexts and callbacks follow the same rule:
binding is pure assignment before initialization with no activation. Dynamic
lookup, name-based registration, and rebinding of live handles are forbidden
unless a decision-log entry explicitly designs them.

## AR-10 — Platform backends implement contracts; they do not extend them

A platform hardware backend implements the operations defined by the Hardware
HAL Interface for its MCU; a platform OS adapter implements the operations
defined by the OS Interface for its execution environment. They MUST NOT
include Device, Manager, Application, or BSP headers, and they MUST NOT add
hidden public APIs that upper layers call directly.

Backend-specific operations that no portable contract needs remain private to
the platform.

## AR-11 — Hardware HAL and OS Interface contracts must be fakeable

Every Hardware HAL and OS Interface contract MUST be replaceable by a fake ops
table in a host test. Production code MUST NOT contain `#ifdef TEST`,
test-only functions, or test-only dependencies.

## AR-12 — Interface changes are repository-wide changes

A change to a public Hardware HAL, OS Interface, Device, or Manager API MUST
update:

- Every platform backend implementing it.
- Every fake used in tests.
- Every call site.
- The relevant document and, for architecture-level changes, the
  [decision log](../Documents/Architecture/05-architectural-decisions.md).

An interface is not "done" while one backend still implements the old version.

## AR-13 — New cross-layer dependencies require a decision

Adding a dependency not allowed by the matrix in
[../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md#dependency-matrix)
requires a
[decision-log](../Documents/Architecture/05-architectural-decisions.md) entry
with rationale, consequences, and an end milestone if temporary. Informal
exceptions are architecture violations.

## AR-14 — Tests must not change production behavior

Unit tests exercise production code through its public API and injected fakes.
Integration tests may use platform code, but production sources MUST NOT be
compiled differently for tests. Test-only build flags may not alter framework
logic.

## AR-15 — Share code only after compatibility is proven

Code moves to `Platform/Common/` or a family `Common/` directory only when:

1. The behavior is the same on at least two supported targets.
2. The shared code has no per-MCU conditional compilation.
3. Its memory layout, runtime, and error behavior are compatible.
4. Tests or hardware evidence cover every target that uses it.
5. Ownership and promotion are documented.

Sharing only because two MCUs use the same CPU core, vendor, or product family
is forbidden. The default location for new code is the exact MCU directory.
Runtime sharing (`syscalls.c`, `sysmem.c`, retarget) additionally requires
compatible heap and I/O behavior; GCC/Newlib runtime does not imply a Keil
runtime.

## AR-16 — Third-party platform files are provenance-tracked

Every vendor, SDK, CMSIS, startup, linker, or runtime file added under
`Platform/` MUST be recorded in `Platform/THIRD_PARTY.md` in the same change,
with its source, version, modifications, and license status.

Vendor code stays separate from framework-owned platform backends. It MUST NOT
be edited without recording the modification and its reason, and it MUST NOT be
mistaken for code owned by this project.

**Check:** manifest diff review; file provenance review.

## AR-17 — Project model configuration headers

Compile-time product configuration uses two project-owned headers selected by
the build target:

- `Projects/<PRODUCT>/Src/model_defines.h` defines the required `MODEL_*`
  values and includes `common/model_defines_base.h` after its values.
- `Projects/<PRODUCT>/Src/model_features.h` defines the required
  `MODEL_FEATURE_*` boolean flags and includes `model_defines.h` and
  `common/model_features_base.h`.

Rules:

- The base headers under `Framework/Inc/common/` declare and validate the
  contract with `#error` checks; required values have no silent defaults.
- Project headers contain portable scalar configuration macros only. They MUST
  NOT include platform, vendor, BSP, or other project headers, expose MCU
  types, pins, or registers, or contain logic.
- Framework code includes only `"model_defines.h"` and/or
  `"model_features.h"`; it MUST NOT `#if` on a project name or board name.
- Platform, HAL backend, and BSP targets MUST NOT include project model
  configuration headers or receive the project configuration include path.
- Each build target selects exactly one `Projects/<PRODUCT>/Src/` include
  directory and defines `EF_EXPECTED_PROJECT_ID`; the base header requires
  `MODEL_PROJECT_ID` to match it.
- Host tests use an explicit host configuration (for example
  `Projects/HOST_TEST/Src/`) through the same contract.

**Check:** build target include paths, header contract validation, review.

## Enforcement status

Review-enforced now. Mechanical checks (include scan, dependency graph, target
isolation) are planned for M4 and CI. See [README.md](README.md#enforcement).
