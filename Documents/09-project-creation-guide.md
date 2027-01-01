# 09 — Project Creation and Toolchain Onboarding

- **Status:** Accepted guide; NUCLEO-F446RE CubeIDE and Keil wrappers verified
- **Scope:** Creating product projects, board support, and new MCU platforms
- **Related:** [Architecture/01-system-architecture.md](Architecture/01-system-architecture.md),
  [Architecture/02-hardware-abstraction.md](Architecture/02-hardware-abstraction.md),
  [04-build-system.md](04-build-system.md),
  [05-repository-layout.md](05-repository-layout.md),
  [06-development-workflow.md](06-development-workflow.md),
  [../standards/git-workflow.md](../standards/git-workflow.md)

## 1. Purpose

This guide defines how to create a new firmware project wrapper without
duplicating framework or platform source. It covers STM32CubeIDE, Keil µVision,
STM32CubeMX, the M4 CMake host test path, and the future CMake STM32/ESP-IDF
paths.

The project wrapper is metadata and build configuration. The shared source tree
remains the only copy of framework, platform, BSP, and product code.

## 2. Core rules

1. A project is a **wrapper**, not a source copy. It points at
   `Framework/`, `Platform/`, `BSP/`, and `Projects/<PRODUCT>/Src/`. Product
   source and configuration files live under `Projects/<PRODUCT>/Src/`; never
   leave `model_defines.h` or `model_features.h` at project root.
2. One project wrapper per environment:
   `Projects/<PRODUCT>/{CubeIDE,Keil,CMake,ESP-IDF}/`.
3. Every wrapper must be verified by the actual IDE/toolchain before it is
   accepted. XML that merely looks valid is not enough.
4. Agent-generated project metadata is allowed when it is based on a verified
   template and passes the acceptance gates in section 9.
5. No absolute paths in project files. Use project-relative paths or Eclipse
   linked resources.
6. One startup implementation per build. GCC builds use GCC startup; ARMClang
   builds use ARMClang startup. Never compile both.
7. Runtime follows the compiler: GCC/Newlib for GCC, ARMClang/microlib or the
   documented ARMClang retarget for Keil.
8. Do not copy generated CubeMX/HAL code into the repository without an
   approved intake plan, provenance records, and the correct platform
   placement.
9. Do not let an IDE project become the only place a source file is listed.
   The shared tree is the source of truth.
10. A new product, board, or MCU starts from the team loop and a task plan; the
    plan controls timing and evidence, not this guide.
11. Every product supplies complete `model_defines.h` and `model_features.h`
    under `Projects/<PRODUCT>/Src/` implementing the base contract in
    `Framework/Inc/common/`; every build target selects exactly one
    `Projects/<PRODUCT>/Src/` include directory and defines
    `EF_EXPECTED_PROJECT_ID` matching it (D-016).
12. Before modifying code or build configuration under `Platform/`,
    `Framework/`, or `Projects/`, verify the unchanged baseline with a clean
    build in the maintained toolchain(s) and record the result/checksums
    (BR-19).

## 3. Choosing the work type

| Need | First step | Reusable pieces |
| ---- | ---------- | --------------- |
| New product on an existing MCU and board | Create `Projects/<PRODUCT>/` and a BSP binding | Framework, platform, BSP, device layers |
| New board on an existing MCU | Add `BSP/<BOARD>/` | Framework, platform, project wrapper pattern |
| New MCU in an existing family | Add `Platform/<VENDOR>/<FAMILY>/<MCU>/` | Framework, HAL contracts, project pattern |
| New MCU family or vendor | Add a new platform branch | Framework and HAL contracts only |
| New application feature | Add source under the proper layer | Existing project wrappers |

A new MCU is not created by copying another MCU's startup, linker, device
header, or system file. Promote code to `Common/` only after compatibility is
proven on at least two targets (AR-15).

## 4. Project wrapper layout

```text
Projects/<PRODUCT>/
├── Src/
│   ├── main.c             # composition root; thin wiring only
│   ├── model_defines.h    # required MODEL_* values (validated contract)
│   ├── model_features.h   # required MODEL_FEATURE_* flags (validated contract)
│   └── (other product .c/.h and configuration files)
├── CubeIDE/
│   ├── .project
│   └── .cproject
├── Keil/
│   └── <PRODUCT>.uvprojx
├── CMake/                 # added when the CMake target milestone lands
└── Examples/              # optional bench examples, outside Src/
```

`Src/` is the only product source/configuration directory. `Examples/` and the
IDE/build wrapper directories stay siblings of `Src/`; do not place
`main.c`, `model_defines.h`, or `model_features.h` at the project root.

Tracked files:

- `.project`, `.cproject`, and `<PRODUCT>.uvprojx`
- the product `Src/main.c`, `Src/model_defines.h`, `Src/model_features.h`, other
  `Src/` source/configuration files, and `Examples/`
- BSP and platform files referenced by the wrapper

Not tracked:

- CubeIDE `.settings/`, `.metadata/`, generated `Debug/` intermediates and
  `Output/` artifacts, launch files
- Keil `.uvoptx`, `.uvguix.*`, `Objects/`, `Listings/`, `DebugConfig/`, build
  logs
- generated HEX/ELF/AXF/MAP artifacts

`.settings/` and the Keil debug configuration are environment-local. A clean
checkout must build after the IDE regenerates them.

## 5. STM32CubeIDE

### 5.1 Base the project on the verified wrapper

Start from the verified `Projects/NUCLEO_F446RE/CubeIDE/` wrapper. Change the
project name, output name, selected application/test, and product paths; keep
the build model and toolchain structure.

The wrapper uses Eclipse linked resources rather than copied folders:

| Linked name | Target |
| ----------- | ------ |
| `Framework` | `../../../Framework` |
| `Platform`  | `../../../Platform` |
| `BSP`       | `../../../BSP` |
| `Src`       | `../Src` |
| `Examples`  | `../Examples` |
| `Tests`     | `../../../Tests` |

From the project directory, `../../../` is the repository root.

### 5.2 Build configuration

Set or verify:

- MCU: `STM32F446RETx` for the current target; use the exact device for a new
  project.
- Core: Cortex-M4; FPU/ABI as documented for the wrapper.
- Defines: `STM32`, `STM32F4`, `STM32F446RETx`,
  `EF_EXPECTED_PROJECT_ID=<product id>` (for NUCLEO-F446RE:
  `0x00044601`), plus other product-specific defines.
- Include paths: `Framework/Inc`, `Projects/<PRODUCT>/Src` (linked as `Src`,
  so `${workspace_loc:/${ProjName}/Src}` resolves; without the link use
  `${workspace_loc:/${ProjName}}/../Src`), the exact MCU `Driver/Inc`, and the
  MCU `HAL` directory. Add `BSP/<BOARD>` only when the BSP exists. Give each
  directory its own `listOptionValue`; never put `A | B` inside an actual
  compiler include entry. (` | ` is only the separator inside the IDE
  `Defaults` metadata string.) Do not add `Framework/Inc/common` separately;
  `common/...` includes resolve from `Framework/Inc`.
- Source entries: the exact MCU `Driver/Src`, `Startup/GCC`,
  `Platform/Common/Runtime/GCC/Newlib`, `Tests/Integration/<BOARD>`, `Examples`,
  and `Src`. Integration tests under `Tests/Integration/<BOARD>/` are flat
  `.c` files that define `main()`; any other `.c` file there without `main()`
  is a helper compiled with the active test and must not define `main()`. The
  `Tests/Integration/<BOARD>` entry excludes every `.c` file there while a
  source or example is selected, and excludes only the other test `.c` files
  while a test is active. `Examples` and `Src` name all but the selected source
  in their entry `excluding` attribute, so exactly one application target is
  compiled; `Src` lists the product `main.c` composition-root slot and
  excludes it while another application target (integration test or one
  example) is selected. Use `python Tools/build/select_active_source.py`
  (`--list`, `--show`, `<target>`, `--main`, `--dry-run`; no action opens the
  interactive chooser) to update both wrappers together; restore `--main`
  before merge.
- Linker script: `Platform/STM32/STM32F4/STM32F446RE/Linker/GCC/`.
- Artifact: ELF and HEX output enabled; MAP/listing retained during the build
  check.

Do not add `Platform/CMSIS/` until CMSIS is actually imported and recorded in
`Platform/THIRD_PARTY.md`.

### 5.3 Build verification

From a clean build directory, run the IDE build and confirm:

- 0 errors and no unresolved symbols
- the exact approved source set, with no duplicate driver copy
- ELF and HEX produced
- warnings recorded against the accepted baseline
- the source list shows one startup and the matching runtime

A headless build may be used for automation. Derive the parameters from the
project files: `<PROJECT_NAME>` is `<name>` in `.project`, `<CONFIG>` is the
single `<configuration name="...">` entry read from `.cproject` (do not assume
or record a profile label), and `<WORKSPACE>` is any writable workspace directory:

```text
stm32cubeidec.exe -nosplash -application \
  org.eclipse.cdt.managedbuilder.core.headlessbuild \
  -data <WORKSPACE> -cleanBuild <PROJECT_NAME>/<CONFIG>
```

For a new/empty workspace, import once with a native Windows `-import`
`<PROJECT_DIR>` path (or import through the IDE); after that `-cleanBuild`
works. Passing `-import D:/...` from Git Bash can be parsed as an Eclipse URI
scheme and fails. Do not run headless while the project is open in the GUI.
There is one build configuration: `Debug/` contains intermediates and the
image loaded for debugging/flashing, while `Output/` contains versioned
artifacts for distribution and tag-traceable release; releases are identified
by tags, not by a build-profile label.
Bound failed runs with a timeout; check the build log and
`Output/checksum-compare.txt` (two clean builds must report `MATCH`). Complete
commands for Git Bash, cmd.exe, PowerShell, and the CubeIDE GUI workflow are in
[../Tools/build/README.md](../Tools/build/README.md).

## 6. Keil µVision

### 6.1 Base the project on the verified wrapper

Start from `Projects/NUCLEO_F446RE/Keil/NUCLEO_F446RE.uvprojx`. Change the target
and output names, device, pack, startup, scatter file, source groups, and
product paths. Keep the ARMClang configuration.

### 6.2 Target configuration

Verify:

- Device: exact STM32 part number; for the current target `STM32F446RETx`.
- Pack: `Keil.STM32F4xx_DFP.2.14.0` (or a later reviewed version).
- Compiler: ARM Compiler 6 (AC6), not ARM Compiler 5.
- CPU: Cortex-M4; FPU/ABI recorded and reviewed. Do not assume ABI parity
  between CubeIDE and Keil.
- Defines: `STM32`, `STM32F4`, `STM32F446RETx`, and `__MICROLIB` when microlib
  is selected, plus `EF_EXPECTED_PROJECT_ID=<product id>` (for NUCLEO-F446RE:
  `0x00044601`).
- Include paths: `Framework/Inc`, `Projects/<PRODUCT>/Src` (for example
  `..\..\..\Projects\NUCLEO_F446RE\Src`), the exact MCU `Driver/Inc`, and
  `HAL`. Do not include the old project-root path.
- Startup: `Platform/.../Startup/ARMClang/startup_stm32f446xx.s`.
- System: the platform `System/` source, with one `SystemInit` definition.
- Scatter: `Platform/.../Linker/ARMClang/STM32F446RETX_FLASH.sct`.
- Runtime: `Platform/Common/Runtime/ARMClang/Retarget/retarget.c` or a
  product-specific retarget.
- Source groups: `Application` (baseline test included, `Src/main.c` listed but
  excluded), `Examples` (all examples listed, **Include in Target Build**
  cleared), all 11 platform drivers, startup, system, and retarget. Exactly one
  application source is included in the build. Never add the GCC startup or GNU
  linker script.

The ARMClang startup uses ARM assembler syntax. Keep the `armasm`
path; the integrated armclang assembler reads the file as GNU syntax and fails.
uVision may omit the explicit `uClangAs` field after it rewrites the project, so
verify the build log shows the startup assembling successfully. Do not convert
the imported startup unless that conversion is part of an approved change.

### 6.3 Build verification

Run a clean rebuild from the Windows directory containing the `.uvprojx`:
`UV4.exe -r <PROJECT_FILE> -t <TARGET_NAME> -j0 -o <BUILD_LOG>` (`<TARGET_NAME>`
comes from `<TargetName>` in the `.uvprojx`; omit `-t` only with one target).
Use cmd.exe, PowerShell, or a `.bat` (from Git Bash bridge through
`cmd.exe //c`); do not invoke `UV4.exe` directly from Git Bash. Read the build
log rather than relying only on the exit code. `Debug/` holds intermediates and
the image loaded for debugging/flashing; `Output/` holds versioned distribution
artifacts. If another target is added later, give it its own post-build output
directory. Exact commands for cmd.exe, PowerShell, Git Bash, and the Keil GUI
rebuild workflow are in [../Tools/build/README.md](../Tools/build/README.md).
Confirm:

- 0 errors and an AXF/HEX produced
- the exact approved source set
- one startup and one system initialization
- the scatter file is the one in `Linker/ARMClang/`
- warnings are classified and recorded

Keil may return exit code 1 when warnings are present even though the build
succeeded. Acceptance is decided from the build log: 0 errors, a produced AXF,
and every warning accounted for. Do not treat the exit code alone as the result.

## 7. STM32CubeMX

STM32CubeMX is a planning and reference tool, not the source of truth.

Allowed uses:

- Plan pin assignment, alternate functions, clock tree, and peripheral
  configuration.
- Generate a scratch project to read the device/clock parameters or to compare
  with the current platform implementation.
- Produce reference startup/linker files for a new MCU intake.

Not allowed without an approved intake:

- Committing a generated `Core/`, `Drivers/`, HAL, startup, linker, or `.ioc`
  tree into `Framework/` or `Platform/`.
- Letting generated HAL code replace the framework HAL backend.
- Adding a second copy of device headers, startup, or linker files.
- Treating a generated project as build evidence for this repository.

If a generated file is adopted, move it to the correct platform directory,
record it in `Platform/THIRD_PARTY.md`, and verify it with the target IDE.
CubeMX `.ioc` files are tracked only when the product intentionally depends on
CubeMX; record that decision.

## 8. New board and new MCU

### 8.1 New board

1. Add `BSP/<BOARD>/` with the pin map, resource assignments, and board
   initialization.
2. Keep product policy out of the BSP.
3. Create or copy the product project wrapper and point it at the new BSP.
4. Build and run the baseline test before adding product features.

### 8.2 New MCU

1. Add `Platform/<VENDOR>/<FAMILY>/<MCU>/` with `Driver/`, `HAL/`, `Startup/`,
   `System/`, and `Linker/`.
2. Split CMSIS Core and vendor device support under `Platform/CMSIS/` when
   imported; record provenance.
3. Provide GCC and ARMClang startup/linker variants when both toolchains are
   maintained.
4. Add the HAL backend for the framework contracts.
5. Add a BSP and a product wrapper, including complete `Src/model_defines.h`
   and `Src/model_features.h` with a unique project ID.
6. Do not share another MCU's startup, linker, device header, or system file by
   accident. Prove compatibility first (AR-15).
7. Run the build gates in both maintained toolchains and the target hardware
   checklist.

## 9. Acceptance criteria for a new project

A new project is accepted only when all of these are true:

- CubeIDE imports the project and a clean build of the single project
  configuration succeeds.
- Keil opens the project and a clean rebuild succeeds with the documented
  compiler.
- The build uses the exact approved source set; no duplicate driver, startup,
  or system source exists.
- Only the startup and runtime matching the active toolchain are compiled.
- The linker memory layout matches the MCU (FLASH/RAM origin and size).
- ELF/AXF and HEX are produced; MAP and size are recorded.
- No absolute path or developer-specific path is required.
- No other MCU/project configuration is changed by the wrapper.
- Framework code has no platform/vendor include, directly or transitively.
- `Src/model_defines.h` and `Src/model_features.h` define every required value
  for the product, the `Src/` project include path is present in both IDE
  wrappers, and `EF_EXPECTED_PROJECT_ID` matches `MODEL_PROJECT_ID`.
- Docs and `Platform/THIRD_PARTY.md` are updated in the same change.
- The target baseline test and its real-board checklist are ready.

## 10. Post-build artifacts and checksums

Every MCU has one main post-build batch, named `Build_<MCU>.bat`. The IDE hooks
call only this file; it owns device-specific naming, roles, and future
bootloader/merge policy, and calls common child tools in `Tools/build/`.

Current target:

```text
Projects/NUCLEO_F446RE/Build_STM32F446RE.bat
```

The build separates intermediates from deliverables:

```text
Projects/NUCLEO_F446RE/CubeIDE/{Debug,Output}/
Projects/NUCLEO_F446RE/Keil/{Debug,Output}/
```

`Debug/` contains compiler/linker intermediates and listings plus the ELF/AXF
loaded for debugging/flashing. `Output/` contains versioned canonical artifacts,
`checksums.xor16`, and `build-info.json`. Releases are identified by tags, not
by separate build configurations or output profiles.
Neither intermediates nor outputs are committed. Checksums describe the binary
file contents, not the artifact filenames; comparisons ignore names.

The artifact filename carries the compiled model version and the XOR-16
checksum of its content:

```text
<ARTIFACT_BASE>_<MODEL_VERSION>_<XOR16>.<ext>
NUCLEO_F446RE_26121700_A24F.hex
NUCLEO_F446RE_26121700_B7C1.elf   # or .axf
NUCLEO_F446RE_26121700_A24F.map
```

`MODEL_VERSION` is the eight packed-BCD digits `YYMMDDBB` read from
`Projects/<PRODUCT>/Src/model_defines.h` (`MODEL_VERSION_YEAR`, `MONTH`, `DAY`,
`BUILD`). There is one build configuration; output artifacts are the versioned
distribution files traced by tags, while `Debug/` holds the local flash/debug
image. The local checksum is XOR-16 over
little-endian 16-bit words of the raw file bytes, formatted as four uppercase
hex digits. It is a simple bootloader-oriented value, not a cryptographic
digest. SHA-256 remains the M10 reproducibility candidate. Git commit, dirty
state, toolchain, role, `model_version`, and `modelversion_checksum`
(`<MODEL_VERSION>_<HEX_XOR16>`) belong in `build-info.json`; there is no
configuration-profile field, and checksum trailers omit configuration labels.

Use distinct roles (`boot`, `app`, `merged`) when a bootloader is introduced.
The per-MCU batch must perform the merge and stage all images; a generic script
must not hide the bootloader policy.

Code-change commits record the resulting checksums as `Checksum:` trailers
without configuration-profile labels (for example
`Checksum: keil NUCLEO_F446RE_26121700_064B.hex xor16=064B`). A merge into
`master` creates the annotated checksum tag on the merge commit (D-015); for
each maintained project whose Keil `modelversion_checksum` changed, it also
creates one annotated project tag named
`<ARTIFACT_BASE>_<MODEL_VERSION>_<KEIL_HEX_XOR16>` on that merge commit
(current example `NUCLEO_F446RE_26121700_064B`; D-017). Keil is the canonical
tag authority; CubeIDE remains transitional verification. This local pipeline
is build evidence, not the M10 reproducibility gate. M10 still requires
independent clean builds, recorded manifests, and bootloader pre/post-merge
verification. See [../Tools/build/README.md](../Tools/build/README.md).

## 11. Verified baseline reference

As of 2026-12-17, the NUCLEO-F446RE wrappers have the following build evidence
with the baseline test selected as the application source:

| Environment | Compiler | Result | Size evidence |
| ----------- | -------- | ------ | ------------- |
| CubeIDE single build configuration | GNU Tools for STM32 14.3.rel1 (GCC 14.3.1) | 0 errors, 0 warnings; ELF + HEX | text 8880, data 0, bss 1568 |
| Keil NUCLEO_F446RE | ARM Compiler 6.14, DFP 2.14.0, microlib | 0 errors, 0 warnings; AXF + HEX | Code 16116, RO-data 1612, RW-data 0, ZI-data 1096 |

The `08_usart` example was also built in both wrappers after the warning
cleanup: CubeIDE 0 errors/0 warnings; Keil 0 errors/0 warnings. AC6 initially
reported padding/conversion warnings that GCC does not enable; they were fixed
in the driver code, not suppressed. The current build policy (D-033) aligns
both toolchains on ISO C11, shared warning flags, hardware FPv4-SP-D16
single-precision FPU, and `SystemInit()` CPACR enablement; see
[04-build-system.md](04-build-system.md) section 7.1. Hardware execution is
verified separately with the NUCLEO-F446RE integration checklist.

## 12. Common failures

| Symptom | Check |
| ------- | ----- |
| CubeIDE cannot find linked folders | Linked resources must resolve to the repository root; no absolute paths |
| CubeIDE builds but uses old sources | Source entries point at a copied folder instead of the shared tree |
| Keil errors on `AREA`, `PROC`, `EXPORT` | The ARM-syntax startup is being assembled as GNU syntax; use the armasm path |
| Keil reports missing `SystemInit` | Add exactly one platform `SystemInit`; do not add a second system source |
| Hard-float firmware jumps to `Default_Handler` on first float operation | Confirm both wrappers compile `Platform/.../System/system_stm32f446re.c`; the GCC weak `SystemInit` reference can link without enabling CPACR |
| Keil rewrites `ListingPath` back to `.\Listings` | uVision treats that as its canonical listing folder; keep it, leave it generated/ignored, and keep objects in `Debug/` and deliverables in `Output/` |
| Keil links the GCC startup or linker script | Select the `Startup/ARMClang` and `Linker/ARMClang` files |
| Firmware builds but uses the wrong memory map | Compare the scatter/ELF map with the GCC linker map |
| A fresh clone cannot build | A project file contains an absolute path or an untracked generated file |
| Warnings differ between IDEs | Record the accepted baseline per compiler; do not assume parity |
| `model_defines.h`/`model_features.h` not found | Add `Projects/<PRODUCT>/Src` to the C include path (and link `Src` in CubeIDE `.project` or use `.../../Src`); `common/...` resolves from `Framework/Inc` |
| `cc1.exe: ... Framework/Inc | : Invalid argument` | Two include paths were merged in one `.cproject` `listOptionValue`; give each directory its own entry |
| CubeIDE cannot resolve `Src` | Add the `Src` linked resource (`PARENT-1-PROJECT_LOC/Src`) to `.project`, or use `${workspace_loc:/${ProjName}}/../Src` |
| `MODEL_PROJECT_ID does not match EF_EXPECTED_PROJECT_ID` | Check the project include path and the target's `EF_EXPECTED_PROJECT_ID` define |
| Missing `MODEL_*` or `MODEL_FEATURE_*` error | Complete the project's model headers; required values have no defaults |
| `multiple definition of main` | Two application sources are included; keep exactly one (CubeIDE source-entry excluding, Keil Options for File > Include in Target Build) |

## 13. Future environments

- CMake host tests use the `host` preset (`cmake --preset host`, build, and
  `ctest --preset host --output-on-failure`); the STM32 CMake target arrives
  at M4-C.
- Keil becomes the maintained STM32 environment at M4-B after build, flash, and
  debug verification.
- ESP32-S3 uses ESP-IDF, not the STM32 project wrappers.
- M10 adds reproducible checksum and bootloader image checks.

Until those environments exist and are verified, do not claim parity between
CubeIDE, Keil, CMake, and ESP-IDF.
