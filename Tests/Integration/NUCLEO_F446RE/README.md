# NUCLEO-F446RE Baseline Integration Test

Target verification for the imported STM32F446RE driver baseline.

## 1. Purpose

This test is separate from the hardware examples. It proves that the shared
platform tree builds from one source set, runs on the board, and preserves the
imported baseline behavior in both CubeIDE and Keil.

The test is not a full peripheral regression. SPI, I2C, TIM, DMA, ADC, CRC, and
PWR remain covered by the examples until their framework modules are refactored.

## 2. Prerequisites

- NUCLEO-F446RE board and its on-board ST-LINK. Record the board revision.
- CubeIDE with GNU Arm Embedded, or Keil MDK with ARM Compiler 6 and the
  STM32F446RETx device pack.
- Optional USB-to-TTL adapter (3.3 V) for the USART1 check:
  PA9 (USART1_TX) to adapter RX, PA10 (USART1_RX) to adapter TX, common GND.
- Bench wiring limited to the LED, user button, and optional USART. Do not
  connect external high voltage or motor hardware for this test.

## 3. Build gate

Run this gate once in CubeIDE and once in Keil.

| Step | Action | Pass condition | Record |
| ---- | ------ | -------------- | ------ |
| B1 | Open the project under `Projects/NUCLEO_F446RE/` | Project opens without missing-source errors | IDE and project path |
| B2 | Select the baseline/debug configuration | Configuration exists and targets STM32F446RE | Configuration name |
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
- Exactly one selected application source is compiled: `test_baseline.c` for the
  baseline test, or one example when running an example check.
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

1. Connect the board through the on-board ST-LINK USB port.
2. Build and flash the baseline test from the IDE used for the build gate.
3. Reset the board and observe it for at least 10 seconds.
4. Confirm there is no hard fault, no repeated reset, and no hang in a bounded
   wait.

Record the IDE, flash tool, board revision, and observed startup behavior.

## 5. Runtime checks

The M1 baseline must not enable the PLL or change the clock tree. The test
checks the reset clock configuration:

| Item | Expected baseline |
| ---- | ----------------- |
| Clock source | HSI |
| HSI frequency | 16 MHz |
| PLL | Disabled |
| AHB prescaler | /1 |
| Expected SYSCLK | 16 MHz |
| Expected HCLK | 16 MHz |

If a later baseline changes the clock configuration, update this table and the
T3 expected values in the same change; do not change the nature of the test.

| ID | Check | Method | Expected pass result | Evidence |
| -- | ----- | ------ | -------------------- | -------- |
| T1 | Driver version | Read `Driver_GetVersion()` | Returns the expected 1.0.0 encoding | USART line or debugger value |
| T2 | SysTick | Initialize SysTick from `RCC_GetHCLKValue()`, then run `SysTick_DelayMs()` and `SysTick_DelayUs()` | Both calls return; no hang; delay duration is consistent with the clock | LED timing or scope capture |
| T3 | RCC read-back | Call `RCC_GetSYSCLKValue()` and `RCC_GetHCLKValue()` | SYSCLK = 16 MHz, HCLK = 16 MHz, matching the table above | USART line or debugger values |
| T4 | GPIO output | Configure PA5 (LD2 green LED) as push-pull output and toggle it every 500 ms | LED completes one on/off cycle per second | Visual observation or scope |
| T5 | GPIO input | Run the bounded press/release procedure in section 5.2 | Released reads 1; pressed reads 0; returns to 1 after release | USART line or debugger value |
| T6 | USART (optional) | USART1, 115200 8N1, PA9/PA10; send the pass/fail summary | Text is readable with no framing errors | Serial capture |

T6 is optional for the bench run. The test emits T6 INFO only when USART1
initializes and accepts the output; this does not prove that an adapter is
connected. USART1 on PA9/PA10 is **not** the ST-LINK Virtual COM Port; the VCP
uses USART2 on PA2/PA3. Use a separate USB-to-TTL adapter for T6, or skip T6.
Without the adapter, T1-T5 still decide the baseline result; note that T6 was
not run.

### 5.1 Button check procedure (T5)

PC13 (B1) is active-low. The NUCLEO-F446RE has an external pull-up on the
button circuit; internal pull-up is optional. Do not configure pull-down.

1. Initialize PC13 as an input, using floating or internal pull-up.
2. Read the released state and confirm it is 1.
3. Prompt for a button press and wait for a bounded window (10 s). During the
   window PA5 blinks at 2 Hz (250 ms on, 250 ms off). A timeout is a FAIL,
   never an infinite wait.
4. Debounce the signal and confirm a stable transition from 1 to 0.
5. While the button is held, PA5 stays on. Prompt for release, wait for the
   bounded window, and confirm a stable return to 1.
6. The LED turns off after release, then the final PASS/FAIL pattern starts.
7. Record the observed levels and any timeout.

## 6. Pass/fail indication

The baseline test must provide a visible result without a serial adapter.
Frequencies below are complete on/off cycles, not edge rates:

| State | ON | OFF | Cycle frequency |
| ----- | -- | --- | --------------- |
| PASS | 500 ms | 500 ms | 1 Hz |
| FAIL | 100 ms | 100 ms | 5 Hz |

The optional USART line reports the first failed check ID. The button check
does not change the pass pattern; it verifies that the input path reads the
released and pressed levels correctly.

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
Overall: PASS / FAIL
Notes:
```

## 8. Build environments

- CubeIDE project under `Projects/NUCLEO_F446RE/CubeIDE/`.
- Keil project under `Projects/NUCLEO_F446RE/Keil/`.
- Test source: `Tests/Integration/NUCLEO_F446RE/test_baseline.c`.
- The project wrappers select the test as the application source; examples are
  selected one at a time for example checks.
- Same test source; no forked driver code.

## 9. Evidence

Record board revision, tool versions, build logs, flash result, observed
pass/fail output, and the completed report above in the active M1 plan.
