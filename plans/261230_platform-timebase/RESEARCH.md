# M5-A Decision Research — Platform Timebase

- **Date:** 2026-12-31
- **Status:** Research input for P0; recommendations are proposals pending maintainer approval.
- **Parent plan:** [PLAN.md](PLAN.md)
- **Scope:** M5-A platform monotonic timebase contract, timeout convention, STM32F446RE timer ownership, and the related roadmap/execution-environment decisions.

This note records the option analysis behind the P0 decisions. No production source
has been changed; accepted decisions are promoted to the decision log and official
documents during implementation.

## 1. Decision summary

| ID | Decision | Recommended choice | Alternatives considered |
| -- | -------- | ------------------ | ----------------------- |
| D1 | Where the timebase contract lives | `Framework/Inc/hal/hal_timebase.h` with `HAL_Timebase_*` types and an ops table/handle | Common `FW_Timebase_*` contract; Device wrapper; new OS-abstraction family |
| D2 | Contract operations | `init(void *context)` and `get_ms(void *context, uint32_t *now_ms)`; `FW_Status_t` returns; handle-first dispatch, context-first ops | Infallible `uint32_t` getter; raw tick/us ops; configurable struct; callback |
| D3 | Time unit, origin, wrap | 1 ms `uint32_t` milliseconds; origin 0 at successful `init`; wraps modulo 2^32 ms (~49.7 days); unsigned-subtraction deadline helpers | 32-bit microsecond ticks (~71.6 min wrap); 64-bit public API; raw timer counts |
| D4 | STM32F446RE timer resource | TIM7 basic 16-bit timer on APB1, dedicated IRQ 55, 1 ms update ISR | TIM6 (shared DAC vector); TIM2/TIM5 (32-bit general purpose); SysTick |
| D5 | Initialization, ownership, concurrency | Single platform instance; init once after clock init; re-init returns `FW_STATUS_BUSY`; `get_ms` task/ISR-safe with a short critical section; reserve TIM7 in platform docs/TIM HAL | SysTick; multi-instance timebase; unsynchronized shared counter |
| D6 | `timeout_ms` convention | `0` = attempt/check once with no waiting; `UINT32_MAX` via `FW_WAIT_FOREVER` = wait indefinitely; finite timeout uses wrap-safe elapsed check | `0` = forever; per-HAL private constants; signed deadline arithmetic |
| D7 | Manager-layer access path | Keep the HAL interface; do not change the Manager include matrix in M5-A; resolve M7-A access by injected time source/timestamp or a separate approved decision | Manager including `HAL_` now; adding an OS abstraction layer now |
| D8 | OS abstraction and TizenRT scope | Keep D-037/D-038: OS abstraction only for a concrete second execution environment; TizenRT evaluation is a separate, time-boxed M9-C activity on QEMU/upstream-supported board | Adding OS wrappers now; treating TizenRT as an ESP32 HAL backend; assuming ESP32-S3 support |

## 2. Local evidence and clock math

- [BSP/NUCLEO_F446RE/bsp_nucleo_f446re.h](../../BSP/NUCLEO_F446RE/bsp_nucleo_f446re.h)
  and D-020 configure 8 MHz HSE bypass, 168 MHz SYSCLK/HCLK, APB1 42 MHz
  (`/4`), and APB2 84 MHz (`/2`). The clock HAL validates and reads back those
  frequencies; `STM32F4_ClockInit` requires SYSCLK on HSI and no peripheral
  clock enabled before it runs.
- STM32F446 APB1 timer clock is twice PCLK1 when the APB1 prescaler is not 1:
  `2 × 42 MHz = 84 MHz`. Verify `RCC_DCKCFGR.TIMPRE` (timer clock doubling
  control) and its reset/default value against RM0390 during P0; the current
  clock API does not document changing it. Update the calculation if the
  selected timer clock differs.
- Basic timer update frequency is
  `f_UPDATE = f_TIMxCLK / ((PSC + 1) × (ARR + 1))`. From 84 MHz, `PSC = 83`
  gives a 1 MHz counter and `ARR = 999` gives exactly 1 kHz (1 ms update):
  `84,000,000 / (84 × 1000) = 1000 Hz`.
- Local startup/device headers confirm:
  - `TIM6_DAC_IRQHandler` / IRQ 54 is shared by TIM6 global and DAC1/DAC2
    underrun interrupts.
  - `TIM7_IRQHandler` / IRQ 55 is dedicated to TIM7.
  - Both GCC and ARMClang startup tables define weak handlers for both vectors.
- `stm32f446xx_tim_driver.c`: `TIM_Init` enables the peripheral clock, stops
  and clears the timer, programs PSC/ARR, and generates an update event while
  leaving `CEN` clear. `TIM_InterruptControl`, `TIM_RegisterCallback`,
  `TIM_CounterControl`, and `TIM_UpdateInterruptHandler` provide the update
  interrupt and acknowledge path; `NVIC_IRQInterruptConfig` and
  `NVIC_IRQPriorityConfig` configure the vector.
- D-031 records TIM2/TIM5 as the only 32-bit timer instances; TIM6/TIM7 and the
  other general-purpose/advanced instances are 16-bit for ARR/CCR. TIM2/TIM5
  are on APB1 and have four capture/compare channels used by future TIM/PWM
  work.
- `stm32f446xx_common_driver.c`: `SysTick_Init`, `SysTick_DelayMs`, and
  `SysTick_DelayUs` reprogram and stop SysTick; existing integration tests use
  them. D-028 states that these helpers are caller-owned, not a general system
  timebase, and must not conflict with a future HAL timebase or RTOS tick.
- `HAL_Timebase` follows the existing `HAL_GPIO` contract style in
  `Framework/Inc/hal/hal_gpio.h` and the HAL API standard (handle validation,
  NULL op -> `FW_STATUS_NOT_SUPPORTED`, backend context first, host fake).

## 3. Detailed rationale

### D1 — Contract location

**Recommended:** `Framework/Inc/hal/hal_timebase.h` with `HAL_Timebase_Ops_t`,
`HAL_Timebase_Handle_t`, and inline dispatch helpers.

- Matches D-002/D-023/D-028, which already describe a HAL timebase contract
  and a platform backend.
- Keeps the standard HAL anatomy (const ops table, `{ ops, context }` handle,
  fake in `Tests/Unit/`) and lets a future RTOS/environment backend implement
  the same contract in M9-B without changing callers.
- Device and platform layers may include HAL Interface contracts under the
  existing dependency matrix; the composition root binds the handle.
- M5-A does not require a Manager dependency on HAL Interface. M7-A can decide
  whether runtime services receive a timestamp/source through Manager APIs or
  request a narrow matrix decision when the concrete need is designed (D7).

**Rejected for now:**

- Common `FW_Timebase`: would blur the HAL Interface boundary and contradict
  D-002; Common should stay a dependency-free foundation.
- Device wrapper: adds a fake device around a platform service before any
  device needs it.
- New OS-abstraction contract family: D-037 defers it until a concrete second
  execution environment exists.

### D2 — Ops and dispatch shape

**Recommended:**

```c
typedef struct
{
    FW_Status_t (*init)(void *context);
    FW_Status_t (*get_ms)(void *context, uint32_t *now_ms);
} HAL_Timebase_Ops_t;
```

- `init` is explicit and fallible; it starts/validates the singleton hardware
  timebase. `get_ms` returns status plus an output timestamp; output is written
  only on success.
- Dispatch validates `handle`, `handle->ops`, and `now_ms` (NULL ->
  `FW_STATUS_INVALID_PARAM`); a NULL op returns `FW_STATUS_NOT_SUPPORTED`.
- `init` is task-context only, called once at startup after clock
  initialization. A second successful-ownership attempt returns
  `FW_STATUS_BUSY`; failed initialization rolls back to a documented
  uninitialized/safe state.
- `get_ms` is task- and ISR-safe, non-blocking, and read-reentrant. Calling it
  before successful initialization returns `FW_STATUS_ERROR` and does not
  modify the output; backend behavior is documented.
- Defer `get_us`/raw ticks until a concrete consumer requires them; the ops
  table can append entries later (HAL design section 12). A single `get_ms`
  operation is enough for `timeout_ms`, timers, and the M7-A millisecond
  scheduler.

### D3/D6 — Units, wrap, and timeout convention

**Recommended:**

- Use 1 ms units. Every HAL `timeout_ms` consumer needs milliseconds;
  microsecond timing stays with the low-level timing/peripheral contract when a
  concrete use case arrives.
- `HAL_Timebase_GetMs` returns milliseconds since successful initialization
  (origin 0). It is monotonic non-decreasing and wraps modulo 2^32 ms
  (49.71 days). Absolute value is not an epoch; callers compare deltas with
  unsigned arithmetic.
- Add Common helpers in `Framework/Inc/common/common_time.h` (recommended
  extension to the M5-A plan, pending approval):

  ```c
  #define FW_WAIT_FOREVER UINT32_MAX

  static inline uint32_t FW_TimeElapsedMs(uint32_t start_ms, uint32_t now_ms)
  {
      return (uint32_t)(now_ms - start_ms);
  }

  static inline bool FW_TimeReached(uint32_t start_ms,
                                    uint32_t now_ms,
                                    uint32_t timeout_ms)
  {
      if (timeout_ms == FW_WAIT_FOREVER)
      {
          return false;
      }

      return FW_TimeElapsedMs(start_ms, now_ms) >= timeout_ms;
  }
  ```

  Names/final placement follow the coding standard. Shared helpers avoid
  divergent timeout checks in every HAL backend and are host-testable without
  hardware. The arithmetic uses unsigned modulo subtraction, avoiding signed
  casts and implementation-defined conversions (CR-17).
- Framework-wide timeout convention (documented in the HAL API and error
  handling standards during implementation):
  - `timeout_ms == 0`: do not wait; attempt/check once and return immediately
    (`FW_STATUS_TIMEOUT` if not complete).
  - `timeout_ms == FW_WAIT_FOREVER` (`UINT32_MAX`): wait indefinitely; the
    operation may still fail with another status.
  - `0 < timeout_ms < UINT32_MAX`: wait until completion or elapsed time
    reaches `timeout_ms`, then return `FW_STATUS_TIMEOUT`.
- A finite timeout interval must be shorter than the 2^32 ms wrap period;
  `UINT32_MAX` is reserved for forever and never compared as a finite elapsed
  value. Host tests cover 0, 1, finite boundary, `FW_WAIT_FOREVER`, and wrap
  across `0xFFFFFFFF -> 0`.

### D4/D5 — STM32F446RE timer and backend

**Recommended:** reserve TIM7 as the platform timebase, configured as a 1 ms
update-interrupt tick.

Why TIM7:

- Basic 16-bit timer on APB1 at 84 MHz; `PSC = 83`, `ARR = 999` gives exact
  1 kHz from the documented clock tree.
- Dedicated IRQ 55 (`TIM7_IRQHandler`), avoiding the TIM6/DAC shared vector
  and future DAC underrun handling.
- No capture/compare channels, so TIM2/TIM5 (32-bit general purpose) and the
  PWM/capture-capable timers stay available to M6 TIM HAL and product use.
- Separate from SysTick, so existing `SysTick_DelayMs/Us` integration-test
  helpers continue to work as caller-owned wall-clock helpers and do not race
  the timebase. A target test can compare the timebase delta against
  `SysTick_DelayMs(1000)` and exercise coexistence directly.
- 1 kHz update ISR cost is small relative to 168 MHz, and `TIM_Init` plus
  `TIM_UpdateInterruptHandler` already provide the register-level sequence.

Implementation notes (to be finalized in P0/P2):

- Backend files under
  `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_timebase.{h,c}`;
  export `STM32F4_Timebase_Ops`; document singleton context/ownership and the
  platform header boundary.
- `init` validates/initializes TIM7 through the TIM driver and NVIC helpers
  after `STM32F4_ClockInit`; use the dedicated IRQ vector and a documented
  NVIC priority constant. ISR acknowledges UIF through the TIM driver and
  increments a 32-bit millisecond counter.
- Protect the 32-bit tick counter read with the platform driver critical
  section (`Driver_EnterCriticalSection`/`ExitCriticalSection`) so task/ISR
  access satisfies CR-08; `volatile` alone is not synchronization. Document
  interrupt-mask latency behavior: an update event that arrives while
  interrupts are masked can be coalesced by hardware, so timebase accuracy
  assumes interrupts are not masked across many update periods.
- Reserve TIM7 in the platform README and in the M6 TIM HAL resource rules;
  TIM6/TIM2/TIM5 remain available subject to their own allocation rules.
- Host tests cover dispatch/validation/status and the common time helpers;
  target integration test covers monotonic progression, wrap-safe timeout
  math, timer initialization/coexistence, and documented accuracy tolerance.

**Rejected:**

- **TIM6:** basic timer behavior is adequate, but IRQ 54 is shared with DAC
  underrun; TIM7 has a cleaner dedicated vector.
- **TIM2/TIM5 as a free-running microsecond counter:** consumes a 32-bit
  general-purpose timer with four capture/compare channels, and a 1 MHz 32-bit
  counter wraps in ~71.6 minutes with a non-power-of-two millisecond
  discontinuity; a 64-bit software extension or 1 kHz ISR is still needed.
- **SysTick:** existing helpers reconfigure/stop it and integration tests
  depend on them (D-028); using it would create a hidden conflict.
- **Callbacks from the tick ISR in M5-A:** no consumer exists yet; M7-A owns
  event/scheduler/watchdog policy and can build on `get_ms` without coupling
  the timebase contract to Manager services.

### D7/D8 — Manager access, OS abstraction, and TizenRT

- Keep D-037/D-038 as accepted direction. M5-A should not add a speculative OS
  abstraction layer or a new Manager dependency. M7-A can design its runtime
  API to receive a timestamp/time source from composition or make a narrow
  dependency decision when a concrete scheduler/watchdog contract is written.
- TizenRT remains an execution environment/platform SDK, not an MCU HAL
  backend. Upstream support verified in the research for D-037 lists
  ESP32-DevKitC, ESP-WROVER-KIT, STM32F407-DISC1, STM32F429I-DISCO,
  STM32L4R9AI-DISCO, ARTIK, i.MX RT, and QEMU; no official ESP32-S3 target is
  listed. M9-C should be a time-boxed compatibility evaluation using an
  upstream-supported board or QEMU (or a maintainer-approved port), with no
  product commitment until OD-13 accepts a target.

## 4. Approval checklist before implementation

- [ ] Approve D1/D2: `HAL_Timebase_*` contract in `Framework/Inc/hal/` with
  `init`/`get_ms` shape and status/context semantics.
- [ ] Approve D3/D6: 1 ms monotonic `uint32_t`, unsigned wrap helpers,
  `FW_WAIT_FOREVER`, and `0` = non-blocking timeout convention; approve adding
  `Framework/Inc/common/common_time.h` and updating HAL/error standards.
- [ ] Approve D4/D5: reserve TIM7 at 84 MHz with `PSC=83`, `ARR=999`, 1 ms
  update ISR, documented NVIC priority and critical-section read, and M6 TIM
  HAL reservation rule.
- [ ] Approve D7/D8: defer Manager direct HAL access to M7-A design and keep
  OS abstraction/TizenRT timing as D-037/D-038.
- [ ] Implementation agent runs the BR-19 CubeIDE/Keil baseline before editing
  `Framework/`, `Platform/`, or `Projects/`.
