# NUCLEO-F446RE Integration Tests

Target verification for the NUCLEO-F446RE platform and framework GPIO HAL and
devices.

## 1. Purpose

This directory contains six integration tests selected through the active
application target in each maintained wrapper:

- `test_baseline.c` verifies the shared platform tree builds from one source
  set, runs on the board, and preserves the imported STM32F446RE driver
  baseline behavior.
- `test_gpio.c` verifies the portable GPIO HAL, STM32F4 GPIO backend, BSP pin
  map, and `Dev_LED`/`Dev_Button` devices through real hardware.
- `test_timebase.c` verifies the TIM5 hardware timebase provider behind the
  generic bare-metal OS Time adapter, monotonic timing accuracy against
  SysTick, timeout behavior, and coexistence with SysTick and GPIO.
- `test_uart.c` verifies the portable UART HAL, STM32F4 UART backend, BSP
  USART2 VCP pins, TIM5-based `timeout_ms` behavior, and host echo exchange
  over the ST-LINK Virtual COM Port.
- `test_spi.c` verifies the portable SPI HAL, STM32F4 SPI backend, BSP SPI1
  pins (board-default Arduino D13/D12/D11), TIM5-based `timeout_ms` behavior,
  and mode-0/mode-3 full-duplex loopback through an external PA6 (MISO) to
  PA7 (MOSI) jumper.
- `test_i2c.c` verifies the portable I2C HAL, STM32F4 I2C master backend, BSP
  I2C1/I2C3 pin identities, TIM5-based `timeout_ms` behavior, and master/slave
  register transfers through external I2C1-to-I2C3 wiring on the same
  NUCLEO-F446RE board.

Each test is a flat `test_<name>.c` file and contains exactly one `main()`.
Any other `.c` file in this directory that does not define `main()` is a
helper: it is compiled with whichever test is active and excluded while
`Src/main.c` or an example is active. Do not define `main()` in helper files.

The tests are not a full peripheral regression. TIM, DMA, ADC, CRC, and PWR
remain covered by the examples until their framework modules are refactored.

### GPIO integration test (`test_gpio.c`)

The test uses the NUCLEO-F446RE board setup described below and needs no USART
adapter. It initializes the platform clock and SysTick, binds the STM32F4 GPIO
HAL handles for PA5 and PC13, checks real-backend parameter validation and
output readback, exercises `Dev_LED` on/off/toggle, and runs a debounced
button check through `Dev_Button`.

Procedure:

1. Reset the board and leave button B1 released. LD2 stays off during the
   self-checks.
2. When LD2 turns on, press and hold B1.
3. When LD2 turns off after the press is accepted, release B1.
4. Observe the LD2 result pattern:
   - PASS: 500 ms on / 500 ms off.
   - FAIL: 100 ms on / 100 ms off.

If no valid press or release arrives within the 10 s prompt window, the test
ends with the FAIL pattern.

### Timebase integration test (`test_timebase.c`)

The test uses the NUCLEO-F446RE board setup described below and needs no USART
adapter or external wiring. It initializes the platform clock and SysTick,
checks GPIO/`Dev_LED` readback on LD2, binds the STM32F446RE TIM5 provider as
the injected bare-metal OS Time source behind `OS_BareMetal_Time_Ops`, and
checks:

- validation and before-init `ERROR` paths leave the output unchanged, and
  invalid injected source bindings are rejected without touching TIM5;
- `OS_Time_Init` establishes the time origin (first read within 5 ms);
- a second init of the active handle returns `BUSY`, a second provider context
  is rejected `BUSY` by the singleton slot, and the active timebase continues
  reading normally;
- five 20 ms samples progress monotonically within the +/-5 ms tolerance per
  sample and over the 100 ms total;
- a 50 ms finite timeout through `FW_TimeReached()` completes within the +/-5
  ms tolerance;
- a 1000 ms `SysTick_DelayMs()` reference delay advances `OS_Time_Get()` by
  1000 ms within the same +/-5 ms tolerance, demonstrating TIM5/SysTick
  coexistence under D-039;
- an ISR-context `OS_Time_Get()` read through a software-triggered unused
  TIM7 vector returns `FW_STATUS_OK` with a timestamp inside the surrounding
  task-context reads;
- LD2 driven through `HAL_GPIO`/`Dev_LED` still turns on and off while TIM5
  is active.

The +/-5 ms tolerance covers the 1 ms timestamp granularity and loop/call
overhead over the measured interval. The test intentionally does not wait for
the 32-bit counter or millisecond wrap (about 71.58 min / 49.7 days); wrap
arithmetic is covered by the host pure-helper tests.

Procedure:

1. Reset the board. LD2 stays off during the self-checks.
2. Wait for the result pattern:
   - PASS: 500 ms on / 500 ms off.
   - FAIL: 100 ms on / 100 ms off.
   - No pattern and no reset within a few seconds: treat as failure and check
     the clock baseline, build source list, and TIM5 vector link.

TIM5 is reserved for the platform timebase; do not assign it to product PWM
or capture use.

### UART integration test (`test_uart.c`)

The test uses the NUCLEO-F446RE on-board ST-LINK Virtual COM Port (USART2 on
PA2 TX / PA3 RX, AF7) and needs no external USB-to-TTL adapter. It initializes
the platform clock, SysTick, and the TIM5/OS Time timebase, configures the
USART2 pins through the GPIO HAL and BSP pin identities, binds the STM32F4
UART HAL backend, and checks:

- configure/write before init return `ERROR` and leave outputs unchanged;
- init succeeds, active re-init returns `BUSY`, invalid configuration is
  rejected, and 115200 8N1 TX_RX configuration succeeds;
- a read with `timeout_ms=0` on an idle line returns `TIMEOUT` with zero bytes;
- a finite 20 ms read timeout returns `TIMEOUT` with zero bytes and completes
  through the active TIM5 timebase within the documented tolerance;
- host handshake and echo:
  1. The target periodically sends
     `NUCLEO-F446RE UART HAL READY\r\n` for up to 15 s until the host sends the
     single ASCII byte `S`.
  2. After receiving `S`, the target sends `GO\r\n` and waits up to 5 s for
     exactly 16 bytes: `NUCLEO-UART-ECHO`.
  3. The target verifies the payload and echoes the same 16 bytes back.

Procedure:

1. Flash `test_uart` firmware (for example the staged `.hex` from
   `Projects/NUCLEO_F446RE/CubeIDE/Output/` via CubeIDE, Keil, or
   `python Tools/hw/target.py flash <hex> --confirm`). LD2 stays off during
   self-checks.
2. Before the 15 s host wait expires, open the ST-LINK VCP COM port on the PC
   at **115200 8N1**, no flow control. For the NUCLEO-F446RE on Windows the
   ST-Link VCP is typically `COM3`; use any serial terminal or host script.
3. Wait for the `NUCLEO-F446RE UART HAL READY` banner, send the single byte
   `S` (0x53) with no newline, wait for `GO\r\n`, then send exactly the
   16-byte payload `NUCLEO-UART-ECHO` and verify the same 16 bytes are echoed.
   One minimal Windows PowerShell check using `.NET SerialPort`:

   ```powershell
   $p = New-Object System.IO.Ports.SerialPort
   $p.PortName = "COM3"; $p.BaudRate = 115200; $p.Parity = "None"
   $p.DataBits = 8; $p.StopBits = "One"; $p.ReadTimeout = 200
   $p.Open()
   # Read until "NUCLEO-F446RE UART HAL READY`r`n" is seen (timeout 15 s),
   # write byte 0x53, read until "GO`r`n", write ASCII "NUCLEO-UART-ECHO",
   # read exactly 16 bytes and compare them to the payload.
   $p.Close()
   ```

   The complete host peer script used for M5-B bench verification is kept as
   bench evidence in the task plan.
4. Observe the LD2 result pattern:
   - PASS: 500 ms on / 500 ms off (self-checks and host echo succeeded).
   - FAIL: 100 ms on / 100 ms off (self-check, timeout, handshake, payload, or
     echo failed; no host start byte within 15 s also selects FAIL).

### SPI integration test (`test_spi.c`)

The test uses the board-default SPI1 pins on the Arduino header: **PA5 (SCK,
Arduino D13)**, **PA6 (MISO, D12)**, and **PA7 (MOSI, D11)** configured as
AF5. PA5 is shared with LD2 on NUCLEO-F446RE: while SPI1 is active the LED
follows SCK/idle level, and after the SPI tests the firmware reconfigures PA5
back to a GPIO output to display the PASS/FAIL pattern. The HAL never toggles
chip-select; no external CS is needed for this loopback test. There is no
on-board SPI peer, so **install a jumper wire between PA6 (MISO) and PA7
(MOSI)** (Arduino D12 to D11) before running the loopback checks.

The test initializes the platform clock, SysTick, and TIM5/OS Time timebase,
binds GPIOA and LD2, configures SPI1 GPIO pins through the GPIO HAL/BSP,
binds the STM32F4 SPI backend, and checks:

- configure/transfer before init return `ERROR` with output unchanged;
- init succeeds, active re-init returns `BUSY`, invalid configuration is
  rejected, and 1 MHz mode 0 (CPOL low, CPHA first) configures successfully;
- a nonblocking `timeout_ms=0` 8-byte transfer returns `TIMEOUT` with a partial
  count smaller than the requested length (the SPI state is then reconfigured);
- with the PA6↔PA7 jumper, mode-0 loopback returns the exact single-byte
  `0xA5` and 8-byte pattern `00 FF 55 AA 01 80 7E C3`, NULL TX clocks dummy
  `0xFF` bytes, and NULL RX completes while discarding bytes;
- reconfiguration to mode 3 (CPOL high, CPHA second edge, 2 MHz) passes the
  exact 4-byte loopback pattern `12 34 56 78`;
- PA5 is restored to GPIO output and LD2 shows the PASS/FAIL result pattern.

Procedure:

1. Connect a jumper between **PA6 (SPI1_MISO, D12)** and **PA7
   (SPI1_MOSI, D11)** on the NUCLEO-F446RE board; do not connect external high
   voltage. SPI1 is the board-default Arduino SPI pin set.
2. Flash `test_spi` firmware (for example
   `Projects/NUCLEO_F446RE/CubeIDE/Output/NUCLEO_F446RE_26121700_*.hex` via
   CubeIDE, Keil, or `python Tools/hw/target.py flash <hex> --confirm`).
3. Reset the board and observe LD2 after the short SPI phase:
   - PASS: 500 ms on / 500 ms off (all self-checks and loopback patterns
     succeeded).
   - FAIL: 100 ms on / 100 ms off (self-check, timeout, or loopback data
     failed; verify the PA6↔PA7 jumper and wiring before treating it as a
     firmware failure).
4. Optional read-only evidence via SWD: `python Tools/hw/target.py blink`
   classifies the LD2 pattern; SPI1 registers at `0x40013000` (CR1),
   `0x40013004` (CR2), `0x40013008` (SR) can be read without issuing a halt
   or write. If the jumper is absent, do not claim data-loopback pass.

### I2C integration test (`test_i2c.c`)

The test uses two I2C instances on the same NUCLEO-F446RE board (UM1724 Rev 17
Table 29 ST morpho CN10 pinout):

- I2C1 master: **PB8 (SCL) / PB9 (SDA)** AF4, CN10 pin 3 / pin 5 (also
  Arduino D15/D14).
- I2C3 slave: **PA8 (SCL) / PC9 (SDA)** AF4, CN10 pin 23 / pin 1.
- I2C2 is not usable on this board: PB11 (I2C2_SDA) is not bonded in the
  STM32F446RE LQFP64 package, and CN10 pin 18 is NC/VCAP_1; do not connect
  anything to CN10 pin 18.
- Wiring: jumper **CN10 pin 3 (PB8/SCL) to CN10 pin 23 (PA8/SCL)** and
  **CN10 pin 5 (PB9/SDA) to CN10 pin 1 (PC9/SDA)**, with **two external
  4.7 kOhm pull-up resistors from SCL and SDA to 3.3 V** (for example CN7
  pin 16 or CN6 pin 4 +3.3 V, never 5 V or GND). Both pin pairs are configured
  as open-drain AF4; internal pull-ups are also enabled, but external 4.7 kOhm
  pull-ups are required for reliable 100 kHz operation. The board already
  shares a common ground between GPIOB/GPIOA/GPIOC, so no extra ground jumper
  is required.

The test initializes the platform clock, SysTick, and TIM5/OS Time timebase,
binds GPIOA (LD2 + PA8), GPIOB (PB8/PB9), and GPIOC (PC9), preflights all four
I2C lines as floating GPIO inputs held high by the external pull-ups (after a
2 ms settle delay; this detects a stuck-low/contended bus, but a floating line
can still read high, so verify the 4.7 kOhm pull-ups are physically fitted),
configures I2C1/I2C3 pins through the GPIO HAL and BSP identities, starts an
interrupt-driven I2C3 register slave using the imported driver (7-bit address
`0x3C`), and binds the STM32F4 I2C1 master HAL backend. The slave's first
written byte selects a register pointer `0..15`; subsequent written bytes
update sequential registers; reads serve registers from the current pointer
(repeated-START `write_read` works without an intervening STOP). A master NACK
ends a slave transmit without STOPF, so the callback closes write framing on
AF and lets the next write restart at a register pointer; TXE may prefetch one
byte past the final NACK, which the transfer checks allow. The test checks:

- configure/write before init return `ERROR` with output unchanged;
- init succeeds, active re-init returns `BUSY`, invalid clocks (0 and
  50 kHz) are rejected, and 100 kHz master configuration succeeds;
- `timeout_ms=0` returns pre-start `TIMEOUT` with count 0 while keeping the
  master configured;
- master read of two initial slave registers (`0x10`, `0x11`), master write of
  register pointer `0x02` plus values `0xA5`, `0x5A`, and repeated-START
  `write_read` reading back `0xA5`, `0x5A`;
- write to missing address `0x55` returns `FW_STATUS_ERROR`, leaves the master
  unconfigured, rejects reuse until `HAL_I2C_Configure`, and then recovers for
  a normal slave read;
- a forced slave SCL-stretch timeout (I2C3 event IRQ masked so ADDR remains
  set) returns `TIMEOUT` with accepted count 1 through the active TIM5
  deadline, aborts/leaves the master unconfigured, then recovers through
  `HAL_I2C_Configure` and a normal slave write after releasing I2C3;
- LD2 shows the PASS/FAIL result pattern.

Note: the forced-timeout step intentionally lets the slave stretch SCL until
the master deadline expires; the test then disables/resets I2C3 to release the
bus before reconfiguring. This is a deliberate bus-recovery check; do not wire
other devices to these pins during the test.

Procedure:

1. With the board unpowered, wire CN10 pin 3 to pin 23 (SCL), CN10 pin 5 to
   pin 1 (SDA), and fit the two 4.7 kOhm pull-ups from SCL and SDA to 3.3 V
   (for example CN7 pin 16 or CN6 pin 4 +3.3 V). Do not connect anything to
   CN10 pin 18. Verify continuity and that 3.3 V is not shorted to ground
   before powering.
2. Flash `test_i2c` firmware (for example
   `Projects/NUCLEO_F446RE/CubeIDE/Output/NUCLEO_F446RE_26121700_*.hex` via
   CubeIDE, Keil, or `python Tools/hw/target.py flash <hex> --confirm`).
3. Reset the board and observe LD2:
   - PASS: 500 ms on / 500 ms off (all transfer, error, timeout, and recovery
     checks succeeded).
   - FAIL: 100 ms on / 100 ms off (check wiring, pull-ups, SCL/SDA polarity,
     and that no other device holds the bus before treating it as a firmware
     failure).
4. Optional read-only SWD evidence via `python Tools/hw/target.py read32`:
   I2C1 registers at `0x40005400` (CR1), `0x40005414` (SR1), `0x40005418`
   (SR2); I2C3 registers at `0x40005C00` (CR1), `0x40005C14` (SR1),
   `0x40005C18` (SR2). Do not claim data-transfer pass without the wiring
   and an observed PASS pattern or equivalent captured evidence.

## 2. Prerequisites

- NUCLEO-F446RE board and its on-board ST-LINK. Record the board revision.
- CubeIDE with GNU Arm Embedded, or Keil MDK with ARM Compiler 6 and the
  STM32F446RETx device pack.
- Optional USB-to-TTL adapter (3.3 V) for the optional USART1 baseline check
  only: PA9 (USART1_TX) to adapter RX, PA10 (USART1_RX) to adapter TX, common
  GND. The `test_uart.c` test uses the on-board ST-LINK VCP (USART2 PA2/PA3)
  and needs no adapter or external wiring.
- Jumper wire between PA6 (SPI1_MISO, D12) and PA7 (SPI1_MOSI, D11) for
  `test_spi.c` loopback data verification.
- Two jumper wires for `test_i2c.c` (CN10 pin 3/pin 23 SCL, pin 5/pin 1 SDA)
  and two external 4.7 kOhm pull-ups to 3.3 V.
- Bench wiring limited to the LED, user button, optional USART, and the
  documented I2C jumpers/pull-ups. Do not connect external high voltage or
  motor hardware for these tests.

## 3. Build gate

Run this gate once in CubeIDE and once in Keil.

| Step | Action | Pass condition | Record |
| ---- | ------ | -------------- | ------ |
| B1 | Open the project under `Projects/NUCLEO_F446RE/` | Project opens without missing-source errors | IDE and project path |
| B2 | Select the project configuration | Configuration exists and targets STM32F446RE | Configuration name |
| B3 | Clean and rebuild the shared tree | 0 errors; 0 unresolved symbols | Build log |
| B4 | Inspect the source list | Exact approved source set; one startup; matching runtime; no duplicate copy | Source-list screenshot or export |
| B5 | Inspect artifacts | `.elf` (CubeIDE) or `.axf` (Keil) produced; `.hex` present when output conversion is configured | Artifact names, Flash/RAM usage |
| B6 | Review warnings | Every warning is recorded against the accepted baseline; no new unaccepted warning | Warning summary |
| B7 | Check includes | No framework code reaches a platform, CMSIS, or vendor header directly or transitively | Include-graph result |

A build with errors, missing/extra sources, duplicate driver copies, a mismatched
startup/runtime choice, or an unrecorded new warning does not pass the gate.

### 3.1 Source-set check (B4)

The source list must be compared line by line with the approved M1 inventory
record in the active task plan, not only counted. Pass requires all of the
following:

- The 11 approved driver sources are present: Common, RCC, GPIO, USART, SPI,
  I2C, TIM, DMA, ADC, CRC, and PWR.
- Exactly one selected application target is compiled: `test_baseline.c`,
  `test_gpio.c`, `test_timebase.c`, `test_uart.c`, or `test_spi.c` (plus any
  helper `.c` files in this directory that do not define `main()`), the
  product `Src/main.c` composition root, or one example when running an
  example check.
- Exactly one startup implementation is compiled for the active toolchain.
  GCC and ARMClang startup files are never compiled together.
- Runtime matches the active toolchain: GCC/Newlib for CubeIDE, ARMClang/Keil
  for Keil.
- No second copy of driver sources exists under `Projects/` or any IDE project.
- The device header is included from `Driver/Inc/`, not from a project-local
  copy.

### 3.2 Include check (B7)

The check covers direct and transitive dependencies, not only a direct grep.
Framework code must not reach `Platform/`, CMSIS, STM32, or vendor headers
through any include chain, including public headers included transitively.

```text
Application / Device -> HAL interface -> ops table
                                           |
                                           v
                              Platform HAL backend -> CMSIS / MCU driver
```

The HAL interface and every framework layer above it know only the contract.
The platform HAL backend may include CMSIS, the device header, and the MCU
driver; framework code may not.

## 4. Flash gate

The flash gate below applies to `test_baseline.c`; for `test_gpio.c` follow
the GPIO integration test procedure in section 1, for `test_timebase.c`
follow the timebase integration test procedure in section 1, for `test_uart.c`
follow the UART integration test procedure in section 1 with the host serial
peer attached, for `test_spi.c` follow the SPI integration test procedure in
section 1 with the PA6↔PA7 loopback jumper installed, and for `test_i2c.c`
follow the I2C integration test procedure in section 1 with the I2C1-to-I2C3
jumpers and pull-ups installed.

1. Connect the board through the on-board ST-LINK USB port.
2. Select `test_baseline` as the active application target, build, and flash
   it from the IDE used for the build gate.
3. Reset the board and observe it through the full prompt and result sequence.
4. Confirm there is no hard fault, no repeated reset, and no hang in a bounded
   wait.

Record the IDE, flash tool, board revision, and observed startup behavior.

## 5. Runtime checks

The test initializes the NUCLEO-F446RE platform clock before any peripheral
clock and checks the documented clock baseline. The board must be MB1136
C-02 or later with the 8 MHz ST-LINK MCO supplying HSE in bypass mode.

| Item | Expected baseline |
| ---- | ----------------- |
| Clock source | HSE in bypass mode from ST-LINK MCO |
| HSE frequency | 8 MHz |
| PLL | Main PLL enabled: M=4, N=168, P=2, Q=7 |
| AHB prescaler | /1 |
| APB1 prescaler | /4 (42 MHz) |
| APB2 prescaler | /2 (84 MHz) |
| Flash latency | 5 wait states; prefetch, instruction cache, and data cache enabled |
| Expected SYSCLK | 168 MHz |
| Expected HCLK | 168 MHz |
| Expected PCLK1 | 42 MHz |
| Expected PCLK2 | 84 MHz |

If a later baseline changes the clock configuration, update this table and the
T3 expected values in the same change; do not change the nature of the test.

| ID | Check | Method | Expected pass result | Evidence |
| -- | ----- | ------ | -------------------- | -------- |
| T1 | Driver version | Read `Driver_GetVersion()` | Actual and expected `0x00010000` match | USART line or debugger value |
| T2 | SysTick | Reject invalid reloads (0 and above the 24-bit LOAD limit), initialize SysTick from `RCC_GetHCLKValue()`, measure a 10 ms delay with DWT, then measure `SysTick_DelayUs(100)` | Init validation and delay calls succeed; 10 ms cycles are within 10% of `HCLK/100` and 100 us cycles are within 50% of `HCLK/10000` (polling overhead at 1 us resolution in the current build configuration); if DWT is unavailable, report it and pass on return | USART line or scope |
| T3 | Clock baseline and read-back | Initialize the platform clock with `STM32F4_ClockInit()`, then call `RCC_GetSYSCLKValue()`, `RCC_GetHCLKValue()`, `RCC_GetPCLK1Value()`, and `RCC_GetPCLK2Value()` | Init returns `FW_STATUS_OK`; printed SYSCLK/HCLK/PCLK1/PCLK2 match the table above | USART line or debugger values |
| T4 | GPIO output | Configure PA5 (LD2 green LED) as push-pull output, toggle four times every 500 ms, read back each state, and measure elapsed DWT cycles | Four toggles succeed; readback matches; elapsed timing is within 10% of `4 x 500 ms` at HCLK; if DWT is unavailable, report timing unavailable and pass on readback | USART line, visual observation, or scope |
| T5 (optional) | GPIO input | Run the optional bounded press/release procedure in section 5.1 | No press = SKIP; press and release reads 1 → 0 → 1 | USART line or debugger value |
| T6 | USART (optional) | USART1, 115200 8N1, PA9/PA10; host receives the report | Text is readable with no framing errors | Serial capture |
| T7 | FPU (mandatory) | Compute `1.5f * 2.5f + 0.5f` using volatile floats | Result is 4.25; proves CPACR/FPU is enabled and hard-float code executes | USART line or debugger value |

T6 is optional for the bench run. The test emits T6 INFO only when USART1
initializes and accepts the output; this does not prove that an adapter is
connected. T6 is informational and is not counted in the mandatory summary.
T7 is mandatory and exercises the Cortex-M4 hardware FPU path; a failure means
the platform did not enable CPACR or the hard-float configuration is invalid.
USART1 on PA9/PA10 is **not** the ST-LINK Virtual COM Port; the VCP uses
USART2 on PA2/PA3. Use a separate USB-to-TTL adapter for T6, or skip T6.
Without the adapter, T1-T4 and T7 still decide the mandatory baseline result
and T5 is optional; note that T6 was not run.

### 5.1 Button check procedure (T5)

PC13 (B1) is active-low. The NUCLEO-F446RE has an external pull-up on the
button circuit; internal pull-up is optional. Do not configure pull-down.

1. Initialize PC13 as an input, using floating or internal pull-up.
2. Read the released state and confirm it is 1.
3. Before the prompt, PA5 stays off for 1 s to separate the T5 phase from the
   T4 pattern. Then prompt for a button press and wait for an optional bounded
   window (10 s). At the start of the prompt PA5 turns on and stays on while
   waiting. No press in the window is `SKIP`, never a failure and never an
   infinite wait; PA5 turns off on timeout.
4. Debounce the signal and confirm a stable transition from 1 to 0.
5. If pressed, PA5 stays on while held. Wait for release, confirm a stable
   return to 1; a release timeout is `FAIL` because the button check was
   attempted.
6. The LED turns off after release, then the final PASS/FAIL pattern starts.
7. Record the observed levels and any timeout.

### 5.2 UART report format

When USART1 is connected, the test prints one line per check, then a summary:

```text
NUCLEO-F446RE baseline test
T1 version: actual=0x00010000 expected=0x00010000 [PASS]
T2 systick: reload=167999 delay10ms_cycles=1680000 delay100us_cycles=16800 [PASS]
T3 clock: init=ok sysclk=168000000 hclk=168000000 pclk1=42000000 pclk2=84000000 [PASS]
T4 gpio: toggles=4 readback=ok timing=ok elapsed_cycles=336000000 [PASS]
T5 button: idle=1 expected=1 (optional)
T5 button (optional): press B1 within 10 s; skip otherwise
T5 button: LED on while waiting
T5 button: no press within 10 s [SKIP]
T6 uart: info USART1 115200 8N1 (host log is the check)
T7 fpu: 1.5*2.5+0.5=4.25 [PASS]
SUMMARY: 5/5 mandatory checks passed
OPTIONAL: T5 button=SKIP
RESULT: PASS
```

`RESULT: FAIL mask=0x...` identifies the failed mandatory T1–T4/T7 bit or an
attempted T5 failure (bit 4). T1–T4 and T7 are mandatory; T5 is optional when
not pressed; T6 is observational.

## 6. Pass/fail indication

The baseline test must provide a visible result without a serial adapter.
Frequencies below are complete on/off cycles, not edge rates:

| State | ON | OFF | Cycle frequency |
| ----- | -- | --- | --------------- |
| PASS | 500 ms | 500 ms | 1 Hz |
| FAIL | 100 ms | 100 ms | 5 Hz |

The USART summary reports failed checks as a bit mask (`mask=0x...`: T1 bit 0
through T5 bit 4 and T7 bit 5). T5 skipped because no button was pressed does
not affect the PASS pattern; an attempted T5 that never releases sets bit 4 and
selects the FAIL pattern.

## 7. Bench run and report

The maintainer runs this checklist on the real board after both IDE builds pass
and the task plan is ready for hardware verification.

Report the following back to the task plan:

```text
Board revision:
ST-LINK / probe:
CubeIDE + compiler version:
Keil + ARM Compiler 6 version:
Device pack version:
Build result (CubeIDE / Keil):
Warnings (accepted baseline / new):
Source-list check B4:
Include check B7:
Artifact names / Flash usage / RAM usage:
Flash result:
T1 version:
T2 SysTick:
T3 SYSCLK / HCLK:
T4 PA5:
T5 PC13 released / pressed / released:
T6 USART:
T7 FPU (1.5*2.5+0.5=4.25):
Overall (T1-T4/T7 mandatory; T5/T6 optional): PASS / FAIL
Notes:
```

## 8. Build environments

- CubeIDE project under `Projects/NUCLEO_F446RE/CubeIDE/`.
- Keil project under `Projects/NUCLEO_F446RE/Keil/`.
- Integration test sources:
  `Tests/Integration/NUCLEO_F446RE/test_baseline.c`,
  `Tests/Integration/NUCLEO_F446RE/test_gpio.c`,
  `Tests/Integration/NUCLEO_F446RE/test_timebase.c`,
  `Tests/Integration/NUCLEO_F446RE/test_uart.c`,
  `Tests/Integration/NUCLEO_F446RE/test_spi.c`, and
  `Tests/Integration/NUCLEO_F446RE/test_i2c.c`. A test is any flat `.c`
  file in this directory that defines `main()`.
- Any other `.c` file in `Tests/Integration/NUCLEO_F446RE/` without `main()`
  is a helper: it is compiled with whichever test is active and must not
  define `main()`.
- Both wrappers always list the product `Src/main.c` composition-root file,
  the examples under `Projects/NUCLEO_F446RE/Examples/`, and the integration
  tests discovered under `Tests/Integration/NUCLEO_F446RE/`, and include
  exactly one application target in the build. The default included source is
  `Src/main.c`; tests, helper files, and all examples stay excluded.
- Select the active target with the repository tool instead of editing either
  wrapper by hand: run with no action for the interactive chooser, or
  `python Tools/build/select_active_source.py --list` to see selectable test
  files (the current target is marked `(active)`), then
  `python Tools/build/select_active_source.py test_gpio`,
  `python Tools/build/select_active_source.py test_baseline`,
  `python Tools/build/select_active_source.py test_timebase`,
  `python Tools/build/select_active_source.py test_uart`,
  `python Tools/build/select_active_source.py test_spi`, or
  `python Tools/build/select_active_source.py test_i2c`.
  The tool updates both CubeIDE and Keil together, includes the selected test
  plus helper `.c` files, and excludes the product source and the other tests;
  when the test run is over, restore the default with
  `python Tools/build/select_active_source.py --main`.
- CubeIDE selects the included target with the `excluding` attribute of the
  `Tests/Integration/NUCLEO_F446RE`, `Examples`, and `Src` source entries. For
  a test, the integration entry excludes only the other test `.c` files, so
  helper `.c` files stay compiled with the selected test.
- Keil selects the included target with per-file **Include in Target Build** in
  Options for File > Properties for application sources, and with a generated
  `IntegrationTest` group containing the selected test plus helper `.c` files
  while a test is active. The group is removed when `Src/main.c` or an example
  is active.
- Switch targets one at a time with the selector tool, clean rebuild, and check
  the build log lists only the selected application source set.
- Same test sources; no forked driver code.

## 9. Evidence

Record board revision, tool versions, build logs, flash result, observed
behavior, and the completed report above in the active task plan under
`plans/`.
