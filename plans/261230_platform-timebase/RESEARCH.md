# M5-A Decision Research — Platform Timebase

- **Date:** 2026-12-31
- **Status:** Research input for P0; recommendations are proposals pending approval.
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
| D3 | Time unit, origin, wrap | 1 ms `uint32_t` milliseconds; origin 0 at successful `init`; monotonic modulo 2^32 ms (~49.7 days); unsigned-subtraction deadline helpers | 32-bit microsecond public value (~71.6 min wrap); 64-bit public API; raw timer counts |
| D4 | STM32F446RE timer resource | TIM5 32-bit free-running timer at 1 MHz (`PSC=83`, `ARR=0xFFFFFFFF`) with a rare overflow extension to 64-bit microseconds; no per-millisecond ISR | TIM6/TIM7 1 ms update ISR (loses time during interrupt masking); TIM2/TIM5 direct 1 kHz counter (impossible: PSC is 16-bit); SysTick |
| D5 | Initialization, ownership, concurrency | Caller-owned backend context stored statically in the composition root; singleton active-context pointer for the fixed ISR; init once after clock init; read-back clock/TIMPRE validation; `get_ms` task/ISR-safe with critical-section snapshot; failed init rolls back | SysTick; multi-instance timebase; unsynchronized shared state; clock assumption without validation |
| D6 | `timeout_ms` convention | `0` = attempt/check once with no waiting; `UINT32_MAX` via `FW_WAIT_FOREVER` = wait indefinitely; finite timeout uses wrap-safe elapsed check | `0` = forever; per-HAL private constants; signed deadline arithmetic |
| D7 | Manager-layer access path | Keep the HAL interface; do not change the Manager include matrix in M5-A; M7-A must record an injected time source/timestamp and platform-blind synchronization seam or obtain a narrow approved decision | Manager including `HAL_` now; adding an OS abstraction layer now |
| D8 | OS abstraction and TizenRT scope | Keep D-037/D-038 direction: OS abstraction only for a concrete second execution environment; TizenRT evaluation is a separate, time-boxed M9-C activity on QEMU/upstream-supported board | Adding OS wrappers now; treating TizenRT as an ESP32 HAL backend; assuming ESP32-S3 support |
| D9 | Decision-log promotion (proposed D-039) | Record the approved timebase contract/timer/timeout/ownership rules and clarify D-028: SysTick helpers remain exclusive to SysTick and may coexist with a HAL timebase on a separate timer (TIM5) | Leaving D-028 ambiguous; changing target tests to avoid a safe reference |

## 2. Local evidence and clock math

- [BSP/NUCLEO_F446RE/bsp_nucleo_f446re.h](../../BSP/NUCLEO_F446RE/bsp_nucleo_f446re.h)
  and D-020 configure 8 MHz HSE bypass, 168 MHz SYSCLK/HCLK, APB1 42 MHz
  (`/4`), and APB2 84 MHz (`/2`). The clock HAL validates and reads back those
  frequencies; `STM32F4_ClockInit` requires SYSCLK on HSI and no peripheral
  clock enabled before it runs.
- STM32F446 APB1 timer clock rules (RM0390 RCC_DCKCFGR.TIMPRE and clock tree;
  verify the exact section/page during P0 and record it in the decision):
  - `TIMPRE = 0` (reset default; the current platform never writes
    `RCC->DCKCFGR`): APB prescaler `1` gives `TIMxCLK = PCLKx`; any other APB
    prescaler gives `TIMxCLK = 2 × PCLKx`. With APB1 `/4` and PCLK1 42 MHz,
    the APB1 timer clock is **84 MHz**.
  - `TIMPRE = 1`: APB prescaler `1`, `2`, or `4` gives `TIMxCLK = HCLK`;
    otherwise `TIMxCLK = 4 × PCLKx`. The backend must read back PCLK1, the APB1
    prescaler field, and TIMPRE rather than assume 84 MHz.
- Timer prescaler `PSC` is 16-bit on every STM32F446 timer (0..0xFFFF). The
  timer update frequency is
  `f_UPDATE = f_TIMxCLK / ((PSC + 1) × (ARR + 1))`.
  A direct 1 kHz counter from 84 MHz would require `PSC = 83999`, which does
  not fit in the 16-bit PSC field; with `PSC = 65535`, the slowest counter
  clock is `84 MHz / 65536 ≈ 1281.74 Hz`, not 1 kHz. A free-running 32-bit
  timer therefore counts at 1 MHz (`PSC = 83`, `ARR = 0xFFFFFFFF`), not at
  1 kHz.
- Local startup/device headers confirm `TIM2_IRQHandler` and `TIM5_IRQHandler`
  have dedicated vectors; `TIM6_DAC_IRQHandler` / IRQ 54 is shared by TIM6 and
  DAC1/DAC2 underrun, while `TIM7_IRQHandler` / IRQ 55 is dedicated to TIM7.
  Both GCC and ARMClang startup tables define weak handlers for these vectors.
- D-031 records TIM2/TIM5 as the only 32-bit ARR/CNT timer instances; TIM6/TIM7
  are 16-bit basic timers with no capture/compare channels.
- `stm32f446xx_tim_driver.c`: `TIM_Init` enables the peripheral clock, stops
  and clears the timer, programs PSC/ARR, generates an update event, and leaves
  `CEN` clear. `TIM_InterruptControl`, `TIM_RegisterCallback`,
  `TIM_CounterControl`, `TIM_GetFlagStatus`, `TIM_ClearFlag`, and
  `TIM_UpdateInterruptHandler` provide the update/interrupt path;
  `NVIC_IRQInterruptConfig` and `NVIC_IRQPriorityConfig` configure the vector.
  `TIM_Init` accepts the 32-bit `ARR` values only on TIM2/TIM5.
- `stm32f446xx_common_driver.c`: `SysTick_Init`, `SysTick_DelayMs`, and
  `SysTick_DelayUs` reprogram and stop SysTick; existing integration tests use
  them. D-028 states that these helpers are caller-owned, not a general system
  timebase, and must not run concurrently with an RTOS tick or a timebase that
  owns SysTick. They do not touch TIM5.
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
- M5-A does not require a Manager dependency on HAL Interface. M7-A must record
  its concrete time-source and ISR-synchronization seam before implementation
  (D7).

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

- `init` is explicit and fallible; it validates/initializes the singleton
  hardware timebase. `get_ms` returns status plus an output timestamp; output
  is written only on success.
- Dispatch validates `handle`, `handle->ops`, and `now_ms` (NULL ->
  `FW_STATUS_INVALID_PARAM`); a NULL op returns `FW_STATUS_NOT_SUPPORTED`.
- `init` is task-context only, called once at startup after clock
  initialization. A second init while active returns `FW_STATUS_BUSY`; failed
  initialization rolls back to the documented uninitialized/safe state.
- `get_ms` is task- and ISR-safe, non-blocking, and read-reentrant. Calling it
  before successful initialization or after a failed init returns
  `FW_STATUS_ERROR` and does not modify the output.
- Defer `get_us`/raw ticks until a concrete consumer requires them; the ops
  table can append entries later (HAL design section 12). A single `get_ms`
  operation is enough for `timeout_ms`, timers, and the M7-A millisecond
  scheduler.

### D3/D6 — Units, wrap, and timeout convention

**Recommended:**

- Use 1 ms units. Every HAL `timeout_ms` consumer needs milliseconds;
  microsecond timing stays with a low-level timing/peripheral contract when a
  concrete use case arrives.
- `HAL_Timebase_GetMs` returns milliseconds since successful initialization
  (origin 0). It is monotonic modulo 2^32 ms and wraps `0xFFFFFFFF -> 0` after
  49.71 days; it is not an epoch. Callers compare deltas with unsigned
  arithmetic.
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
  casts and implementation-defined conversions (CR-17). Helper preconditions:
  the measured interval must be shorter than the 2^32 ms wrap period;
  `UINT32_MAX` is reserved for forever.
- Framework-wide timeout convention (documented in the HAL API and error
  handling standards during implementation):
  - `timeout_ms == 0`: do not wait; attempt/check once and return immediately
    (`FW_STATUS_TIMEOUT` if not complete).
  - `timeout_ms == FW_WAIT_FOREVER` (`UINT32_MAX`): wait indefinitely; the
    operation may still fail with another status.
  - `0 < timeout_ms < UINT32_MAX`: wait until completion or elapsed time
    reaches `timeout_ms`, then return `FW_STATUS_TIMEOUT`. Finite timeouts are
    bounded below `UINT32_MAX` ms.
- Host tests cover 0, 1, finite boundary, `FW_WAIT_FOREVER`, and synthetic wrap
  across `0xFFFFFFFF -> 0`; a normal target run does not wait 49.7 days.

### D4/D5 — STM32F446RE timer, ownership, and backend contract

**Recommended:** reserve **TIM5** as a 32-bit free-running 1 MHz timebase with
a rare overflow extension; no per-millisecond interrupt.

Configuration and arithmetic:

- TIM5 is a 32-bit general-purpose timer on APB1 with a dedicated
  `TIM5_IRQHandler` vector and four capture/compare channels; reserving TIM5
  leaves TIM2 (also 32-bit) plus TIM1/TIM3/TIM4/TIM6-TIM14 available to the M6
  TIM HAL and products, subject to their own allocation rules.
- Read back the actual APB1 PCLK, APB1 prescaler, and RCC_DCKCFGR.TIMPRE in
  `init`; compute `timer_clock_hz` with the RM0390 rules above. Require an
  exact 1 MHz timer tick: `timer_clock_hz % 1000000 == 0` and
  `prescaler = timer_clock_hz / 1000000 - 1 <= 0xFFFF`. If the running clock is
  unsupported, return a documented error (`FW_STATUS_ERROR`) without starting
  the timer. The baseline 84 MHz clock yields `PSC = 83`; the backend must not
  hard-code 84 MHz.
- Configure TIM5 up-counting with `PSC = computed`, `ARR = 0xFFFFFFFF`, and
  update interrupt on overflow. At 1 MHz the 32-bit `CNT` wraps every
  4294.967296 s (~71.58 min); the update interrupt increments a 32-bit
  overflow word so the full time is `((uint64_t)overflow_count << 32) | CNT`
  microseconds. `HAL_Timebase_GetMs` returns
  `(uint32_t)(time_us / 1000U)`, which increments once per millisecond and
  wraps modulo 2^32 ms. The overflow interrupt is rare (once per ~71.58 min),
  and the hardware counter continues measuring elapsed time while the CPU is
  stalled or interrupts are masked (flash erase/program, long critical
  sections), removing the tick-coalescing time loss of a per-millisecond ISR.

Why the alternatives are rejected:

- **TIM6/TIM7 1 ms update ISR:** `UIF` is a single flag; update events that
  occur while interrupts are masked coalesce, so the software counter loses
  time permanently. That is unsuitable as the foundation for HAL timeouts,
  M7-A liveness/watchdog supervision, and M10 flash/update paths.
- **Direct 1 kHz TIM2/TIM5 counter:** impossible from 84 MHz because PSC is
  16-bit (`PSC = 83999` does not fit); the slowest prescaled counter clock is
  ~1281.74 Hz. Using `PSC=0..65535` with `ARR=0xFFFFFFFF` gives a free-running
  counter, not a 1 ms count; the valid free-running design uses 1 MHz plus the
  overflow extension above.
- **TIM2/TIM5 at 1 MHz without overflow extension:** a bare 32-bit
  microsecond counter wraps in ~71.6 min and its direct millisecond quotient
  has a non-power-of-two wrap; the overflow word is required for the 2^32 ms
  contract.
- **SysTick:** existing helpers reconfigure/stop it and integration tests
  depend on them (D-028); using it would create a hidden conflict and an
  additional concurrency rule.
- **Callbacks from the timebase overflow ISR in M5-A:** no consumer exists
  yet; M7-A owns event/scheduler/watchdog policy and can build on `get_ms`
  without coupling the timebase contract to Manager services.

Context, active-instance, and concurrency ownership:

- The platform header
  `Platform/STM32/STM32F4/STM32F446RE/HAL/stm32f4_hal_timebase.h` defines
  `STM32F4_Timebase_Context_t` (caller-owned storage, statically allocated by
  the composition root, matching the GPIO context pattern) and exports
  `STM32F4_Timebase_Ops`. Context contains the initialization state and the
  32-bit overflow count; implementation details stay platform-private.
- The fixed vector `TIM5_IRQHandler` cannot receive a handle parameter. The
  backend keeps one documented file-scope singleton active-context pointer
  (`sActiveContext`, `s` + `PascalCase` per D-034) registered by `init` under
  a critical section and cleared on failed init; this is documented private
  singleton/ISR state under CR-03/D-027, not hidden configuration. Only one
  timebase instance may be active; a second init returns `FW_STATUS_BUSY`.
- `get_ms` runs under the platform driver critical section
  (`Driver_EnterCriticalSection`/`ExitCriticalSection`): service any pending
  update flag into the overflow count, snapshot `CNT`, recheck the update flag
  to cover an overflow crossing the read boundary (retry/loop as needed), form
  the 64-bit microsecond value, restore interrupts, and convert to
  milliseconds. The ISR acknowledges UIF through the TIM driver and updates
  the overflow count; critical sections prevent task/ISR races, so `volatile`
  alone is not used for synchronization (CR-08). `get_ms` is ISR-safe and
  reentrant for reads; it briefly masks interrupts.
- `init` validates the context/handle and active-context state, validates the
  running clock/TIMPRE, configures TIM5 through the TIM driver (PSC/ARR,
  update event, clear flags), registers the update callback/handler
  context, configures the TIM5 vector/priority with named constants, enables
  the counter, and publishes the active context last. On any failure, roll
  back in reverse order: disable NVIC/TIM5 interrupt and counter, clear
  pending flag, reset TIM5 state/clock via the driver as appropriate, clear
  the active pointer and context state, and leave the handle uninitialized and
  safe to retry.
- `init` is task-context only, called once after `STM32F4_ClockInit`; calling
  it before clock initialization is not the supported sequence (the dynamic
  read-back still prevents silently wrong ticks; an unsupported clock returns
  an error). Clock re-initialization already rejects enabled peripheral clocks,
  so an active TIM5 prevents a silent clock-tree change.
- Debugger halt behavior for TIM5 (Keil `DBG_TIM5_STOP`) is documented; it is
  not part of the runtime timing contract.
- Host tests cover dispatch/validation/status, fake progression, timeout
  helpers, and pure overflow/counter-to-millisecond conversion edge cases;
  target tests cover init failure/rollback where safely testable, monotonic
  progression, timeout behavior, measured accuracy/tolerance, and SysTick
  coexistence under the clarified D-028 rule. Do not wait 49.7 days on target;
  verify wrap arithmetic through host synthetic tests/helper inputs.
- Reserve TIM5 in platform documentation and in M6 TIM HAL resource rules;
  TIM2, TIM6, TIM7, and the capture/PWM timers remain available subject to
  their own allocations.

### D7/D8 — Manager access, OS abstraction, and TizenRT

- Keep D-037/D-038 direction. M5-A does not add a speculative OS abstraction
  layer or a new Manager dependency. M7-A must record its concrete Manager
  time-source/synchronization seam (injected time source/timestamp and a
  platform-blind ISR synchronization mechanism or a narrow approved matrix
  change) before implementation.
- TizenRT remains an execution environment/platform SDK, not an MCU HAL
  backend. Upstream support verified for D-037 lists ESP32-DevKitC,
  ESP-WROVER-KIT, STM32F407-DISC1, STM32F429I-DISCO, STM32L4R9AI-DISCO, ARTIK,
  i.MX RT, and QEMU; no official ESP32-S3 target is listed. M9-C is a
  time-boxed compatibility evaluation using an upstream-supported board or
  QEMU (or a maintainer-approved port), with no product commitment until
  OD-13 accepts a target; it must state what is being proven for the execution
  environment versus hardware platform.

### D9 — Proposed decision-log promotion and D-028 clarification

When approved, promote the concrete choices to `Documents/07-decision-log.md`
as D-039 (or equivalent) and update the affected standards:

- HAL timebase contract location/API; 1 ms modulo-2^32 semantics and
  `FW_WAIT_FOREVER` timeout convention; TIM5 free-running 1 MHz + overflow
  extension and its context/active-instance ownership; dynamic clock/TIMPRE
  read-back validation; M6 TIM HAL reservation of TIM5.
- Clarify D-028: the SysTick helpers remain exclusive to SysTick and must not
  run concurrently with an RTOS tick or a HAL timebase that uses SysTick; a
  HAL timebase on a separate timer (TIM5) may coexist with SysTick helpers
  when documented, so tests may use `SysTick_DelayMs` as an independent
  wall-clock reference and existing integration tests remain valid.
- Update `standards/hal-api-standard.md` and `standards/error-handling.md`:
  replace the example name `HAL_WAIT_FOREVER` with `FW_WAIT_FOREVER`, state
  `0`/`UINT32_MAX` semantics, modulo wrap, and finite timeout bound.
- Update `rules/architecture-rules.md` AR-02 to name RTOS/execution-environment
  SDK headers explicitly (for example FreeRTOS, TizenRT) as forbidden in
  `Framework/`.

## 4. Roadmap ownership follow-ups required by review

- **Watchdog/reset-cause:** M7-A watchdog supervision depends on an owned
  watchdog HAL and reset-cause contract/backend. Add a watchdog and
  reset-cause foundation stage to M6 (after CRC/PWR) with explicit
  `NOT_SUPPORTED` behavior where hardware lacks a feature; M7-A must consume
  that contract, not platform code or registers.
- **M7-A Manager seam:** require the M7-A task plan to record the concrete
  Manager time-source and ISR-synchronization seam before implementation (see
  D7).
- **OD-14 update primitives:** OD-14 must assign ownership of flash/NVM
  driver/HAL, integrity/CRC, and reset-cause primitives before M10 exit
  criteria are considered stable; M6 provides CRC/PWR and watchdog/reset-cause,
  flash/NVM ownership is assigned under OD-14 to M6 or a pre-M10 task.
- **Decision status:** D-037/D-038 remain Proposed until explicit maintainer
  approval is recorded; do not merge the branch while official files present
  them as accepted without that approval.

## 5. Approval checklist before implementation

- [ ] Approve D1/D2: `HAL_Timebase_*` contract in `Framework/Inc/hal/` with
  `init`/`get_ms` shape and status/context semantics.
- [ ] Approve D3/D6: 1 ms monotonic modulo-2^32 `uint32_t`, unsigned wrap
  helpers, `FW_WAIT_FOREVER`, and `0` = non-blocking timeout convention;
  approve adding `Framework/Inc/common/common_time.h` and updating HAL/error
  standards.
- [ ] Approve D4/D5: reserve TIM5 as a 32-bit free-running 1 MHz timer with
  overflow extension, dynamic clock/TIMPRE validation, caller-owned context +
  documented active-context ISR pointer, rollback contract, and M6 TIM HAL
  reservation rule.
- [ ] Approve D7/D8: defer Manager direct HAL access to M7-A design with a
  recorded seam; keep OS abstraction/TizenRT timing as D-037/D-038.
- [ ] Approve D9/D-039 promotion and D-028 clarification, plus the B6 roadmap
  ownership additions (M6 watchdog/reset-cause, OD-14 flash/NVM ownership).
- [ ] Implementation agent runs the BR-19 CubeIDE/Keil baseline before editing
  `Framework/`, `Platform/`, or `Projects/`.
