# M1 Migration Research

Research for importing the delivered STM32F446RE project while keeping both
CubeIDE and Keil verification paths, adding a baseline test, and fitting the
framework standards/tooling.

## 1. Delivered baseline

- Path: `D:\UserData\Project\STM32\CubeIDE\target\13_Drivers`
- Git commit: `3fa6d30997b5af8761fbf05e01e4297b03c07200`
- Branch: `master`, clean.
- Custom driver set upstream version 3.0.0; the EmbeddedFramework baseline
  version is reset to 1.0.0. No CubeMX `.ioc`.
- CubeIDE Debug builds `08_USART.c`; other examples are excluded by the Debug
  source entries.
- Examples live in `Src/`; startup and linker are GCC/CubeIDE artifacts.

## 2. Platform layout decision

Use one directory per MCU, splitting CMSIS ownership, runtime by compiler, and
startup/linker by toolchain:

```text
Platform/
├── Common/
│   └── Runtime/
│       ├── GCC/Newlib/        # GCC syscalls.c, sysmem.c
│       └── ARMClang/Retarget/ # ARMClang retarget; content decided in P4
├── CMSIS/
│   ├── Core/Include/          # ARM CMSIS Core
│   └── Device/ST/STM32F4xx/
│       ├── Include/           # ST device/system headers
│       └── Source/            # optional ST system source
└── STM32/STM32F4/
    ├── Common/                # only proven-shared F4 code
    └── STM32F446RE/
        ├── Driver/{Inc,Src}/  # F446RE register drivers + delivered device header
        ├── HAL/               # framework HAL backend (not vendor ST HAL)
        ├── Startup/{GCC,ARMClang}/
        ├── System/            # clock/system initialization (C)
        └── Linker/{GCC,ARMClang}/
```

Rules:

- `CMSIS/Core` and `CMSIS/Device/ST/STM32F4xx` are separate because ARM Core
  and ST device support have different owners, versions, and licenses. Any
  imported files are recorded in `Platform/THIRD_PARTY.md`.
- The delivered `stm32f446xx.h` is a project-specific device header, not the
  ST CMSIS Device package. It stays under `Driver/Inc/` during the
  behavior-preserving import. Replacing it with ST CMSIS Device files is a
  later decision, not part of M1.
- No CMSIS Core or ST CMSIS Device file is delivered today. The CMSIS
  directories are reserved placeholders and stay empty in M1.
- `Platform/Common/Runtime/GCC/Newlib/` holds the delivered GCC/Newlib runtime
  when it is portable. A per-MCU override is allowed if heap, retarget, or
  memory behavior differs.
- `Runtime/ARMClang/Retarget/`, `Startup/ARMClang/`, and `Linker/ARMClang/` are
  reserved locations, not imported content. P4 may populate them only after
  deciding and verifying the Keil startup/scatter/retarget source. No
  speculative files are created now.
- `HAL/` is framework-owned adaptation code implementing
  `Framework/Inc/hal/` contracts on top of the MCU driver. It is not a copy of
  vendor ST HAL. If vendor ST HAL is ever introduced, it is third-party code
  recorded in `Platform/THIRD_PARTY.md` and kept in its own directory; it does
  not replace the framework backend.
- ARMClang is the compiler; Keil is the IDE/project. Toolchain-named
  directories follow the compiler, while project files follow the IDE.
- Promote code to `Common/` only when it is proven compatible across targets
  (AR-15), not merely because the MCUs share a CPU architecture or product
  family.
- A future STM32F401RE gets its own sibling directory; it does not share the
  F446RE startup, linker, device header, or system code by accident.

## 3. CubeIDE path

The delivered project is GCC-based:

- startup: GNU assembler syntax;
- linker: GNU linker script;
- runtime: newlib `syscalls.c` / `sysmem.c`;
- debug configuration: Eclipse/CDT managed build with GNU Arm Embedded.

These files move to:

- `STM32F446RE/Startup/GCC/` (GCC startup);
- `STM32F446RE/Linker/GCC/` (GCC linker scripts);
- `Platform/Common/Runtime/GCC/Newlib/` (`syscalls.c`, `sysmem.c`).

The CubeIDE project moves to `Projects/NUCLEO_F446RE/CubeIDE/` and its source
entries point at the shared tree. The delivered code does not use CMSIS Core
headers; the `Platform/CMSIS` tree is reserved for a later, explicitly recorded
import.

## 4. Keil path

Keil/ARM Compiler 6 does not consume the GCC startup, GNU linker script, or
newlib syscalls as-is:

| Area | Delivered GCC artifact | Keil requirement |
| ---- | ---------------------- | ---------------- |
| Startup | GNU `.s` with `.syntax`, `.section`, `.word` | Keil/ARM-compatible startup or verified AC6 GNU assembler support |
| Linker | GNU `.ld` | Keil scatter file (`.sct`) |
| Runtime | newlib `syscalls.c`/`sysmem.c` | Keil/microlib retarget or equivalent |
| Vector/linker symbols | `_sidata`, `_sdata`, `_edata`, `_sbss`, `_ebss`, `_estack` | scatter symbols or equivalent startup |
| C sources | `__attribute__((weak))`, `volatile`, fixed-width types | AC6 supports GNU-style attributes; verify build warnings |

The C driver sources should be reusable without a fork. Keil startup goes under
`STM32F446RE/Startup/ARMClang/` and the scatter file under
`STM32F446RE/Linker/ARMClang/`; the Keil project goes under
`Projects/NUCLEO_F446RE/Keil/`. These locations are reserved now, but stay
empty until P4 selects and verifies their contents.

The newlib runtime under `Platform/Common/Runtime/GCC/Newlib/` is not
automatically a Keil runtime. ARMClang retarget/microlib is a separate runtime
decision and may live under `Platform/Common/Runtime/ARMClang/Retarget/` if it
is portable, or in the Keil project if it is not. The choice and the exact
toolchain files are recorded in `Platform/THIRD_PARTY.md`.

Research decisions still open:

1. Use a Keil-compatible startup generated from the GCC vector table or the
   vendor device-pack startup.
2. Define the Keil scatter file from the same memory map as the GCC linker
   script.
3. Decide whether Keil uses microlib and a minimal retarget, or a full C library
   retarget.
4. Record the exact Keil device pack and ARM Compiler 6 version.

## 5. Baseline test

Add a dedicated target test under:

```text
Tests/Integration/NUCLEO_F446RE/
```

The baseline test is not an example. It verifies the imported driver API and
board baseline:

- `Driver_GetVersion()` returns the expected 1.0.0 version.
- SysTick delay completes and returns.
- RCC SYSCLK read-back is nonzero and matches the documented clock.
- GPIO PA5 output toggles and PC13 input is readable.
- Optional USART1 pass/fail line for bench visibility.

The test must build from the shared tree in both CubeIDE and Keil. It does not
replace the delivered examples; examples verify bus protocols and peer devices.

## 6. Standards and tools

- Framework rules and standards govern new files, tests, project glue, and
  refactoring.
- Shared runtime is allowed only for proven-compatible compiler/runtime
  behavior (AR-15); GCC/Newlib never implies ARMClang/Keil compatibility.
- Imported driver code keeps its upstream style until that module is
  refactored; do not run the framework `clang-format` over it.
- The delivered `standards/` and `standards/tools/` are reference material:
  `check.py`, `fmt.py`, `test_host.py`, and the driver-specific layout rules.
  They are not imported into the framework root because they would conflict
  with the framework rules.
- CI/CD direction:
  - current: documentation checker and Git hygiene;
  - M1: CubeIDE and Keil manual build/flash evidence;
  - later: CMake host tests, ARMClang/GCC parity, and automated target
    verification.

## 7. Import sequence

1. Inventory (this plan).
2. Behavior-preserving move into the per-MCU platform tree.
3. CubeIDE project integration.
4. Keil project integration.
5. Baseline test + hardware verification in both IDEs.
6. Review, audit, tag `driver-baseline`, merge, close plan.
