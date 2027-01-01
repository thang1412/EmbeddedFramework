# Build Artifact and Checksum Tools

Host-side scripts that stage final firmware artifacts after a build and record
their XOR-16 checksums. They do not run on target hardware.

`Tools/build/` is source and is intentionally not ignored. Generated
`Debug/` and `Output/` directories are ignored instead.

## Entry point

Each MCU/platform has one main post-build batch, named `Build_<MCU>.bat`. The
current target uses:

```text
Projects/NUCLEO_F446RE/Build_STM32F446RE.bat
```

The main batch owns device-specific decisions: MCU/board identity, artifact
naming, bootloader/merge policy, and future image rules. It calls common child
tools:

| Child | Responsibility |
| ----- | -------------- |
| `stage_artifacts.py` | Copy/rename artifacts, compute XOR-16, write manifest and JSON metadata |
| `compare_checksums.bat` | Compare two manifests by artifact content checksum, ignoring filenames |

The main batch is the only file the IDE should call. Do not attach the child
scripts directly to CubeIDE or Keil.

## Layout

```text
Projects/<PRODUCT>/
├── Src/                         # product source/configuration (main.c, model headers)
├── Build_<MCU>.bat              # one post-build entry per product/MCU
├── CubeIDE/
│   ├── Debug/                   # intermediates + debug/flash-loadable image
│   └── Output/                  # versioned distribution artifacts
└── Keil/
    ├── Debug/                   # intermediates + debug/flash-loadable image
    └── Output/                  # versioned distribution artifacts
```

`Debug/` and `Output/` are generated and ignored. There is **one build
configuration** per project/toolchain: `Debug/` is the toolchain intermediate
directory (the location of the ELF/AXF loaded for debugging and flashing),
while `Output/` contains the versioned artifacts
(`<ARTIFACT_BASE>_<MODEL_VERSION>_<XOR16>`) for distribution and tag-traceable
release. Artifact names carry the model version and checksum, not a
configuration-profile label; `build-info.json` has no configuration field. If a
project later adds another target, give that target its own output directory.

## Run

The IDE passes three arguments: toolchain, artifact directory, and output
directory. From `Projects/NUCLEO_F446RE/`:

```bat
Build_STM32F446RE.bat cubeide CubeIDE\Debug CubeIDE\Output
Build_STM32F446RE.bat keil Keil\Debug Keil\Output
```

CubeIDE runs the main batch as a post-build step. Keil runs it from
After Build/Rebuild, so both environments produce the same `Output/` contract.

## One-command clean build (CubeIDE and Keil)

`build_project.bat` runs the maintained headless clean build for any product
under `Projects/<PRODUCT>/` without the IDE GUI and without remembering
toolchain paths, the Eclipse workspace, the build configuration, or the Keil
target. It discovers them from the product wrapper files:

| Value | Source |
| ----- | ------ |
| CubeIDE project name | `<name>` in `Projects/<PRODUCT>/CubeIDE/.project` |
| CubeIDE configuration and artifact | the single `<configuration>` element in `.cproject` |
| CubeIDE workspace | `EF_CUBEIDE_WORKSPACE`, else `%TEMP%\ef_cubeide_ws_<project>` (imported on first build) |
| CubeIDE executable | `EF_CUBEIDE_EXE` (full path), else `EF_CUBEIDE_HOME` (installation directory), else `stm32cubeidec` on `PATH`, else newest auto-discovered standard install: `C:\ST\STM32CubeIDE_*\STM32CubeIDE\`, `Program Files`/`Program Files (x86)` `STMicroelectronics\STM32Cube\STM32CubeIDE_*\STM32CubeIDE\`, `%USERPROFILE%\ST\`, Linux/macOS `/opt/st/stm32cubeide_*`, `/opt/ST`, `~/ST`, and macOS `/Applications/STM32CubeIDE.app` (natural version order) |
| Keil project, target, output | the single `Projects/<PRODUCT>/Keil/*.uvprojx` |
| Keil executable | `EF_UV4_EXE` (full path), else `EF_KEIL_HOME` (installation directory containing `UV4/UV4.exe`), else `UV4` on `PATH`, else newest auto-discovered `C:\Keil_v*\UV4\UV4.exe`, `Program Files`/`Program Files (x86)` `Keil_v*\UV4\UV4.exe`, or `%USERPROFILE%\Keil_v*\UV4\UV4.exe` (natural version order) |

Tool paths are discovered flexibly and never require a fixed
`C:\ST\...` or user-specific path. Supported overrides are `EF_CUBEIDE_EXE`,
`EF_CUBEIDE_HOME`, `EF_CUBEIDE_WORKSPACE`, `EF_UV4_EXE`, `EF_KEIL_HOME`, and
`EF_KEIL_TARGET`. `EF_CUBEIDE_EXE`/`EF_UV4_EXE` must point to an existing file;
a bad explicit override fails with an error naming the variable instead of
silently falling back. `--dry-run` prints the resolved executables and
commands. For hardware probe/flash/read/observe operations use
[Tools/hw/target.py](../hw/README.md), which resolves `STM32_Programmer_CLI`
through `--programmer-cli`, `EF_STM32_PROGRAMMER_CLI`,
`EF_STM32_PROGRAMMER_PATH`, `PATH`, `EF_CUBEIDE_EXE` plugins, or standard
install locations.

From the repository root:

```bat
Tools\build\build_project.bat
Tools\build\build_project.bat --product NUCLEO_F446RE --toolchain cubeide
Tools\build\build_project.bat --toolchain keil --runs 2
Tools\build\build_project.bat --dry-run
```

```sh
uv run python Tools/build/build_project.py --product NUCLEO_F446RE --toolchain cubeide
```

- `--product <PRODUCT>` is optional while only one product has the requested
  IDE wrappers; with several matching products it is required.
- `--toolchain cubeide|keil|all` selects the toolchain (default: `all`).
- `--runs N` runs N consecutive clean builds per toolchain (default: 1; use
  `--runs 2` for the checksum reproducibility gate). On every run after the
  first, the tool requires `Output/checksum-compare.txt` to be refreshed and
  contain `CHECKSUM MATCH (content)`; a mismatch fails the build.
- `--timeout SECONDS` bounds each build (default: 900; `0` disables it); a
  timed-out build is reported as FAIL.
- `--dry-run` prints the resolved commands and paths without building or
  creating the workspace.
- `--require-clean` fails when the git working tree is dirty, for release or
  checksum-tag builds. CubeIDE workspaces are also checked against the
  project's `.location` path so a stale workspace from another checkout is
  rejected instead of silently reused.
- The wrapper forwards every argument to `build_project.py`, uses `uv` when
  installed (otherwise the `python` on `PATH`), and prints the `Checksum:`
  trailers for the built `Output/` directories after a passing build.
- A build passes only when the toolchain log reports 0 errors and 0 warnings,
  the debug image in `Debug/` was rebuilt by this run, the post-build
  `Build_<MCU>.bat` staging refreshed `Output/checksums.xor16`, and (for
  repeated runs) the refreshed checksum comparison matches. Keil also requires
  its `build.log` to be refreshed by the run.
- Build logs are written to `Projects/<PRODUCT>/CubeIDE/build.log` and
  `Projects/<PRODUCT>/Keil/build.log` (both ignored by Git).
- The environment variables above are optional overrides; auto-discovery
  covers common standard installs, and non-standard installs only need the
  matching override. Do not commit machine-specific paths.
- Do not run the CubeIDE headless build while the same project is open in the
  CubeIDE GUI.

## Local build instructions (agents and users)

These instructions apply to any product project under `Projects/<PRODUCT>/`
and any shell/workspace. The workflow is parameterized first, followed by the
verified NUCLEO_F446RE reference example. Current maintained STM32
verification environments are CubeIDE (transitional) and Keil (target IDE);
the CMake/Makefile STM32 target is not active yet (M4-C). The future Keil +
Makefile workflow keeps Keil as the canonical project-tag authority (D-017).

### Rules that apply before and after every build

- **Before editing** code or build configuration under `Platform/`,
  `Framework/`, or `Projects/`, run the unchanged baseline in every maintained
  toolchain for the affected project and record the build log and `Output/`
  checksums (BR-19). If a baseline fails, stop and record the blocker before
  editing.
- **After an edit**, run two consecutive clean builds per maintained
  toolchain. The second run must report `CHECKSUM MATCH (content)` in the
  project's `Output/checksum-compare.txt`.
- Keep `Debug/` (toolchain intermediate/debug-flash image) and `Output/`
  (versioned distribution artifacts) separate. There is one build configuration
  (release is tracked by tag, not by a profile label); if a project adds another
  target later, give it its own output directory.
- Never fabricate results. If a tool/workspace/project is missing, report the
  blocker or fix the setup explicitly.

### Parameters and how to discover them

| Placeholder | Meaning | How to find it |
| ----------- | ------- | -------------- |
| `<PRODUCT>` | Product directory name | `Projects/<PRODUCT>/` |
| `<PROJECT_DIR>` | CubeIDE project directory (contains `.project`/`.cproject`) | `Projects/<PRODUCT>/CubeIDE/` |
| `<PROJECT_NAME>` | Eclipse project name (may differ from folder name) | `<name>` in `<PROJECT_DIR>/.project` |
| `<CONFIG>` | CubeIDE build configuration name | The single `<configuration name="...">` in `<PROJECT_DIR>/.cproject`; read it from the file and do not record it as a profile label in artifacts, metadata, or docs |
| `<TARGET_NAME>` | Keil target/build name | `<TargetName>` in the `.uvprojx`; the current NUCLEO wrapper has one target, `NUCLEO_F446RE`; use `-t` when multiple targets exist |
| `<WORKSPACE>` | Any writable CubeIDE workspace directory | `build_project.py` uses `EF_CUBEIDE_WORKSPACE` or a temp workspace; choose a stable directory outside the repository for manual builds |
| `<CUBEIDE_EXE>` | `stm32cubeidec(.exe)` executable | Auto-discovered by `build_project.py`; override with `EF_CUBEIDE_EXE` or `EF_CUBEIDE_HOME`; `where stm32cubeidec` / `command -v stm32cubeidec` |
| `<UV4_EXE>` | Keil `UV4.exe` executable | Auto-discovered by `build_project.py`; override with `EF_UV4_EXE` or `EF_KEIL_HOME`; `where UV4` / `command -v UV4` |
| `<KEIL_DIR>` | Keil project directory (contains `.uvprojx`) | `Projects/<PRODUCT>/Keil/` |
| `<PROJECT_FILE>` | Keil `.uvprojx` file name or absolute path | `Projects/<PRODUCT>/Keil/<PRODUCT>.uvprojx` (verify actual name) |
| `<BUILD_LOG>` | Keil build log file | e.g. `build.log` in the Keil project directory or an absolute path |
| `<OUTPUT_DIR>` | Versioned distribution artifact directory | `Projects/<PRODUCT>/{CubeIDE,Keil}/Output` |
| `<BUILD_BATCH>` | Project/MCU post-build batch | `Projects/<PRODUCT>/Build_<MCU>.bat` (current: `Projects/NUCLEO_F446RE/Build_STM32F446RE.bat`) |

### CubeIDE headless — generic workflow

Use `-cleanBuild "<PROJECT_NAME>/<CONFIG>"` for an existing workspace that
already contains the imported project (or after importing once). Use a native
Windows path for `-import`; passing `-import D:/...` directly from Git Bash
makes Eclipse parse `D:` as a URI scheme and abort with rc 13.

First-time/new workspace (cmd.exe or PowerShell, native Windows path for
`-import`):

```bat
"<CUBEIDE_EXE>" -nosplash -application org.eclipse.cdt.managedbuilder.core.headlessbuild -data "<WORKSPACE>" -import "<PROJECT_DIR>" -cleanBuild "<PROJECT_NAME>/<CONFIG>"
```

Existing workspace, any shell:

```sh
# Git Bash (Unix path to the executable is also valid)
"<CUBEIDE_EXE>" -nosplash -application org.eclipse.cdt.managedbuilder.core.headlessbuild -data "<WORKSPACE>" -cleanBuild "<PROJECT_NAME>/<CONFIG>"
```

```bat
rem cmd.exe
"<CUBEIDE_EXE>" -nosplash -application org.eclipse.cdt.managedbuilder.core.headlessbuild -data "<WORKSPACE>" -cleanBuild "<PROJECT_NAME>/<CONFIG>"
```

```powershell
# PowerShell
& "<CUBEIDE_EXE>" -nosplash `
  -application org.eclipse.cdt.managedbuilder.core.headlessbuild `
  -data "<WORKSPACE>" `
  -cleanBuild "<PROJECT_NAME>/<CONFIG>"
```

- Quote paths with spaces; use a `.bat` file for complex commands.
- From Git Bash calling `cmd.exe`, use `cmd.exe //c` (not `/c`) to avoid MSYS
  path conversion. Keep the Windows shell command free of nested quotes when
  paths have no spaces, or put it in a `.bat`.
- Do not run headless while the project is open in the CubeIDE GUI, and do not
  run two commands concurrently on the same workspace.
- Bound automated runs with a timeout; a failed headless build can linger after
  `Saving workspace` — stop only the process you started.
- Verify the build log says 0 errors/0 warnings/`Build Finished` and check
  `Output/checksum-compare.txt`.
- There is one build configuration: `Debug/` is the intermediate/flash-load
  directory and `Output/` is the versioned distribution directory. Do not create
  a separate release build configuration; release artifacts are traced by
  merge/tag policy (D-017).

### Keil headless — generic workflow

Keil selects configuration by target (`-t "<TARGET_NAME>"`; omit `-t` only when
the project has a single target). Run from the canonical Windows directory
containing `.uvprojx`; do not invoke `UV4.exe` directly from Git Bash because
MSYS path conversion and path-casing differences change debug metadata/AXF
checksums.

cmd.exe:

```bat
cd /d "<KEIL_DIR>"
"<UV4_EXE>" -r "<PROJECT_FILE>" -t "<TARGET_NAME>" -j0 -o "<BUILD_LOG>"
```

PowerShell:

```powershell
Set-Location '<KEIL_DIR>'
& '<UV4_EXE>' -r '<PROJECT_FILE>' -t '<TARGET_NAME>' -j0 -o '<BUILD_LOG>'
```

Git Bash bridge through `cmd.exe //c` (paths without spaces; for paths with
spaces put the two command lines in a `.bat` and run
`cmd.exe //c '<path-to-bat>'`):

```sh
cmd.exe //c 'cd /d <KEIL_DIR> && <UV4_EXE> -r <PROJECT_FILE> -t <TARGET_NAME> -j0 -o <BUILD_LOG>'
```

- Read `<BUILD_LOG>`; `UV4` can return exit code 1 when warnings exist. Require
  0 errors and the accepted warning baseline (currently 0 warnings).
- The project has a single Keil target; if another target is added later, give
  it its own output directory. `Debug/` stays the intermediate/debug-flash
  directory and `Output/` the versioned distribution directory.
- Check `Output/checksum-compare.txt` after two clean rebuilds.

### IDE GUI — human users

CubeIDE:

1. Open STM32CubeIDE and import `<PROJECT_DIR>` (or select the existing project
   in the chosen workspace).
2. Select the project's single configuration from `.cproject` and run
   **Project > Clean...**, then **Build**. The post-build step stages versioned
   files into `Output/`; `Debug/` holds the image loaded for debugging/flashing.
3. Confirm 0 errors/0 warnings and check `Output/checksum-compare.txt`. Repeat
   clean + build once more; the second run must show
   `CHECKSUM MATCH (content)`.
4. Close the project before an agent runs the headless command on the same
   workspace.

Keil:

1. Open `<PROJECT_FILE>` and select target `<TARGET_NAME>`.
2. Run **Project > Rebuild all target files**. The After Build step runs the
   project batch and stages files into that target's output directory.
3. Check `<BUILD_LOG>` for 0 errors/0 warnings and verify the target's
   `Output/checksum-compare.txt` after a second rebuild shows
   `CHECKSUM MATCH (content)`.

### Switching the active application source

Use the selector tool instead of editing IDE files by hand:

```sh
# Interactive: show active target, ask whether to change, list mains, select one
python Tools/build/select_active_source.py --product NUCLEO_F446RE

# Show the active application target; exits non-zero on mismatch
python Tools/build/select_active_source.py --show

# List selectable targets: every source with main()
python Tools/build/select_active_source.py --list

# Build one integration test or example in both maintained wrappers
python Tools/build/select_active_source.py test_gpio

# Return both wrappers to the product composition root
python Tools/build/select_active_source.py --main

# Preview without writing
python Tools/build/select_active_source.py test_baseline --dry-run
```

Pass `--product <PRODUCT>` when more than one product has maintained IDE
projects; if only one product has both wrappers, it is selected automatically.
The tool reads only that product's application source entries (`Src`,
`Examples`, `Tests/Integration/*`) and discovers targets by content, not from a
hardcoded list:

- an application source is any `.c` file under `Src` or `Examples` that
  defines `main()`;
- an integration test is any flat `.c` file under
  `Tests/Integration/<BOARD>/` that defines `main()`;
- every other `.c` file in that board directory without `main()` is a helper:
  it is compiled with whichever test is active and excluded while
  `Src/main.c` or an example is active. Helpers are not selectable targets and
  do not need their own directory.

Select a target by test name (`test_gpio`), source name, or path. With no
action argument the tool runs interactively: it prints the active target, asks
`Change active target? [y/N]`, lists numbered selectable targets that define
`main()`, and accepts a number, name, or path (or `q` to quit). Choosing the
already-active target, declining, or reaching end-of-input makes no changes.
`--list` prints the same selectable targets non-interactively: the product
main, examples, and integration tests, with `(active)` on the current target;
helper files without `main()` are not listed. The interactive list marks the
current target with `(active)` too. `--show` prints one `Active target:` line
because both wrappers are always changed together; a mismatch reports both
sides and exits non-zero.

The tool updates the CubeIDE `.cproject` source-entry exclusions and the Keil
`.uvprojx` together, validates both XML files, and refuses to leave the
wrappers inconsistent. Switching to `--main` removes the generated Keil
`IntegrationTest` group, restores the canonical per-file `IncludeInBuild`
state, and returns both wrappers to the product source selection. It never
changes `Src/main.c` itself.

- CubeIDE: the `Tests/Integration/<BOARD>` source entry excludes every `.c`
  file in that directory while a source or example is active; while a test is
  active it excludes only the other test `.c` files, so the selected test and
  all helper `.c` files are compiled. `Examples` and `Src` use the same
  `excluding` mechanism. For NUCLEO_F446RE the default included source is
  `Src/main.c`, with both tests, any helpers, and all examples excluded.
  Right-click a file and use **Resource Configurations > Exclude from Build**
  to inspect the resulting state.
- Keil: group `Application` holds the `Src/main.c` slot; group `Examples`
  holds the nine examples with **Include in Target Build** cleared. While a
  test is active, the tool adds a generated `IntegrationTest` group containing
  the selected test plus every helper `.c` file in the integration directory,
  and excludes `Src/main.c`; while `Src/main.c` or an example is active, the
  generated group is removed. Right-click a file > **Options for File... >
  Properties** to inspect the flags.
- Only one `main()` may be compiled at a time: two included application
  sources fail at link time.

### Post-build staging for another product/MCU

Each product/MCU needs its own `Projects/<PRODUCT>/Build_<MCU>.bat` wrapper
(see [Documents/09-project-creation-guide.md](../../Documents/09-project-creation-guide.md)
and [Documents/04-build-system.md](../../Documents/04-build-system.md)). The
IDE passes three arguments: `<toolchain> <artifact_dir> <output_dir>`. The
wrapper must pass `--model-header` pointing to
`Projects/<PRODUCT>/Src/model_defines.h`, the correct `--mcu`, `--board`,
`--artifact-base`, and the matching `<output_dir>`. `stage_artifacts.py` is
generic; it fails if the model header is missing or its version fields are not
valid packed BCD. Use the project creation guide when adding a new product or
MCU; keep `Debug/` intermediates separate from `Output/` distribution artifacts
and give any future added target its own output directory.

### NUCLEO_F446RE reference example (environment-independent)

The NUCLEO_F446RE project parameters are:

- `<PROJECT_DIR>` = `Projects/NUCLEO_F446RE/CubeIDE`; `<PROJECT_NAME>` =
  `NUCLEO_F446RE`; `<CONFIG>` = the single configuration name read from
  `.cproject`; `<TARGET_NAME>` = `NUCLEO_F446RE`. `Debug/` holds intermediates
  and the flash/debug image; `Output/` holds versioned distribution artifacts.
- `.uvprojx` = `Projects/NUCLEO_F446RE/Keil/NUCLEO_F446RE.uvprojx`;
  `<BUILD_LOG>` = `build.log`.

Tool paths are not fixed to one workstation. `build_project.py`
auto-discovers standard CubeIDE/Keil installations; for a non-standard
installation set the override variables. Example (cmd.exe):

```bat
set EF_CUBEIDE_EXE=<CUBEIDE_EXE>
set EF_CUBEIDE_WORKSPACE=<WORKSPACE>
set EF_UV4_EXE=<UV4_EXE>
Tools\build\build_project.bat --product NUCLEO_F446RE --toolchain all --runs 2
```

Manual commands use the same placeholders as the generic workflows above; for
example, a CubeIDE clean build with an existing workspace:

```sh
"<CUBEIDE_EXE>" -nosplash \
  -application org.eclipse.cdt.managedbuilder.core.headlessbuild \
  -data "<WORKSPACE>" \
  -cleanBuild "NUCLEO_F446RE/<CONFIG>"
```

Fresh workspace import (native Windows `-import` path) and the Keil rebuild
commands use the generic forms in the sections above with `<PROJECT_DIR>`,
`<WORKSPACE>`, `<KEIL_DIR>`, `<PROJECT_FILE>`, and `<TARGET_NAME>` substituted
from the list above. Reference outputs from a prior verification run (the
checksums are evidence for that tree and change with source; they are not
hardcoded expectations for a new checkout):

- CubeIDE: `NUCLEO_F446RE_26121700_340B.hex` (`340B`),
  `NUCLEO_F446RE_26121700_2EEE.elf` (`2EEE`), `CHECKSUM MATCH (content)`.
- Keil: `NUCLEO_F446RE_26121700_064B.hex` (`064B`),
  `NUCLEO_F446RE_26121700_3572.axf` (`3572`), `CHECKSUM MATCH (content)`.
- Canonical D-017 project tag candidate (Keil HEX): `NUCLEO_F446RE_26121700_064B`.

For probe, flash, read, and blink observation on real hardware, use
[Tools/hw/target.py](../hw/README.md).

### Common build failures and fixes

| Symptom | Cause / fix |
| ------- | ----------- |
| `No file system is defined for scheme: D` or rc 13 from CubeIDE | `-import D:/...` was parsed as a URI from Git Bash; use a native Windows path via cmd/PowerShell or an existing imported workspace |
| CubeIDE headless hangs after `Saving workspace` | Failed headless run can linger; bound with timeout and stop only the process you started; inspect build log and project config |
| CubeIDE still runs an old post-build command after `.cproject` edit | Existing workspace/window caches the project configuration; refresh/re-import the project or use a fresh workspace |
| CubeIDE workspace lock / build rejected | Close the CubeIDE GUI using that workspace or use a separate workspace |
| CubeIDE `cc1.exe: ... | : Invalid argument` | Two include directories were merged into one `.cproject` `listOptionValue`; each directory needs its own entry |
| Keil exit code 1 but AXF exists | Read `build.log`; UV4 can return 1 on warnings; require 0 errors and accepted warning baseline |
| Keil AXF checksum differs between shells | Run from the canonical Windows directory via cmd/PowerShell or a `.bat`; do not invoke `UV4.exe` directly from Git Bash |
| `stm32cubeidec executable not found` | Install STM32CubeIDE, add it to `PATH`, or set `EF_CUBEIDE_EXE` (full path) or `EF_CUBEIDE_HOME` (installation directory); check the paths printed by `--dry-run` |
| `UV4.exe not found` | Install Keil MDK, add it to `PATH`, or set `EF_UV4_EXE` (full path) or `EF_KEIL_HOME` (installation directory); check the paths printed by `--dry-run` |
| `ERROR: model header not found` / `missing MODEL_VERSION_*` / non-BCD | Point `--model-header` at `Projects/<PRODUCT>/Src/model_defines.h`; define complete packed-BCD `MODEL_VERSION_*` fields |
| No `NUCLEO_*_<checksum>.hex` in Output | Check the post-build hook/batch, the configuration's artifact directory, and that HEX conversion is enabled |

## Checksum definition

The local artifact checksum is:

- **algorithm:** XOR-16 over raw file bytes;
- **word order:** little-endian 16-bit words;
- **padding:** a final partial word is zero-padded;
- **format:** four uppercase hexadecimal digits;
- **scope:** the file content, never its filename.

The checksum is a simple bootloader-oriented integrity value, not a
cryptographic digest. SHA-256 remains the working candidate for the later M10
reproducibility gate; it is not used for the current artifact filename.

## Artifact naming

The compiled model version and the artifact content checksum are part of the
filename:

```text
<ARTIFACT_BASE>_<MODEL_VERSION>_<XOR16>.<ext>
```

Example:

```text
NUCLEO_F446RE_26121700_A24F.hex
NUCLEO_F446RE_26121700_B7C1.elf
NUCLEO_F446RE_26121700_A24F.map
```

`MODEL_VERSION` is the eight packed-BCD digits `YYMMDDBB` read from
`Projects/<PRODUCT>/Src/model_defines.h` (`MODEL_VERSION_YEAR`, `MONTH`, `DAY`,
`BUILD`). There is one build profile: the filename carries model version and
checksum (no configuration-profile label); `Debug/` is the
intermediate/flash-load directory and `Output/` is the versioned distribution
directory. The HEX and
executable checksum their own content; the MAP uses the HEX checksum as a build
identifier. Do not put the git commit or a timestamp in the filename. The full
commit, dirty flag, toolchain, role, sizes, `model_version`, per-toolchain
`modelversion_checksum` (`<MODEL_VERSION>_<HEX_XOR16>`), and checksums are
recorded in `build-info.json`; there is no `config` field. The canonical
per-project merge tag uses the Keil HEX checksum (D-017).

Staging fails when `--model-header` is missing, not found, lacks a
`MODEL_VERSION_*` field, or has a non-BCD version field; it never silently
falls back to an unversioned filename.

When a bootloader exists, use distinct roles such as `boot`, `app`, and
`merged`. The per-MCU batch is the place to add the merge step; it must not be
hidden in a generic script.

## Output contract

Each `Output/` contains:

- canonical HEX, executable (`.elf`/`.axf`), and a map file when the toolchain
  produces one;
- artifact filenames carrying the XOR-16 content checksum;
- `checksums.xor16` in `<checksum> *<filename>` form;
- `build-info.json` with provenance and artifact records;
- `checksums.previous.xor16` after the second build;
- `checksum-compare.txt` with `MATCH`, `DIFF`, or `BASELINE_CREATED`.

The comparison uses the checksum values of the file contents, not the artifact
names. A `DIFF` after a source change is normal. A `DIFF` between two clean
builds of the same commit and toolchain is a reproducibility failure and must
be investigated. Because XOR-16 is weak, a match is evidence of identical
local output, not a cryptographic guarantee.

## Commit and tag evidence

After building the maintained toolchains, print the trailers for a code-change
commit or merge tag:

```bat
Tools\build\checksum_trailer.bat Projects\NUCLEO_F446RE\CubeIDE\Output Projects\NUCLEO_F446RE\Keil\Output
```

Example output (no configuration-profile field):

```text
Checksum: cubeide NUCLEO_F446RE_26121700_340B.hex xor16=340B
Checksum: cubeide NUCLEO_F446RE_26121700_2EEE.elf xor16=2EEE
Checksum: keil NUCLEO_F446RE_26121700_3572.axf xor16=3572
Checksum: keil NUCLEO_F446RE_26121700_064B.hex xor16=064B
```

Add these lines to the commit footer. The merge tag uses the same evidence for
the merged source. For each maintained project whose Keil
`modelversion_checksum` changed since its previous project tag, the merge commit
gets one annotated project tag named
`<ARTIFACT_BASE>_<MODEL_VERSION>_<KEIL_HEX_XOR16>` (current example
`NUCLEO_F446RE_26121700_064B`; D-017). Keil is the canonical tag authority;
CubeIDE does not create a separate project tag. A code-change commit without a
build checksum is incomplete; do not copy values from another build.

## CI/CD direction

This is local build evidence and a CI building block, not the M10
reproducibility gate. M10 still requires two independent clean builds with the
same canonical artifact checksum, plus recorded manifests and bootloader
pre/post-merge images when a bootloader is used. SHA-256 remains the working
candidate for M10; OD-11 defines the final canonical form.

Research references used for the structure:

- Arm Keil µVision User guide, After Build/Rebuild external tools:
  https://support.arm.com/documentation/101407/0543/Dialogs/Project/Options/User
- LinuxBoot/heads artifact naming with `git describe` and dirty markers:
  https://github.com/linuxboot/heads/blob/master/doc/build-artifacts.md
- ESP-Vision release manifests and `SHA256SUMS`:
  https://docs.espressif.com/projects/esp-vision/en/latest/esp32s3/how-to/publish-firmware.html
- Reproducible-builds guidance on timestamps and normalized comparison:
  https://reproducible-builds.org/docs/
- Nordic DevZone note that merged HEX images can differ because of timestamps
  or generated signatures:
  https://devzone.nordicsemi.com/f/nordic-q-a/106103/merged-hex-file-built-from-the-same-code-base-is-different

## Tool self-tests

`stage_artifacts.py` model-version parsing/staging behavior,
`checksum_trailer.py` output, `select_active_source.py` selection, and
`build_project.py` product discovery, flexible CubeIDE/Keil tool-path
discovery, command building, and build verification are covered by:

```sh
uv run python -m unittest discover -s Tools/build -p "test_*.py"
```

Target hardware tool tests live under `Tools/hw/`; see
[Tools/hw/README.md](../hw/README.md).
