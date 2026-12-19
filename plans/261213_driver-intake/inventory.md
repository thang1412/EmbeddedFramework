# STM32F446RE Driver Inventory (M1)

Completed during [phase P1](PLAN.md#phase-p1--driver-inventory) from the
delivered CubeIDE project.

## Baseline record

| Field                    | Value |
| ------------------------ | ----- |
| Delivered path           | `D:\UserData\Project\STM32\CubeIDE\target\13_Drivers` |
| Delivered Git commit     | `3fa6d30997b5af8761fbf05e01e4297b03c07200` |
| Delivered branch         | `master` |
| Delivered tree status    | clean |
| Delivery date            | 2026-12-13 |
| CubeIDE platform         | Eclipse 4.33.0; STM32CubeIDE 2.2.0 (buildId), installed under `STM32CubeIDE_2.1.1` |
| CubeIDE compiler         | GNU Tools for STM32 14.3.rel1 (arm-none-eabi-gcc 14.3.1) |
| Keil environment         | Keil MDK Plus 5.31; ARM Compiler 6.14; STM32F4xx DFP 2.14.0 |
| STM32 firmware package   | none; custom driver set, no `.ioc` |
| Driver version           | Upstream 3.0.0; EmbeddedFramework baseline 1.0.0 |
| Board                    | NUCLEO-F446RE (board revision not recorded; not supplied in available evidence) |
| Source checksum          | `b0c45dc472d6ded3c34b313d0f6ad153f2c66459d1544b203c9bc157ea14b244` over `Driver/Inc`, `Driver/Src`, `Startup`, `Src` |
| Normalized import checksum | `e3529ffde620e5605ee42d9b966bef30941fee5a2f90859c16ca43bdf3577675` over 37 imported files, LF-normalized |
| Baseline commit in repo  | `b76e10b` (consolidated platform/project/test baseline) |
| Tag                      | `driver-baseline` (planned on merge commit; pending authorization) |

The delivered project has no `.ioc` and no CubeMX-generated `Core/` tree. The
custom SDK-style project owns its device header, startup, linker scripts, and
all drivers.

## Module inventory

All modules are custom driver code, not stock STM32Cube HAL. They share
`stm32f446xx.h`, `Status_t`, and `stm32f446xx_common_driver`.

| Module | Files (H/C lines) | Key public API | Depends on | Mode | Examples | Destination |
| ------ | ----------------- | -------------- | ---------- | ---- | -------- | ----------- |
| Common | `stm32f446xx_common_driver.h/.c` (658/433) | `Driver_GetVersion`, NVIC config, SysTick delay, bit-field helpers, peripheral clock/reset helpers | `stm32f446xx.h` | N/A | SysTick used by examples | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| RCC | `stm32f446xx_rcc_driver.h/.c` (309/330) | HSE/LSE/LSI, CSS, PLL, SYSCLK, MCO1/MCO2, clock read-back | device header | configuration | clock setup in examples | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| GPIO | `stm32f446xx_gpio_driver.h/.c` (660/831) | init/de-init, pin config, port/pin read/write, lock, EXTI/IRQ | device header, common NVIC | polling + EXTI | `01_LedToggle`, `02_PinRead`, `03_ISR` | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| USART | `stm32f446xx_usart_driver.h/.c` (684/925) | init, baud, control, blocking/IT transfer, DMA, advanced modes, IRQ | GPIO, RCC, NVIC, DMA | blocking + IT + DMA | `08_USART`, `09_USART-IRQ` | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| SPI | `stm32f446xx_spi_driver.h/.c` (596/690) | init, control, blocking/IT transfer, full-duplex, DMA, CRC, IRQ | GPIO, RCC, NVIC, DMA | blocking + IT + DMA | `04_SPI` | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| I2C | `stm32f446xx_i2c_driver.h/.c` (722/1051) | master/slave init, control, blocking/IT transfer, memory read/write, DMA, IRQ | GPIO, RCC, NVIC, DMA | blocking + IT + slave | `05_I2C`, `06_I2C-IRQ`, `07_I2C-Slave` | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| TIM | `stm32f446xx_tim_driver.h/.c` (513/574) | time base, prescaler, ARR, output compare/PWM, input capture, break/dead-time, IRQ | RCC, NVIC | polling + IRQ + PWM/IC | none | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| DMA | `stm32f446xx_dma_driver.h/.c` (442/396) | stream init/de-init/config, start/stop, peripheral transfer, IRQ/callbacks, flags | RCC, NVIC | IRQ/callback | used by SPI/USART/I2C paths (no dedicated example) | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| ADC | `stm32f446xx_adc_driver.h/.c` (630/547) | init, clock prescaler, multi-mode, sequence/scan, regular/injected conversion, watchdog, DMA, IRQ | RCC, NVIC, DMA | polling + IT + DMA | none | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| CRC | `stm32f446xx_crc_driver.h/.c` (144/111) | reset, polynomial config, word/buffer calculate, ID read | RCC | polling | none | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| PWR | `stm32f446xx_pwr_driver.h/.c` (228/206) | regulator, PVD, wake-up pin, BOR, flags, sleep/stop/standby | device header | mode entry | none | `Platform/STM32/STM32F4/STM32F446RE/Driver/` |
| Device header | `stm32f446xx.h` (1515) | register maps, base addresses, IRQ numbers, `Status_t`, `__vo`/`__weak`, includes driver headers at end | standard C headers | N/A | all examples | `Platform/STM32/STM32F4/STM32F446RE/Driver/Inc/` |

## Other delivered files

| Item | Count / files | Import decision |
| ---- | ------------- | --------------- |
| Startup | `Startup/startup_stm32f446retx.s` | `Platform/STM32/STM32F4/STM32F446RE/Startup/GCC/` |
| Linker scripts | `STM32F446RETX_FLASH.ld`, `STM32F446RETX_RAM.ld` | `Platform/STM32/STM32F4/STM32F446RE/Linker/GCC/` |
| Newlib runtime | `Src/syscalls.c`, `Src/sysmem.c` | `Platform/Common/Runtime/GCC/Newlib/` (per-MCU override if needed) |
| CMSIS Core | none delivered | Reserved under `Platform/CMSIS/Core/Include/`; not imported in M1 |
| CMSIS Device (ST) | none delivered; custom `stm32f446xx.h` stamped in `Driver/Inc/` | `Platform/CMSIS/Device/ST/STM32F4xx/` reserved; delivered header stays in `Driver/Inc/` |
| Examples | 9 `Src/0x_*.c` files | `Projects/NUCLEO_F446RE/Examples/` |
| CubeIDE project | `.project`, `.cproject` | `Projects/NUCLEO_F446RE/CubeIDE/` |
| Baseline test | new test source | `Tests/Integration/NUCLEO_F446RE/` |
| Keil startup/scatter/runtime | new toolchain files | `STM32F446RE/{Startup,Linker}/ARMClang/`, plus `Platform/Common/Runtime/ARMClang/Retarget/` if portable |
| Keil project | new `.uvprojx` | `Projects/NUCLEO_F446RE/Keil/` |
| IDE-local metadata | `.metadata/`, `.settings/`, `*.launch` | do not import; ignored |
| Build output | `Debug/` | do not import; ignored |
| Driver-project standards | `standards/`, `AGENTS.md`, `standards/tools/` | not imported; external reference only |
| Empty include dir | `Inc/` | not imported |
| Host test binary | `Debug/spi_host_test.exe` | build artifact; not imported |

## Build configuration observations

- CubeIDE has one build configuration; there is no second build profile.
- The project source entries always list `Examples`, `Src`, and
  `Tests/Integration/NUCLEO_F446RE`; every application source except the
  selected one is excluded in the entry `excluding` attribute (default
  `test_baseline.c`; all nine examples and `Src/main.c` are excluded), so the
  build compiles the driver set, one application source, `syscalls`, and
  `sysmem`. Keil lists the same set (`Application` and `Examples` groups) with
  per-file `IncludeInBuild` values.
- Distribution artifacts are the versioned files staged in `Output/`; `Debug/`
  remains the intermediate/flash-load directory.
- The delivered project compiles with CubeIDE-managed GNU Arm Embedded.
- No `.ioc` exists; clock/pin setup is written in examples.

## Classification checklist

- [x] Device header identified: `stm32f446xx.h`.
- [x] Startup assembly and vector table identified.
- [x] Linker scripts identified (FLASH and RAM).
- [x] CubeMX-generated files: none.
- [x] IRQ handlers and callbacks identified in examples and driver headers.
- [x] Board-specific pin/clock assumptions identified in examples.
- [x] Files requiring a layout exception: none.
- [x] External project standards/tools classified as external, not imported.
- [x] IDE-local files and build output excluded.
- [x] Per-MCU platform layout and GCC/Keil split recorded.
- [x] Dual-IDE and baseline-test plan recorded in `research.md`.

## Known issues / notes

- The delivered project had no `System/` clock source; P4 added the minimal
  `SystemInit` in `System/system_stm32f446re.c` for the Keil startup, while the
  GCC startup keeps its weak default.
- Imported C sources used CRLF; repository policy normalizes them to LF. No
  source content changed during import.
- CubeIDE 2.2.0 (buildId) and GNU Tools for STM32 14.3.rel1 (GCC 14.3.1),
  Keil MDK Plus 5.31 / ARM Compiler 6.14, and STM32F4xx DFP 2.14.0 are recorded
  in the baseline table and verified again at the P6 audit.
- Board revision, ST-LINK probe firmware, and the exact flash tool were not
  recorded in the available hardware evidence; they remain explicit
  not-recorded bench fields in the M1 plan.
- No dedicated examples for TIM, DMA, ADC, CRC, PWR, and RCC.
- The driver set uses its own `Status_t` and `GPIO_Handle_t`-style API; M1 does
  not refactor it.
- `stm32f446xx.h` includes peripheral driver headers at the end; the include
  guards make this work. Preserve this behavior during the move.
- `03_ISR.c` and interrupt examples contain application-level IRQ handlers;
  they are examples, not framework code.
- Keil normalizes `ListingPath` to `.\Listings\`; this folder is generated and
  ignored. Objects remain in `.\Debug\`, and staged deliverables go to
  `.\Output\`.

## Baseline verification

| Check | Result | Evidence |
| ----- | ------ | -------- |
| Inventory reviewed against CubeIDE source list | PASS — P6 audit | Current CubeIDE build has 15 objects: 11 shared drivers, GCC startup, two Newlib runtime files, and `test_baseline.c`; Examples and `Src/main.c` are listed but excluded; delivered 37-file source set is fully mapped and no duplicate driver source exists |
| Imported files match source byte-for-byte | PASS — 37/37 files | SHA-256 comparison before import |
| Imported Git blobs match LF-normalized source | PASS — `e3529ffd...` | SHA-256 over `git show` content |
| Drivers, startup, linker, runtime imported | PASS | `b76e10b` |
| Examples imported | PASS | `b76e10b` |
| Include paths changed during import | None required | No source edits; includes resolve from planned include paths |
| CubeIDE 08_USART example build gate B1-B7 | PASS — 0 errors, 0 warnings | Clean headless build; 15 objects; ELF/HEX/MAP/LIST; text 9624, data 108, bss 2004 |
| Keil 08_USART example build gate B1-B7 | PASS — 0 errors at P4; 28 warnings were fixed in P5 | Clean `UV4 -r` build; 15 objects; AXF/HEX/MAP; Code 16844, RO-data 1052, RW-data 20, ZI-data 1140 |
| CubeIDE baseline-test build gate B1-B7 | PASS — 0 errors, 0 warnings | Current P5D clean build (retained `cubeide_after_blink_1/2.log`): 15 objects; ELF/HEX; text 8880, data 0, bss 1568; HEX `340B`, ELF `2EEE`, `CHECKSUM MATCH (content)` |
| Keil baseline-test build gate B1-B7 | PASS — 0 errors, 0 warnings after P5 fixes | Current P5D clean `UV4 -r` build from Windows shell (`Keil/build.log`): 15 units; AXF/HEX; Code 16116, RO-data 1612, RW-data 0, ZI-data 1096; HEX `064B`, AXF `3572`, `CHECKSUM MATCH (content)` |
| CubeIDE post-build artifact staging | PASS | `Build_STM32F446RE.bat` post-build hook; versioned config-free `NUCLEO_F446RE_26121700_340B.hex`/`..._2EEE.elf`/map in `CubeIDE/Output`; `checksums.xor16`, `build-info.json` with `model_version`/`modelversion_checksum` |
| Keil post-build artifact staging | PASS | After Build hook; versioned config-free `NUCLEO_F446RE_26121700_064B.hex`/`..._3572.axf` in `Keil/Output`; `checksums.xor16`, `build-info.json` with `model_version`/`modelversion_checksum` |
| CubeIDE two-clean-build checksums | PASS — content match | Current P5D: HEX `340B`, ELF `2EEE`, `NUCLEO_F446RE_26121700_*`; comparison ignores filenames |
| Keil two-clean-build checksums | PASS — content match | Current P5D: HEX `064B`, AXF `3572`, `NUCLEO_F446RE_26121700_*`; comparison ignores filenames; canonical Windows-shell invocation needed for startup debug-path case |
| Framework include isolation B7 | PASS — P6 audit re-check | `Framework/` contains only the portable model contract headers; the only include is `model_features_base.h` -> `common/model_defines_base.h`; no Platform, CMSIS, STM32, ESP-IDF, or vendor include; CubeIDE/Keil compile include sets match the layer contract |
| Maintainer real-board T1-T4 + optional T5/T6 run | PASS — UART logic captures | Decoded `USART_new.sr` button capture: T1-T4 PASS (`actual=0x00010000`, T2 `10ms=160217`, `100us=2217` cycles, T3 `sysclk=16000000 hclk=16000000`, T4 `toggles=4 readback=ok elapsed_cycles=32001817`), T5 `idle=1 pressed=0 released=1 [PASS]`, optional T5 PASS, `SUMMARY: 4/4 mandatory checks passed`, `RESULT: PASS`; recorded no-button run: T1-T4 PASS, T5 SKIP, `RESULT: PASS`. Hardware captures used CubeIDE firmware HEX `3748`; current `340B`/`2EEE` and Keil `064B`/`3572` not reflashed; board revision/probe/flash tool not recorded; full bench report in M1 plan section 14 |
| `08_USART` flashes and runs | Waived | Maintainer confirmed example hardware runs are not required; builds recorded |
| Additional examples build/run one at a time | Waived | Maintainer confirmed example hardware runs are not required; source-toggle/build checks recorded |
| No IDE-local or build-output files committed | PASS after wrapper commits | `Debug/`, `.settings/`, `Objects/`, `Listings/`, `DebugConfig/`, logs ignored |
| Wrappers list test, examples, and `Src/main.c` with one included source | PASS | CubeIDE `.cproject` entry `excluding` + clean build (15 objects, no example compiled) + toggle check to `01_LedToggle.c`; Keil `Application`/`Examples` `FileOption` `IncludeInBuild=0` + real-project rebuild after µVision reload (0 errors, 15 units, no example compiled, HEX `064B`, `CHECKSUM MATCH`) + toggle check to `08_USART.c` on a copy of the µVision-normalized project (0 errors, linked, Code 16852); `Src/main.c` composition-root placeholder exists in both NUCLEO_F446RE and HOST_TEST and remains excluded by default |
| Baseline tagged `driver-baseline` | Pending | Planned on merge commit after P6 audit PASS and maintainer authorization, together with D-017 project tag `NUCLEO_F446RE_26121700_064B`; no tag created yet |

### Keil warning baseline

The first Keil build reported 21 AC6 warnings from imported code: padding in
configuration/handle structs, implicit integer/sign conversions, and one
const-qualifier cast. The base CubeIDE build and the migrated CubeIDE build
both reported 0 warnings; the difference was the AC6 warning profile, not a
source migration drift.

The warnings were fixed with explicit `Reserved` padding fields (same size and
offset), validated `(uint8_t)` DMA stream casts, masked `(uint32_t)` I2C
shift operands, and a non-const clock-table instance pointer for de-init
lookup. The resulting Keil and CubeIDE clean builds both report 0 errors and
0 warnings.

The 37-file import was verified byte-identical to the delivered base during
P2 (LF-normalized SHA-256 `e3529ffd...`). The consolidated baseline commit
`b76e10b` differs from the delivered source in the seven documented warning-fix/
version files; later commits apply the SysTick defect correction (`SYSTICK_VAL`
added; `systick_start()` clears CTRL/CVR and COUNTFLAG before enabling;
`SysTick_Init()` programs the documented reload directly), the baseline test,
the repository C TAB/Doxygen formatting (P5C), and model-header moves into
`Src/` with build-path updates (P5D). P5C formatting is token-identical for
all 27 driver/runtime/system C/H files and left the HEX images unchanged
(`3748` CubeIDE, `4D78` Keil). P5D changed only the baseline-test indication
helper, `Src/` layout, and build metadata, so the current clean builds are
CubeIDE HEX `340B`/ELF `2EEE` and Keil HEX `064B`/AXF `3572`; no driver logic
changed. The hardware captures were produced with CubeIDE firmware HEX `3748`;
the current firmware was not reflashed. The SysTick correction was required
after the first hardware T2 run measured 18160 cycles for
`SysTick_DelayUs(100)` (about 1.1 ms) instead of about 100 us; post-fix
real-board captures pass T1-T4 (`delay10ms_cycles=160217`,
`delay100us_cycles=2217`), T5 SKIP/PASS, and button-run T5 PASS. A new warning
in either toolchain must still be reviewed and fixed, not silently suppressed.
