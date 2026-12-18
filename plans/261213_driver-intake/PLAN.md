# M1 — STM32F446RE Driver Intake Task Plan

- **Plan ID:** `261213_driver-intake`
- **Task:** M1 — import and baseline the STM32F446RE driver code
- **Status:** Active — P1–P4 done; P5 baseline test/hardware pass, P5B model-config improvement, and P5C C coding standard/checker verified; example flash/run, bench report, and P6 pending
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
| P5 | Baseline test and hardware verification | Baseline test and examples pass in both IDEs | In progress |
| P5B | Project model configuration improvement | Model headers, validation, build wiring, and evidence complete | In progress |
| P5C | C coding standard and checker alignment | Standard, checker, self-tests, and evidence complete | In progress |
| P6 | Review, audit, and close | Audit PASS, tag authorized, plan closed | Planned |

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
- **Evidence:** clean headless Debug build with STM32CubeIDE 2.2.0 (buildId)
  and GNU Tools for STM32 14.3.rel1 (GCC 14.3.1); 0 errors, 0 warnings; 15
  objects (11 drivers, GCC startup, 2 Newlib runtime files, `08_USART`);
  `NUCLEO_F446RE.elf`, `.hex`, `.map`, `.list`; text 9624, data 108, bss 2004.
  Build command:
  `stm32cubeidec.exe -nosplash -application
  org.eclipse.cdt.managedbuilder.core.headlessbuild -data <workspace>
  -import <project> -cleanBuild NUCLEO_F446RE/Debug`.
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
  - [ ] Flash and run the USART example in both IDEs.
  - [ ] Run additional examples one at a time.
  - [ ] Hand the completed bench checklist to the maintainer; the maintainer
        runs T1-T6 on the real NUCLEO-F446RE and returns the report.
  - [ ] Record board revision, tool versions, observations, and pass/fail.
  - [ ] Compare behavior with the source baseline.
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
  checks passed`, and `RESULT: PASS`. Board revision and the full bench report
  fields remain to be recorded with the example runs.
- **Exit criteria:** build gate B1-B7 passes in both IDEs; the maintainer's
  real-board run returns PASS for mandatory T1-T4, optional T5 when attempted,
  and T6 when available; examples show
  no unresolved regression.
- **Status:** In progress — build gates and baseline hardware T1-T4/T5 pass; example flash/run and full bench report pending.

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
  - [x] Add complete `Projects/NUCLEO_F446RE/model_defines.h` and
    `model_features.h` (`MODEL_PROJECT_ID=0x00044601`, version
    `0x26/0x12/0x17/0x00`, LED count 2, button count 1, LED driver enabled).
  - [x] Add complete `Projects/HOST_TEST/model_defines.h` and
    `model_features.h` (`MODEL_PROJECT_ID=0x484F5354`, counts/features 0).
  - [x] Record D-016 in `Documents/07-decision-log.md`; update
    `rules/architecture-rules.md` (AR-01 exception, AR-17), `rules/build-rules.md`
    (BR-05/BR-12), layer dependency matrix/ownership, architecture/build/CMake/
    layout docs, and the project creation guide.
  - [x] Add compile coverage: `test_baseline.c` includes both model headers.
  - [x] Wire Keil: add `..\..\..\Projects\NUCLEO_F446RE` include path and
    `EF_EXPECTED_PROJECT_ID=0x00044601`.
  - [x] Wire CubeIDE Debug/Release: add `${workspace_loc:/${ProjName}}/..`
    include path and `EF_EXPECTED_PROJECT_ID=0x00044601`.
  - [x] Wire CMake scaffold: `EF_PROJECT` selection validates project name and
    presence of both model headers; no CMake targets added.
  - [x] Verify positive/negative compile checks and maintain 0 warnings.
  - [x] Record evidence and update checksum examples.
- **Deliverables:** six contract/project headers, D-016 and rule/doc updates,
  Keil/CubeIDE/CMake wiring, compile/build/CMake evidence.
- **Evidence:** host GCC and `arm-none-eabi-gcc` positive compile checks pass;
  negative checks (missing `MODEL_LED_COUNT`, feature value 2, wrong/missing
  `EF_EXPECTED_PROJECT_ID`) fail with the expected `#error`. CubeIDE Debug
  clean build (twice): 0 errors/0 warnings, `text 8900, data 0, bss 1568`,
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
- **Status:** In progress — implementation/build verification complete; review
  and audit pending in P6.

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
  - `python Tools/check_docs.py` -> 63 Markdown files/273 relative links, 0
    broken, 0 plan-policy violations; `git diff --check` clean.
  - CubeIDE Debug clean build twice: 0 errors/0 warnings, text 8900/data 0/bss
    1568, HEX `3748`, ELF `FBF6`, `CHECKSUM MATCH`.
  - Keil Debug clean build twice: 0 errors/0 warnings, Code 16136/RO 1612/RW 0/ZI
    1096, HEX `4D78`, AXF `4C7E`, `CHECKSUM MATCH`.
  - Both HEX values remain `3748` (CubeIDE) and `4D78` (Keil), identical to the
    hardware-verified captures; only executable debug metadata changed.
- **Exit criteria:** standard and checker implemented, all project-owned C code
  clean under the checker, tests pass, docs checks pass, both IDE builds clean
  with matching clean-build checksums; final review/audit recorded in P6.
- **Status:** In progress — implementation, formatting, checks, and rebuild
  evidence complete; review/audit pending in P6.

### Phase P6 — Review, audit, and close

- **Objective:** review the import, record audit evidence, and close M1.
- **Entry criteria:** P5 exit.
- **Work breakdown:**
  - [ ] Review the move diff, inventory, research, project references,
        baseline test, model-configuration contract/build wiring (P5B), C
        coding standard/checker (P5C), and hardware evidence.
  - [ ] Record the baseline commit and tag plan, including both toolchain
        checksums.
  - [ ] Record one `Checksum:` trailer on every code-change commit from this
        point forward (D-015).
  - [ ] After audit PASS and merge, create the annotated `driver-baseline` tag
        on the merge commit with the checksum evidence, only with maintainer
        authorization.
  - [ ] Record audit result.
  - [ ] Close the plan after merge; delete only this plan.
- **Deliverables:** audit record, annotated checksum tag, closed M1.
- **Evidence:** review evidence, dual-IDE build/flash logs, test record, commit
  checksum trailers, tag annotation.
- **Exit criteria:** audit PASS, merge complete, annotated tag created with
  checksums.
- **Status:** Planned.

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
- `driver-baseline` tag when authorized.
- Audit record.

Acceptance criteria:

1. Inventory covers every delivered module and file.
2. Moves are behavior-preserving and reviewable by diff/content comparison.
3. CubeIDE builds the shared tree; no duplicate driver source.
4. Keil builds the shared C sources; no duplicate driver source.
5. Build gate B1-B7 passes for the baseline test in both CubeIDE and Keil, and
   the maintainer's real-board checklist passes (T4 mandatory; T5 optional
   when not pressed, T6 optional).
6. Examples flash and behave as before.
7. No framework file includes a platform or vendor header.
8. No IDE-local or build-output file is committed.
9. Tag and commit evidence follow maintainer authorization.
10. Audit record is complete.
11. Project model configuration headers validate required values, feature
    flags, and project identity; Keil, CubeIDE, and CMake scaffold wiring
    compile the headers without warnings (P5B).
12. All project-owned C code follows the project C standard and passes the
    C style checker and its self-tests (P5C).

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

- Keil startup source and scatter file format are open until P4 research is
  validated against the device pack.
- Keil runtime choice (microlib vs full library retarget) is open until P4.
- `Startup/ARMClang/`, `Linker/ARMClang/`, and
  `Platform/Common/Runtime/ARMClang/Retarget/` are reserved locations; no
  speculative implementation is added before P4.
- `Platform/CMSIS/Core/Include/` and `Platform/CMSIS/Device/ST/STM32F4xx/` are
  structural placeholders in M1. The delivered custom device header stays under
  `Driver/Inc/`; no CMSIS package is imported without a separate decision.
- The baseline tag name is `driver-baseline`.
- Refactoring starts only after M1 closes.

## 10. Review focus

- Inventory and migration research correctness.
- Behavior-preserving moves vs content changes.
- CubeIDE and Keil source references and absence of duplicates.
- Baseline test and target behavior evidence in both IDEs.
- Tag/commit authorization and audit evidence.

## 11. Audit record

- Date: pending
- Auditor: pending
- Review type: solo self-review planned
- Acceptance criteria: pending
- CubeIDE build/flash evidence: build PASS after P5C formatting (0 errors/0 warnings, text 8900/data 0/bss 1568, HEX 3748/ELF FBF6 MATCH); flash evidence from code-identical HEX 3748; full bench fields pending
- Keil build/flash evidence: build PASS after P5C formatting (0 errors/0 warnings, Code 16136/RO 1612/RW 0/ZI 1096, HEX 4D78/AXF 4C7E MATCH); flash evidence from code-identical HEX 4D78; full bench fields pending
- Baseline test evidence: PASS — UART captures T1-T4 PASS, T5 SKIP/PASS, RESULT PASS
- Maintainer real-board report: captures recorded; board revision/tool versions/full report fields pending
- Documentation updated: P5B and D-016 docs updated; P5C standards split and docs cleanup complete; P6 audit pending
- Commit/tag state: P5B and P5C committed (`133bdfe`, `94a241a`, `09564c6`, `14189ae`, `b66b7a4`); no tag/push yet; next is P5 example flash/run, bench report fields, and P6 review/audit/merge/tag
- Independent review: not performed
- Result: **PENDING**

## 12. Lifecycle and exit actions

1. The plan is the first commit of `refactor/driver-intake`.
2. Implementation commits follow the phase plan.
3. Record audit PASS.
4. Merge `refactor/driver-intake` into `master` with a merge commit.
5. Create the annotated `driver-baseline` tag on the merge commit with the
   checksum evidence, when authorized.
6. Delete only this plan after merge; leave branch deletion to the user.
7. M2 starts only after M1 closes.

## 13. Commit record and P5C grouping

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

The M1 plan remains Active until the remaining P5 example flash/run and bench
report fields are resolved and P6 review/audit/merge/tag completes.
