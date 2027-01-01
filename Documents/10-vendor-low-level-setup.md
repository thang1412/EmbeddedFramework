# 10 — Vendor Startup, Linker, and Runtime Setup

- **Status:** Accepted guide for new projects and MCU ports
- **Scope:** CMSIS, device headers, startup, linker, runtime, and retarget files
- **Related:** [Architecture/02-hardware-abstraction.md](Architecture/02-hardware-abstraction.md),
  [09-project-creation-guide.md](09-project-creation-guide.md),
  [04-build-system.md](04-build-system.md),
  [05-repository-layout.md](05-repository-layout.md),
  [../Platform/THIRD_PARTY.md](../Platform/THIRD_PARTY.md)

## 1. Purpose

Low-level vendor files are where a new project or MCU port most often fails.
This document defines which file belongs to which owner, how to select it for a
toolchain, and what to verify before adding it to a maintained project.

CMSIS, startup, linker, runtime, and vendor-SDK files are **vendor or toolchain
material**, not framework code. They keep their own source, version, license,
and modification record. The framework owns the HAL contract; the platform owns
the adaptation; the vendor file supplies the device-specific boot and link
mechanics.

The `Driver/` directory is different: its register-level driver and current
device header are **project-owned code**, not vendor ST HAL. They live on the
platform side because they touch registers, but they are maintained like
project code. If vendor ST HAL is introduced later, it is third-party material
with its own directory and provenance entry; it does not replace `Driver/`.

## 2. Ownership matrix

| File kind | Owner | Location | May be shared? |
| --------- | ----- | -------- | -------------- |
| CMSIS Core | ARM | `Platform/CMSIS/Core/Include/` | Yes, after version/provenance review |
| CMSIS Device support | ST | `Platform/CMSIS/Device/ST/<family>/` | Yes within the family after review |
| Device header (current custom) | Project | `Platform/<vendor>/<family>/<mcu>/Driver/Inc/` | Only the exact MCU |
| Register-level driver | Project | `Platform/<vendor>/<family>/<mcu>/Driver/{Inc,Src}/` | Only after a port review |
| GCC startup | ST/toolchain template | `.../<mcu>/Startup/GCC/` | No, per MCU |
| ARMClang startup | Keil device pack | `.../<mcu>/Startup/ARMClang/` | No, per MCU |
| GCC linker script | ST/toolchain template | `.../<mcu>/Linker/GCC/` | No, per MCU |
| ARMClang scatter file | project-derived | `.../<mcu>/Linker/ARMClang/` | No, per MCU |
| GCC/Newlib runtime | ST/toolchain template | `Platform/Common/Runtime/GCC/Newlib/` | Only after heap/retarget proof |
| ARMClang retarget | project or ARM library | `Platform/Common/Runtime/ARMClang/Retarget/` | Only after library/ABI proof |
| System initialization | project/platform | `.../<mcu>/System/` | No, per MCU |

The exact imported files and their provenance are recorded in
[../Platform/THIRD_PARTY.md](../Platform/THIRD_PARTY.md); this document explains
how to use them. Vendor/toolchain-owned paths are marked `linguist-vendored`
in `.gitattributes`, and upstream whitespace is preserved.

## 3. CMSIS and device support

### 3.1 CMSIS Core

CMSIS Core provides the Cortex-M core definitions and intrinsics. It is owned by
ARM and is independent of the STM32 device family. Keep it under
`Platform/CMSIS/Core/Include/`, not mixed into an MCU directory.

Before importing:

- record the CMSIS Core version and license;
- verify the compiler include path uses the intended Core header;
- do not add a second copy inside a driver or project directory.

No CMSIS Core file is imported in the current STM32F446RE baseline. The
directory is a reserved placeholder.

### 3.2 CMSIS Device support

CMSIS Device support is vendor-owned and family-specific. Keep ST device headers
and optional system source under
`Platform/CMSIS/Device/ST/<family>/{Include,Source}/`.

Do not mix ARM Core and ST Device headers in one directory. Do not replace a
working project-specific device header with a CMSIS Device header unless the
change is reviewed and its behavior is verified.

For the current STM32F446RE baseline, the device header remains under
`Driver/Inc/`; the CMSIS Device directories are reserved. A future replacement
must update include paths, register definitions, startup expectations, and
provenance together.

## 4. Startup files

### 4.1 GCC startup

Use the STM32CubeIDE/GCC startup under `Startup/GCC/`. It is GNU assembler
syntax and typically:

- defines the vector table and weak default handlers;
- loads `_estack` from the linker script;
- calls `SystemInit`, copies `.data`, zeroes `.bss`, calls `__libc_init_array`,
  then calls `main`;
- expects linker symbols such as `_sidata`, `_sdata`, `_edata`, `_sbss`,
  `_ebss`, and `_estack`.

Verify that the linker script defines every symbol the startup uses. Do not use
this file in an ARMClang/Keil target.

### 4.2 ARMClang startup

Use the Keil device-pack startup under `Startup/ARMClang/`. It is ARM
assembler syntax (`AREA`, `PROC`, `EXPORT`, `DCD`) and differs from the GCC
startup:

- it imports `SystemInit` instead of providing a weak empty default;
- it branches to the ARM C library `__main`, not directly to `main`;
- it relies on the scatter file and the selected C library for image loading.

Keep the `armasm` path; the integrated armclang assembler reads this
file as GNU syntax and fails. Provide exactly one `SystemInit` in `System/` or
the project. Do not add the GCC startup to a Keil target.

## 5. Linker and scatter files

### 5.1 GCC linker script

Use the STM32CubeIDE/GCC `.ld` file under `Linker/GCC/`. It defines:

- `MEMORY` regions: FLASH origin/size and RAM origin/size;
- entry point `Reset_Handler`;
- `.isr_vector`, `.text`, `.rodata`, `.data`, `.bss`, heap and stack symbols;
- `_estack`, `_sidata`, `_sdata`, `_edata`, `_sbss`, `_ebss` used by startup.

The memory map must come from the exact MCU datasheet/reference manual, not
from a sibling MCU. Check the map after linking; do not trust the script name.

### 5.2 ARMClang scatter file

The scatter file under `Linker/ARMClang/` is toolchain-specific and normally
project-derived from the same memory map as the GCC linker script. It defines
the load/execution regions and places the reset vector and sections.

A scatter file is not interchangeable with a `.ld` file. Verify:

- load region base and size match FLASH;
- execution RAM base and size match the MCU;
- the reset vector is first in the image;
- stack/heap placement matches the startup and C library choice;
- the linker map reports the expected regions and no overflow.

### 5.3 Bootloader layout

When a bootloader is introduced, the application's FLASH origin and vector
table offset change. The per-MCU `Build_<MCU>.bat` owns the merge/offset policy;
the startup and linker/scatter files must agree with it. Do not hide bootloader
offsets inside a generic tool.

## 6. Runtime and retarget

### 6.1 GCC/Newlib

`Platform/Common/Runtime/GCC/Newlib/` contains the CubeIDE `syscalls.c` and
`sysmem.c`. They provide the Newlib system-call layer and heap support. The
current `_write` implementation uses ITM, not a UART; product code that needs a
UART console must provide its own retarget.

Newlib runtime is not automatically valid for ARMClang/Keil. Sharing it requires
evidence that the heap, `_sbrk`, `_write`, and library behavior are compatible.

### 6.2 ARMClang/microlib and retarget

`Platform/Common/Runtime/ARMClang/Retarget/` contains the project retarget for
the current Keil baseline. The baseline links with microlib and provides a weak
`Platform_ConsolePutChar` hook; the default discards `printf` output. Product
code may override the hook with ITM or UART output.

The Keil startup imports `SystemInit`; the current baseline supplies a minimal
no-op in `Platform/STM32/STM32F4/STM32F446RE/System/` so the reset clock remains
HSI 16 MHz. Do not add a second `SystemInit`.

## 7. New project or MCU setup sequence

1. Identify the exact MCU, package, FLASH size, RAM size, and any CCM/backup
   regions.
2. Select the device pack or CMSIS Device version.
3. Add the exact MCU directory under `Platform/<vendor>/<family>/<mcu>/`.
4. Add or select:
   - `Driver/Inc`, `Driver/Src`;
   - `Startup/GCC`, `Startup/ARMClang`;
   - `Linker/GCC`, `Linker/ARMClang`;
   - `System/`;
   - `HAL/`.
5. Add CMSIS Core and Device files only when actually required; record them.
6. Record every imported low-level file in `Platform/THIRD_PARTY.md` before or
   with the import.
7. Add include paths, defines, source groups, startup, and linker/scatter
   selection to each maintained project wrapper.
8. Build both maintained toolchains from a clean state.
9. Inspect the source list, map, region sizes, entry point, and artifacts.
10. Run the target baseline test and record hardware evidence.

## 8. Verification checklist

| Check | Pass condition |
| ----- | -------------- |
| Startup count | Exactly one startup per toolchain; GCC and ARMClang never together |
| System init | Exactly one `SystemInit`; weak/strong expectations understood |
| Linker symbols | Startup references resolve in the selected linker/scatter file |
| Memory map | FLASH/RAM origin and size match the exact MCU |
| Vector placement | Reset vector is first; bootloader offset is correct when used |
| Runtime | newlib/microlib choice matches the compiler; retarget is intentional |
| Source list | No duplicate driver, startup, device header, or CMSIS copy |
| Artifacts | ELF/AXF and HEX produced; map checked for overflow |
| Provenance | Source, version, license, and modification recorded |
| Reproduction | A clean rebuild produces the expected local checksum |

## 9. Common failures

| Symptom | Likely cause | Fix |
| ------- | ------------ | --- |
| `AREA`, `PROC`, `EXPORT` errors in Keil | GCC startup used with armclang integrated assembler | Use the ARMClang startup and armasm path |
| Missing `SystemInit` in Keil | Keil startup imports it, project has no system source | Add exactly one platform `SystemInit` |
| Link fails on `_sidata`, `_sdata`, `_ebss` | GCC startup paired with a scatter file or wrong linker script | Match startup and linker for the toolchain |
| Image starts at wrong address | Scatter/linker memory map differs from the MCU or bootloader | Recheck FLASH origin, vector offset, and map |
| Stack/heap corruption | Linker stack/heap and startup/library disagree | Use one consistent runtime model |
| `printf` disappears | ITM/microlib retarget discards output | Use direct USART API or override the console hook |
| New project inherits old device | Copied project wrapper without updating device/pack | Update device, pack, startup, linker, and defines together |

## 10. Current baseline reference

The STM32F446RE baseline uses:

- GCC startup and `.ld` linker from the STM32CubeIDE template;
- ARMClang startup from Keil STM32F4xx DFP 2.14.0;
- ARMClang scatter derived from the GCC memory map;
- GCC/Newlib runtime under `Platform/Common/Runtime/GCC/Newlib/`;
- ARMClang/microlib retarget and a minimal `SystemInit`;
- the project device header under `Driver/Inc/` while CMSIS Device remains
  reserved.

The current verified build, warning, checksum, and hardware status is recorded
in the active task plan; this document defines the setup contract, not live
execution status.
