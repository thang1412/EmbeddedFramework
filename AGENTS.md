# AGENTS.md

Operational instructions for AI coding agents and automation working in
EmbeddedFramework. This file does not replace the project rules; if it
conflicts with [rules/](rules/README.md), the rules win.

## 1. Start here

Before changing files:

1. Read [rules/README.md](rules/README.md) and
   [rules/team-loop.md](rules/team-loop.md).
2. Read the architecture documents under `Documents/Architecture/`:
   [01-system-architecture.md](Documents/Architecture/01-system-architecture.md),
   [02-hardware-abstraction.md](Documents/Architecture/02-hardware-abstraction.md),
   [03-os-abstraction.md](Documents/Architecture/03-os-abstraction.md),
   [04-execution-model.md](Documents/Architecture/04-execution-model.md), and
   [05-architectural-decisions.md](Documents/Architecture/05-architectural-decisions.md).
3. Open the active plan under [plans/](plans/); read its overview and its phase
   documents.
4. Check `git status` before editing. Do not overwrite or discard uncommitted
   user work.
5. If the request conflicts with a rule, an accepted decision, or an open
   decision, stop and ask instead of inventing a new architecture.

Repository documentation, identifiers, comments, and commit messages are
English. Conversation may be Vietnamese; durable repo content is English
(decision D-011).

## 2. Project snapshot

- Portable embedded firmware framework in C11 for STM32F4, STM32G4, and
  ESP32-S3.
- HAL contracts use function-pointer ops tables and `{ ops, context }` handles.
- First target: NUCLEO-F446RE (STM32F446RE).
- Current task, gate status, active branch, trunk state, and next milestone are
  recorded in the active task plan under `plans/`. Do not infer current status
  from this file; official docs define stable rules, not live execution status.
- The stable roadmap defines milestone dependencies (for example, M1 depends on
  the M0 audit). Confirm the current gate in the active task plan before starting
  work.
- An audit may pass without an unauthorized commit: record the clean diff and
  pending state. Do not create a commit or tag just to satisfy a checklist.
- Build targets are added by roadmap milestones. Do not assume a target exists;
  never claim a build or test passed without running it and capturing output.
- STM32CubeIDE is the transitional STM32 IDE; Keil µVision is the target IDE
  (D-013). CMake becomes authoritative for the host build in M4 and for the
  STM32 target at M4-C. ESP-IDF remains the ESP32 build environment.

## 3. Non-negotiable architecture

- Dependencies flow one way: Application → Manager → Device → HAL Interface →
  Common. Application, Manager, and Device may also depend on OS Interface
  contracts (execution services), which depend only on Common and are parallel
  to Hardware HAL Interface, not between Device and HAL. Platform HAL depends
  on the HAL Interface and MCU Driver; Platform OS adapters depend on OS
  Interface and Common. BSP depends on the MCU HAL and board configuration.
  Projects compose.
- No file under `Framework/` may include `Platform/`, CMSIS, STM32, ESP-IDF,
  vendor headers, or RTOS/execution-environment SDK headers (for example
  FreeRTOS, TizenRT).
- No MCU-specific type, register, pin enum, IRQ number, vendor status, or
  RTOS/vendor API type may appear in a framework public header.
- Only the composition root (`Projects/<PRODUCT>/Src/main.c`) binds a concrete
  backend to a Hardware HAL or OS Interface handle. Devices receive handles and
  resources as parameters.
- BSP contains board wiring/configuration only. Projects contain composition and
  build files only.
- Register access is confined to `Platform/**/Driver/` and `Platform/**/HAL/`.
- Do not finalize the open HAL decisions (pin type, status name, GPIO
  configuration shape) without the maintainer's approval. See OD-01/02/03 in
  the stable roadmap.

## 4. Coding constraints

- C11; no unguarded compiler extensions.
- No dynamic allocation by default.
- No mutable global state unless explicitly justified and documented.
- Private functions/data are `static`.
- Fallible public APIs return the framework status; callers handle it.
- Validate parameters at the public boundary.
- Document task/ISR context and blocking behavior.
- No direct `printf`/stdio in framework code.
- Use `Tools/standards/fmt_c_style.py` TAB layout rules (TAB = 4 columns) and
  `Tools/standards/check_c_style.py`; do not hand-format a file differently.
- Follow the C standard through its selector
  [standards/c-coding-standard.md](standards/c-coding-standard.md) and load only
  the topic under [standards/c/](standards/c/) that matches the work; also
  follow [standards/error-handling.md](standards/error-handling.md).
- Run `python Tools/standards/check_c_style.py --fix` (or
  `fmt_c_style.py --write` then `check_c_style.py`) for changed project-owned C
  code and paste the real output in the report (see
  [Tools/standards/README.md](Tools/standards/README.md)).

## 5. Repository map

| Path                  | Purpose                                                        |
| --------------------- | -------------------------------------------------------------- |
| `Framework/`          | Portable Application, Manager, Device, HAL interface, Common    |
| `Platform/`           | MCU-specific drivers and HAL backends                          |
| `BSP/`                | Board pin maps and board initialization                         |
| `Projects/`           | Product source under `Src/`, wrappers and build configuration   |
| `Tests/Unit/`         | Host tests with fake HAL ops                                    |
| `Tests/Integration/`  | Target/hardware tests                                           |
| `Tools/`              | Host-side scripts and CI helpers                                |
| `Documents/`          | Architecture and rationale                                      |
| `rules/`              | Mandatory constraints                                           |
| `standards/`          | Detailed coding and process conventions                         |
| `plans/`              | Living plans, one dated directory per plan                      |

Placement details: [Documents/05-repository-layout.md](Documents/05-repository-layout.md).

## 6. Workflow: team loop

Every non-trivial task follows:

```text
Task start -> Research -> Planning -> Implement -> Review -> Audit
                                                         -> Plan cleanup
                                                            -> Pre-merge verification (local + remote on exact HEAD)
                                                               -> Merge or formal close
```

- **Task start:** create or confirm the task branch (or document a no-branch
  exception) and create a detailed task plan under `plans/` using the plan
  template in that directory. It must contain phases with
  entry/exit criteria, work breakdown, deliverables, evidence, risks, and stage
  gates. Commit the plan first; implementation commits follow it. The plan
  belongs to this task; do not edit another task's plan. If a task has no
  branch, record a documented exception in its plan.
- Research before editing; cite sources for hardware behavior.
- Before editing code or build configuration under `Platform/`, `Framework/`,
  or `Projects/`, build the affected maintained project(s) from the unchanged
  tree in every maintained toolchain and record the baseline result and
  checksums (BR-19). If the baseline fails, stop and record the blocker instead
  of editing over an unverified state.
- Update phase status in the active plan only at phase boundaries. Keep scope,
  tests, risks, and acceptance criteria explicit.
- Implement in small logical changes. Keep moves, refactors, behavior changes,
  tests, and docs separate.
- Review against the layer rules, status handling, ISR/task context, ownership,
  and tests. Prefer an independent reviewer. If none is available, perform a
  separate solo self-review pass with the checklist and record it as "solo
  self-review", never as "independent review".
- Audit acceptance criteria with evidence. Do not mark a task or phase `Done`
  without the audit record.
- **Plan cleanup before merge / formal close:** after the audit has PASSED and
  before merging the task branch, delete only the plan directory created for
  this task in a separate cleanup commit on the task branch; the plan must not
  enter `master`. For a task with a documented no-branch exception, wait until
  the audit has PASSED and the maintainer approves formal close, then delete
  only this plan in a separate cleanup commit. Never delete another task's plan.
- **Pre-merge verification gate (TL-08/BR-20):** before merging a task branch
  into `master`, run local verification on the exact task-branch HEAD to be
  merged (after the plan-cleanup commit) and, when remote CI is configured and
  branch push is authorized, push the task branch and wait until every
  required GitHub Actions job on that exact HEAD commit completes with success;
  record the run ID/URL and results. Never merge into `master` first and use
  the `master` push as the first remote CI run. If a later cleanup/review-fix
  commit changes HEAD, repeat remote verification. If remote CI is unavailable
  or pushing is not authorized, record not run/blocked and obtain explicit
  maintainer waiver before merge; never claim remote CI passed without an
  actual successful workflow run.
- **Branches:** never delete a branch. Branch deletion is the user's decision.
- Fast path is allowed only for trivial docs/formatting changes; never for
  architecture, HAL, bootloader, or CI changes. Task start, plan cleanup, and
  the pre-merge verification gate still apply (unless a maintainer-waived
  local-only exception is recorded).

Do not create commits, tags, pushes, or history rewrites unless the user
explicitly asks. When asked, follow
[standards/git-workflow.md](standards/git-workflow.md). If commits are not
authorized, record the planned commit grouping and pending state; delete the
task plan in the working tree only after audit PASS and maintainer approval of
the merge or formal close, before the merge commit, and report the pending
cleanup commit. The M1 `driver-baseline` tag
requires explicit authorization and a passed audit.

## 7. Build and test expectations

Build capabilities are introduced by roadmap milestones. Do not assume a target,
toolchain, or test runner exists; inspect the repository and the active task
plan before claiming a build capability.

- CubeIDE is the transitional STM32 environment; the driver baseline arrives in
  M1.
- M4 adds the CMake host build and CTest path while STM32 development stays in
  CubeIDE.
- The Keil transition and the CMake STM32 target come later (M4-B/M4-C); do not
  claim parity between environments that are not maintained.
- Use the repository presets and commands in
  [standards/cmake-conventions.md](standards/cmake-conventions.md). CI must
  run the same commands as local development.
- Host CMake/CTest verification (standalone CMake/CTest >=3.22, Ninja, host
  compiler, and Python on PATH; no STM32CubeIDE or Keil required):
  `cmake --preset host`, `cmake --build --preset host`, and
  `ctest --preset host --output-on-failure`. `python Tools/run_host_tests.py`
  is a compatibility wrapper for the same preset commands. Run these plus the
  local static checks before reporting host/build changes and record actual
  output; remove `build/host` before changing the `CC` compiler.
- One-command headless clean build for any product with IDE wrappers:
  `Tools\build\build_project.bat [--product <PRODUCT>] [--toolchain cubeide|keil|all] [--runs N] [--dry-run]`;
  it discovers the project, configuration, target, workspace, and toolchain
  paths from the product wrapper files. Use `--runs 2` for the checksum
  reproducibility gate; the second run must refresh
  `Output/checksum-compare.txt` with `CHECKSUM MATCH (content)`. See
  [Tools/build/README.md](Tools/build/README.md).

### Current NUCLEO_F446RE local build procedure

Before any edit under `Platform/`, `Framework/`, or `Projects/`, run the
unchanged baseline build in both maintained toolchains and record the build log
and `Output/` checksums (BR-19). If either baseline fails, stop and record the
blocker before editing. After an edit, run two clean builds per toolchain; the
second run must report `CHECKSUM MATCH (content)` in
`Output/checksum-compare.txt`. Full shell and IDE-GUI instructions for agents
and human users, including arbitrary project/workspace/config parameters, are
in [Tools/build/README.md](Tools/build/README.md).

Preferred one-command flow (discovers product, configuration, target,
workspace, and tool paths from the checkout and environment):

```bat
Tools\build\build_project.bat --product NUCLEO_F446RE --toolchain all --runs 2
```

Tool paths are never hardcoded to one workstation. Override a non-standard
install with environment variables (do not commit machine-specific paths):
- `EF_CUBEIDE_EXE` = full path to `stm32cubeidec.exe` (or `stm32cubeidec`);
  `EF_CUBEIDE_HOME` = CubeIDE installation directory; `EF_CUBEIDE_WORKSPACE` =
  writable Eclipse workspace directory. Without overrides,
  `build_project.py` uses `stm32cubeidec` on `PATH`, then standard CubeIDE
  install locations (Windows `C:\ST`, `Program Files` STMicroelectronics
  STM32Cube roots, `%USERPROFILE%\ST`; Linux/macOS `/opt/st`, `/opt/ST`,
  `~/ST`, macOS app bundle), newest natural version.
- `EF_UV4_EXE` = full path to `UV4.exe`; `EF_KEIL_HOME` = Keil installation
  directory containing `UV4/UV4.exe`. Without overrides, `build_project.py`
  uses `UV4` on `PATH`, then standard Keil install locations (`C:\Keil_v*`,
  `Program Files` `Keil_v*`, `%USERPROFILE%\Keil_v*`), newest natural version.
- `EF_KEIL_TARGET` = Keil target name when a project has several.
- `EF_STM32_PROGRAMMER_CLI` / `EF_STM32_PROGRAMMER_PATH` = STM32CubeProgrammer
  CLI executable or install directory for the target tool below;
  `--programmer-cli` overrides both. No machine-specific path is required.

`build_project.py --dry-run` prints the resolved executables and commands
without building. `EF_CUBEIDE_EXE`/`EF_UV4_EXE` set to a missing file fail with
an error naming the variable.

For any project under `Projects/<PRODUCT>/`, discover the parameters from the
project files instead of copying the NUCLEO example blindly:
- `<PROJECT_DIR>` = `Projects/<PRODUCT>/CubeIDE`; `<PROJECT_NAME>` = `<name>` in
  `.project`; `<CONFIG>` = the single `<configuration name="...">` read from
  `.cproject` (do not record or assume a profile label); `<WORKSPACE>` = any
  writable workspace directory (or use `build_project.py` /
  `EF_CUBEIDE_WORKSPACE`).
- CubeIDE generic clean build:
  `stm32cubeidec.exe -nosplash -application org.eclipse.cdt.managedbuilder.core.headlessbuild -data "<WORKSPACE>" -cleanBuild "<PROJECT_NAME>/<CONFIG>"`.
  For a new/empty workspace add `-import "<PROJECT_DIR>"` using a native Windows
  path from cmd/PowerShell (or import once in the GUI, or let
  `build_project.py` import it on first build); `-import D:/...` from Git Bash
  fails. There is one build configuration: `Debug/` is the toolchain
  intermediate/flash-load directory; `Output/` is the versioned distribution
  directory; no build-profile label is recorded in artifacts or metadata.
- Keil generic clean rebuild from `<KEIL_DIR>` in a Windows working directory:
  `UV4.exe -r "<PROJECT_FILE>" -t "<TARGET_NAME>" -j0 -o "<BUILD_LOG>"` where
  `<TARGET_NAME>` comes from `<TargetName>` in the `.uvprojx` (omit `-t` only
  when one target). `Debug/` remains the debug/flash image directory and
  `Output/` the versioned distribution directory; if another target is added
  later, give it its own output directory.
- The project batch `Projects/<PRODUCT>/Build_<MCU>.bat` takes
  `<toolchain> <artifact_dir> <output_dir>` and passes `--model-header`
  (`Src/model_defines.h`), `--artifact-base`, `--mcu`, `--board`, `--role`, and
  the matching output directory; there is no configuration-profile argument. See
  [Tools/build/README.md](Tools/build/README.md) for the complete Git Bash,
  cmd.exe, PowerShell, and IDE-GUI matrix and troubleshooting.

Optional workstation examples (not required; use overrides or auto-discovery):
- CubeIDE build executable: `<CUBEIDE_EXE>` (for example
  `C:\ST\STM32CubeIDE_<VERSION>\STM32CubeIDE\stm32cubeidec.exe`);
  workspace: `<WORKSPACE>` (for example `%TEMP%\ef_cubeide_ws_NUCLEO_F446RE`).
- Keil MDK executable: `<UV4_EXE>` (for example `C:\Keil_v<VERSION>\UV4\UV4.exe`
  or `<KEIL_HOME>\UV4\UV4.exe`).
- `Build_STM32F446RE.bat` runs automatically as the post-build step.
- `<CONFIG>` in the CubeIDE commands is the single `<configuration name="...">`
  read from `.cproject`; do not record a profile label in documentation or
  metadata.

CubeIDE clean build — Git Bash (generic placeholders):

```sh
"<CUBEIDE_EXE>" -nosplash \
  -application org.eclipse.cdt.managedbuilder.core.headlessbuild \
  -data "<WORKSPACE>" \
  -cleanBuild "NUCLEO_F446RE/<CONFIG>"
```

CubeIDE clean build — cmd.exe (one line):

```bat
"<CUBEIDE_EXE>" -nosplash -application org.eclipse.cdt.managedbuilder.core.headlessbuild -data "<WORKSPACE>" -cleanBuild "NUCLEO_F446RE/<CONFIG>"
```

CubeIDE clean build — PowerShell:

```powershell
& "<CUBEIDE_EXE>" -nosplash `
  -application org.eclipse.cdt.managedbuilder.core.headlessbuild `
  -data "<WORKSPACE>" `
  -cleanBuild "NUCLEO_F446RE/<CONFIG>"
```

- The workspace must already contain the imported `NUCLEO_F446RE` project
  unless `build_project.py` imports it on first use. To import manually, use
  `-import "<PROJECT_DIR>"` once in CubeIDE GUI or a native Windows shell; do
  not pass `-import D:/...` from Git Bash (Eclipse parses `D:` as a URI scheme
  and aborts with rc 13).
- Do not run headless while the project is open in the CubeIDE GUI.
- Bound the run with a timeout; a failed headless build can linger after
  `Saving workspace`. Stop only the process you started.
- From Git Bash calling `cmd.exe`, use `//c` (not `/c`) to avoid MSYS path
  conversion; put commands with spaces/quotes in a `.bat`.

Keil clean rebuild — cmd.exe (generic placeholders):

```bat
cd /d "<KEIL_DIR>"
"<UV4_EXE>" -r NUCLEO_F446RE.uvprojx -t NUCLEO_F446RE -j0 -o build.log
```

Keil clean rebuild — Git Bash (bridge through `cmd.exe //c`; paths have no
spaces in this form):

```sh
cmd.exe //c 'cd /d <KEIL_DIR> && <UV4_EXE> -r NUCLEO_F446RE.uvprojx -t NUCLEO_F446RE -j0 -o build.log'
```

For paths with spaces, write a temporary `.bat` with the two lines above and
run `cmd.exe //c '<path-to-bat>'`.

Keil clean rebuild — PowerShell:

```powershell
Set-Location '<KEIL_DIR>'
& '<UV4_EXE>' -r NUCLEO_F446RE.uvprojx -t NUCLEO_F446RE -j0 -o build.log
```

- Do not invoke `UV4.exe` directly from Git Bash: MSYS path conversion and
  working-directory casing change AXF debug metadata/checksum.
- Read `build.log`; `UV4` can return exit code 1 when warnings exist. Require 0
  errors and the accepted warning baseline (currently 0 warnings).
- There is one CubeIDE build configuration and one Keil target
  (`NUCLEO_F446RE`); `Debug/` holds intermediates and the file loaded for
  debugging/flashing, while `Output/` holds versioned artifacts for
  distribution and tag-traceable release.
- Verify `Projects/NUCLEO_F446RE/CubeIDE/Output/checksum-compare.txt` and
  `Projects/NUCLEO_F446RE/Keil/Output/checksum-compare.txt`. For NUCLEO_F446RE,
  Keil accepts `-t NUCLEO_F446RE`; fresh workspace import with a native Windows
  `-import` path is verified.

### Probe, flash, and observe target hardware

Use the reusable tool [Tools/hw/target.py](Tools/hw/target.py) (Windows wrapper
`Tools/hw/target.bat`; see [Tools/hw/README.md](Tools/hw/README.md)) instead of
ad-hoc `STM32_Programmer_CLI` commands:

```sh
python Tools/hw/target.py info --dry-run
python Tools/hw/target.py --programmer-cli "<PATH_TO_STM32_Programmer_CLI>" info
python Tools/hw/target.py flash "<FIRMWARE>.hex" --dry-run
python Tools/hw/target.py flash "<FIRMWARE>.hex" --confirm
python Tools/hw/target.py read32 0x40020014
python Tools/hw/target.py regs
python Tools/hw/target.py blink
```

- Programmer discovery: `--programmer-cli`, `EF_STM32_PROGRAMMER_CLI`,
  `EF_STM32_PROGRAMMER_PATH`, `STM32_Programmer_CLI` on `PATH`,
  `EF_CUBEIDE_EXE` bundled plugins, or standard standalone/CubeIDE installs;
  no machine-specific path is required.
- Reads (`info`, `read32`, `regs`, `blink`) use SWD HOTPLUG and issue no
  halt/reset/write command; `info`/`regs` may still cause brief debug access
  inside STM32CubeProgrammer/CoreSight on timing-sensitive targets. `flash`
  overwrites target flash only for an explicit
  `.hex`/`.bin`/`.elf` file whose load addresses stay inside the STM32 main
  flash window `0x08000000..0x081FFFFF`, requires `--address` for `.bin`
  inside that window, needs `--confirm` when non-interactive (or typing `yes`
  interactively), supports `--dry-run`, and never issues `--erase-all`,
  option-byte, RDP/unlock, or mass-erase commands. It stops on probe/target
  failure or non-zero exit; never report
  hardware success without running the command on a connected board and
  capturing its actual output.

Never fabricate a tool result. If a toolchain is missing, report that and
either install it with permission or leave the phase blocked.

## 8. CI/CD and bootloader expectations

Activation is staged:

- **M4:** CMake host build and unit tests; CubeIDE remains the STM32 build
  environment. No CubeIDE/Keil/CMake parity is required. The host CI workflow
  runs existing static checks and the `host` CMake/CTest commands on push and
  pull requests; see `Documents/04-build-system.md` section 11.1 for the
  user/agent procedure. Agents run the same local commands, never add
  CI-only flags or source switches, and record remote GitHub Actions status
  honestly (pending/not run in local-only mode; never claim a pass without an
  actual workflow run). Workflow/CI trust-boundary changes require maintainer
  approval. The repository uses Git SHA-256 object format; keep the
  `git config --global init.defaultObjectFormat sha256` pre-checkout step in
  every workflow job so `actions/checkout` fetches 64-character commit hashes.
- **Merge gate (BR-20/TL-08):** before merging a task branch into `master`,
  local verification MUST pass and, when remote CI is configured and branch
  push is authorized, remote GitHub Actions on the exact task-branch HEAD commit
  to be merged (including the plan-cleanup commit) MUST complete success. Never
  merge into `master` and use the master push as the first remote CI run.
  Record the run ID/URL/results in the task plan; a local-only/offline merge
  without a remote run requires an explicit maintainer waiver recorded in the
  plan.
- **M4-C later:** maintain a CMake STM32 build and archive firmware artifacts.
- **M10:** checksum and reproducibility gates activate once a maintained
  firmware CI build exists.

Local transition rule (D-015):

- A commit that changes code or maintained build configuration includes one
  `Checksum:` trailer per maintained toolchain, generated by the per-MCU
  `Build_<MCU>.bat` from the built artifact content. Documentation-only and
  comment-only commits are exempt.
- Do not fabricate a checksum. If the build cannot run, record the blocker and
  leave the commit unverified.
- Artifact names follow D-017: `<ARTIFACT_BASE>_<MODEL_VERSION>_<XOR16>.<ext>`
  with the packed-BCD `MODEL_VERSION` from `Projects/<PRODUCT>/Src/model_defines.h`.
  There is one build configuration; `Debug/` is the intermediate/flash-load
  directory and `Output/` is the versioned distribution directory traced by
  tags. `build-info.json` has no configuration-profile field; each toolchain's
  `modelversion_checksum` is `<MODEL_VERSION>_<HEX_XOR16>`.
- Checksum trailers omit configuration-profile labels:
  `Checksum: cubeide NUCLEO_F446RE_26121700_340B.hex xor16=340B`,
  `Checksum: keil NUCLEO_F446RE_26121700_064B.hex xor16=064B`.
- Every merge into `master` creates an annotated checksum tag on the merge
  commit after the merge, with the same checksum evidence. For each maintained
  project whose Keil `modelversion_checksum` changed since its previous project
  tag, also create one annotated project tag
  `<ARTIFACT_BASE>_<MODEL_VERSION>_<KEIL_HEX_XOR16>` on the merge commit (for
  example `NUCLEO_F446RE_26121700_064B`; D-017). Keil is the canonical tag
  authority for the future Keil + Makefile workflow; CubeIDE does not create a
  separate project tag. Tag creation still requires maintainer authorization.
- The current local checksum is XOR-16; M10 still decides the SHA-256
  reproducibility algorithm and gate.

When the checksum pipeline is active:

- The fixed principle is: two independent clean builds must produce the same
  canonical artifact checksum. The algorithm, canonical HEX form, and
  normalization are decided by OD-11; SHA-256 is the working candidate.
- Build the maintained target in a clean directory, record the checksum, clean,
  rebuild independently, and compare checksums.
- Fail on mismatch; do not treat the check as informational.
- When a bootloader is used, build and checksum the bootloader and the
  application **before** merge, then build, checksum, and verify the **merged**
  image after the merge.
- Retain both pre-merge and merged images and their manifests.
- Verify flash offsets, overlap, vector-table placement, and boot behavior.
- A checksum is integrity/reproducibility evidence, not a signature.

The stable roadmap and the active task plan cover implementation timing and
evidence.

## 9. Documentation and decisions

- Update the affected document in the same change as the code.
- Architecture-level changes require an entry in
  [Documents/Architecture/05-architectural-decisions.md](Documents/Architecture/05-architectural-decisions.md).
- Open questions go in the active plan, not silently into code.
- Plans live under `plans/<YYMMDD>_<short-name>/`. The plan area owns its own
  index. Do not recreate a root plan file.
- Each task creates its own plan. Delete only that task's plan in a separate
  cleanup commit on the task branch before merge (or at formal close); never
  another task's plan. Promote durable decisions first. The plan must not enter
  `master`.
- Official files must not link to specific plan files; see
  [rules/plan-rules.md](rules/plan-rules.md).
- Use relative Markdown links and keep them valid.
- Run `python Tools/check_docs.py` after documentation changes. It checks link
  validity and blocks official-to-plan links; use `uv run python
  Tools/check_docs.py` when working in the tooling environment.

## 10. Safety and repository hygiene

- Never commit secrets, credentials, `.env` files, build output, firmware
  binaries, or IDE-local files.
- Respect `.gitignore`, `.gitattributes`, and `.editorconfig`.
- Do not edit `.git/` or rewrite shared history.
- Do not delete branches. Only the user decides branch cleanup.
- Delete a task plan only after audit PASS and maintainer approval of the merge
  or formal close, before the merge commit, and only the plan created for that
  task; the plan must not enter `master`.
- Do not delete or overwrite user changes to resolve a conflict; ask first.
- Do not run destructive commands against the repository or connected hardware
  without explicit authorization.
- Stop and ask before changing architecture rules, security behavior, bootloader
  layout, or CI trust boundaries.

## 11. Reporting changes

After every change, report concisely:

1. **Changed paths/sections:** which files and sections changed.
2. **Review focus:** what the user/reviewer should inspect or decide.
3. **Evidence:** commands run and their results; explicitly state what was not
   verified.
4. **Open items:** pending sign-off, authorization, or follow-up.

Do not dump an entire diff. Link the files and suggest focused diff commands.
This applies to documentation-only changes as well.

## 12. Definition of done for an agent task

- [ ] Task branch (or a documented exception) and task plan created and scoped
      to this task.
- [ ] Research and plan recorded in the active phase file.
- [ ] Code and tests complete; build/test output captured.
- [ ] Layer and coding rules respected.
- [ ] Docs and decision log updated.
- [ ] Hardware evidence recorded when the change affects target behavior.
- [ ] Phase checkboxes/status updated; audit record completed when closing.
- [ ] Local verification passed and remote CI on the exact task-branch HEAD
      to be merged (including plan-cleanup commit) succeeded before merge, or
      a maintainer-waived local-only exception is recorded; run ID/URL recorded.
- [ ] Before merge or at formal close: only this task's plan deleted in a
      separate cleanup commit; branch untouched.
- [ ] No commit/push/tag unless requested.
- [ ] Final report states what was verified and what was not.
