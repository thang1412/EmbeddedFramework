# M4-A Host CMake Build and CTest Task Plan

- **Plan ID:** `261220_cmake-host-build`
- **Task:** Deliver the M4-A host CMake/Ninja build and CTest execution path for framework code, fake HAL, unit tests, and platform driver host tests, including presets, target-scoped warning profiles, compatibility tooling, static-check CI, and documentation, without changing STM32 firmware behavior.
- **Status:** Active — P0 research complete; P1 implementation pending
- **Owner:** maintainer
- **Task branch:** `feature/cmake-host-build` (from `master` `7e54522`)
- **Stable trunk:** `master` (SHA-256 object format; baseline commit `7e54522`)
- **Started:** 2026-12-20
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

Make the host build authoritative through CMake/CTest for the M4-A stage:

- From a clean checkout and clean build directory, `cmake --preset host`
  configures the host build, `cmake --build --preset host` builds all host
  targets with the enforced warning profile, and `ctest --preset host
  --output-on-failure` runs the complete host suite (currently 8 tests: 5 unit
  and 3 STM32F446RE driver host tests) with all tests passing.
- The CMake target model mirrors the architecture: `framework_headers`,
  `framework_core`, a project-model configuration interface target,
  `test_fakes`, unit-test executables, and host-only platform driver test
  executables. Framework targets cannot see platform include directories;
  platform targets/driver host tests cannot see the selected project
  configuration include directory.
- `EF_PROJECT=HOST_TEST` selects the validated project configuration and
  supplies `EF_EXPECTED_PROJECT_ID` through target compile definitions without
  duplicating the identifier in CMake files.
- Existing local invocation `python Tools/run_host_tests.py` delegates to the
  same CMake preset/build/CTest commands (no duplicate compiler/test-list
  logic), and CI runs existing static checks plus the same host commands.
- CubeIDE and Keil STM32 builds remain unchanged and still produce the same
  firmware HEX checksums; docs and decision log describe the durable M4-A
  build contract.

## 2. Scope and non-goals

In scope:

- Finalize top-level `CMakeLists.txt` project selection/validation and add
  reusable target-scoped warning helper under `cmake/`.
- Add `Framework/CMakeLists.txt` with `framework_headers`, host
  `framework_core`, and the project model configuration target
  (`framework_model_config` recommended name).
- Add `Tests/Unit/CMakeLists.txt` with `test_fakes` and the five existing unit
  tests, including `FW_ASSERT_ENABLED=0` for
  `test_common_assert_disabled`.
- Add `Tests/Platform/CMakeLists.txt` with host-only targets for the three
  existing STM32F446RE driver tests, compiling the needed driver sources
  directly without creating the production `platform_stm32f4` target
  (M4-C), and preserving the existing GCC `-Wno-int-to-pointer-cast`
  exception only where driver register helpers require it.
- Add `CMakePresets.json` with `host` configure/build/test presets using Ninja,
  `build/host`, `EF_BUILD_TESTS=ON`, and `EF_PROJECT=HOST_TEST`; no absolute
  paths.
- Convert `Tools/run_host_tests.py` to a compatibility wrapper around the host
  preset commands; update its documentation references.
- Add a GitHub Actions workflow (subject to maintainer CI approval) that runs
  existing static checks (`check_c_style.py`, `check_c_naming.py`,
  `check_docs.py`) and the host CMake/CTest commands on push/pull requests.
- Update `Documents/04-build-system.md`, `standards/cmake-conventions.md`,
  `Tools/README.md`, `Platform/STM32/STM32F4/STM32F446RE/Driver/README.md` as
  needed, and record the durable M4-A build decisions in
  `Documents/07-decision-log.md` (next entry D-035).
- Verify host tests from a clean build directory, verify CMake project-config
  validation and include isolation, and re-run the maintained CubeIDE/Keil
  baseline/final builds per BR-19.

Out of scope / deferred:

- Production CMake STM32 targets (`platform_stm32f4`, `bsp_nucleo_f446re`,
  `app_nucleo_f446re`), cross toolchain/ARMClang parity, firmware CMake
  artifacts, and STM32 CMake linker/startup integration (M4-C).
- Making Keil the maintained STM32 build environment and replacing CubeIDE
  (M4-B); the existing `Projects/NUCLEO_F446RE/Keil/` verification project is
  retained unchanged.
- Additional release profiles, LTO, coverage reports, CTest dashboards, or
  hardware/HIL automation.
- New architecture static analyzers beyond existing automated checks (include
  graph extraction, full public-header self-containment checker); these
  remain a separate tooling follow-up. Existing `check_c_style.py` CST-05
  already rejects forbidden Framework includes.
- Peripheral HAL expansion (M5), application logic, and ESP32-S3/ESP-IDF work.

## 3. Inputs and prerequisites

- Governing documents:
  - [Documents/08-roadmap.md](../../Documents/08-roadmap.md) M4-A scope and exit
    criteria; [Documents/04-build-system.md](../../Documents/04-build-system.md)
    sections 6, 7, 9, 11, 12;
    [standards/cmake-conventions.md](../../standards/cmake-conventions.md);
    [rules/build-rules.md](../../rules/build-rules.md) BR-01..BR-19;
    [Documents/02-layer-dependencies.md](../../Documents/02-layer-dependencies.md);
    [Documents/07-decision-log.md](../../Documents/07-decision-log.md) D-016,
    D-030, D-033, D-034.
- Existing implementation inputs:
  - Top-level CMake scaffolding and `cmake/toolchains/*.cmake`.
  - `Framework/Inc/{common,hal,dev}` and
    `Framework/Src/dev/{dev_button.c,dev_led.c}`.
  - `Projects/HOST_TEST/Src/model_defines.h` (`MODEL_PROJECT_ID=0x484F5354U`)
    and `model_features.h`.
  - `Tests/Unit/` (5 test programs plus `fake_hal_gpio.{c,h}`) and
    `Tests/Platform/STM32F446RE/` (3 driver host tests).
  - `Tools/run_host_tests.py`, `Tools/README.md`, and existing Python checkers.
- Current verified baseline on `master` `7e54522` (SHA-256 repository; working
  tree clean):
  - `Tools/standards` 83 tests OK; `Tools/build` 51 tests OK; host runner
    8/8 PASS; `Tools/logic_sr` 19 tests OK.
  - `check_c_style.py` 71 files/0 violations; `check_c_naming.py` 71/0;
    `check_docs.py` 60 Markdown files/272 links, 0 broken/plan-policy
    violations; `git diff --check` clean.
  - Clean two-run CubeIDE build 0 errors/0 warnings
    (`3A40.hex`/`9110.elf`); clean two-run Keil build 0 errors/0 warnings
    (`414E.hex`/`ECF0.axf`); `Output/checksum-compare.txt` reports
    `CHECKSUM MATCH (content)` for both.
- Toolchain/environment research:
  - Host GCC 15.2.0 and Python 3.12 are available.
  - CMake/CTest 4.3.1 and Ninja 1.13.2 are bundled under the installed
    STM32CubeIDE plugin directories but are not on the default PATH; the
    implementation must expose them on PATH or install CMake >=3.22 + Ninja
    with maintainer permission. Never hardcode machine-specific paths in
    repository files.
  - `CMakePresets.json` schema must remain compatible with the documented
    minimum CMake 3.22 (prefer schema version 3) while working with the
    available CMake 4.3.1.
- CI:
  - Repository remote is GitHub (`origin`); `.github/workflows/` does not
    exist yet. Adding a workflow changes CI trust boundaries, so P3 requires
    explicit maintainer approval before committing workflow files.
- No new roadmap decision-number conflicts; D-035 is the next decision-log
  slot after D-034.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, research, and baseline record | Plan committed; constraints and baseline recorded | Done |
| P1 | CMake target model, presets, and warning helper | Configure/build host libraries/targets from clean tree; config validation and include isolation verified | Planned |
| P2 | Host test targets, CTest, wrapper, and local docs | CTest runs all 8 host tests; wrapper delegates cleanly; docs updated | Planned |
| P3 | CI workflow, static checks, and durable decisions | Approved CI workflow reviewed; docs/decision log updated; static checks green | Planned |
| P4 | Verification, review, audit, cleanup, and merge | Full suite and clean CubeIDE/Keil builds pass; review/audit PASS; plan removed before merge | Planned |

### Phase P0 — Task setup and research

- **Objective:** establish scope, constraints, and baseline before
  implementation.
- **Entry criteria:** `master` clean at `7e54522`; format-checker task merged.
- **Work breakdown:**
  - [x] Read roadmap M4-A, build rules, CMake conventions, architecture and
    decision log; inspect current CMake scaffolding and toolchain files.
  - [x] Inventory host tests, fake HAL, HOST_TEST model configuration, and
    existing checker/CI expectations.
  - [x] Record local toolchain prerequisites and baseline evidence.
  - [x] Create task branch and commit this plan first.
- **Deliverables:** plan/STAGES and active plans index entry.
- **Evidence/verification:** repository/standard inspection; baseline results
  listed in section 3.
- **Exit criteria:** scope, target model, test list, prerequisites, and
  verification criteria are explicit.
- **Status:** Done.

### Phase P1 — CMake target model, host presets, and warning profile

- **Objective:** implement the host library/config target model and clean
  configure/build path.
- **Entry criteria:** P0 exit criteria met; CMake/Ninja available on PATH (or
  blocker recorded); BR-19 baseline CubeIDE/Keil builds captured from the
  unchanged tree before editing build files under `Framework/`.
- **Work breakdown:**
  - [ ] Run the unchanged CubeIDE and Keil baseline builds and record logs,
    zero-warning baseline, and checksums before editing `Framework/` build
    configuration (BR-19).
  - [ ] Update top-level `CMakeLists.txt`: require and validate `EF_PROJECT`
    (non-empty, safe directory name, both model headers present), extract
    `MODEL_PROJECT_ID` from the selected `model_defines.h` into
    `EF_EXPECTED_PROJECT_ID`, define an INTERFACE configuration target
    (`framework_model_config`) carrying only the selected `Projects/<PROJECT>/Src`
    include directory and compile definition, and add `Framework/` plus
    host-only test subdirectories when `EF_BUILD_TESTS` is enabled and not
    cross-compiling. Remove stale scaffold-only comments.
  - [ ] Add target-scoped warning helper (for example
    `cmake/ef_warnings.cmake` with `ef_enable_warnings(target)`): GNU/Clang
    `-Wall -Wextra -Wpedantic -Werror`, ARMClang rule per
    `standards/cmake-conventions.md`; no global `CMAKE_C_FLAGS`, no global
    include/link directories, no source globbing, no absolute paths.
  - [ ] Add `Framework/CMakeLists.txt`: `framework_headers` INTERFACE exposing
    `Framework/Inc`; `framework_core` STATIC with explicit current sources
    (`Src/dev/dev_led.c`, `Src/dev/dev_button.c`; no glob), linking PUBLIC
    `framework_headers` and `framework_model_config`, with warnings enabled.
  - [ ] Add `CMakePresets.json` with `host` configure/build/test presets:
    Ninja, binary dir `${sourceDir}/build/host`, `EF_BUILD_TESTS=ON`,
    `EF_PROJECT=HOST_TEST`, optional `CMAKE_EXPORT_COMPILE_COMMANDS=ON` for
    isolation inspection; no absolute machine paths.
  - [ ] Verify configuration/build: clean `cmake --preset host` and
    `cmake --build --preset host` succeed with zero warnings; missing/invalid
    `EF_PROJECT`, missing model headers, and mismatched expected project ID
    fail with clear diagnostics; compile commands show only `Framework/Inc`
    and `Projects/HOST_TEST/Src` (+ compiler/system paths) on framework
    targets, never `Platform/`.
- **Deliverables:** updated top-level CMake, warning module,
  `Framework/CMakeLists.txt`, `CMakePresets.json`.
- **Evidence/verification:** configure/build output, compile-command/isolated
  include checks, negative configure checks, baseline build logs/checksums.
- **Exit criteria:** host CMake configure/build target model works from a
  clean build directory with correct visibility and project configuration.
- **Rollback:** revert the CMake/preset/warning commits; no firmware source
  changes.
- **Status:** Planned.

### Phase P2 — Host tests, CTest, wrapper, and local docs

- **Objective:** migrate all host tests to CTest and keep one repeatable local
  command.
- **Entry criteria:** P1 exit criteria met.
- **Work breakdown:**
  - [ ] Add `Tests/Unit/CMakeLists.txt`: `test_fakes` STATIC
    (`fake_hal_gpio.c`, PUBLIC include of `Tests/Unit`, PUBLIC link of
    `framework_headers`); five test executables (`test_common`,
    `test_common_assert_disabled`, `test_hal_gpio`, `test_dev_led`,
    `test_dev_button`) linking `framework_core` and `test_fakes`, with
    warnings enabled; apply `FW_ASSERT_ENABLED=0` only to
    `test_common_assert_disabled`; register each with CTest under its target
    name. Explicit sources only; tests host-only (never cross-compiled).
  - [ ] Add `Tests/Platform/CMakeLists.txt`: host-only executables
    `test_common_driver`, `test_crc_driver`, and `test_usart_driver`; compile
    the required driver `.c` files explicitly into each test (common driver;
    common+crc; common+usart), private `Platform/.../Driver/Inc` include
    path, warnings enabled, and the documented target-scoped GCC/Clang
    `-Wno-int-to-pointer-cast` exception only where register helper casts
    require it. Do not create the production `platform_stm32f4` target, do
    not link framework/BSP targets, and do not pass
    `framework_model_config`/`EF_EXPECTED_PROJECT_ID` or project include
    directories to these tests.
  - [ ] Convert `Tools/run_host_tests.py` into a compatibility wrapper that
    locates `cmake`/`ctest` on PATH and runs the same preset commands
    (`cmake --preset host`, `cmake --build --preset host`, `ctest --preset
    host --output-on-failure`), returning the real exit status and failing
    with a clear message if tools are missing. Remove the duplicated test
    list/compiler invocation.
  - [ ] Update `Tools/README.md`, `Platform/STM32/STM32F4/STM32F446RE/Driver/README.md`,
    and any host-test command references to document the preset/CTest path
    and wrapper.
  - [ ] Verify from a clean `build/host` directory and through the wrapper:
    CTest finds exactly the 8 host tests and all pass; build is repeatable with
    no warnings; verify target include/definitions in compile commands and
    ensure no `file(GLOB)`, global flags, or absolute paths.
- **Deliverables:** `Tests/Unit/CMakeLists.txt`,
  `Tests/Platform/CMakeLists.txt`, wrapper, local docs updates.
- **Evidence/verification:** `cmake --preset host`, `cmake --build --preset
  host`, `ctest --preset host --output-on-failure` output; wrapper output;
  compile-command isolation checks; `python Tools/check_docs.py`.
- **Exit criteria:** all existing host tests run via CTest from a clean build
  directory and pass; local wrapper delegates cleanly; docs match behavior.
- **Rollback:** revert test-CMake/wrapper/docs commits; keep P1 library build
  if independently valid.
- **Status:** Planned.

### Phase P3 — CI workflow, static checks, and durable decisions

- **Objective:** wire the host path into CI and record the stable build
  contract.
- **Entry criteria:** P2 exit criteria met; maintainer approves adding a CI
  workflow/trust boundary change.
- **Work breakdown:**
  - [ ] With maintainer approval, add `.github/workflows/host-tests.yml` (name
    may be finalized during implementation) triggered on push and pull
    requests. On `ubuntu-latest`, run:
    - static checks: `python3 Tools/standards/check_c_style.py`,
      `python3 Tools/standards/check_c_naming.py`,
      `python3 Tools/check_docs.py`;
    - host build/tests using exactly the local preset commands:
      `cmake --preset host`, `cmake --build --preset host`,
      `ctest --preset host --output-on-failure`.
    Ensure required runner tools (CMake >=3.22, Ninja, GCC) are present;
    no CI-only compiler defines, flags, or source changes (BR-13). Do not add
    firmware cross-builds in M4-A.
  - [ ] Review workflow YAML for syntax and least-privilege defaults; record
    that actual GitHub Actions execution is pending a push/PR, while local
    commands pass.
  - [ ] Update `Documents/04-build-system.md` sections 6, 11, and 12 to
    describe the active host CMake target model, `framework_model_config` and
    preset/CTest commands, and remove the stale “scaffolding only; no target
    builds yet” statement. Keep STM32 CMake targets and firmware pipelines
    marked M4-C/M10; do not record live task status in official docs.
  - [ ] Update `standards/cmake-conventions.md` with any normative additions
    introduced by P1/P2 (configuration target name, host preset/test target
    names, host-only platform driver test integration until M4-C).
  - [ ] Add D-035 to `Documents/07-decision-log.md` recording the M4-A host
    CMake target model, `EF_PROJECT`/`EF_EXPECTED_PROJECT_ID` handling,
    host-only driver test integration, and CI host gate.
- **Deliverables:** approved CI workflow, updated docs/standards, D-035.
- **Evidence/verification:** workflow review, local reproducibility of every
  workflow command, `python Tools/check_docs.py`, `git diff --check`;
  confirm no absolute paths or CI-only source switches.
- **Exit criteria:** CI configuration and durable documentation are reviewed
  and consistent with local behavior; CI execution status is recorded as
  pending external GitHub run if not yet pushed.
- **Rollback:** revert CI/docs/decision commits; no firmware source changes.
- **Status:** Planned.

### Phase P4 — Verification, review, audit, cleanup, and merge

- **Objective:** prove the host CMake path and close the task cleanly.
- **Entry criteria:** P3 exit criteria met (or CI explicitly deferred by
  maintainer with recorded approval); implementation commits complete.
- **Work breakdown:**
  - [ ] Run full verification: clean CMake host configure/build/CTest twice
    (remove `build/host` between runs), wrapper, `Tools/standards` tests,
    `Tools/build` tests, host runner/CTest, `Tools/logic_sr` tests, style and
    naming checkers, `Tools/check_docs.py`, `git diff --check`.
  - [ ] Re-run clean two-run CubeIDE and Keil target builds in both maintained
    toolchains per BR-19/D-015; record zero-error/zero-warning results and
    artifact checksums; confirm firmware HEX checksums unchanged (expected
    `3A40` CubeIDE and `414E` Keil) since no firmware source behavior changes.
  - [ ] Perform separate review-agent/solo self-review against rules,
    standards, target visibility, CI trust boundary, and tests; fix findings.
  - [ ] Record audit PASS in this plan; update phase statuses and evidence;
    promote all durable outcomes to official docs/decision log.
  - [ ] Delete only this task's plan directory in a separate cleanup commit on
    the task branch and reset the plans index; merge `--no-ff` into `master`
    with checksum trailers after verification; leave branch intact; create
    tags only with explicit maintainer authorization.
- **Deliverables:** verification/audit record, cleanup commit, merge commit.
- **Evidence/verification:** command logs, checksums, review findings/status,
  `git diff --check`, clean status report.
- **Exit criteria:** acceptance criteria pass, audit PASS, plan removed from
  branch before merge, branch untouched, no vendor files changed.
- **Rollback:** revert implementation commits before audit; after merge follow
  normal history policy (no history rewrite without maintainer authorization).
- **Status:** Planned.

## 5. Stage gates

```text
Research (P0) -> Planning (P0 plan) -> Implement (P1-P3) -> Review -> Audit -> Cleanup -> Merge
```

- No phase is marked Done without evidence and its exit criteria.
- P3 cannot start without maintainer approval for the CI workflow change.
- The plan is updated only at phase boundaries; all findings are resolved or
  explicitly deferred with owner and milestone in this plan.

## 6. Deliverables and acceptance criteria

Deliverables:

- `Framework/CMakeLists.txt`, `Tests/Unit/CMakeLists.txt`,
  `Tests/Platform/CMakeLists.txt`, `CMakePresets.json`, `cmake/` warning helper.
- Updated top-level `CMakeLists.txt` and `Tools/run_host_tests.py` wrapper.
- `.github/workflows/` host workflow (only after maintainer CI approval).
- Updated build/CMake/tool docs and D-035 decision entry.

Acceptance criteria:

1. From a clean checkout and clean `build/host`, `cmake --preset host`,
   `cmake --build --preset host`, and `ctest --preset host --output-on-failure`
   succeed; CTest discovers and passes all 8 existing host tests (5 unit +
   3 platform driver host tests).
2. CMake targets use explicit source lists, C11 with extensions off,
   target-scoped warnings, no global include/link/compile flags, no globbing,
   and no absolute paths.
3. `EF_PROJECT` is required and validated; missing/invalid project or model
   headers fail clearly; selected model include dir and
   `EF_EXPECTED_PROJECT_ID` reach only framework/test consumers, never platform
   driver host tests or future platform/BSP targets.
4. Framework targets and tests cannot see platform include directories;
   verified by target configuration and compile-command inspection.
5. `python Tools/run_host_tests.py` delegates to the preset/CTest path and
   returns real pass/fail status; local docs and CI use the same commands
   (BR-13).
6. CI workflow (if approved) runs existing static checks and host CMake/CTest
   on push/PR; workflow has no CI-only source or behavior changes.
7. `Documents/04-build-system.md`, `standards/cmake-conventions.md`,
   `Tools/README.md`, driver README, and `Documents/07-decision-log.md` (D-035)
   are updated; `Tools/check_docs.py` passes.
8. CubeIDE and Keil maintained builds remain clean in both toolchains with
   unchanged firmware HEX checksums; all existing repository tests/checks pass;
   no vendor files touched.

What must not happen:

- Implementing production STM32 CMake platform/BSP/app targets or ARMClang
  cross parity early (M4-C).
- Changing Framework/Platform/Projects function behavior to make host tests
  build; hardware/build source changes are out of scope.
- Adding CI-only flags/defines/source switches, hiding warnings, using globs,
  global CMake flags, absolute paths, or hardcoded local tool paths in repo
  files.
- Committing build output (`build/`, binaries, logs), vendor changes, or a
  task plan into `master`; deleting another task's plan or branch; creating
  tags without explicit authorization.

## 7. Evidence plan

- Host CMake: `cmake --preset host`, `cmake --build --preset host`, `ctest
  --preset host --output-on-failure` from a clean `build/host`; run twice
  independently and record output.
- Project config/isolation: negative configure tests for missing/invalid
  `EF_PROJECT` and missing model headers; compile-command inspection for
  include dirs and compile definitions on framework/test/platform-driver
  targets; verify no `Platform/` include on framework targets and no
  `Projects/HOST_TEST/Src`/`EF_EXPECTED_PROJECT_ID` on driver host tests.
- Wrapper: run `python Tools/run_host_tests.py`; verify nonzero propagation
  (for example by a temporary failing test not committed, or review plus clean
  run).
- Existing quality gates: `python -m unittest discover -s Tools/standards -p
  "test_*.py"`; `python -m unittest discover -s Tools/build -p "test_*.py"`;
  `python Tools/logic_sr/test_logic_sr.py`; `python
  Tools/standards/check_c_style.py`; `python Tools/standards/check_c_naming.py`;
  `python Tools/check_docs.py`; `git diff --check`.
- Firmware baseline/final: `python Tools/build/build_project.py --product
  NUCLEO_F446RE --runs 2 --require-clean` for CubeIDE and Keil; record logs,
  `CHECKSUM MATCH (content)`, and HEX checksums before and after; commit
  checksum trailers per D-015/BR-18.
- CI: review workflow YAML and mirror all commands locally; actual GitHub run
  status recorded only after push/PR (do not fabricate a CI pass).
- Docs: `python Tools/check_docs.py`; manual review against RP-01/RP-10
  (no official-to-plan links or live status in official docs).

## 8. Risks, rollback, and dependencies

- **CMake/Ninja PATH risk (high):** bundled CubeIDE CMake/CTest 4.3.1 and Ninja
  1.13.2 are not on default PATH, and `cmake`/`ctest`/`ninja` are not in Git
  Bash PATH. Implementation must expose them on PATH or install CMake >=3.22 +
  Ninja with maintainer permission; record a blocker if unavailable. Do not
  commit absolute tool paths.
- **Preset compatibility:** use a preset schema valid at CMake 3.22 (prefer
  version 3) and verify with available CMake 4.3.1; avoid workflow presets
  requiring newer CMake.
- **Platform test integration risk:** compiling driver sources directly in
  host-only test executables must not leak project config or create a
  premature platform target; target-scoped include dirs, explicit source
  lists, and compile-command review mitigate this. D-030/D-035 record the
  temporary host-test integration until M4-C.
- **Warning profile risk:** `-Wpedantic`/extra flags may expose existing
  warnings in framework/tests; fix real warnings only within scope or use a
  documented target-scoped exception (e.g., existing
  `-Wno-int-to-pointer-cast` for driver host tests); do not silently disable
  warnings.
- **CI trust boundary risk:** adding `.github/workflows` requires maintainer
  approval; CI cannot be fully executed locally, so record local command
  evidence and pending GitHub result honestly.
- **Repository SHA-256 state:** commit hashes/refs are SHA-256; tooling build
  verification already works, but commit trailers/checksum evidence must use
  actual clean-build outputs and never fabricated values.
- **Rollback:** revert CMake/preset/test/wrapper/docs/CI commits; build
  directory `build/` is ignored and disposable; no firmware source/runtime
  behavior changes; maintained CubeIDE/Keil builds remain usable throughout.
- **Dependencies:** `master` `7e54522`; existing checkers; host GCC/Python;
  CMake/Ninja; CI maintainer approval; M4-C/M4-B remain later milestones.

## 9. Plan maintenance and lifecycle

- Created before implementation on `feature/cmake-host-build`; plan commit is
  the first commit of the branch.
- Status and audit are updated only at phase boundaries with evidence.
- Durable build rules/decisions are promoted to official docs and
  `Documents/07-decision-log.md` before cleanup.
- After audit PASS and maintainer merge/close approval, delete only this plan
  directory in a separate cleanup commit on the task branch; never delete
  another task's plan or branch; use `--no-ff` merge; tags only with explicit
  authorization.

## 10. Audit record

- Date: 2026-12-20
- Auditor: pending
- Review type: pending
- Rule/test evidence: pending
- Repository verification evidence: pending
- Commit/tag state: plan commit follows; implementation/cleanup/merge pending
- Result: **PENDING**
