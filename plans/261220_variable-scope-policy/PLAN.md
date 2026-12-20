# Variable Scope and Naming Policy Task Plan

- **Plan ID:** `261220_variable-scope-policy`
- **Task:** Define a consistent variable scope, linkage, and naming policy for Framework application/device state, including debug observability rules for global, static, and local variables.
- **Status:** Active — P2 naming migration complete; review/audit PASS; cleanup/merge pending
- **Owner:** maintainer
- **Task branch:** `refactor/variable-scope-policy`
- **Stable trunk:** `master`
- **Task start trunk:** `8cc909f` (merge of `fix/build-config-hardening`)
- **Started:** 2026-12-20
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

Make variable scope and linkage obvious from the declaration and name, mainly
in the Framework `app` and `dev` layers, and make debugger observation
predictable without weakening the repository's ownership and concurrency rules.

The intended direction from the maintainer (2026-12-20) is:

- `s...` (for example `sAppLedData`) for a file-scope `static` variable owned
  by the current `.c` file (internal linkage, not visible to other files);
- `g...` (for example `gAppLed`) for an external-linkage global defined once
  and declared in a header for use by another file;
- function-local `static` and automatic locals remain distinct cases, with
  automatic context variables (for example test `ctx`) observed at breakpoints
  rather than turned into globals for debugging.

Success is observable when:

- The maintainer-approved rules fully specify prefixes, casing, declaration
  placement, linkage, lifetime/ownership, synchronization, and debugger
  observation for each variable class.
- A decision-log entry records the policy and resolves its relationship with
  the existing no-Hungarian-notation rule.
- The official C coding standard and development guidance describe the policy
  consistently; official files do not link to this plan.
- Existing Framework `app`/`dev` state either follows the policy or has an
  explicit, approved migration note; no behavior changes are introduced by
  renaming.
- Verification checks pass; if C code changes, target builds/checksum evidence
  and D-015 trailers are produced.

## 2. Scope and non-goals

In scope:

- Repo-wide review and behavior-preserving migration of project-owned C
  variables, parameters, struct fields, and example file names to the naming
  policy, starting with Framework `app`/`dev` and covering Platform Drivers,
  HAL, BSP, Examples, and Tests. Excludes vendor runtime wrappers and the
  memory-mapped register field names in `stm32f446xx.h`, plus explicit
  exported ops-table names.
- Naming and declaration rules (prefix letters, casing, `extern` header
  declarations, single definition, const/table handling).
- Debug observability guidance for STM32CubeIDE/Keil Live Expressions/Live
  Watch and breakpoint-only automatic locals.
- Ownership/lifetime documentation, CR-03 mutable-global restrictions, CR-08
  synchronization (not `volatile`) rules, and ISR visibility guidance.
- Official standards/decision-log updates and a repository survey of affected
  symbols.

Out of scope:

- HAL API/interface changes, driver behavior changes, synchronization
  implementation changes, or new app/dev features.
- Build configuration or toolchain policy changes (already merged as D-033).
- Public function/type/macro families outside variable/field/file-name
  policy (legacy layer prefixes stay as recorded by D-006 unless separately
  approved), hardware register-map fields, and vendor runtime sources.
- Changing the no-Hungarian-notation rule without a recorded decision.

Explicitly deferred:

- Automated naming lint enforcement, if the P1 decision concludes it is not
  needed now; manual review and style-check integration can be planned later.
- Applying the policy to future ESP32-S3 app/dev modules after those modules
  exist; this plan defines the rule they must follow.
- Automated naming lint (still deferred pending P1 decision).

## 3. Inputs and prerequisites

- Maintainer decision (2026-12-20): use PascalCase after the `s`/`g` prefixes
  (`sAppLedData`/`gAppLed`), mainly in Framework app/dev layers; review when
  `lower_snake_case` versus PascalCase applies.
- Current naming standard: [standards/c/naming.md](../../standards/c/naming.md)
  defines public variables as avoid-if-possible (`PREFIX_lower_snake`),
  variables as `lower_snake_case`, and prohibits Hungarian notation such as
  `pHandle`/`u32Count`. The proposed `s`/`g` linkage prefixes therefore need an
  explicit decision and wording update rather than an undocumented conflict.
- Current practices:
  [standards/c/practices.md](../../standards/c/practices.md) requires an
  explicit owner and lifetime for mutable globals (CR-03) and says shared data
  uses real synchronization, not `volatile` (CR-08).
- D-006 layer-prefixed naming and type ownership in
  [Documents/07-decision-log.md](../../Documents/07-decision-log.md); D-033
  build policy (C11, hard-float FPU, CPACR, warnings-as-errors) is now merged.
- Current code survey (2026-12-20):
  - `Framework/Inc/app`, `Framework/Inc/mng`, `Framework/Src/app`,
    `Framework/Src/mng`, and `Framework/Src/common` currently contain only
    `.gitkeep` placeholders; `Framework/Src/dev` contains `dev_led.c` and
    `dev_button.c` with no file-scope variables (per-instance state lives in
    the caller-owned handle structs; all other state is automatic locals).
  - Existing file-scope names are inconsistent: Platform Driver uses
    `static uint32_t g_CriticalSectionNesting`/`g_HostPrimask` and static
    const tables with layer-style names; BSP uses
    `static const ... bsp_nucleo_f446re_clock_config`; Examples use
    `static ... g_...` for file-local ISR-shared flags plus handle globals;
    host tests use `static` test fixtures.
  - No external-linkage mutable global exists in Framework app/dev today.
- Debug observation facts recorded for the policy:
  - File-scope `static` variables have a stable symbol/address while debug
    info is present and are suitable for Live Expressions/Live Watch; the
    symbol's internal linkage does not prevent debugger observation.
  - Function-local `static` variables are private to one function and are
    less convenient for live watch; if live observation is required, prefer a
    file-scope `s...` variable or a debug snapshot/accessor.
  - Automatic locals such as integration-test `ctx` remain breakpoint/step
    observations; they are not promoted to globals just for debugging.
  - `volatile` is not a debugging or synchronization mechanism; use it only
    for hardware/async-data reasons under CR-08, and use real synchronization
    for ISR/task shared state.

### 3.1 Pre-edit baseline (BR-19, trunk `8cc909f`)

- Baseline inherited from the merged trunk `8cc909f` (tree identical to
  build-config branch tip `960aff0`; clean two-run builds recorded in the
  previous task close, evidence in commit `0ce01a7`):
  - Host: 8/8 PASS; `Tools/build`: 51 tests OK; `logic_sr`: 19 tests OK;
    style: 71 files 0 violations; docs after plan cleanup: 60 files/270 links,
    0 violations.
  - CubeIDE clean build x2: 0 errors/0 warnings; text 4280, data 0, bss 1568;
    `NUCLEO_F446RE_26121700_3A40.hex` (`3A40`) and
    `NUCLEO_F446RE_26121700_41BD.elf` (`41BD`); `CHECKSUM MATCH (content)`.
  - Keil clean rebuild x2: 0 errors/0 warnings; Code 4084, RO-data 508,
    RW-data 0, ZI-data 1032; `NUCLEO_F446RE_26121700_414E.hex` (`414E`) and
    `NUCLEO_F446RE_26121700_E334.axf` (`E334`); `CHECKSUM MATCH (content)`.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, survey, and research record | Branch/plan ready; current patterns and open decisions recorded | Done |
| P1 | Policy decision and standards update | Maintainer-approved rules in decision log and official standards/docs; docs checks pass | Done (audit PASS) |
| P2 | Apply policy and add verification | Approved code/docs/tests updated with no behavior change; checks pass and builds/checksums recorded if C changes | Done (audit PASS) |
| P3 | Review, audit, and closeout | Review/audit evidence complete; plan cleanup and authorized merge follow rules | In progress (audit PASS; cleanup/merge pending) |

### Phase P0 — Task setup and research

- **Objective:** establish the branch/plan and record the current standard,
  code patterns, debugger constraints, and decisions required before editing.
- **Entry criteria:** `fix/build-config-hardening` merged into `master` at
  `8cc909f`; working tree clean.
- **Work breakdown:**
  - [x] Create task branch `refactor/variable-scope-policy` from trunk.
  - [x] Read naming/practices standards, D-006, D-033, architecture/roadmap
    context, and Framework app/dev code.
  - [x] Survey existing file-scope static/global names and debugger
    observation constraints.
  - [x] Record open decisions and non-goals in this plan.
  - [x] Commit this plan before implementation changes.
- **Deliverables:** task branch, this plan, research record.
- **Evidence/verification:** standards and code references above; branch
  created from clean `master`; plan committed first.
- **Exit criteria:** scope, current state, and decisions required are recorded.
- **Status:** Done — initial survey recorded and P1 policy decisions incorporated.

### Phase P1 — Policy decision and standards update

- **Objective:** turn the proposal into precise, maintainer-approved rules and
  promote them to official standards and the decision log.
- **Entry criteria:** P0 exit criteria met.
- **Work breakdown:**
  - [x] Confirm with maintainer the exact prefix spelling and casing for
    file-scope static and external globals: `s`/`g` plus PascalCase
    (`sAppLedData`/`gAppLed`). Function-local `static` and automatic locals
    stay `lower_snake_case`.
  - [x] Decide rules for `static const`/external data objects, handle objects,
    and public variables; record the explicit exception permitting `s`/`g`
    linkage prefixes while keeping type/unit Hungarian prefixes forbidden.
  - [x] Define declaration/definition rules: definitions in `.c`, `extern`
    declarations in the appropriate header, single definition, visibility
    boundary, ownership/lifetime comment, and ISR/task synchronization
    expectations.
  - [x] Define debug observability rules: file-scope `s...` for live
    observation, function-local `static` only for private single-function
    state, automatic locals (`ctx`) at breakpoints, and `volatile` not for
    debugging or synchronization.
  - [x] Decide legacy `static ... g_...` names outside Framework app/dev:
    frozen until their module is refactored (D-006); no bulk rename and no
    automated naming lint in this task.
  - [x] Record the policy in `Documents/07-decision-log.md` (D-034) and update
    [standards/c/naming.md](../../standards/c/naming.md) and
    [standards/c/practices.md](../../standards/c/practices.md) with the
    snake_case/PascalCase decision rules and debug guidance.
- **Deliverables:** decision-log entry, updated standards/official guidance.
- **Evidence/verification:** policy checklist covers every variable class;
  `python Tools/check_docs.py` passes; no official-to-plan links; user
  approval recorded in plan/review notes.
- **Exit criteria:** maintainer-approved policy is complete and official docs
  match it.
- **Rollback:** revert the standards/decision-log commit; no runtime code is
  changed in this phase.
- **Status:** Done — audit PASS; D-034 and standards/practices updated; docs checks pass.

### Phase P2 — Apply policy and add verification

- **Objective:** apply the approved policy to the agreed code scope and add
  durable verification without changing runtime behavior.
- **Entry criteria:** P1 exit criteria met and migration scope explicitly
  approved.
- **Work breakdown:**
  - [x] Rename example files to lowercase snake_case (`<NN>_<name>.c`) and
    update all IDE/build/docs references in one mechanical commit (`c71dd0a`).
  - [x] Rename all project-owned file-scope static variables to `s` +
    `PascalCase` (including const data tables and test fixtures), updating
    references and comments (`1b079b7`).
  - [x] Review and rename variable/parameter/struct-field identifiers across
    Platform Drivers, HAL, BSP, Examples, and Tests to clear
    `lower_snake_case` names (remove legacy Hungarian/type prefixes); keep
    runtime behavior unchanged and preserve comments/Doxygen context
    (`e7c96fc`, `42fa246`). Examples: `gpio_port`, `pin_config`,
    `adc_handle`, `tx_buffer`, `event`, `enable`, `pll_source`.
  - [x] Clarify public helper/API abbreviations while preserving behavior:
    `PeripheralClockControl`/`PeripheralIsClockEnabled`/`PeripheralReset`/
    `PeripheralEnable`/`PeripheralControlMask`/`PeripheralDeInitAll`,
    `PeripheralClock_t`, `DMA_Config_t`, `scb_scr()`/`scb_cpacr()`,
    `bit_band_*`, and `isb`/`dsb`/`dmb` static helpers (`f884088`).
  - [x] Add or update host tests/fixtures for renamed fields; keep vendor
    runtime and register-map names untouched; record explicit exceptions
    (register-map fields in `stm32f446xx.h`, vendor runtime wrappers, exported
    `PREFIX_Peripheral_Ops` tables).
  - [x] Keep comments/Doxygen context and AGENTS layer rules intact; run
    `python Tools/run_host_tests.py`, `Tools/build` tests, `logic_sr` tests,
    style, docs, and whitespace checks.
  - [x] If any C code changes, run clean target builds in both maintained
    toolchains with `build_project.py --runs 2` and include D-015 checksum
    trailers in code/build commits: 0 errors/0 warnings, `CHECKSUM MATCH
    (content)`, CubeIDE `3A40`/`350A`, Keil `414E`/`F5E8` (binary HEX
    checksums unchanged at `3A40`/`414E`).
- **Deliverables:** applied code/docs/tests, verification output.
- **Evidence/verification:** host/tool/style/docs check output; target build
  logs and checksums if C changed; diff confirms behavior-preserving rename
  where applicable.
- **Exit criteria:** approved scope complies with policy; tests/builds pass;
  no unrelated churn or behavior change.
- **Rollback:** revert rename/docs commits; code behavior is unchanged so
  no board rollback is expected; if any behavior change appears, stop and
  revert.
- **Status:** Done — audit PASS; example files, statics, fields/parameters, helpers/APIs migrated; checks and clean two-run builds pass.

### Phase P3 — Review, audit, and closeout

- **Objective:** review the policy application, verify acceptance criteria, and
  close the task under the team loop.
- **Entry criteria:** P1–P2 complete.
- **Work breakdown:**
  - [x] Perform independent review or labeled solo self-review against layer,
    status, ownership, ISR/task, naming, and debug-guidance rules (separate
    review-agent pass + solo self-review; no blockers; findings below fixed
    in `8bd967b`, `4c3f27a`, and this plan update).
  - [x] Audit every acceptance criterion with concrete evidence; record review
    findings and dispositions in this plan.
  - [x] Commit implementation/docs with D-015 trailers if C/build config
    changed; keep plan update separate from cleanup.
  - [ ] After audit PASS and maintainer approval of merge/formal close, delete
    only this task's plan directory in a separate cleanup commit; leave the
    branch for the user.
  - [ ] Merge `--no-ff` only with explicit authorization; create tags only with
    explicit authorization.
- **Deliverables:** review/audit record, commits, cleanup and merge evidence.
- **Evidence/verification:** audit record in this plan; `git diff --check`;
  docs/test/build output; final plan cleanup diff.
- **Exit criteria:** review/audit PASS, approved merge/cleanup, branch
  untouched.
- **Status:** In progress — audit PASS; cleanup and authorized merge pending.

## 5. Stage gates

Every phase follows:

```text
Research -> Planning -> Implement -> Review -> Audit
```

Phase status is updated at phase boundaries only. No phase is marked `Done`
without audit evidence; P3 records the final audit result before plan cleanup.

## 6. Deliverables and acceptance criteria

Deliverables:

- Maintainer-approved variable scope/linkage/naming/debug policy.
- Decision-log entry (next ID) and updated official standards/guidance.
- Approved app/dev code updates or a documented no-migration result.
- Verification evidence and review/audit record.

Acceptance criteria:

1. The policy explicitly covers file-scope `static` (`s...`), external globals
   (`g...`), function-local `static`, automatic locals, and const/table cases,
   with casing and declaration/definition rules.
2. The policy resolves the existing no-Hungarian-notation and public-variable
   rules through an explicit decision-log entry rather than silent drift.
3. Ownership/lifetime, ISR/task synchronization, and debug-observability rules
   are consistent with CR-03, CR-08, and D-033.
4. Existing Framework app/dev code is either compliant or has a clearly
   recorded migration/no-change outcome; no runtime behavior changes.
5. Checks pass (`host`, `Tools/build`, `logic_sr`, style, docs, whitespace);
   if C changes, both target builds pass with checksum match and D-015
   trailers.
6. Review/audit PASS; plan cleanup and merge/tag rules follow team-loop and
   authorization rules; other tasks' plans and branches remain untouched.

What must not happen:

- Renaming variables solely for debugging in a way that introduces mutable
  globals without owner/lifetime or breaks encapsulation.
- Using `volatile` as synchronization or as a debugger workaround.
- Silently contradicting the existing naming standard; any `s`/`g` convention
  must be an approved documented decision.
- Mixing a mechanical rename with a behavior or architecture change.
- Bulk-renaming Platform/Examples/Tests outside the approved scope.
- Adding official-to-plan links or deleting another task's plan/branch.

## 7. Evidence plan

- Docs/policy: `python Tools/check_docs.py` -> 0 broken links and 0
  plan-policy violations; review official docs for consistency with
  `standards/c/naming.md`, `standards/c/practices.md`, and D-006/D-033.
- Code/test checks: `python Tools/run_host_tests.py`,
  `python -m unittest discover -s Tools/build -p 'test_*.py'`,
  `python Tools/logic_sr/test_logic_sr.py`,
  `python Tools/standards/check_c_style.py`, `git diff --check`.
- Target builds if C/build config changes:
  `python Tools/build/build_project.py --runs 2 --require-clean`, record
  `Output/checksum-compare.txt` and checksum trailers.
- Hardware: not required for a documentation/naming-only policy; if any
  approved change modifies compiled behavior (out of scope here), stop and
  re-scope with board verification.
- Closeout: D-015 trailers when required, plan cleanup commit before merge,
  authorized `--no-ff` merge and tags only on request.

## 8. Risks, rollback, and dependencies

Risks:

- The proposed `s`/`g` prefixes conflict with the current "no Hungarian
  notation" rule and variable `lower_snake_case` convention; an explicit
  decision and examples are needed to avoid arbitrary names.
- Over-broad renaming creates review noise and touch conflicts with future
  ESP32/app/dev work; keep migration scoped and mechanical.
- File-scope statics must not be used as an excuse for unowned mutable state;
  CR-03/CR-08 still apply.
- Debugger live observation depends on debug info, optimization (`-Og`/`-O1`),
  and RAM residency; naming alone does not guarantee a watch expression works.
- Renaming could accidentally affect `static` symbols visible to tests or
  debug scripts; verify references and symbols.

Rollback:

- Revert policy/docs commits if maintainer rejects the convention.
- Revert mechanical rename commits independently; no runtime behavior changes
  are intended, so no hardware rollback is expected. If any behavior change is
  detected, stop and revert immediately.

Dependencies:

- Merged trunk `8cc909f` (D-033 build policy and FPU/CPACR support).
- Maintainer decisions in P1 (prefix spelling/casing/scope, legacy migration,
  lint enforcement).
- Related decisions: D-006 (layer prefixes), D-033 (build policy); existing
  standards CR-03/CR-08.
- Future Framework app/dev modules (including ESP32-S3 work) must follow the
  approved policy after it lands.

Decisions required before implementation:

- Exact prefix/casing convention for `s`/`g` and whether function-local
  `static` uses a prefix.
- Treatment of `static const`/`extern const` lookup tables and handle objects.
- Whether existing `static ... g_...` names in Platform/Examples/Tests are
  migrated now or deferred.
- Whether to add an automated naming check in `Tools/standards/`.

## 9. Plan maintenance and lifecycle

- This plan is created before work starts and is the first commit of
  `refactor/variable-scope-policy`; do not implement code or standards changes
  before this plan is committed.
- Update phase statuses only at boundaries; keep scope, risks, tests, and
  acceptance criteria explicit.
- Promote durable decisions to official docs or the decision log before plan
  cleanup; official files must not link to this plan.
- After audit PASS and maintainer approval of merge/formal close, delete only
  this plan directory in a separate cleanup commit on the task branch; never
  delete another task's plan or any branch.
- Leave branch deletion to the user; create merge/tag only with explicit
  authorization.

## 10. Audit record

- Date: 2026-12-20
- Auditor: solo self-review (developer) plus separate review-agent pass;
  human independent review not performed
- Review type: independent review-agent pass (separate context) + solo
  self-review; no blocker findings. Review findings resolved: (1) naming.md
  contradiction about repo-wide migration aligned with D-034; (2) remaining
  PascalCase static helpers in examples renamed to `lower_snake_case`
  (`8bd967b`); (3) mechanical-rename prose corruption (`is_read`, article
  grammar), D-029 stale `EnorDi` reference, and `PeripheralClock_t` macro
  usage snippet fixed (`4c3f27a`); (4) BR-19 baseline evidence recorded in
  section 3.1; (5) build-info dirty warning resolved by the final clean
  two-run build after commit/cleanup with a clean worktree.
- Decisions: D-006 and D-033 are inputs; D-034 records the variable scope,
  linkage, naming, file-name, and debug-observability policy.
- Policy decisions evidence: D-034 (repo-wide migration, `s`/`g` PascalCase,
  lower_snake fields/locals/function-local statics, file-name convention,
  explicit exceptions for register-map fields, vendor runtime, and exported
  ops tables); `standards/c/naming.md` and `standards/c/practices.md` updated
  and aligned.
- Standards/official docs evidence: `python Tools/check_docs.py` -> 62 files,
  282 links, 0 broken, 0 plan-policy violations; no official-to-plan links;
  D-029 parameter wording and example/documentation references updated.
- Code/migration evidence: nine example files renamed to `<NN>_<name>.c`;
  file-scope statics renamed to `s` + PascalCase across 22 files; variable,
  parameter, and struct-field names migrated across 42 files (zero remaining
  non-compliant variable candidates in the repository scanner); helper/public
  API names clarified (`PeripheralClockControl`, `PeripheralClock_t`,
  `DMA_Config_t`, `scb_scr`, `bit_band_*`, `isb`/`dsb`/`dmb`); example static
  helpers renamed to lower_snake_case; vendor Startup/Linker/Runtime files
  untouched; project-owned register-map field names in `stm32f446xx.h` kept
  as explicit exception.
- Host/tool/style/docs checks: 8/8 host tests; 51 Tools/build tests; 19
  logic_sr tests; 71 C files 0 style violations; 62 docs/282 links 0 broken;
  `git diff --check` clean; all examples and integration tests compile
  cleanly with final GCC and ARMClang flags.
- Target build/hardware evidence: clean two-run builds pass with 0 errors/0
  warnings and `CHECKSUM MATCH (content)` in both toolchains; CubeIDE
  `3A40`/`350A`, Keil `414E`/`F5E8`; binary HEX checksums remain `3A40` and
  `414E`, proving behavior-preserving changes; hardware verification from
  the merged build-config baseline remains valid and no new board run is
  required.
- Commit/tag state: policy and migration commits created (`c71dd0a`,
  `1b079b7`, `e7c96fc`, `42fa246`, `f884088`, `8bd967b`, `4c3f27a`); plan
  cleanup and merge pending; no tags created (tag creation requires explicit
  authorization).
- Result: **PASS** — technical work, review, and audit complete; cleanup and
  merge authorized by maintainer.
