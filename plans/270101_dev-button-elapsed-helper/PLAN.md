# Dev Button Elapsed Helper Refactor Task Plan

- **Plan ID:** `270101_dev-button-elapsed-helper`
- **Task:** Replace the duplicated wrap-safe millisecond helper in `Dev_Button` with Common `FW_TimeElapsedMs()` and confirm the repository has no tracked build artifacts.
- **Status:** Audit
- **Owner:** maintainer
- **Task branch:** `refactor/dev-button-elapsed-helper` (from `master` `0079c57`)
- **Stable trunk:** `master`
- **Started:** 2027-01-01
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Coding rules:** [../../rules/coding-rules.md](../../rules/coding-rules.md)
- **Build rules:** [../../rules/build-rules.md](../../rules/build-rules.md)

## 1. Goal and success definition

Remove the local `elapsed_ms()` helper in `Framework/Src/dev/dev_button.c` and
reuse the Common wrap-safe helper `FW_TimeElapsedMs()` from
`Framework/Inc/common/common_time.h`, preserving `Dev_Button` behavior. Confirm
the review's artifact-tracking check: no build artifacts are tracked in Git.

Success is observable when:

- `dev_button.c` includes `common/common_time.h`, contains no local
  `elapsed_ms()` helper, and computes debounce elapsed time with
  `FW_TimeElapsedMs(button->last_change_time_ms, current_time_ms)`.
- Host unit tests (including the existing time-wrap case) and all CTest tests
  pass; static checks pass.
- Baseline and post-change CubeIDE/Keil builds pass with zero errors/warnings
  and two-run `CHECKSUM MATCH (content)` on the post-change tree.
- `git ls-files` confirms no tracked `.o`, `.elf`, `.hex`, `.axf`, or `.map`
  artifacts (and no other tracked build binaries).
- BSP headers/sources and architecture decision records remain unchanged.

## 2. Scope and non-goals

- **In scope:**
  - Verify tracked build artifacts with `git ls-files` and record the result
    (BR-08).
  - Refactor `Framework/Src/dev/dev_button.c` from local `elapsed_ms()` to
    Common `FW_TimeElapsedMs()`.
  - Reproduce the baseline build/checksum evidence before editing (BR-19) and
    verify two-run checksum reproducibility after editing.
  - Run host tests, formatting/style/naming/documentation checks, Python tool
    tests, independent review, and audit.
- **Out of scope / explicitly rejected for this task:**
  - Opaque-refactoring `BSP/NUCLEO_F446RE/bsp_nucleo_f446re.h` to hide platform
    HAL/clock types. The proposal conflicts with the dependency matrix (BSP may
    include platform HAL/clock headers), D-020 (BSP owns
    `STM32F4_ClockConfig_t` and the composition root calls
    `STM32F4_ClockInit(BSP_NUCLEO_F446RE_GetClockConfig())`), D-021 (BSP pin
    constants use platform port IDs), and D-046 (BSP exposes SPI instance
    identity); duplicating platform types as opaque aliases violates single
    type ownership and weakens type safety. Architecture remains unchanged.
  - Any behavior change in `Dev_Button` or any other module.
  - New public API, header, build configuration, or decision-log change.
  - Target hardware execution: this is a behavior-preserving refactor with no
    target behavior change; host unit tests cover the wrap-safe arithmetic and
    both maintained target toolchains verify compilation/link/checksum. No
    hardware verification is claimed or required.
- **Explicitly deferred:** none.

## 3. Inputs and prerequisites

- **Code and review inputs:**
  - `Framework/Src/dev/dev_button.c` currently defines static
    `elapsed_ms(uint32_t earlier, uint32_t now)` using wrap-safe unsigned
    arithmetic and calls it from `Dev_Button_Process`.
  - `Framework/Inc/common/common_time.h` provides header-only
    `FW_TimeElapsedMs(start_ms, now_ms)` returning
    `(uint32_t)(now_ms - start_ms)`, documented as task/ISR-safe,
    non-blocking, reentrant, and platform-free.
  - `Tests/Unit/test_dev_button.c` already exercises debounce, bounce, wrap at
    `0xFFFFFFF0 -> 0x00000030` (60 ms elapsed), and error propagation.
  - `git ls-files | grep -E '\.(o|elf|hex|axf|map)$'` returned no matches;
    additional `.bin/.a/.lib/.obj/.d` scan also returned no matches.
  - Architecture verification for the rejected BSP proposal: dependency matrix
    in `Documents/Architecture/01-system-architecture.md`, D-020/D-021/D-046 in
    `Documents/Architecture/05-architectural-decisions.md`, and
    `rules/architecture-rules.md` AR-02/AR-03/AR-06.
- **Rules/standards read:** `rules/README.md`, `rules/team-loop.md`,
  `rules/plan-rules.md`, `rules/coding-rules.md`, `rules/build-rules.md`,
  `standards/git-workflow.md`, `standards/c-coding-standard.md`,
  `standards/c/formatting.md`, `standards/c/practices.md`,
  `standards/c/checks.md`, `standards/c/naming.md`,
  `standards/error-handling.md`, `Tools/build/README.md`.
- **Environment prerequisites:** clean working tree on `master` `0079c57`;
  STM32CubeIDE and Keil maintained builds available via
  `Tools\build\build_project.bat`; CMake/Ninja/CTest host preset; Python for
  style/check scripts. Baseline build must pass before any source edit
  (BR-19).
- **Known constraints:** every commit follows Conventional Commits and
  `standards/git-workflow.md`; code commits carry real CubeIDE/Keil `Checksum:`
  trailers (D-015/BR-18); no tags/pushes/merge without maintainer authorization
  (merge authorization given for direction A; tag creation requires explicit
  confirmation); plan deleted in a separate cleanup commit before merge and
  must never enter `master`; branch must not be deleted.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task start, research, planning, and baseline build | Branch/plan committed; baseline builds/checksums recorded | Done |
| P1 | Implement the helper reuse and verify host/build checksums | Code formatted, tests/checks pass, two-run checksums match | Done |
| P2 | Independent review, findings resolution, audit | Review closed; audit PASS recorded | Done |
| P3 | Plan cleanup, pre-merge verification, merge | Cleanup commit local + remote CI green on exact HEAD; merged | In progress |

### Phase P0 — Task start, research, planning, and baseline build

- **Objective:** Establish the task branch and plan, finish research, and record
  the unchanged baseline build evidence required by BR-19.
- **Entry criteria:** Maintainer approved direction A; working tree clean on
  `master` `0079c57`.
- **Work breakdown:**
  - [x] Create branch `refactor/dev-button-elapsed-helper` from `master`.
  - [x] Read rules, standards, architecture/decision references, and affected
        source/test files.
  - [x] Verify tracked build artifacts with `git ls-files`; record no matches.
  - [x] Create this plan and update `plans/README.md`; commit the plan first.
  - [x] Run baseline two-run clean builds for NUCLEO_F446RE in CubeIDE and
        Keil on the unchanged source tree; record logs and checksums.
  - [x] Record P0 evidence.
- **Deliverables:** Task branch; first plan commit; baseline evidence recorded
  in this plan.
- **Evidence/verification:**
  - Plan commit: `19ae9fe` (`docs(plans): start dev button elapsed helper task
    plan`).
  - `git ls-files | grep -E '\.(o|elf|hex|axf|map)$'` -> no matches; extra
    `.bin/.a/.lib/.obj/.d` scan -> no matches.
  - Baseline command:
    `EF_CUBEIDE_WORKSPACE='C:\Users\Welcome\AppData\Local\Temp\ef_cubeide_ws_NUCLEO_F446RE_270101'`
    then `cmd.exe //c "Tools\build\build_project.bat --product NUCLEO_F446RE
    --toolchain all --runs 2"`.
    The pre-existing default temp workspace failed first with
    `ERROR: workspace ... project NUCLEO_F446RE has no readable .location; use
    a fresh workspace or set EF_CUBEIDE_WORKSPACE`; resolved by using the fresh
    workspace above (no source edit had been made).
  - Baseline logs: full command output captured in the session transcript and
    artifacts/status verified through the generated
    `Projects/NUCLEO_F446RE/CubeIDE/Output/` and
    `Projects/NUCLEO_F446RE/Keil/Output/` manifests (`checksums.xor16`,
    `checksums.previous.xor16`, `checksum-compare.txt`, `build-info.json`) and
    toolchain logs (`build.log`), noting the on-disk artifacts were later
    refreshed by the post-change build with identical checksums. CubeIDE runs
    1/2 and 2/2 each `0 errors, 0 warnings` and `CHECKSUM MATCH (content)`;
    Keil runs 1/2 and 2/2 each `0 Error(s), 0 Warning(s)` and `CHECKSUM MATCH
    (content)`.
  - Baseline checksums (same as M5-C merge `0079c57` tree):
    - `cubeide NUCLEO_F446RE_26121700_7E48.hex xor16=7E48`
    - `cubeide NUCLEO_F446RE_26121700_1941.elf xor16=1941`
    - `keil NUCLEO_F446RE_26121700_7C70.hex xor16=7C70`
    - `keil NUCLEO_F446RE_26121700_90C9.axf xor16=90C9`
- **Exit criteria:** Baseline builds report 0 errors/0 warnings and recorded
  checksums; research/planning notes complete.
- **Rollback:** Delete only this new task branch only if the maintainer
  decides; do not touch other branches or plans.
- **Status:** Done

### Phase P1 — Implement helper reuse and verify

- **Objective:** Replace the duplicate helper without changing behavior and
  capture post-change verification evidence.
- **Entry criteria:** P0 baseline builds pass and are recorded.
- **Work breakdown:**
  - [x] In `Framework/Src/dev/dev_button.c`, add
        `#include "common/common_time.h"` in the Framework include group.
  - [x] Remove static `elapsed_ms()`; call
        `FW_TimeElapsedMs(button->last_change_time_ms, current_time_ms)` in
        `Dev_Button_Process()`.
  - [x] Run `python Tools/standards/fmt_c_style.py --write` and
        `python Tools/standards/check_c_style.py --fix` on changed C code, then
        re-run checks without fix; run naming and docs checks.
  - [x] Run host CMake configure/build/CTest and relevant unit test; verify the
        wrap test still passes.
  - [x] Run two-run clean builds in CubeIDE and Keil; verify 0 errors/0 warnings,
        `CHECKSUM MATCH (content)`, and record checksums for the code commit.
  - [x] Commit the code change with real CubeIDE and Keil `Checksum:` trailers;
        keep plan evidence updates in the plan commit(s).
- **Deliverables:** Edited `dev_button.c`; code commit; verification outputs and
  checksums recorded.
- **Evidence/verification:**
  - Code commit: `15865b3` (`refactor(dev): reuse FW_TimeElapsedMs in button
    debounce`). Diff: 2 insertions, 8 deletions in
    `Framework/Src/dev/dev_button.c`: adds `#include "common/common_time.h"`,
    removes static `elapsed_ms()`, and replaces its call with
    `FW_TimeElapsedMs(button->last_change_time_ms, current_time_ms)`.
  - `python Tools/standards/check_c_style.py --fix` and
    `python Tools/standards/check_c_style.py`: `Checked 105 files: 0
    violation(s).`
  - `python Tools/standards/check_c_naming.py`: `Checked 105 files: 0
    violation(s).`; `python Tools/check_docs.py`: `Checked 68 Markdown files
    and 521 relative links: 0 broken, 0 plan-policy violations.`
  - Python tool tests: `Tools/standards` 86 tests OK; `Tools/build` 63 tests
    OK; `Tools/hw` 61 tests OK.
  - Host CMake/CTest (`cmake --preset host && cmake --build --preset host &&
    ctest --preset host --output-on-failure`): `100% tests passed out of 20`,
    including `test_dev_button` (existing wrap test passes).
  - Post-change two-run clean builds:
    `EF_CUBEIDE_WORKSPACE='C:\Users\Welcome\AppData\Local\Temp\ef_cubeide_ws_NUCLEO_F446RE_270101'`
    then `cmd.exe //c "Tools\build\build_project.bat --product NUCLEO_F446RE
    --toolchain all --runs 2"` -> exit 0; CubeIDE runs 1/2 and 2/2 `0 errors,
    0 warnings` + `CHECKSUM MATCH (content)`; Keil runs 1/2 and 2/2
    `0 Error(s), 0 Warning(s)` + `CHECKSUM MATCH (content)`.
  - Post-change checksums identical to baseline:
    `cubeide NUCLEO_F446RE_26121700_7E48.hex xor16=7E48`,
    `cubeide NUCLEO_F446RE_26121700_1941.elf xor16=1941`,
    `keil NUCLEO_F446RE_26121700_7C70.hex xor16=7C70`,
    `keil NUCLEO_F446RE_26121700_90C9.axf xor16=90C9`.
    The changed TU compiles/links cleanly in both toolchains (Keil log shows
    `compiling dev_button.c...` with `0 Error(s), 0 Warning(s)`; the post-change
    objects list `common_time.h` in their `.d` files). The current
    NUCLEO_F446RE `main.c` does not reference `Dev_Button_*`, so the linker
    discards the device code; identical target checksums therefore are not
    codegen-identity evidence. Behavior preservation is verified by the host
    `test_dev_button` (rebuilt host `libframework_core.a` contains
    `FW_TimeElapsedMs` and no local `elapsed_ms`).
  - No unrelated files edited; `git diff master..HEAD` holds only the plan
    files and `Framework/Src/dev/dev_button.c`.
- **Exit criteria:** Code compiles/tests cleanly in host and both maintained
  toolchains; checksums recorded; no unrelated files edited.
- **Rollback:** Revert the code commit on the task branch; baseline checksums
  remain recorded in P0.
- **Status:** Done

### Phase P2 — Review and audit

- **Objective:** Verify correctness, rule compliance, and acceptance criteria
  with an independent reviewer (or labeled solo self-review if unavailable) and
  produce the audit decision.
- **Entry criteria:** P1 deliverables and evidence complete.
- **Work breakdown:**
  - [x] Obtain independent review of the diff against the review checklist
        (`Documents/06-development-workflow.md` section 7): dependency
        direction, status handling, no dynamic allocation/global state, naming,
        formatting, headers, tests, builds, docs, plan scope.
  - [x] Resolve every blocking finding or record an explicit deferral with
        owner and milestone; re-run affected verification after fixes.
  - [x] Audit each acceptance criterion against concrete evidence; record audit
        `PENDING` -> `PASS`/`RETURN` with artifact references.
- **Deliverables:** Review record with findings/resolution; audit record in this
  plan; plan updated to Audit/Closed status at the gate boundary.
- **Evidence/verification:**
  - **Independent review:** delegated reviewer agent reviewed commits
    `19ae9fe..68eaa00`, `git diff master..HEAD -- Framework/Src/dev/dev_button.c`,
    plan, tests, rules/standards/architecture, and on-disk build artifacts.
    Verdict: **APPROVE**; no important/blocking findings; checklist items PASS.
    - Nit 1 (resolved in plan wording only): target checksum equality does not
      prove codegen identity because `Dev_Button_*` is discarded from the
      current NUCLEO_F446RE image; target builds prove the changed TU
      compiles/links cleanly and host `test_dev_button` proves behavior
      preservation.
    - Nit 2 (resolved in plan wording only): cite persisted build log/Output
      artifact paths instead of only session log.
    - Nit 3 (no action): existing wrap tests plus `test_common_time` exact wrap
      boundary cover the behavior-preserving refactor; no test change needed.
    - Observation: post-change `build-info.json` recorded `git.commit:
      05f1d24...`, `dirty: true` because the post-change build ran before
      commit `15865b3`; object contents confirm the post-change source.
  - Reviewer verified old/new arithmetic equivalence for all `uint32_t` pairs,
    argument order (`last_change_time_ms`, `current_time_ms`), and that using
    `FW_TimeElapsedMs(...) >= debounce_ms` (rather than `FW_TimeReached`) keeps
    `debounce_ms == UINT32_MAX` semantics unchanged. Re-ran style/naming/docs
    checks, host tests, XOR-16 recomputation (`7E48/1941/7C70/90C9`), and
    `git diff --check`; all pass.
  - **Audit traceability:** see section 10; audit `PASS` recorded before plan
    cleanup.
- **Exit criteria:** No unresolved blocking findings; audit `PASS`.
- **Rollback:** Return to P1 on audit failure; fix and repeat review/audit.
- **Status:** Done

### Phase P3 — Plan cleanup, pre-merge verification, merge

- **Objective:** Complete the plan-cleanup lifecycle, pass the exact-HEAD
  local + remote verification gate (BR-20/TL-08), and integrate into `master`.
- **Entry criteria:** Audit `PASS`; maintainer merge authorization recorded.
- **Work breakdown:**
  - [ ] Promote any durable outcome if needed (none expected: no API,
        architecture, or rule change).
  - [ ] Delete only `plans/270101_dev-button-elapsed-helper/` and reset the
        `plans/README.md` active row in a separate cleanup commit on the task
        branch; verify plan never enters `master`.
  - [ ] On the exact cleanup HEAD, run full local verification: style/naming/
        docs checks, Python tool tests, host CMake/CTest, both toolchain
        two-run builds with checksum match.
  - [ ] Push the task branch (authorized) and wait for remote GitHub Actions on
        the exact cleanup HEAD to complete success; record run ID/URL and job
        results as evidence for the merge (the cleanup commit is the exact
        verified HEAD; if HEAD changes, repeat local and remote checks).
  - [ ] Merge `refactor/dev-button-elapsed-helper` into `master` with
        `--no-ff` per `standards/git-workflow.md` only after local + remote
        pass; push `master`; do not delete the task branch.
  - [ ] Create annotated merge tag(s) per D-015/BR-18/BR-19 (D-015 merge tag and
        D-017 project tag if Keil checksum changed) only after explicit
        maintainer authorization; record tag names/evidence.
- **Deliverables:** Cleanup commit; verification evidence; merge commit;
  authorized tags; post-merge CI confirmation.
- **Evidence/verification:** Cleanup commit diff; local check outputs on exact
  HEAD; remote workflow run ID/URL and jobs; merge commit hash; tag list/remote
  refs; post-merge master CI run.
- **Exit criteria:** Local and remote verification green on exact pre-merge
  HEAD; merge complete; task branch retained; plan absent from `master`.
- **Rollback:** If pre-merge fails, fix on task branch or return to P1/P2;
  never merge on failure; do not rewrite shared history.
- **Status:** Planned

## 5. Stage gates

Every phase passes the team loop:

```text
Task start -> Research -> Planning -> Implement -> Review -> Audit
           -> Plan cleanup -> Pre-merge verification (local + remote)
           -> Merge or formal close
```

Evidence for each stage is recorded in the phase sections of this plan. Before
merging, local verification and remote GitHub Actions CI on the exact
task-branch HEAD to be merged (including the plan-cleanup commit) must pass.
No local-only waiver is planned; push and merge are authorized for direction A.

## 6. Deliverables and acceptance criteria

- **Deliverables:** Refactored `Framework/Src/dev/dev_button.c`; code commit
  with real checksum trailers; verification evidence; review/audit record;
  cleanup commit; merge commit and authorized tag(s).
- **Acceptance criteria:**
  1. `Framework/Src/dev/dev_button.c` includes `common/common_time.h` and no
     longer defines or calls a local `elapsed_ms()` helper; `Dev_Button_Process`
     uses `FW_TimeElapsedMs()`.
  2. No behavior change; all host tests (including existing time-wrap test)
     pass.
  3. `git ls-files` shows no tracked build artifacts (`*.o`, `*.elf`, `*.hex`,
     `*.axf`, `*.map`, plus `.bin/.a/.lib/.obj/.d`); BR-08 evidence recorded.
  4. BSP files and architecture/decision docs unchanged; no platform/vendor
     include added under `Framework/`.
  5. BR-19 baseline recorded before edit; post-change two-run clean builds in
     CubeIDE and Keil both show `CHECKSUM MATCH (content)` with 0 errors and 0
     warnings; real checksums recorded in commit.
  6. Independent review (or labeled solo self-review) complete and findings
     resolved; audit `PASS` with traceable criterion -> commit -> evidence.
  7. Plan deleted in a separate cleanup commit before merge; plan never enters
     `master`; branch untouched.
  8. Local verification and remote CI on exact cleanup HEAD pass before merge;
     merge `--no-ff` into `master`; tags created only with explicit maintainer
     authorization.
- **What must not happen:** behavior regression, unrelated cleanup, BSP
  architecture changes, tracked binaries, fabricated checksum/CI claims, branch
  deletion, plan entering `master`.

## 7. Evidence plan

- **Build/test commands and expected results:**
  - `git ls-files | grep -E '\.(o|elf|hex|axf|map)$'` -> empty.
  - `Tools\build\build_project.bat --product NUCLEO_F446RE --toolchain all --runs 2`
    before and after edit -> 0 errors/0 warnings, `CHECKSUM MATCH (content)`,
    printed checksum trailers.
  - `cmake --preset host`, `cmake --build --preset host`,
    `ctest --preset host --output-on-failure` -> all tests pass; also run
    `python Tools/run_host_tests.py` if needed.
  - `python Tools/standards/fmt_c_style.py --write`,
    `python Tools/standards/check_c_style.py --fix`,
    `python Tools/standards/check_c_style.py`,
    `python Tools/standards/check_c_naming.py`,
    `python Tools/check_docs.py` -> clean outputs recorded.
  - `python -m unittest discover -s Tools/standards -p "test_*.py"` and
    `Tools/build`/other tool test suites as run in prior tasks -> all pass.
- **Hardware verification:** not applicable; behavior-preserving refactor, no
  target behavior change; target builds/checksums cover firmware link.
- **Documentation/link checks:** `python Tools/check_docs.py`; no official
  docs/decision log changes expected.
- **Artifacts to retain/delete:** `Debug/` and `Output/` generated build
  artifacts remain ignored and are not committed; plan directory deleted only in
  cleanup commit.

## 8. Risks, rollback, and dependencies

- **Risks:**
  - Behavior change from signed/unsigned arithmetic mismatch: mitigated by
    existing wrap test and exact equivalence of unsigned modulo subtraction;
    verify full CTest.
  - Target checksum/build behavior: changing `dev_button.c` does not change the
    current NUCLEO_F446RE firmware checksum because `main.c` does not reference
    `Dev_Button_*` and the linker discards the device code; target builds still
    verify the changed TU compiles cleanly in both toolchains. Record actual
    checksums and keep the two-run reproducibility match.
  - Toolchain/environment failure during baseline: stop and record blocker;
    do not edit source over a failing baseline (BR-19).
  - Scope creep into BSP refactor: prevented by non-goals and architecture
    verification above.
- **Rollback:** Revert the single code commit on the task branch; baseline
  evidence remains; no shared history rewrite.
- **Dependencies:** Maintained CubeIDE and Keil installations, host
  CMake/Ninja/CTest, Python checks, remote GitHub Actions available.
- **Decisions required before implementation:** none; maintainer approved
  direction A (only `elapsed_ms()` reuse, keep BSP unchanged). Tag creation
  requires explicit maintainer confirmation after checksums are known.

## 9. Plan maintenance and lifecycle

- This plan is the first commit of
  `refactor/dev-button-elapsed-helper`; implementation commits follow it.
- Plan starts with audit `PENDING`; phase status is updated only at phase
  boundaries; final accepted state records audit `PASS` and evidence.
- After audit `PASS` and before merge, delete only this plan directory in a
  separate cleanup commit on the task branch; never delete another task's plan
  or the branch.
- Promote durable outcomes to official docs/decision log if any; none are
  expected for this behavior-preserving refactor.

## 10. Audit record

- **Audit status:** PASS (technical scope P0-P2; lifecycle gates 7-8 verified
  in P3 after cleanup)
- **Findings / traceability:**

| # | Acceptance criterion | Evidence | Result |
| - | -------------------- | -------- | ------ |
| 1 | `dev_button.c` includes `common/common_time.h`; local `elapsed_ms()` removed; uses `FW_TimeElapsedMs()` | Code commit `15865b3`; diff 2+/8-; reviewer line verification | PASS |
| 2 | No behavior change; host tests incl. time wrap pass | `ctest --preset host --output-on-failure` 20/20 including `test_dev_button`; reviewer arithmetic equivalence check | PASS |
| 3 | No tracked build artifacts (`*.o/.elf/.hex/.axf/.map`, `.bin/.a/.lib/.obj/.d`), BR-08 evidence recorded | `git ls-files` scans P0 -> no matches | PASS |
| 4 | BSP and architecture/decision docs unchanged; no platform/vendor include in Framework | `git diff --name-status master..HEAD` only plan files + `Framework/Src/dev/dev_button.c`; only new include is Device -> Common; BSP proposal rejected per matrix/D-020/D-021/D-046 | PASS |
| 5 | BR-19 baseline recorded before edit; post-change two-run CubeIDE/Keil builds 0 errors/warnings + `CHECKSUM MATCH (content)`; real checksums in commit | P0 baseline evidence; P1 post-change build evidence; commit `15865b3` trailers `7E48`/`7C70`; reviewer recomputed artifacts | PASS |
| 6 | Independent review complete, findings resolved; audit PASS traceable | Reviewer verdict APPROVE; nits resolved in plan wording; this table | PASS |
| 7 | Plan deleted in separate cleanup commit before merge; plan never enters `master`; branch untouched | P3 cleanup commit (recorded in merge evidence/report before plan removal) | Pending P3 |
| 8 | Local verification + remote CI on exact cleanup HEAD pass before merge; `--no-ff` merge; tags only with explicit authorization | P3 exact-HEAD local/remote evidence and merge/tag report | Pending P3 |

- **Open items:** P3 cleanup, exact-HEAD local/remote verification, merge, and
  maintainer authorization for the D-015 merge tag (`dev-button-elapsed-helper-baseline`,
  proposed); D-017 project tag is not due because Keil
  `modelversion_checksum` remains `26121700_7C70` matching the existing
  `NUCLEO_F446RE_26121700_7C70` tag on `0079c57`.
