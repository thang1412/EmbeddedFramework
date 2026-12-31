# 02 — Layer Dependencies

- **Status:** Accepted baseline
- **Scope:** Every source and header in the repository
- **Normative rules:** [../rules/architecture-rules.md](../rules/architecture-rules.md)
- **Related:** [01-architecture.md](01-architecture.md), [03-hal-design.md](03-hal-design.md)

## 1. Dependency matrix

Rows may include headers from columns marked **Allowed**. Columns marked
**Forbidden** are architecture violations even if the compiler accepts them.

| Layer                  | Allowed includes                                  | Forbidden includes                                  |
| ---------------------- | ------------------------------------------------- | --------------------------------------------------- |
| Application            | Manager API, Device API, OS Interface, Common     | HAL backends, MCU drivers, CMSIS, BSP internals, RTOS/SDK APIs |
| Manager                | Device API, OS Interface, Common                  | HAL backends, MCU drivers, Application, BSP, RTOS/SDK APIs |
| Device                 | HAL Interface, OS Interface, Common               | Manager, Application, BSP, Platform, MCU drivers, RTOS/SDK APIs |
| HAL Interface          | Common                                            | Everything else                                     |
| OS Interface           | Common                                            | Hardware HAL, Platform, vendor/RTOS APIs            |
| HAL implementation     | HAL Interface, MCU Driver, Common, its own private headers | Device, Manager, Application, BSP, Project, OS Interface |
| OS backend adapter     | OS Interface, Common, its own private headers     | Device, Manager, Application, BSP, RTOS/SDK APIs in public headers |
| MCU Driver             | CMSIS, MCU registers, its own headers             | Framework layers, Device, Manager, Application      |
| BSP                    | HAL Interface, MCU HAL implementation, board configuration | Device, Manager, Application               |
| Project / main         | Any layer (composition root)                      | — (but keep it thin)                                |
| Tests                  | Code under test, fakes, test framework            | Production `main.c`; test hooks in production code  |

**Project model configuration contract (D-016 / AR-17).** Every framework layer
may include only the selected project's `model_defines.h` and
`model_features.h` as portable compile-time configuration. Platform, MCU driver,
HAL backend, and BSP code MUST NOT include them or receive the project
configuration include directory. The headers must contain scalar macros only
and must not include platform, vendor, BSP, or other project headers.

## 2. What each boundary means

### 2.1 HAL Interface boundary

`Framework/Inc/hal/` defines contracts. It may include `Framework/Inc/common/`
only. It must not include:

- `stm32f446xx.h`, `stm32f4xx_hal.h`, any CMSIS header.
- Any header from `Platform/`.
- Any board header from `BSP/`.

It must not mention:

- GPIO port names (`GPIOA`, `GPIOB`), STM32 pin enums, NVIC IRQ numbers,
  register names, DMA stream numbers, ESP32 GPIO matrix concepts.
- Vendor status types or vendor handle types.

If an interface needs a board-specific value, it receives it through a
platform-neutral parameter or an opaque pin/resource identity.

### 2.1a OS Interface boundary

`Framework/Inc/os/` defines execution-service contracts (Task/Executor, Time,
Sync, Event, Queue, Timer, Critical Section, capability) and may include
`Framework/Inc/common/` only. It must not include Hardware HAL contracts,
platform/vendor headers, or RTOS/SDK headers. OS Interface is parallel to
Hardware HAL, not layered between Device and HAL. Adapters live under
`Platform/OS/<ENV>/`; isolated `Platform/Integrations/<SDK>/` glue may depend
on both hardware and OS SDKs when a vendor SDK requires coupling. Exact
contract modules, prefixes, and capability representation are fixed by the
architecture baseline milestone.

### 2.2 Device boundary

A device may include:

```c
#include "hal_gpio.h"
#include "common/common_status.h"
```

A device must not include:

```c
#include "stm32f446xx_gpio_driver.h"   /* MCU leak */
#include "bsp_nucleo_f446re.h"         /* board leak */
#include "app.h"                       /* upward dependency */
```

The board pin is passed to `Dev_<X>_Init` by the composition root. The device
stores it and passes it back to the HAL. It never interprets it.

### 2.3 Manager boundary

A manager coordinates device, OS Interface, and Common contracts. It must not
include HAL backends, platform drivers, BSP headers, or RTOS/SDK headers. If a
manager needs a hardware capability, the capability must be exposed through a
device API or a Common contract; execution services come through OS Interface
contracts. Manager runtime policy must not duplicate generic event queue,
scheduler, timer, or critical-section mechanisms implemented by OS backends.

### 2.4 Platform boundary

Platform code implements the HAL contracts. A backend may include its own MCU
driver headers, CMSIS, and the HAL interface. It must not include Device,
Manager, Application, or BSP headers. The dependency is inverted: the platform
depends on the interface, not the other way around.

```text
   Device  --->  HAL Interface  <---  Platform backend  --->  MCU Driver
```

### 2.5 BSP boundary

The BSP is allowed to know the board and the MCU family. It may include the HAL
interface and the platform backend because it maps board pins to backend
resources. It must not include Device, Manager, or Application headers, and it
must not contain product behavior.

BSP headers expose board constants and board initialization helpers, not
reusable logic. A board constant is prefixed `BSP_`.

### 2.6 Project boundary

`Projects/<PRODUCT>/Src/main.c` is the composition root. It is allowed to include
everything it wires: platform backend, BSP, devices, managers, application.
That does not make it a good place for logic. Keep it to:

- Initialization order.
- Handle/backend binding.
- Dependency injection into devices, managers, and application.
- The superloop or RTOS entry.

If `main.c` grows business logic, that logic belongs in a manager or the
application.

The project also owns `Src/model_defines.h` and `Src/model_features.h` under
`Projects/<PRODUCT>/` (D-016). These files are compile-time configuration, not
reusable logic: they define every required `MODEL_*` value and
`MODEL_FEATURE_*` flag and include the base contract headers after the values.
Each build target selects exactly one `Projects/<PRODUCT>/Src/` configuration
directory and defines `EF_EXPECTED_PROJECT_ID`; the base header rejects a
mismatching `MODEL_PROJECT_ID`. Host tests use an explicit host configuration
under `Projects/HOST_TEST/Src/`. Project source such as `main.c`, model
headers, and other product `.c`/`.h` files live under `Src/`; `Examples/` stays
outside `Src/`.

## 3. Type ownership

Each type has exactly one owner. Do not redefine another layer's types.

| Type / prefix        | Owner                    | Examples                                                        |
| -------------------- | ------------------------ | --------------------------------------------------------------- |
| `FW_*`               | Common                   | `FW_Status_t`, portable scalar helpers                          |
| `HAL_*`              | HAL Interface            | `HAL_GPIO_Handle_t`, `HAL_GPIO_Ops_t`, `HAL_GPIO_Pin_t`         |
| `Dev_*`              | Device                   | `Dev_LED_t`, `Dev_Button_t`                                     |
| `Mng_*`              | Manager                  | `Mng_System_t`, `Mng_Comm_t`                                    |
| `App_*`              | Application              | `App_Context_t`, `App_State_t`                                  |
| `BSP_*`              | BSP                      | `BSP_LED_STATUS_PIN`, `BSP_Button_Init`                         |
| `MODEL_*` / `MODEL_FEATURE_*` | Project model configuration | `MODEL_LED_COUNT`, `MODEL_FEATURE_USART_LOG` |
| `STM32F4_*`          | STM32F4 platform         | `STM32F4_GPIO_Ops`, backend-private types                       |
| Driver-specific      | MCU Driver               | Existing register-level driver API, refactored per module       |

Rules:

- A public HAL header may use only `FW_*` and `HAL_*` types in its signatures.
- A Device public header may use only `FW_*`, `HAL_*`, and `Dev_*` types.
- A public API never exposes a typedef whose definition requires a platform
  header.
- Status enums are not redefined per module. There is one framework status type.

## 4. Header organization

| Kind                       | Location                                      | Visibility                                    |
| -------------------------- | --------------------------------------------- | --------------------------------------------- |
| Framework public headers   | `Framework/Inc/<layer>/`                      | Included by upper layers and platform code     |
| Framework private headers   | `Framework/Src/<layer>/` beside the `.c` file | Module-private; never included outside the module |
| HAL interface headers      | `Framework/Inc/hal/`                          | Public contract                               |
| OS interface headers       | `Framework/Inc/os/`                           | Public contract                               |
| Platform driver headers    | `Platform/**/Driver/Inc/`                     | Platform-private; never included by Framework  |
| Platform HAL headers       | `Platform/**/HAL/`                            | BSP, composition root, platform; never Framework upper layers |
| Platform OS adapter headers | `Platform/OS/<ENV>/`                         | Composition root and OS backend; never Framework upper layers |
| BSP headers                | `BSP/<BOARD>/`                                | Composition root and BSP only                 |

Every public header is self-contained: it compiles on its own, includes what it
uses, and has a header guard. Do not rely on include order.

## 5. Enforcement

Dependencies are enforced in three layers of defense:

### 5.1 Build graph

CMake targets scope include directories (host targets in M4, STM32 targets
later):

```text
framework_headers      INTERFACE Framework/Inc (public headers only)
framework_model_config INTERFACE selected Projects/<PROJECT>/Src + EF_EXPECTED_PROJECT_ID
framework_core         PUBLIC    framework_headers, framework_model_config
test_fakes             PUBLIC    framework_headers (Tests/Unit include)
test_<unit>            PRIVATE   framework_core, framework_headers, test_fakes

platform_stm32f4       PUBLIC    framework_headers
                       PRIVATE   Platform/STM32/STM32F4/STM32F446RE/Driver/Inc
                       PRIVATE   Platform/STM32/STM32F4/STM32F446RE/HAL
bsp_nucleo_f446re      PRIVATE   platform + BSP
app_nucleo_f446re      PRIVATE   framework_core + project + BSP + platform
                                 (composition root only)
```

Platform links `framework_headers`, not the `framework_core` implementation.
Because framework targets never receive platform include directories, a framework
include of a platform header fails to compile. This is the primary mechanical
enforcement.

For model configuration, CMake requires `EF_PROJECT`, validates both model
headers and parses exactly one `MODEL_PROJECT_ID` into `EF_EXPECTED_PROJECT_ID`.
Only `framework_core` and test consumers linked through `framework_model_config`
receive the selected `Projects/<PRODUCT>/Src` include directory and compile
definition; platform, BSP, `framework_headers`, and platform driver host tests
never receive it.

### 5.2 CI checks (planned)

- Forbidden-include scan over `Framework/`: `stm32`, `cmsis`, `esp_`, `driver/`,
  RTOS/SDK headers (for example `freertos`, `tizenrt`).
- Include-graph extraction and layer-cycle detection.
- Build matrix: host tests (GCC), cross build (GCC Arm), optional ARMClang.
- Public header self-containment check: compile each public header alone.

The checker will live under `Tools/` and run in CI. It complements the build
graph; it does not replace code review.

### 5.3 Review checklist

Every pull request touching more than one layer answers:

- [ ] Does any new include cross a forbidden boundary?
- [ ] Did a platform type, constant, or header leak into `Framework/`?
- [ ] Is the new dependency necessary, or can it be passed as a parameter?
- [ ] Is the dependency direction consistent with the matrix?
- [ ] If a boundary changed, is the change recorded in the decision log?

## 6. Exceptions

There are no standing exceptions. A temporary exception requires:

1. A documented reason and an end date/milestone.
2. An entry in [07-decision-log.md](07-decision-log.md).
3. A rule-compliant alternative if one exists.

All project-owned driver code follows the coding standard and is never exempt
from the architecture boundary. Third-party vendor files recorded in
`Platform/THIRD_PARTY.md` may keep their upstream style; they may not leak MCU
headers into `Framework/`.

> Third-party code may keep its upstream style; it may not leak MCU headers into `Framework/`.

## 7. Common violations and fixes

| Violation                                                        | Fix                                                           |
| ---------------------------------------------------------------- | ------------------------------------------------------------- |
| Device includes BSP header for a pin                             | Pass `HAL_GPIO_Pin_t` through `Dev_*_Init`                    |
| HAL header includes `stm32f446xx.h`                              | Move the type/definition behind `void *context` or an opaque handle |
| Application calls `STM32F4_GPIO_Write`                           | Call the HAL/Device API; bind the backend only in `main.c`    |
| Manager includes a driver header                                 | Add the capability to a Device API or Common contract        |
| Device reads a global handle                                     | Receive the handle as an init parameter                       |
| BSP contains a product state machine                             | Move behavior to Application; keep BSP to wiring              |
| Two modules define `Status_t`                                    | Use the single Common status type                             |
| Header requires another header to be included first              | Make the header self-contained                                 |

## 8. Relationship to the layer table

This document refines — and does not silently replace — the dependency table in
[01-architecture.md](01-architecture.md). If the two documents disagree, the
stricter rule wins until the conflict is resolved and both are updated.
