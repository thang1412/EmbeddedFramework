# STM32F446RE MCU Driver Contract

- **Scope:** `Platform/STM32/STM32F4/STM32F446RE/Driver/`
- **Status:** Active driver contract
- **Related:** [HAL API Standard](../../../../../standards/hal-api-standard.md),
  [Hardware Abstraction](../../../../../Documents/Architecture/02-hardware-abstraction.md),
  [Error Handling Standard](../../../../../standards/error-handling.md),
  [C Coding Standard](../../../../../standards/c-coding-standard.md)

The register-level driver is platform-private. Its consumers are the STM32F4
platform HAL backends; framework layers never include a driver header.
`Platform/**/Driver/` is the only layer besides `Platform/**/HAL/` that may
access peripheral registers.

## 1. Status taxonomy

`Status_t` values 0..2 are stable and new values are appended only:

| Value | Meaning |
| ----- | ------- |
| `STATUS_OK` | Operation completed. |
| `STATUS_ERROR` | Hardware or driver failure without a more specific result. |
| `STATUS_TIMEOUT` | A bounded wait spent its poll budget. |
| `STATUS_BUSY` | Resource is in use or must be disabled first; a retry may succeed. |
| `STATUS_INVALID_PARAM` | A pointer, instance, pin, channel, range, mode, or configuration value is invalid. |
| `STATUS_NOT_SUPPORTED` | The request is valid but not supported by this instance or configuration. |

Platform HAL backends translate every status through
`HAL/stm32f4_hal_status.h` (`STM32F4_HAL_StatusFromDriver`) so no value is
silently collapsed. Public driver APIs validate their boundary before touching
a register and return only statuses documented in the header. Output
parameters are written only on success unless the header says otherwise.

## 2. Validation and error paths

- A register-pointer argument is trusted only after an instance check against
  the driver's own clock table (`GPIOA..GPIOH`, `TIM1..TIM14`, `USART1..USART6`,
  `SPI1..SPI4`, `I2C1..I2C3`, `ADC1..ADC3`, `DMA1/DMA2`, and fixed singletons
  `RCC`, `PWR`, `CRC`, `SYSCFG`, `EXTI`). A pointer outside the valid set is
  `STATUS_INVALID_PARAM`.
- `enable` parameters accept only `ENABLE` or `DISABLE`. An invalid
  value is `STATUS_INVALID_PARAM`, never a silent disable.
- Pin, channel, prescaler, period, buffer, length, and alignment ranges are
  checked before any register write. Unsupported hardware instances (for
  example repetition/dead-time on a non-advanced timer) return
  `STATUS_NOT_SUPPORTED`.
- A stream or peripheral that must be disabled before reprogramming returns
  `STATUS_BUSY` when it is still enabled.
- Failed interrupt-transfer startup rolls the staged handle fields back to
  idle; it never leaves a handle busy after reporting an error.

## 3. Blocking and time budgets

Driver blocking APIs are task-context, non-reentrant operations. Each bounded
wait uses a named poll budget (`*_TIMEOUT_LOOPS`, `*_POLL_LIMIT`), counts
status-register polls, and returns `STATUS_TIMEOUT` when the budget expires.
A poll count is not a millisecond measurement; blocking HAL contracts that
need `timeout_ms` must use a platform monotonic timebase and convert the
deadline there.

`SysTick_Init`, `SysTick_DelayMs`, and `SysTick_DelayUs` are a low-level
startup and integration-test helper that owns the Cortex-M SysTick timer while
in use. They are not a general system timebase. Per D-028/D-039 they are
exclusive to SysTick and must not run concurrently with an RTOS tick or a
timebase that owns SysTick; a timebase on a separate timer (TIM5) may coexist
with them, so integration tests may use `SysTick_DelayMs` as an independent
reference.

### Platform timebase provider (TIM5)

The STM32F446RE hardware timebase is the platform-private provider
`HAL/stm32f4_os_time_provider.{h,c}` behind the generic bare-metal OS Time
adapter under `Platform/OS/BareMetal/`; it is not a public Hardware HAL
contract. It reserves **TIM5** as a 32-bit free-running 1 MHz up-counter
(`ARR = 0xFFFFFFFF`, prescaler derived from read-back HCLK/PCLK1/APB1 prescaler
and `RCC_DCKCFGR.TIMPRE`; baseline 84 MHz gives `PSC = 83`) and extends the
32-bit overflow to 64-bit microseconds with a rare update interrupt. TIM5 is
reserved for this purpose: the M6 TIM HAL and products must not allocate TIM5;
TIM2, TIM6, TIM7, and the capture/PWM timers remain available subject to their
own allocation rules. `Driver_EnterCriticalSection` and
`Driver_ExitCriticalSection` protect the coherent overflow/counter snapshot and
the single documented active-context pointer (`sActiveContext`, CR-03/D-027)
used by the fixed `TIM5_IRQHandler` vector; only one timebase provider context
may be active at a time.

RM0390 Rev 9 (February 2026) references for this design:

- Section 6.3.25 RCC_DCKCFGR (pp. 165-166) and section 6.2 clock tree notes
  (pp. 118-119): `TIMPRE` bit 24 and the APB timer-clock rule.
- Section 6.3.3 RCC_CFGR (pp. 130-132): `PPRE1` bits 12:10 encoding.
- Sections 17.1-17.2 (p. 510): TIM2/TIM5 are 32-bit counters with a 16-bit
  prescaler.
- Section 17.4.5 TIMx_SR (pp. 554-555): UIF is set on overflow and cleared by
  software; section 17.4.6 TIMx_EGR (p. 556): `UG` generates an update and
  reinitializes the counter.
- Section 10.1.3 Table 38 (p. 237): TIM5 global interrupt vector entry.
- Section 33.16.4 DBGMCU_APB1_FZ (pp. 1299-1300): POR value `0x0000 0000`;
  `DBG_TIMx_STOP` bits 8:0 default 0 so TIM5 keeps counting while the core is
  halted unless a debugger sets `DBG_TIM5_STOP` (bit 3), which freezes TIM5
  during the halt.

Because the timer exposes one UIF bit, a halt with TIM5 running or an
interrupt-masked interval longer than one 32-bit counter wrap (~71.58 min at
1 MHz) cannot recover missed wraps; normal task/ISR operation and bounded
critical sections stay well below this bound.

`STM32F4_OsTime_GetActiveMs()` is the platform-private helper for STM32F4 HAL
backends that need the active timebase for finite `timeout_ms` deadlines. It
returns the coherent active-provider millisecond snapshot without exposing an
OS Interface include to the backend, and returns `FW_STATUS_ERROR` when no
timebase is active (callers must not substitute a fixed poll budget).

The USART driver exposes read-only polling primitives (`USART_GetFlagStatus`,
`USART_TryWriteFrame`, `USART_TryReadFrame`) so the UART HAL can wait with its
own millisecond deadline through that helper. `USART_TryReadFrame` consumes an
errored frame and clears PE/FE/NE/ORE without overwriting the caller's data or
count output. They do not wait, touch interrupt enables, or use
`USART_TIMEOUT_LOOPS`; the existing blocking
`USART_SendData`/`USART_ReceiveData` and IT/DMA APIs keep their documented
behavior. `USART_WORDLEN_8BITS`/`USART_WORDLEN_9BITS` name the CR1.M hardware
word length: with parity enabled the parity bit occupies the top bit of that
word (8-bit word gives 7 data bits + parity; 9-bit word gives 8 data bits +
parity); the write path masks bit 7 for the 8-bit+parity case to match the
read path.

The SPI driver exposes the analogous non-blocking polling seam:
`SPI_GetFlagStatus`, `SPI_TryWriteFrame`, `SPI_TryReadFrame`, and
`SPI_TryInit`. `SPI_TryInit` validates/configures without `SPI_Init`'s fixed
`SPI_TIMEOUT_LOOPS` BSY drain and returns `STATUS_BUSY` when BSY is set;
`SPI_TryReadFrame` snapshots SR, reads DR into a local frame, clears OVR with
the DR-then-SR sequence, and reports `STATUS_ERROR` without overwriting
caller data/count on overrun. Existing blocking, IT, DMA, CRC and TI APIs keep
their documented behavior and fixed budgets; a HAL polling caller owns its
millisecond deadline, SPE enable, chip-select GPIO, and BSY completion wait.

The I2C driver exposes the analogous non-blocking polling seam:
`I2C_GetFlagStatus`, `I2C_GenerateStartCondition`, `I2C_ClearAddrFlag`,
`I2C_TryWriteByte`, `I2C_TryReadByte`, `I2C_SendAddress`, `I2C_ValidateConfig`,
and `I2C_AbortMaster`. The try primitives succeed only when TXE/RXNE is
already set and return `STATUS_BUSY` otherwise; `I2C_TryReadByte` checks error
flags before publishing data, `I2C_SendAddress` writes the EV5 7-bit
address/R-W byte, and `I2C_ValidateConfig` performs the same speed/address/
ACK/duty/CCR validation as `I2C_Init` without touching hardware.
`I2C_AbortMaster` clears BERR/ARLO/AF/OVR/TIMEOUT, issues STOP when still
master, and restores ACK without waiting. Existing blocking, IT, and slave
APIs keep their documented behavior and fixed `I2C_TIMEOUT_LOOPS` budgets; an
I2C HAL polling caller owns its millisecond deadline, bus-free prechecks and
bounded STOP/BUSY completion wait, plus reconfigure after timeout/error once a
transaction has started.

`SCB_FPUEnable` grants full access to CP10/CP11 in SCB->CPACR and completes
with DSB/ISB. `SystemInit()` calls it during reset startup so the Cortex-M4
FPU is enabled before any C code can execute a floating-point instruction.

## 4. ISR context, callbacks, and ownership

- Interrupt handlers (`*_IRQHandling`, `TIM_CCInterruptHandler`,
  `TIM_UpdateInterruptHandler`) run in ISR context, are short, never block, and
  check both the flag and its interrupt-enable bit before reporting.
- Each asynchronous driver supports a per-handle callback and
  `void *user_context` registration:
  `GPIO_RegisterIRQCallback`, `USART_RegisterEventCallback`,
  `SPI_RegisterEventCallback`, `I2C_RegisterEventCallback`,
  `DMA_RegisterCallback`, `TIM_RegisterCallback`, and
  `ADC_RegisterEventCallback`.
  Registered callbacks run in ISR context and must defer application work.
- The weak `*_ApplicationEventCallback`, `*_Callback`, and
  `*_Transfer*Callback` functions remain fallback hooks for compatibility with
  existing examples when no per-handle callback is registered.
- Handles are caller-owned and task-context objects unless an API says
  otherwise. State shared with an ISR is updated under
  `Driver_EnterCriticalSection`/`Driver_ExitCriticalSection` using the
  documented single-writer protocol.
- GPIO EXTI lines are MCU-wide resources. A port owns a line only when its
  `SYSCFG_EXTICR` field selects that port; port deinit and pin reconfiguration
  release only lines owned by that port, and callback-table reads/writes are
  protected by the critical section.
- GPIO lock uses the complete RM0390 LCKR key sequence and verifies `LCKK` and
  the requested pin mask before reporting success.

## 5. Compiler boundary

The MCU Driver layer does not include Framework Common headers. Compiler
extensions used by this driver (`__weak`, Cortex-M barrier/instruction macros,
PRIMASK helpers) are isolated in `Inc/stm32f446xx_compiler.h`. Only GCC and
GCC-compatible ARMClang are supported; any other compiler fails at compile
time. `__vo` is a plain `volatile` qualifier for memory-mapped registers.

## 6. Testing

- Host-compiled platform driver tests live under
  `Tests/Platform/STM32F446RE/` and run through the host CMake/CTest suite
  (`ctest --preset host --output-on-failure`, or the compatibility wrapper
  `python Tools/run_host_tests.py`). They compile the required driver sources
  directly in host-only test targets and cover pure/register-local logic such
  as common helpers, CRC byte vectors, and USART BRR computation without
  hardware.
- Target behavior is verified with separate integration test sources under
  `Tests/Integration/NUCLEO_F446RE/`; production `main.c` is not a test
  harness.
