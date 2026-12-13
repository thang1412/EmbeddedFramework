# Architecture Rules

Mandatory. See [../Documents/01-architecture.md](../Documents/01-architecture.md)
and [../Documents/02-layer-dependencies.md](../Documents/02-layer-dependencies.md)
for rationale and examples.

## AR-01 — Dependencies flow one way

Application → Manager → Device → HAL Interface → Common. Platform HAL depends
on HAL Interface and the MCU Driver. BSP depends on the MCU HAL and board
configuration. Projects compose any layer as the composition root.

The reverse direction is forbidden. No cyclic dependencies between modules.

**Check:** include graph, target link graph, review.

## AR-02 — Framework code must not include platform or vendor headers

No file under `Framework/` may include `Platform/`, CMSIS, STM32, ESP-IDF, or
any vendor SDK header. This includes headers included transitively from public
framework headers.

**Check:** forbidden-include scan; CMake include scoping when available.

## AR-03 — No MCU-specific type or constant in a framework public API

Public framework headers must not expose:

- Vendor handle or register types (`GPIO_TypeDef`, `UART_HandleTypeDef`, ...).
- Port/pin/IRQ/DMA enum values from an MCU family.
- Register addresses, bit masks, clock-tree constants.
- Vendor status codes.

Use portable types and opaque context (`void *`) instead.

## AR-04 — Register access is confined to the platform layer

Only `Platform/**/Driver/` and `Platform/**/HAL/` may access peripheral
registers or vendor SDK calls. Application, Manager, and Device MUST NOT touch
registers, CMSIS intrinsics for peripherals, or NVIC configuration.

## AR-05 — Devices receive dependencies explicitly

A device MUST receive its HAL handles and portable resource identities through
an initialization function. It MUST NOT:

- Reach for a global singleton handle.
- Construct a backend handle itself.
- Include BSP headers to discover a pin.
- Include an application or manager header.

## AR-06 — BSP contains board wiring, not product behavior

`BSP/` may define board constants, pin maps, and board initialization. It MUST
NOT contain application state machines, protocol logic, or policy decisions.
A BSP may know the board and MCU; it must not know the product.

## AR-07 — Projects contain composition, not reusable logic

`Projects/<PRODUCT>/main.c` is the composition root. It may order
initialization, bind backends, inject dependencies, and run the main loop. It
MUST NOT contain reusable drivers, protocol parsers, or business logic.

## AR-08 — Public headers are self-contained

Every public header:

- Compiles when included alone.
- Includes every header it uses.
- Does not depend on include order.
- Has a unique header guard.
- Does not expose internal implementation details.

## AR-09 — HAL binding happens once, at the composition root

A HAL handle's `ops` and `context` are assigned before initialization and are
not changed afterward. Dynamic lookup, name-based registration, and rebinding of
live handles are forbidden. Unless a decision-log entry explicitly designs them.

## AR-10 — Platform backends implement contracts; they do not extend them

A platform HAL backend implements the operations defined by the HAL interface
for its MCU. It MUST NOT include Device, Manager, Application, or BSP headers,
and it MUST NOT add hidden public APIs that upper layers call directly.

Backend-specific operations that no portable contract needs remain private to
the platform.

## AR-11 — HAL interfaces must be fakeable

Every HAL contract MUST be replaceable by a fake ops table in a host test.
Production code MUST NOT contain `#ifdef TEST`, test-only functions, or
test-only dependencies.

## AR-12 — Interface changes are repository-wide changes

A change to a public HAL/Device/Manager API MUST update:

- Every platform backend implementing it.
- Every fake used in tests.
- Every call site.
- The relevant document and, for architecture-level changes, the decision log.

An interface is not "done" while one backend still implements the old version.

## AR-13 — New cross-layer dependencies require a decision

Adding a dependency not allowed by the matrix in
[../Documents/02-layer-dependencies.md](../Documents/02-layer-dependencies.md)
requires a decision-log entry with rationale, consequences, and an end
milestone if temporary. Informal exceptions are architecture violations.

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

## Enforcement status

Review-enforced now. Mechanical checks (include scan, dependency graph, target
isolation) are planned for M4 and CI. See [README.md](README.md#enforcement).
