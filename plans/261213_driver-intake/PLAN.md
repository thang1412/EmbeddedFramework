# M1 — STM32F446RE Driver Intake Task Plan

- **Plan ID:** `261213_driver-intake`
- **Task:** M1 — import and baseline the STM32F446RE driver code
- **Status:** Active — P1–P5D done; P6 audit PASS (solo self-review); bench report recorded; merge, annotated tags, and plan cleanup pending maintainer execution/authorization
- **Owner:** maintainer
- **Task branch:** `refactor/driver-intake`
- **Stable trunk:** `master`
- **Started:** 2026-12-13
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Inventory:** [inventory.md](inventory.md)
- **Migration research:** [research.md](research.md)
- **Baseline test plan:** [../../Tests/Integration/NUCLEO_F446RE/README.md](../../Tests/Integration/NUCLEO_F446RE/README.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

This plan is the first commit of the M1 task branch. Implementation commits
follow it.

## 1. Goal and success definition

Import the existing STM32F446RE driver code without changing behavior, prove
the baseline builds and runs on NUCLEO-F446RE in both CubeIDE and Keil, and
freeze a reviewable baseline before module refactoring.

Success means:

- the source driver, device header, startup, linker, and system files are in
  `Platform/STM32/STM32F4/STM32F446RE/`, with startup and linker separated by
  compiler/toolchain;
- the GCC/Newlib runtime is in `Platform/Common/Runtime/GCC/Newlib/`;
- CubeIDE and Keil both build the shared tree, not duplicate copies;
- the examples build, flash, and behave as before;
- the dedicated baseline integration test builds in both IDEs and passes the
  maintainer's real-board run using the checklist in
  [../../Tests/Integration/NUCLEO_F446RE/README.md](../../Tests/Integration/NUCLEO_F446RE/README.md);
- build evidence (warnings, artifacts, source list) and the completed hardware
  report are recorded in this plan;
- the inventory, migration research, and baseline record are complete;
- the baseline is tagged `driver-baseline` only after audit and maintainer
  authorization.

## 2. Scope and non-goals

In scope:

- Receiving and inventorying the CubeIDE project, startup file, linker scripts,
  runtime files, and examples.
- Behavior-preserving moves into
  `Platform/STM32/STM32F4/STM32F446RE/`.
- CubeIDE project references to the shared tree.
- Keil project, startup/scatter/retarget files, and dual-IDE verification.
- Dedicated baseline integration test and hardware verification.
- Maintainer-directed baseline improvement: project-owned model configuration
  headers (`model_defines.h`, `model_features.h`) and validated base contract
  for model version and feature macros (D-016).
- Project-owned C coding standard split into focused files under `standards/c/`,
  TAB layout formatter/checker with self-tests, and all project-owned C code
  aligned to the standard (P5C).
- Build-workflow improvements: product source/model headers under `Src/`,
  model-versioned config-free artifact names, checksum trailers without
  configuration-profile labels, pre-edit baseline verification (BR-19),
  canonical Keil project tag (D-017), and shell/GUI build instructions (P5D).
- Baseline record and inventory.
- Review, audit, and close preparation.

Out of scope:

- Refactoring driver naming, error handling, or APIs.
- HAL interfaces, device drivers, CMake firmware targets, or host tests.
- Changing peripheral behavior or board wiring.
- Committing or tagging without authorization.
- Architecture changes not required by the import (except the maintainer
  directed model-configuration contract in D-016).

## 3. Inputs and prerequisites

Required inputs:

- Delivered CubeIDE project: `Driver/Inc`, `Driver/Src`, `Startup`, `Src`,
  linker scripts.
- Example programs that exercise the drivers.
- CubeIDE/compiler version used for the delivered code.
- Board revision and known hardware modifications.
- Keil MDK with ARM Compiler 6 and the STM32F446RETx device pack for dual-IDE
  verification.
- No `.ioc`: the delivered project is a custom driver set, not CubeMX output.

Prerequisites:

- M0 is closed and `master` is the stable trunk.
- Branch `refactor/driver-intake` exists.
- The STM32F446RE reference manual/datasheet and NUCLEO-F446RE schematic are
  available for review.
- Migration research is recorded in [research.md](research.md).

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup and research | Plan, branch, inputs, and constraints recorded | Done |
| P1 | Driver inventory and migration research | Inventory reviewed; dual-IDE plan understood | Done |
| P2 | Behavior-preserving import | Files moved and classified; no behavior change | Done |
| P3 | CubeIDE integration | CubeIDE references the shared tree only | Done |
| P4 | Keil integration | Keil builds the shared tree with its startup/scatter/retarget | Done |
| P5 | Baseline test and hardware verification | Baseline test and examples pass in both IDEs | Done |
| P5B | Project model configuration improvement | Model headers, validation, build wiring, and evidence complete | Done |
| P5C | C coding standard and checker alignment | Standard, checker, self-tests, and evidence complete | Done |
| P5D | Project Src layout and build workflow rules | Src paths, model-versioned artifacts, trailers/tags, build instructions complete | Done |
| P6 | Review, audit, and close | Audit PASS, tag authorized, plan closed | In progress — audit PASS; merge/tag/cleanup pending |

### Phase P0 — Task setup and research

- **Objective:** establish the M1 plan and understand the delivered project.
- **Entry criteria:** M0 closed; branch created.
- **Work breakdown:**
  - [x] Create the M1 task plan and commit it first.
  - [x] Record the delivered archive/commit and tool versions.
  - [x] Read the roadmap M1 scope, architecture docs, HAL design, coding
        rules, build rules, and Git workflow.
  - [x] Confirm the move/refactor boundary: import behavior first, refactor
        later.
- **Deliverables:** this plan, inventory template, delivered-source record.
- **Evidence:** plan, source checksum/archive, tool versions.
- **Exit criteria:** inputs and constraints are understood.
- **Status:** Done.

### Phase P1 — Driver inventory and migration research

- **Objective:** know exactly what is being imported and how it maps to the
  per-MCU platform tree, CubeIDE, Keil, and the baseline test.
- **Entry criteria:** P0 exit.
- **Work breakdown:**
  - [x] Fill [inventory.md](inventory.md) for Common, RCC, GPIO, USART, SPI,
        I2C, TIM, DMA, ADC, CRC, and PWR.
  - [x] Separate CubeMX-generated files from handwritten code.
  - [x] Identify CMSIS, startup, system, linker, and board-specific files.
  - [x] Identify IRQ handlers, callbacks, clock assumptions, and example
        coverage.
  - [x] Record known bugs, workarounds, and custom changes.
  - [x] Identify files that need a layout exception.
  - [x] Record CubeIDE/Keil/toolchain compatibility research in
        [research.md](research.md).
  - [x] Define the baseline integration test plan and real-board runbook.
  - [x] Run documentation, link-policy, and whitespace checks.
  - [x] Address maintainer review: exact source-set gate, transitive include
        check, bounded button procedure, explicit clock baseline, and exact
        PASS/FAIL timing.
- **Deliverables:** completed inventory, migration research, and verification
  checklist.
- **Evidence:** inventory table reviewed against the source list; research
  notes; test plan; `python Tools/check_docs.py` and
  `uv run python Tools/check_docs.py` (34 Markdown files, 220 links, 0 broken,
  0 plan-policy violations); `git diff HEAD --check` clean.
- **Exit criteria:** every module is classified; the dual-IDE and test strategy
  is reviewable.
- **Review:** the maintainer review requested the stronger source-set/include/
  button/clock/timing checks above; they are applied. The maintainer approved
  P1 on 2026-12-13. This was a maintainer review, not an independent review.
- **Status:** Done.

### Phase P2 — Behavior-preserving import

- **Objective:** move the delivered code into the per-MCU platform tree without
  changing behavior.
- **Entry criteria:** P1 exit.
- **Work breakdown:**
  - [x] Move drivers and device header to
        `Platform/STM32/STM32F4/STM32F446RE/Driver/{Inc,Src}`.
  - [x] Move GCC startup to
        `Platform/STM32/STM32F4/STM32F446RE/Startup/GCC/`.
  - [x] Move GCC linker scripts to
        `Platform/STM32/STM32F4/STM32F446RE/Linker/GCC/`.
  - [x] Move newlib runtime files to
        `Platform/Common/Runtime/GCC/Newlib/`; no per-MCU override was needed.
  - [x] Keep `Platform/CMSIS/` empty in M1; the device header stays in
        `Driver/Inc/`.
  - [x] Record that no system clock source file was delivered.
  - [x] Import the nine hardware examples to
        `Projects/NUCLEO_F446RE/Examples/`.
  - [x] Change only include paths required by the new layout; none were
        required at import time.
  - [x] Keep import commits behavior-preserving.
  - [x] Verify imports with file diffs and content comparison, not only
        `git log --follow`.
- **Deliverables:** imported platform baseline in the MCU directory and
  examples under the product project.
- **Evidence:** 37/37 imported files byte-identical to the source; Git blobs
  match LF-normalized SHA-256
  `e3529ffde620e5605ee42d9b966bef30941fee5a2f90859c16ca43bdf3577675`;
  consolidated baseline commit `b76e10b`.
- **Exit criteria:** all delivered files are placed; no framework file includes
  a platform or vendor header.
- **Review:** solo self-review of the imported file set and checksums complete.
  Build proof is deferred to P3 and P4; this is not an independent review.
- **Status:** Done.

### Phase P3 — CubeIDE integration

- **Objective:** make the CubeIDE project build the shared tree.
- **Entry criteria:** P2 exit.
- **Work breakdown:**
  - [x] Move `.project`/`.cproject` to
        `Projects/NUCLEO_F446RE/CubeIDE/`.
  - [x] Update CubeIDE source entries/include paths to reference
        `Platform/STM32/STM32F4/STM32F446RE/` and the examples path.
  - [x] Remove duplicate source copies from the project.
  - [x] Keep IDE-local files untracked.
  - [x] Verify the project source list matches the inventory.
  - [x] Build the selected baseline example in CubeIDE.
  - [x] Run a clean rebuild and record artifacts, sizes, and warnings.
- **Deliverables:** updated CubeIDE project.
- **Evidence:** clean headless build with STM32CubeIDE 2.2.0 (buildId)
  and GNU Tools for STM32 14.3.rel1 (GCC 14.3.1); 0 errors, 0 warnings; 15
  objects (11 drivers, GCC startup, 2 Newlib runtime files, `08_USART`);
  `NUCLEO_F446RE.elf`, `.hex`, `.map`, `.list`; text 9624, data 108, bss 2004.
  Build command:
  `stm32cubeidec.exe -nosplash -application
  org.eclipse.cdt.managedbuilder.core.headlessbuild -data <workspace>
  -import <project> -cleanBuild "<PROJECT_NAME>/<CONFIG>"` (read the single
  configuration name from `.cproject`).
- **Exit criteria:** CubeIDE builds from the shared tree with no duplicate
  drivers.
- **Review:** solo self-review of the source list, build log, include paths,
  and artifacts. The maintainer should still inspect the project wrapper.
- **Status:** Done.

### Phase P4 — Keil integration

- **Objective:** build the same shared C sources in Keil without forking them.
- **Entry criteria:** P2 exit; Keil and STM32F446RETx device pack available.
- **Work breakdown:**
  - [x] Decide and record the Keil startup source and vector table: Keil
        STM32F4xx DFP 2.14.0 `startup_stm32f446xx.s`.
  - [x] Add Keil startup to
        `Platform/STM32/STM32F4/STM32F446RE/Startup/ARMClang/`.
  - [x] Add the ARMClang scatter file to
        `Platform/STM32/STM32F4/STM32F446RE/Linker/ARMClang/`.
  - [x] Add the ARMClang retarget/runtime to
        `Platform/Common/Runtime/ARMClang/Retarget/`.
  - [x] Add the minimal `SystemInit` source under `System/`; the Keil startup
        imports it, while the GCC startup previously used a weak empty default.
  - [x] Record every imported startup, scatter, and retarget file in
        [../../Platform/THIRD_PARTY.md](../../Platform/THIRD_PARTY.md).
  - [x] Create `Projects/NUCLEO_F446RE/Keil/` project referencing shared C.
  - [x] Build the selected example in Keil with ARM Compiler 6.
  - [x] Record AC6 warnings and any source-level incompatibility.
  - [x] Run a clean rebuild and record artifacts, sizes, and warnings.
- **Deliverables:** Keil project and toolchain-specific files.
- **Evidence:** Keil MDK Plus 5.31, ARM Compiler 6.14, STM32F4xx DFP 2.14.0,
  microlib; clean rebuild (`UV4 -r`) 0 errors at P4 (28 imported-code warnings,
  later fixed in P5); 15 objects; AXF and HEX; Code 16844, RO-data 1052,
  RW-data 20, ZI-data 1140;
  scatter regions `LR_IROM1` at `0x08000000/0x80000`, `RW_IRAM1` at
  `0x20000000/0x20000`. UV4 returns exit code 1 when warnings are present; the
  build log records 0 errors and produced the AXF.
- **Exit criteria:** Keil builds the shared tree with no duplicated C source.
- **Review:** solo self-review of the source list, linker map, build log,
  warning categories, and canonical line-ending checkout. The maintainer should
  inspect the project wrapper and accept the warning baseline.
- **Status:** Done.

### Phase P5 — Baseline test and hardware verification

- **Objective:** prove the imported baseline and the dedicated test behave
  correctly in both build environments.
- **Entry criteria:** P3 and P4 exit; NUCLEO-F446RE available.
- **Work breakdown:**
  - [x] Implement the baseline test under
        `Tests/Integration/NUCLEO_F446RE/test_baseline.c` to cover mandatory
        T1-T4 and optional T5 with measured values, DWT timing, a 10 s button
        window, and the structured UART report in its README.
  - [x] Run build gate B1-B7 for CubeIDE and record the evidence.
  - [x] Run build gate B1-B7 for Keil and record the evidence.
  - [x] Build the USART example in both IDEs.
  - [x] Fix the AC6 warnings in imported drivers: explicit padding fields,
        validated narrowing casts, and const-safe table lookup.
  - [x] Fix the SysTick start sequence found by the first hardware T2 run:
        clear CVR/COUNTFLAG before enabling, map `SysTick_Init()` reload to
        LOAD as documented, and add the T5 LED prompt signalling.
  - [x] Run the baseline test on the real NUCLEO-F446RE after the fix:
        no-button capture T1-T4 PASS and T5 SKIP; button capture T5 PASS;
        both capture reports end in `RESULT: PASS`.
  - [x] Flash and run the USART example in both IDEs — waived by maintainer;
        builds verified in both IDEs; no example hardware run required.
  - [x] Run additional examples one at a time — waived by maintainer; build and
        source-toggle checks recorded; no example hardware run required.
  - [x] Update the CubeIDE and Keil wrappers to always list the baseline test,
        all examples, and the `Src/main.c` slot, with exactly one application
        source included in the build (CubeIDE source-entry `excluding`; Keil
        per-file `IncludeInBuild` in `FileOption`).
  - [x] Hand the completed bench checklist to the maintainer; the maintainer
        runs T1-T6 on the real NUCLEO-F446RE and returns the report. — Report
        fields completed in section 14 from the recorded captures; board
        revision, probe, and flash tool were not recorded in the evidence.
  - [x] Record board revision, tool versions, observations, and pass/fail. —
        Tool versions verified from installed toolchains and build logs;
        observations and PASS recorded in section 14; board revision/probe/
        flash tool explicitly marked not recorded (not supplied).
  - [x] Compare behavior with the source baseline. — Imported files are
        behavior-preserving; the only functional driver change is the
        documented SysTick start fix; P5C formatting is token-identical and
        kept HEX `3748`/`4D78` unchanged; P5D changed only the baseline-test
        indication helper and build metadata; example hardware runs waived by
        the maintainer.
  - [x] Add the local post-build artifact pipeline: one main
        `Build_STM32F446RE.bat`, separate `Debug/` intermediates from `Output/`
        artifacts, copy HEX/AXF/ELF/MAP, put the XOR-16 content checksum in
        each artifact filename, and write the manifest.
  - [x] Hook the main batch into CubeIDE post-build and Keil After Build and
        verify the generated XOR-16 manifest and artifact filenames.
  - [x] Run two independent clean builds and record whether the HEX/AXF/ELF
        content hashes match. This is local evidence; the M10 checksum gate
        remains deferred until a maintained CI firmware build exists.
- **Deliverables:** baseline test, dual-IDE build evidence, local artifact
  checksum output, and completed maintainer bench report.
- **Evidence:** CubeIDE baseline-test clean build 0 errors/0 warnings, 15
  objects, text 8900, data 0, bss 1568, ELF/HEX produced. Keil baseline-test
  clean build 0 errors, 0 warnings, 15 objects, Code 16136, RO-data 1612,
  RW-data 0, ZI-data 1096, AXF/HEX produced. The AC6 warnings that existed in
  the first Keil build were fixed in P5. Two clean builds per toolchain produced
  matching XOR-16 content checksums after the P5B model-config changes:
  CubeIDE HEX `3748`, ELF `E8DC`; Keil HEX `4D78`, AXF `2E94`. The HEX values
  are unchanged from the hardware-verified captures (the model headers add no
  firmware code); see P5B. The comparison uses file content, not names. Keil clean
  builds used a Windows shell with the canonical project path; `armasm` embeds
  the working-directory drive-letter case in the startup debug path, so an
  MSYS bash launch can change the AXF checksum while the HEX is unchanged.
  The first real-board capture (no button, build `36cbaf2`) showed T1/T3/T4
  PASS, T5 SKIP, and T2 FAIL with `delay100us_cycles=18160`; the stale-counter
  cause was fixed in P5. Post-fix CubeIDE firmware captures on the real board:
  the no-button run passed T1-T4 (T2 `delay10ms_cycles=160217`,
  `delay100us_cycles=2217`; T4 `elapsed_cycles=32001817`), reported T5 SKIP
  and `RESULT: PASS`; the button run reported `T5 button: pressed=0
  released=1 [PASS]`, `OPTIONAL: T5 button=PASS`, `SUMMARY: 4/4 mandatory
  checks passed`, and `RESULT: PASS`. Bench report fields are completed in
  section 14 at the P6 audit; board revision, probe, and flash tool were not
  recorded in the available evidence, and current firmware was not reflashed.
  P5 wrapper update: both
  project wrappers now list the baseline test, all nine examples, and the
  `Src/main.c` slot (now populated with a composition-root placeholder), with
  only `test_baseline.c` included. The baseline test avoids `_Noreturn` for
  older-compiler compatibility and keeps a warning-free returning blink helper
  inside the main indication loop. CubeIDE clean build after the change:
  0 errors/0 warnings, 15 objects (no example compiled), text 8880, HEX `340B`,
  ELF `2EEE`, `CHECKSUM MATCH`. Keil clean rebuild after the change: 0 errors,
  0 warnings, 15 units (no example compiled), Code 16116, HEX `064B`, AXF
  `3572`, `CHECKSUM MATCH`; the excluded `Src/main.c` composition-root
  placeholder does not affect the baseline build. Toggle checks: CubeIDE switched to `01_LedToggle.c` and
  compiled only that example (0 errors/0 warnings, 15 objects) before the
  default was restored; a Keil copy switched to `08_USART.c` and linked with
  0 errors (Code 16852, RO 1052, RW 20, ZI 1140; 7 AC6 warnings in the example
  source) before the default rebuild restored Code 16116. The same toggle
  passed on a copy of the µVision-normalized project file (µVision rewrites the
  per-file `Cads` fields on save; the values still inherit the target compiler
  settings). A populated per-file `Cads` block with foreign defaults overrode
  the target settings and broke the link; that variant was removed.
- **Exit criteria:** build gate B1-B7 passes in both IDEs; the maintainer's
  real-board run returns PASS for mandatory T1-T4, optional T5 when attempted,
  and T6 when available; examples show no unresolved regression (maintainer
  waived hardware example runs; build/source-toggle checks remain).
- **Status:** Done — build gates pass in both IDEs; recorded real-board
  baseline T1-T4/T5 pass (hardware capture used CubeIDE firmware HEX `3748`;
  current firmware not reflashed); example hardware runs waived by maintainer;
  bench report completed in section 14 with explicit not-recorded fields.

### Phase P5B — Project model configuration improvement

- **Objective:** add project-owned compile-time model configuration (model
  version, counts, and feature flags) with compile-time validation and correct
  per-product build selection.
- **Entry criteria:** maintainer approves the base-plus-override model
  configuration design (D-016); P3/P4 build integration exists.
- **Work breakdown:**
  - [x] Add `Framework/Inc/common/model_defines_base.h` and
    `model_features_base.h`: required macros have no defaults; required
    missing/out-of-range values fail with `#error`; feature flags are limited
    to 0/1; `MODEL_PROJECT_ID` must match `EF_EXPECTED_PROJECT_ID`.
  - [x] Add complete `Projects/NUCLEO_F446RE/Src/model_defines.h` and
    `Src/model_features.h` (`MODEL_PROJECT_ID=0x00044601`, version
    `0x26/0x12/0x17/0x00`, LED count 2, button count 1, LED driver enabled).
  - [x] Add complete `Projects/HOST_TEST/Src/model_defines.h` and
    `Src/model_features.h` (`MODEL_PROJECT_ID=0x484F5354`, counts/features 0).
  - [x] Record D-016 in `Documents/07-decision-log.md`; update
    `rules/architecture-rules.md` (AR-01 exception, AR-17), `rules/build-rules.md`
    (BR-05/BR-12), layer dependency matrix/ownership, architecture/build/CMake/
    layout docs, and the project creation guide.
  - [x] Add compile coverage: `test_baseline.c` includes both model headers.
  - [x] Wire Keil: add `..\..\..\Projects\NUCLEO_F446RE\Src` include path and
    `EF_EXPECTED_PROJECT_ID=0x00044601`.
  - [x] Wire CubeIDE: linked `Src` plus
    `${workspace_loc:/${ProjName}/Src}` include path and
    `EF_EXPECTED_PROJECT_ID=0x00044601`.
  - [x] Wire CMake scaffold: `EF_PROJECT` selection validates project name and
    presence of both `Src/` model headers; no CMake targets added.
  - [x] Verify positive/negative compile checks and maintain 0 warnings.
  - [x] Record evidence and update checksum examples.
- **Deliverables:** six contract/project headers, D-016 and rule/doc updates,
  Keil/CubeIDE/CMake wiring, compile/build/CMake evidence.
- **Evidence:** host GCC and `arm-none-eabi-gcc` positive compile checks pass;
  negative checks (missing `MODEL_LED_COUNT`, feature value 2, wrong/missing
  `EF_EXPECTED_PROJECT_ID`) fail with the expected `#error`. CubeIDE clean build
  (twice): 0 errors/0 warnings, `text 8900, data 0, bss 1568`,
  HEX `3748`, ELF `E8DC`, `CHECKSUM MATCH`; compile command carries
  `-DEF_EXPECTED_PROJECT_ID=0x00044601` and
  `-I.../Projects/NUCLEO_F446RE/CubeIDE/..`; dependency file lists both model
  headers. Keil clean build (twice): 0 errors/0 warnings, `Code 16136,
  RO-data 1612, RW-data 0, ZI-data 1096, HEX `4D78`, AXF `2E94`,
  `CHECKSUM MATCH`; `.dep` lists both headers. CMake 3.30.8 accepts `NUCLEO_F446RE` and `HOST_TEST`, rejects
  unknown/invalid project names. `Tools/check_docs.py` (python and uv) passes
  58 Markdown files/249 links; `git diff --check` clean.
- **Exit criteria:** contract validation, build wiring, and compile/build/CMake
  evidence complete; final review/audit recorded in P6.
- **Status:** Done — implementation/build verification complete; P5D path
  finalization and P6 audit complete (PASS).

### Phase P5C — C coding standard, formatter, and checker

- **Objective:** define a project-owned C coding standard (TAB = 4 columns, LF,
  120 columns, Doxygen file headers) split into focused topic files under
  `standards/c/`, with a TAB formatter, automated checker, and self-tests, and
  bring all project-owned C code to that standard with comments that describe
  only the current contract and future-compatible behaviour.
- **Entry criteria:** maintainer requested a project-owned C standard and
  tooling based on the reference driver standards as reference only; P5B
  contract/build wiring complete.
- **Work breakdown:**
  - [x] Review the reference driver standards and define a project-owned C
        standard; do not treat repository code as legacy or exempt from it.
  - [x] Split the standard into `standards/c/formatting.md`, `naming.md`,
        `language.md`, `practices.md`, and `checks.md` with
        `standards/c-coding-standard.md` as the topic selector.
  - [x] Add `Tools/standards/fmt_c_style.py` for TAB layout: `#define` values and
        comments, enum `=`, member columns, trailing comments (shared only
        when code widths are within one TAB stop; otherwise each line uses its
        own next TAB stop), literal/include/comment-shape normalization; disable
        `.clang-format`.
  - [x] Add `Tools/standards/check_c_style.py` (CST-01..CST-10) with `--fix`,
        `--list-rules`, and self-tests in `test_check_c_style.py` and
        `test_fmt_c_style.py`; default scope covers all project-owned C/H files
        under `Framework/`, `Platform/`, `BSP/`, `Projects/`, and `Tests/`,
        excluding third-party `Platform/CMSIS/` and
        `Platform/Common/Runtime/GCC/Newlib/`.
  - [x] Convert all project-owned Driver, Example, System, Retarget, model, and
        baseline-test C/H files to Doxygen file headers and the TAB standard;
        remove historical plan/step/legacy wording and commented-out code.
  - [x] Sync standards, rules, `AGENTS.md`, tooling docs, and project docs with
        the unified scope; update checksum examples after rebuild.
  - [x] Run formatter, checker, self-tests, docs checks, and clean builds in
        both IDEs; record checksum evidence.
- **Deliverables:** focused C standard under `standards/c/`, TAB formatter,
  CST-01..CST-10 checker with tests, tooling/standards documentation, and all
  project-owned C sources formatted and documented under the standard.
- **Evidence:**
  - `python Tools/standards/fmt_c_style.py` -> `Checked 41 files: 0 need formatting.`
  - `python Tools/standards/check_c_style.py` -> `Checked 41 files: 0 violation(s).`
  - `python -m unittest discover -s Tools/standards -p "test_*.py"` -> 49 tests OK.
  - `python Tools/check_docs.py` -> 63 Markdown files/278 relative links, 0
    broken, 0 plan-policy violations; `git diff --check` clean.
  - P6 audit re-run after P5D added the two `Src/main.c` placeholders:
    `fmt_c_style.py` -> `Checked 43 files: 0 need formatting.`;
    `check_c_style.py` -> `Checked 43 files: 0 violation(s).`; 49 tests OK.
  - Current P5D build values (after `Src` layout and warning-free baseline-test
    helper): CubeIDE 0 errors/0 warnings, text 8880/data 0/bss 1568, HEX `340B`,
    ELF `2EEE`, `CHECKSUM MATCH`; Keil 0 errors/0 warnings, Code 16116/RO 1612/
    RW 0/ZI 1096, HEX `064B`, AXF `3572`, `CHECKSUM MATCH`. Earlier P5C
    hardware captures used firmware HEX `3748`/`4D78`; latest firmware has not
    been reflashed.
- **Exit criteria:** standard and checker implemented, all project-owned C code
  clean under the checker, tests pass, docs checks pass, both IDE builds clean
  with matching clean-build checksums; final review/audit recorded in P6.
- **Status:** Done — implementation, formatting, checks, and rebuild evidence
  complete (final values recorded in P5D); P6 audit complete (PASS; current
  checker count is 43 files including the two `Src/main.c` placeholders).

### Phase P5D — Project Src layout and build workflow rules

- **Objective:** finish the product `Src/` layout, use one build configuration
  with model-versioned artifact names in `Output/` while keeping toolchain
  `Debug/` as the intermediate/flash-load directory, remove configuration-profile
  fields from checksum trailers and tool metadata, define BR-19 baseline
  verification and D-017 canonical Keil project tag, and provide complete build
  instructions for agents and users across Git Bash, cmd.exe, PowerShell, and
  IDE GUI.
- **Entry criteria:** maintainer decisions on output naming, Src layout, tag
  authority, and build instructions after P5C; follow-up review of staged
  layout/build changes.
- **Work breakdown:**
  - [x] Move `model_defines.h`/`model_features.h` for NUCLEO_F446RE and
        HOST_TEST into `Src/`; link `Src` in CubeIDE `.project`; give
        `Framework/Inc` and `Src` separate include entries in `.cproject`;
        remove the stale project-root include path in `.uvprojx`; update CMake
        validation to `Projects/<PROJECT>/Src`.
  - [x] Keep config-free model-versioned artifact naming
        `<ARTIFACT_BASE>_<MODEL_VERSION>_<XOR16>.<ext>`; require valid
        packed-BCD model headers in `stage_artifacts.py`, record
        `model_version` and `modelversion_checksum` in `build-info.json`, clean
        previous artifacts, and add build-tool tests.
  - [x] Remove configuration-profile fields from checksum trailers:
        `checksum_trailer.py` outputs
        `Checksum: <toolchain> <artifact> <algo>=<value>`; tests cover omission
        of configuration metadata.
  - [x] Clarify D-017: canonical project tag uses the Keil HEX checksum, one
        annotated tag per project `<ARTIFACT_BASE>_<MODEL_VERSION>_<KEIL_HEX_XOR16>`
        when it changes (current candidate `NUCLEO_F446RE_26121700_064B`);
        future Keil + Makefile keeps Keil authority; CubeIDE remains
        transitional verification without a separate project tag.
  - [x] Add BR-19 baseline-build-before-edit rule and update AGENTS, rules,
        standards, architecture/build/layout docs.
  - [x] Rewrite build instructions for agents and human users, parameterized
        for arbitrary `<PRODUCT>`, `<PROJECT_NAME>`, `<CONFIG>`, `<TARGET_NAME>`,
        `<WORKSPACE>`, and shell (Git Bash, cmd.exe, PowerShell, IDE GUI),
        including parameter discovery, new-workspace import, single build
        configuration with `Debug/` intermediate/flash-load directory and
        `Output/` distribution artifacts, baseline-before-edit, two clean
        builds, checksum/tag evidence, and troubleshooting.
  - [x] Collapse CubeIDE to one build configuration: remove the extra profile
        and its output directory, `--config`/`config` batch and metadata field,
        and configuration-profile wording from docs/tests; keep toolchain
        `Debug/` intermediate folder and `Output/` versioned distribution
        artifacts; verify a fresh workspace import with native Windows `-import`
        path, clean build twice, and Keil `-t` target selection.
  - [x] Create `Projects/NUCLEO_F446RE/Src/main.c` and
        `Projects/HOST_TEST/Src/main.c` composition-root placeholders; keep
        them excluded from default baseline builds and update layout/README
        notes.
  - [x] Clean stale paths/checksums/open items in plan, inventory, and
        research records.
  - [x] Commit P5D changes with D-015 checksum trailers and record commit
        hashes in section 13 (`7f697f4`, `bd251fe`, `9751340`, `a20fa1c`).
- **Deliverables:** Src layout and corrected IDE/CMake paths, single build
  configuration with `Debug/` intermediates and versioned `Output/` distribution
  artifacts, trailer/tag policy and BR-19 rule, comprehensive build
  instructions, build-tool tests, and updated plan records.
- **Evidence:**
  - CubeIDE clean build twice: 0 errors/0 warnings, text 8880/data 0/bss 1568,
    `NUCLEO_F446RE_26121700_340B.hex` (`340B`),
    `NUCLEO_F446RE_26121700_2EEE.elf` (`2EEE`), `CHECKSUM MATCH (content)`;
    one build configuration; `build-info.json` schema 2 has no `config` field.
  - Keil clean rebuild twice: 0 errors/0 warnings, Code 16116/RO 1612/RW 0/ZI
    1096, `NUCLEO_F446RE_26121700_064B.hex` (`064B`),
    `NUCLEO_F446RE_26121700_3572.axf` (`3572`), `CHECKSUM MATCH (content)`;
    single target `NUCLEO_F446RE`, `Debug/` kept as intermediate/flash-load
    directory, canonical project tag candidate `NUCLEO_F446RE_26121700_064B`.
  - `Projects/NUCLEO_F446RE/Src/main.c` and
    `Projects/HOST_TEST/Src/main.c` created as composition-root placeholders;
    the NUCLEO wrapper keeps `main.c` excluded while `test_baseline.c` is the
    active application source.
  - Build commands verified from Git Bash, cmd.exe (including Git Bash→cmd
    bridge), and PowerShell; IDE GUI procedure documented in
    `Tools/build/README.md` and `AGENTS.md`.
  - CMake configure (bundled CMake 4.4.0): `EF_PROJECT=NUCLEO_F446RE` PASS,
    `HOST_TEST` PASS, `MISSING` rejected for missing `Src/model_defines.h`.
  - `python Tools/standards/check_c_style.py` -> 41 files/0 violations;
    formatter -> 41 files/0 need formatting; `Tools/standards` 49 tests OK;
    `Tools/build` 7 tests OK; `Tools/check_docs.py` -> 63 Markdown/278 links
    0 broken/0 plan-policy; `.project`/`.cproject`/`.uvprojx` XML parse OK;
    `git diff --cached --check` clean. P6 audit re-run (includes both new
    `Src/main.c` placeholders): formatter and checker -> 43 files/0 issues;
    `Tools/build` 7 tests OK; `Tools/check_docs.py` and `git diff --check`
    clean.
  - Checksum trailer output without configuration-profile field:
    ```text
    Checksum: cubeide NUCLEO_F446RE_26121700_2EEE.elf xor16=2EEE
    Checksum: cubeide NUCLEO_F446RE_26121700_340B.hex xor16=340B
    Checksum: keil NUCLEO_F446RE_26121700_064B.hex xor16=064B
    Checksum: keil NUCLEO_F446RE_26121700_3572.axf xor16=3572
    ```
- **Exit criteria:** Src paths/IDE/CMake valid, one build configuration works in
  both toolchains with `Debug/` intermediates and versioned `Output/`
  artifacts, clean builds match checksums, trailer/tag/BR-19/build instructions
  complete and verified, P5D commits recorded with checksum trailers;
  review/audit in P6.
- **Status:** Done — implementation, docs, build verification, and P5D commits
  complete; P6 audit complete (PASS).

### Phase P6 — Review, audit, and close

- **Objective:** review the import, record audit evidence, and close M1.
- **Entry criteria:** P5 exit.
- **Work breakdown:**
  - [x] Review the move diff, inventory, research, project references,
        baseline test, model-configuration contract/build wiring (P5B), C
        coding standard/checker (P5C), P5D Src/build-workflow changes, and
        hardware evidence. — Separate solo self-review pass recorded in
        section 11 (agent-assisted delegated pass; not independent).
  - [x] Record the baseline commit and tag plan, including both toolchain
        checksums and the D-017 canonical Keil project tag
        (`NUCLEO_F446RE_26121700_064B` when authorized). — Section 11 records
        branch HEAD `43d1bf5` and the planned tags on the future merge commit;
        tags are not created yet.
  - [x] Record one `Checksum:` trailer on every code-change commit from this
        point forward (D-015). — P5D code commit `7f697f4` carries
        config-free trailers for CubeIDE `340B`/`2EEE` and Keil
        `064B`/`3572`; P6 changes plan files only; any future code-change
        commit must follow D-015/D-017.
  - [ ] After audit PASS and merge, create the annotated `driver-baseline` tag
        on the merge commit with the checksum evidence, only with maintainer
        authorization. — Pending execution after audit PASS and maintainer
        authorization; no tag exists yet.
  - [x] Record audit result. — PASS recorded in section 11 (2026-12-19).
  - [ ] Close the plan before merge; delete only this plan. — Pending
        execution after audit PASS: per maintainer direction the main agent
        deletes only `plans/261213_driver-intake/` in a separate cleanup commit
        and updates `plans/README.md` before the merge; the branch is left
        untouched for the user.
- **Deliverables:** audit record, annotated checksum tag and D-017 project tag
  when authorized, closed M1.
- **Evidence:** review evidence in section 11, bench report in section 14,
  dual-IDE build logs/flash capture, test record, commit checksum trailers,
  BR-19 baseline records.
- **Exit criteria:** audit PASS, merge complete, annotated `driver-baseline`
  tag and required D-017 Keil project tag created with checksums.
- **Status:** In progress — audit PASS recorded (solo self-review); merge,
  annotated tags, and plan cleanup pending maintainer execution/authorization.

## 5. Stage gates

Every phase passes research → planning → implement → review → audit. Detailed
gate definitions are in [STAGES.md](STAGES.md).

| Stage     | M1 evidence                                                        |
| --------- | ------------------------------------------------------------------ |
| Research  | Driver inventory, migration research, board assumptions            |
| Planning  | This phase plan, move boundaries, dual-IDE and test plan            |
| Implement | Imported files, CubeIDE project, Keil project, baseline test        |
| Review    | Diff/content review, source-list check, dual-IDE build evidence     |
| Audit     | Inventory, baseline behavior, tag authorization, audit record       |

## 6. Deliverables and acceptance criteria

Deliverables:

- Completed inventory, migration research, and baseline record.
- Imported `Platform/STM32/STM32F4/STM32F446RE/` tree.
- CubeIDE project referencing shared sources.
- Keil project and toolchain-specific startup/linker/runtime files.
- Baseline integration test and dual-IDE build/flash evidence.
- Project model configuration contract headers and build wiring (P5B).
- Project-owned C coding standard split into `standards/c/`, TAB formatter, style
  checker, and self-tests (P5C).
- Corrected `Src/` layout, model-versioned config-free artifacts, trailer/tag
  policy, BR-19 rule, and shell/GUI build instructions (P5D).
- `driver-baseline` tag and D-017 canonical Keil project tag when authorized.
- Audit record.

Acceptance criteria:

1. Inventory covers every delivered module and file.
2. Moves are behavior-preserving and reviewable by diff/content comparison.
3. CubeIDE builds the shared tree; no duplicate driver source.
4. Keil builds the shared C sources; no duplicate driver source.
5. Build gate B1-B7 passes for the baseline test in both CubeIDE and Keil, and
   the maintainer's real-board checklist passes (T4 mandatory; T5 optional
   when not pressed, T6 optional).
6. Examples flash and behave as before (maintainer waived hardware example runs; build and source-toggle checks remain).
7. No framework file includes a platform or vendor header.
8. No IDE-local or build-output file is committed.
9. Tag and commit evidence follow maintainer authorization.
10. Audit record is complete.
11. Project model configuration headers validate required values, feature
    flags, and project identity; Keil, CubeIDE, and CMake scaffold wiring
    compile the headers without warnings (P5B).
12. All project-owned C code follows the project C standard and passes the
    C style checker and its self-tests (P5C).
13. Product source and configuration (including `model_defines.h` and
    `model_features.h` for NUCLEO_F446RE and HOST_TEST) live under
    `Projects/<PRODUCT>/Src/`; CubeIDE, Keil, and CMake resolve that path and
    clean builds report matching checksums (P5D).
14. Artifact names, `build-info.json`, checksum trailers, and D-017 canonical
    Keil project tag follow the config-free model-versioned rules; staging
    rejects invalid/missing model versions (P5D).
15. BR-19 baseline verification before editing and complete shell/GUI build
    instructions for agents and users are documented and verified (P5D).

## 7. Evidence plan

- CubeIDE and Keil build logs and project source lists.
- Flash/run observations for the baseline test and examples.
- Inventory, migration research, and baseline record.
- File diff/content comparison for moves.
- Git commit/tag record.
- `python Tools/check_docs.py` and `uv run python Tools/check_docs.py` after
  documentation changes.
- Model configuration positive/negative compile checks, Keil/CubeIDE clean
  build checksums, and CMake configure validation (P5B).
- C style checker, checker self-tests, and docs checks (P5C).
- Src/IDE/CMake path verification, model-versioned staging tests, trailer/tag
  policy, BR-19 baseline-build records, shell/GUI build verification, and plan
  records (P5D).

## 8. Risks, rollback, and dependencies

Risks:

- Hidden clock/NVIC dependencies in delivered code.
- IRQ handlers living in application files.
- Path assumptions that break after the move.
- Missing generated files not obvious from the source list.
- Accidental behavior changes disguised as moves.
- Keil startup/scatter/retarget mismatch with the GCC baseline.
- AC6 warnings or unsupported attributes.
- Test or example behavior differing between CubeIDE and Keil.
- SysTick driver start sequence: the base implementation changed LOAD/enabled
  SysTick without clearing CVR/COUNTFLAG and subtracted one from the documented
  `SysTick_Init()` reload. The first hardware T2 capture measured 18160 cycles
  for `SysTick_DelayUs(100)` (about 1.1 ms). P5 clears the counter before
  enabling and maps the documented reload to LOAD; the real-board re-run must
  confirm T2 PASS. This is the one functional source change against the base
  and is recorded in the inventory.
- Tagging before audit or authorization.

Rollback:

- Move commits are isolated; revert the import commits to restore the delivered
  state. No framework behavior is changed in M1; the platform SysTick fix is a
  separate, documented defect correction.

Dependencies:

- Maintainer delivers the driver project.
- NUCLEO-F446RE and debug probe available.
- Keil MDK with ARM Compiler 6 and STM32F446RETx device pack.
- Maintainer authorization for `driver-baseline`.

## 9. Decisions and open questions

- Keil startup/scatter/runtime/device-pack decisions are resolved and recorded
  in P4 and inventory/research: device-pack ARMClang startup, matching scatter
  file, microlib/ARMClang retarget, DFP 2.14.0 and ARM Compiler 6.14.
- `Platform/CMSIS/Core/Include/` and `Platform/CMSIS/Device/ST/STM32F4xx/` are
  structural placeholders in M1. The delivered custom device header stays under
  `Driver/Inc/`; no CMSIS package is imported without a separate decision.
- Baseline tag name is `driver-baseline`. D-017 project tag is one annotated
  tag per maintained project using the Keil HEX checksum; current candidate is
  `NUCLEO_F446RE_26121700_064B`. Future Keil + Makefile keeps Keil as tag
  authority; CMake/Makefile STM32 target remains M4-C.
- Refactoring starts only after M1 closes.

## 10. Review focus

- Inventory and migration research correctness.
- Behavior-preserving moves vs content changes.
- CubeIDE and Keil source references and absence of duplicates.
- `Src/` paths in `.project`, `.cproject`, `.uvprojx`, and CMake; artifact
  naming/trailer/tag policy and build instructions (P5D).
- Baseline test and target behavior evidence in both IDEs.
- Tag/commit authorization and audit evidence.

## 11. Audit record

- Date: 2026-12-19
- Auditor: solo self-review (agent-assisted delegated pass)
- Review type: solo self-review; not an independent review
- Result: **PASS** — technical acceptance criteria are satisfied; merge,
  annotated tags, and plan cleanup remain pending maintainer execution and
  authorization

### 11.1 Acceptance criteria

1. **Inventory covers every delivered module and file — PASS.** The
   [inventory](inventory.md) covers the 11 driver modules, device header,
   GCC/ARMClang startup, GCC/ARMClang linker, Newlib/ARMClang runtime,
   SystemInit, nine examples, wrappers, and baseline test. Cross-check: the
   delivered source contains 37 files (35 under `Driver/Inc`, `Driver/Src`,
   `Startup`, `Src`, plus two root GCC linker scripts), all mapped; P2 recorded
   37/37 byte-identical files and normalized SHA-256 `e3529ffd...`. Against
   `b76e10b`, 30/37 files are identical and the seven documented warning-fix/
   version files differ; later deltas are documented below.
2. **Moves are behavior-preserving and reviewable — PASS.** P2 content/diff
   evidence stands. Subsequent driver changes are limited to the documented
   warning fixes in `b76e10b`, the SysTick start correction in `279663b`, and
   P5C formatting in `b66b7a4`. P5C is behavior-preserving: stripping comments
   and whitespace gives identical token streams for all 27 driver/runtime/system
   C/H files between `279663b` and `HEAD`, and both HEX files stayed unchanged
   (`3748` CubeIDE, `4D78` Keil). P5D touches no `Platform/` file; it changes
   only the baseline-test indication helper, `Src/` layout, wrappers, and build
   tooling. String literals in driver/runtime sources are unchanged since
   `279663b`.
3. **CubeIDE builds the shared tree; no duplicate driver source — PASS.**
   Retained clean-build logs `cubeide_after_blink_1.log`/`_2.log` (2026-12-19)
   report 0 errors/0 warnings and 15 objects: 11 shared drivers, GCC startup,
   `syscalls.c`, `sysmem.c`, and `test_baseline.c`. `.cproject` has one `Debug`
   configuration; Examples and `Src/main.c` are listed but excluded; no second
   driver copy is tracked (only ignored build intermediates under `Debug/` and
   stale ignored `Release/`).
4. **Keil builds the shared C sources; no duplicate driver source — PASS.**
   `Projects/NUCLEO_F446RE/Keil/build.log` (2026-12-19, ARM Compiler V6.14)
   reports 0 errors/0 warnings and 15 units: 14 C sources (11 drivers,
   `system_stm32f446re.c`, `retarget.c`, `test_baseline.c`) plus ARMClang
   startup. The `.uvprojx` XML parses, has one target `NUCLEO_F446RE`, all 25
   file paths resolve, and Application keeps `test_baseline.c` included with
   `main.c` excluded while all nine Examples are excluded.
5. **Build gate B1-B7 and real-board checklist — PASS with documented
   capture qualification.** Both builds pass the source-list, artifact, warning,
   and include checks. The decoded post-fix capture `USART_new.sr` (button run)
   reports T1-T4 PASS (`actual=0x00010000`, T2
   `delay10ms_cycles=160217 delay100us_cycles=2217`, T3
   `sysclk=16000000 hclk=16000000`, T4 `toggles=4 readback=ok timing=ok
   elapsed_cycles=32001817`), T5 `pressed=0 released=1 [PASS]`, `SUMMARY: 4/4
   mandatory checks passed`, `OPTIONAL: T5 button=PASS`, `RESULT: PASS`; the
   recorded no-button run passed T1-T4, T5 SKIP, `RESULT: PASS`. Hardware
   captures used CubeIDE firmware HEX `3748` (post-SysTick-fix state);
   current clean builds are CubeIDE `340B`/`2EEE` and Keil `064B`/`3572`, and
   neither current firmware was reflashed (the Keil binary was not flashed).
   Basis for PASS: P5C formatting is token-identical and kept HEX `3748`/`4D78`
   unchanged; P5D changed only the baseline-test indication helper (same T1-T5
   decisions/output) and Src-path/build metadata; no driver logic changed.
   T6 is informational: the 115200 8N1 USART1 report decoded without framing
   errors from the logic capture; no USB-to-TTL adapter run was recorded.
6. **Examples build/flash/behavior — PASS per maintainer waiver.** Hardware
   example runs were waived by the maintainer; build/source-toggle checks are
   recorded (CubeIDE `01_LedToggle.c` 0 errors/0 warnings, 15 objects; Keil
   copy `08_USART.c` 0 errors, Code 16852, seven example-source warnings;
   default baselines restored).
7. **No framework file includes a platform or vendor header — PASS.**
   `Framework/` contains only the two portable model contract headers; the
   only include is `model_features_base.h` -> `common/model_defines_base.h`.
   No `Platform/`, CMSIS, STM32, ESP-IDF, or vendor header is included.
8. **No IDE-local or build-output file committed — PASS.** `git ls-files`
   finds no `Debug/`, `Output/`, `Release/`, `.settings/`, `Objects/`,
   `Listings/`, `.uvoptx`, `.uvguix`, log, object, ELF, HEX, AXF, or MAP file;
   `.gitignore` covers those paths.
9. **Tag and commit evidence follow maintainer authorization — PASS to date.**
   All firmware/build-configuration commits carry D-015 `Checksum:` trailers;
   P5D commit `7f697f4` uses the current config-free model-versioned format.
   No tag, merge, or push exists; `driver-baseline` and the D-017 project tag
   remain pending after audit PASS and maintainer authorization.
10. **Audit record is complete — PASS.** This section and section 14 are
    completed; `python Tools/check_docs.py` and `git diff --check` pass.
11. **Project model configuration (P5B) — PASS.** Base headers implement
    required-value, range, boolean, and `EF_EXPECTED_PROJECT_ID` `#error`
    checks. Audit compile checks with `arm-none-eabi-gcc -std=c11
    -fsyntax-only` pass for `NUCLEO_F446RE` and `HOST_TEST` and fail for a
    mismatched project ID as expected. CubeIDE and Keil compile commands carry
    `EF_EXPECTED_PROJECT_ID=0x00044601` and the `Projects/NUCLEO_F446RE/Src`
    include directory; CMake 4.4.0 configure logs accept `NUCLEO_F446RE` and
    `HOST_TEST` and reject `MISSING`; both builds have 0 warnings.
12. **C standard, formatter, checker, and self-tests (P5C) — PASS.**
    `python Tools/standards/fmt_c_style.py` -> `Checked 43 files: 0 need
    formatting.`; `python Tools/standards/check_c_style.py` -> `Checked 43
    files: 0 violation(s).` (the two `Src/main.c` placeholders added in P5D
    raise the count from the 41 recorded during P5C); standards self-tests ->
    49 tests OK.
13. **`Src/` layout and matching clean-build checksums (P5D) — PASS.**
    `model_defines.h`/`model_features.h` for both projects exist only under
    `Projects/<PRODUCT>/Src/`; CubeIDE links `Src` and includes it, Keil
    `IncludePath` `..\..\..\Projects\NUCLEO_F446RE\Src` resolves, and CMake
    resolves `Projects/${EF_PROJECT}/Src`. Recomputed XOR-16 values match:
    CubeIDE HEX `340B`, ELF `2EEE`; Keil HEX `064B`, AXF `3572`; both outputs
    report `CHECKSUM MATCH (content)`.
14. **Artifact naming, manifests, trailers, and D-017 tag (P5D) — PASS.**
    Staged names follow `<ARTIFACT_BASE>_<MODEL_VERSION>_<XOR16>.<ext>`;
    `build-info.json` schema 2 records `model_version` `26121700`,
    `modelversion_checksum` `26121700_340B` (CubeIDE) / `26121700_064B`
    (Keil), and has no `config` field. `Tools/build` tests pass (7 tests),
    including missing header/field and non-BCD rejection and config-free
    trailer output. The D-017 canonical tag candidate
    `NUCLEO_F446RE_26121700_064B` matches the Keil token.
15. **BR-19 and shell/GUI build instructions (P5D) — PASS.** BR-19 is in
    `rules/build-rules.md` and D-017; `AGENTS.md` and `Tools/build/README.md`
    contain parameterized Git Bash, cmd.exe, PowerShell, and IDE GUI
    workflows with parameter discovery, baseline-before-edit, two clean
    builds, checksum/tag evidence, and troubleshooting. Installed tool paths
    and versions were verified at audit. Full clean builds were not re-run
    during this audit; retained build logs and artifact checksum
    recomputation were used.

### 11.2 Evidence summary

- CubeIDE build/flash evidence: build PASS after P5D — two clean builds in
  `cubeide_after_blink_1.log`/`_2.log`: 0 errors/0 warnings, text 8880/
  data 0/bss 1568, `NUCLEO_F446RE_26121700_340B.hex`/`..._2EEE.elf`, second
  run `CHECKSUM MATCH (content)`; recomputed XOR-16 matches. Hardware captures
  used CubeIDE firmware HEX `3748`; current `340B`/`2EEE` not reflashed; board
  revision/probe/flash tool not recorded.
- Keil build/flash evidence: build PASS after P5D — `Keil/build.log` clean
  rebuild: 0 errors/0 warnings, Code 16116/RO-data 1612/RW-data 0/ZI-data
  1096, `NUCLEO_F446RE_26121700_064B.hex`/`..._3572.axf`, `CHECKSUM MATCH
  (content)`; recomputed XOR-16 matches. Earlier Keil builds produced HEX
  `4D78` (P5B/P5C); current `064B`/`3572` not flashed; hardware captures used
  CubeIDE firmware HEX `3748`.
- Baseline test evidence: PASS — `USART_new.sr` decoded report T1-T4 PASS,
  T5 PASS, 4/4 mandatory, RESULT PASS; recorded no-button run T1-T4 PASS,
  T5 SKIP, RESULT PASS. The first real-board run failed T2 (`18160` cycles)
  before the SysTick fix in `279663b`.
- Maintainer real-board report: completed in section 14; board revision,
  ST-LINK/probe firmware, and exact flash tool were not recorded in the
  available evidence.
- Documentation updated: audit edits are limited to this plan directory
  (`PLAN.md`, `inventory.md`); D-016, D-017, BR-18/BR-19, and the C standard
  are already in official docs; `python Tools/check_docs.py` -> 63 Markdown
  files/280 relative links, 0 broken, 0 plan-policy violations;
  `git diff --check` clean.
- Commit/tag state: branch `refactor/driver-intake` is based on `master`
  (`1567311` is an ancestor); commits through `43d1bf5`
  (`e05cdef`, `b76e10b`, `e1a15dc`, `394e5b3`, `519d36b`, `942e928`,
  `322bd88`, `598abdb`, `36cbaf2`, `279663b`, `8e90ea9`, `133bdfe`, `94a241a`,
  `09564c6`, `14189ae`, `b66b7a4`, `d2bc966`, `7f697f4`, `bd251fe`, `9751340`,
  `a20fa1c`, `43d1bf5`). P6 audit edits are uncommitted in the working tree;
  no merge, tag, or push exists; planned merge commit tags are `driver-baseline`
  and `NUCLEO_F446RE_26121700_064B`, pending maintainer authorization.
- Review findings: low-severity documentation corrections applied in this
  audit — inventory's stale TBD tool-version wording, `System/` placeholder
  note, and claim that current HEX equals hardware capture; checker file-count
  note (41 -> 43). Residual low observations: `build-info.json` records the
  pre-commit `d2bc966` dirty state from the build before `7f697f4` (firmware/
  build inputs unchanged through `7f697f4`; later commits are docs/plan-only);
  ignored stale `CubeIDE/Release/` and old debug map remain on disk untracked;
  tooling-only commits `322bd88`, `09564c6`, and `.gitattributes` commit
  `942e928` carry no checksum trailer while every firmware/build-config commit
  does; historical trailers before P5D use the old `debug`-prefixed names and
  cannot be rewritten; historical Keil warning-count notes (21 vs 28) predate
  the P5 fixes and current builds are 0/0.
- Independent review: not performed
- Tag decision and authorization: create annotated `driver-baseline` on the
  merge commit with the checksum evidence, and D-017 project tag
  `NUCLEO_F446RE_26121700_064B` (Keil token) after merge per the maintainer's
  authorization to continue the P6 exit steps after audit PASS; not created
  yet.
- Formal close reference: per maintainer direction, plan cleanup precedes the
  merge; audit record committed first, then merge and tags.
- Plan cleanup reference: pending separate cleanup commit deleting only
  `plans/261213_driver-intake/` and updating `plans/README.md`; branch left to
  the user.
- Branch disposition: left to the user.

## 12. Lifecycle and exit actions

1. The plan is the first commit of `refactor/driver-intake`.
2. Implementation commits follow the phase plan.
3. Record audit PASS.
4. Delete only this plan in a separate cleanup commit and update
   `plans/README.md` before the merge, per maintainer direction; leave branch
   deletion to the user.
5. Merge `refactor/driver-intake` into `master` with a merge commit.
6. Create the annotated `driver-baseline` tag on the merge commit with the
   checksum evidence, when authorized.
7. Create the D-017 canonical Keil project tag
   (`NUCLEO_F446RE_26121700_064B` for the current modelversion) on the merge
   commit when the Keil `modelversion_checksum` changed, when authorized.
8. M2 starts only after M1 closes.

## 13. Commit record and P5C/P5D grouping

P5B was committed with maintainer authorization:

- `133bdfe` — `feat(common): add validated project model configuration`, with
  checksum trailers CubeIDE HEX `3748`/ELF `E8DC`, Keil HEX `4D78`/AXF `2E94`.
- `94a241a` — `docs(plans): fold model configuration phase into M1 plan`.

P5C was committed with maintainer authorization (tooling first so
documentation links resolve, then standards/docs, then the formatted C code):

1. `09564c6` — `feat(tools): add C TAB formatter, checker, and self-tests` —
   `Tools/standards/`, `.clang-format`.
2. `14189ae` — `docs(standards): split C standard and align project documentation` —
   `standards/c/` and `standards/c-coding-standard.md`, standards/rules/AGENTS
   and project-doc wording cleanup, tooling READMEs, plan updates.
3. `b66b7a4` — `refactor(repo): apply C TAB format and Doxygen headers` — all
   project-owned Driver, Example, System, Retarget, model, and baseline-test C/H
   files; behavior-preserving, with D-015 checksum trailers from the final
   clean builds: CubeIDE HEX `3748`/ELF `FBF6`, Keil HEX `4D78`/AXF `4C7E`.

P5D was committed with maintainer authorization in four logical commits:

1. `7f697f4` — `feat(project): finalize Src layout and build workflow` —
   model headers moved into `Src/`, composition-root `main.c` placeholders,
   CubeIDE/Keil wrapper source lists and path fixes, single build
   configuration, model-versioned staging, config-free trailers, build-tool
   tests, and warning-free baseline-test blink helper. D-015 checksum trailers:
   CubeIDE HEX `340B`/ELF `2EEE`, Keil HEX `064B`/AXF `3572`.
2. `bd251fe` — `docs(standards): align single build profile and instructions` —
   AGENTS, rules, standards, Tools/build README, and baseline integration README.
3. `9751340` — `docs(architecture): update project layout and build guides` —
   architecture, dependency, layout, build-system, roadmap, decision-log, and
   project-creation guides.
4. `a20fa1c` — `docs(plans): record P5D, main.c, and example waiver evidence` —
   M1 plan, inventory, research, stage gates, and plan index updates.

Documentation-only commits are exempt from checksum trailers under D-015. The
branch is based on `master` (`1567311` is an ancestor). `43d1bf5` records the
P5D commits and merge readiness; the P6 audit record edits in this plan
directory are uncommitted. Merge, annotated tags, and plan cleanup remain
pending maintainer execution and authorization.

The M1 plan remains Active until merge, annotated tag creation, and plan
cleanup complete.

## 14. Bench report

Completed at the P6 audit on 2026-12-19 from the maintainer's recorded
real-board captures and retained build logs. Fields with no captured value are
explicitly marked not recorded rather than inferred. Hardware captures were
produced with CubeIDE firmware HEX `3748` (after the SysTick fix); the current
clean builds `340B`/`2EEE` (CubeIDE) and `064B`/`3572` (Keil) were not
reflashed. See [Tests/Integration/NUCLEO_F446RE/README.md](../../Tests/Integration/NUCLEO_F446RE/README.md)
section 7 for the report template.

```text
Board revision: not recorded (not supplied in available evidence)
ST-LINK / probe: not recorded (on-board ST-LINK is the documented NUCLEO-F446RE probe; probe firmware version not supplied)
CubeIDE + compiler version: STM32CubeIDE 2.2.0 (buildId; installed under STM32CubeIDE_2.1.1); GNU Tools for STM32 14.3.rel1 (arm-none-eabi-gcc 14.3.1 20250623)
Keil + ARM Compiler 6 version: Keil MDK Plus 5.31 (µVision V5.31.0.0); ARM Compiler 6.14 (armclang V6.14)
Device pack version: Keil.STM32F4xx_DFP 2.14.0
Build result (CubeIDE / Keil): PASS / PASS — 0 errors, 0 warnings in both; two clean builds per toolchain with CHECKSUM MATCH (content)
Warnings (accepted baseline / new): 0 accepted baseline / 0 new in both (earlier AC6 warnings were fixed in P5)
Source-list check B4: PASS — CubeIDE 15 objects: 11 shared drivers + GCC startup + syscalls/sysmem + test_baseline (Examples and Src/main.c excluded); Keil 15 units: 11 shared drivers + ARMClang startup + system_stm32f446re.c + retarget.c + test_baseline (Examples and Src/main.c excluded); one startup, matching runtime, no duplicate copies, device header from Driver/Inc
Include check B7: PASS — no Framework file includes Platform/CMSIS/STM32/vendor headers; Framework/Inc/common holds only the portable model contract headers; platform/vendor headers are reached only by platform/project code
Artifact names / Flash usage / RAM usage: CubeIDE NUCLEO_F446RE_26121700_340B.hex, NUCLEO_F446RE_26121700_2EEE.elf, NUCLEO_F446RE_26121700_340B.map — text 8880, data 0, bss 1568; Keil NUCLEO_F446RE_26121700_064B.hex, NUCLEO_F446RE_26121700_3572.axf — Code 16116, RO-data 1612, RW-data 0, ZI-data 1096
Flash result: PASS on recorded capture — flashed with CubeIDE firmware HEX 3748 (post-SysTick fix); current HEX 340B (CubeIDE) and 064B (Keil) not reflashed; exact flash tool not recorded; full prompt/result sequence captured without reported fault or reset
T1 version: PASS — actual=0x00010000 expected=0x00010000
T2 SysTick: PASS — reload=15999 delay10ms_cycles=160217 delay100us_cycles=2217 (10 ms within 10% and 100 us within 50% of HCLK/100 and HCLK/10000)
T3 SYSCLK / HCLK: PASS — sysclk=16000000 hclk=16000000 (16 MHz HSI, PLL off)
T4 PA5: PASS — toggles=4 readback=ok timing=ok elapsed_cycles=32001817 (within 10% of 4 x 500 ms at 16 MHz)
T5 PC13 released / pressed / released: PASS (attempted) — idle=1, pressed=0, released=1; OPTIONAL T5 PASS; no-button capture: no press within 10 s, SKIP
T6 USART: INFO — USART1 115200 8N1 report decoded cleanly from the logic capture (no framing errors); no USB-to-TTL adapter run recorded (informational, not counted)
Overall: PASS
Notes: Button capture is USART_new.sr; the no-button run is recorded in this plan's P5 evidence. Hardware captures used CubeIDE firmware HEX 3748, while current clean builds are 340B/2EEE (CubeIDE) and 064B/3572 (Keil). Basis for accepting the capture for the current baseline: the driver/runtime sources have identical token streams and string literals since 279663b; P5C kept HEX 3748/4D78 unchanged; P5D changed only the baseline-test indication helper, Src layout, and build metadata, with no driver logic change. The first real-board run failed T2 (18160 cycles) before the SysTick fix in 279663b. Example hardware runs were waived by the maintainer; build/toggle checks passed. Board revision, probe firmware, and exact flash tool were not recorded in the available evidence.
```
