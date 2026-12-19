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
- CubeIDE builds `08_USART.c` in the delivered project; repository wrappers
  select one application/test/example source at a time.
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
- build configuration: Eclipse/CDT managed build with GNU Arm Embedded (one
  build configuration; `Debug/` holds intermediates and the flash-load image).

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

Research decisions resolved during P1–P4:

1. Keil uses the vendor device-pack ARMClang startup under
   `Platform/STM32/STM32F4/STM32F446RE/Startup/ARMClang/`.
2. The Keil scatter file matches the GCC linker memory map under
   `Platform/STM32/STM32F4/STM32F446RE/Linker/ARMClang/`.
3. Keil uses microlib with the minimal ARMClang retarget under
   `Platform/Common/Runtime/ARMClang/Retarget/`.
4. The verified Keil device pack is STM32F4xx DFP 2.14.0 with ARM Compiler 6.14.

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
- Driver code follows the repository C standard under `standards/c/` and
  passes the TAB formatter/checker in `Tools/standards/` (P5C).
- External reference standards/tools were used only as research input; the
  repository owns its standard and tooling under `standards/` and `Tools/`.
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
