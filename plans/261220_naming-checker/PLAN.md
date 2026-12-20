# C Naming Checker Task Plan

- **Plan ID:** `261220_naming-checker`
- **Task:** Add an automated checker for the repository C naming policy (D-034/naming.md) on the existing `refactor/variable-scope-policy` branch, with tests and verification before merge.
- **Status:** Active — P1 implemented; review/audit PASS; cleanup/merge pending
- **Owner:** maintainer
- **Task branch:** `refactor/variable-scope-policy` (maintainer-directed continuation on the same branch)
- **Stable trunk:** `master` (pre-merge baseline `8cc909f`)
- **Started:** 2026-12-20
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

Provide a repeatable tool that catches naming regressions against
`standards/c/naming.md` and D-034 without touching vendor-provided files:

- `Tools/standards/check_c_naming.py` checks project-owned `.c`/`.h` files with
  clear `path:line: NAM-xx message` diagnostics, `--list-rules`, and exit code 1
  on violations.
- The tool enforces file names, file-scope `s`/`g` storage-prefix rules,
  lower_snake_case variables/parameters/fields, static-function style, and
  documented naming exceptions.
- Self-tests cover every rule with positive and negative fixtures; the existing
  repository passes with 0 violations; existing style/tool checks still pass.
- No vendor-provided Startup, Linker, Runtime, or CMSIS files are modified.

## 2. Scope and non-goals

In scope:

- New `Tools/standards/check_c_naming.py`.
- New `Tools/standards/test_check_c_naming.py`.
- Documentation updates in `Tools/standards/README.md` and
  `standards/c/checks.md` (and any naming-standard clarification needed).
- Running the new checker, its tests, and the existing verification suite.

Out of scope:

- Auto-fixing names or changing existing C code unless a real violation of
  D-034 is found.
- Adding semantic API/Doxygen completeness checks or brace/operator format
  rules in this task (deferred).
- Editing vendor files listed in `Platform/THIRD_PARTY.md`.

## 3. Inputs and prerequisites

- D-034 and [standards/c/naming.md](../../standards/c/naming.md) define the
  naming policy and exceptions.
- Existing [Tools/standards/check_c_style.py](../../Tools/standards/check_c_style.py)
  provides token/comment scanning and default owned-scope discovery to reuse or
  mirror.
- Vendor paths are those recorded in `Platform/THIRD_PARTY.md`; the current
  checker excludes `Platform/CMSIS/**` and `Platform/Common/Runtime/GCC/Newlib/**`.
- Tooling baseline on `master` `8cc909f` / branch tip: host 8/8, Tools/build 51,
  logic_sr 19, style 71/0, final artifacts unchanged (`3A40`/`350A` CubeIDE,
  `414E`/`F5E8` Keil).

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Research current checker, naming rules, and tool design | Gaps, rule mapping, exclusions recorded | Done |
| P1 | Implement naming checker, tests, and docs | Tool and self-tests pass; repo scan is clean | Done (audit PASS) |
| P2 | Verify, review, audit, cleanup, and authorized merge | All checks pass; audit PASS; plan removed before merge | In progress (audit PASS; cleanup/merge pending) |

### Phase P0 — Task setup and research

- **Objective:** scope the naming checker against existing tools and D-034.
- **Entry criteria:** naming migration merged/ready on branch; maintainer
  requested tool on same branch.
- **Work breakdown:**
  - [x] Review `check_c_style.py`, `fmt_c_style.py`, `checks.md`, and
    `naming.md`.
  - [x] Identify gaps: naming rules are not automated; vendor scope maps to
    `Platform/THIRD_PARTY.md`.
  - [x] Define rule set and exceptions for the new checker.
  - [x] Commit this plan before implementation.
- **Deliverables:** this plan and STAGES.md, plans index entry.
- **Evidence/verification:** existing tool inspection; naming standard.
- **Exit criteria:** rules, scope, and verification criteria recorded.
- **Status:** Done — research recorded; implementation follows.

### Phase P1 — Implement naming checker, tests, and docs

- **Objective:** add `check_c_naming.py`, self-tests, and documentation.
- **Entry criteria:** P0 exit criteria met.
- **Work breakdown:**
  - [x] Implement `NAM-01` file names (snake_case; examples `<NN>_<name>.c`;
    vendor excluded).
  - [x] Implement `NAM-02` file-scope `static` -> `s` + PascalCase and external
    globals -> `g` + PascalCase (exported `*_Ops` exception).
  - [x] Implement `NAM-03` variable/parameter/struct-field/function-local
    snake_case and reject CamelCase/Hungarian identifiers.
  - [x] Implement `NAM-04` static/static-inline function lower_snake_case and
    public API/type/macro shape checks with explicit ISR/handler/ABI
    exceptions.
  - [x] Respect vendor paths from `Platform/THIRD_PARTY.md` (Startup, Linker,
    Runtime, CMSIS) and the project-owned register-map field exception in
    `stm32f446xx.h`; never modify vendor files.
  - [x] Add `test_check_c_naming.py` fixtures for each rule, exclusions,
    `--list-rules`, exit codes, and path errors.
  - [x] Update `Tools/standards/README.md` and `standards/c/checks.md`.
- **Deliverables:** checker, tests, docs.
- **Evidence/verification:** `python -m unittest discover -s Tools/standards
  -p "test_*.py"`; `python Tools/standards/check_c_naming.py`; style/doc checks.
- **Exit criteria:** tool and tests pass; actual repository scan reports zero
  violations.
- **Rollback:** revert the tool/test/doc commit; no runtime files touched.
- **Status:** Done — audit PASS; tool/tests/docs implemented; repo scan clean.

### Phase P2 — Verify, review, audit, cleanup, and merge

- **Objective:** prove the tool is safe/useful and close the task cleanly.
- **Entry criteria:** P1 exit criteria met.
- **Work breakdown:**
  - [x] Run full relevant verification (host tests, Tools/build, logic_sr,
    style, naming checker, tools tests, docs, whitespace, clean target builds
    if needed).
  - [x] Perform separate review-agent/solo self-review; fix findings.
  - [x] Update the plan audit record with evidence and result.
  - [ ] Delete only this task's plan directory in a separate cleanup commit;
    reset plans index.
  - [ ] Merge `--no-ff` into `master` only after verification passes; leave the
    branch to the user; create tags only with explicit authorization.
- **Deliverables:** verification log, audit record, cleanup and merge commits.
- **Evidence/verification:** commands output; final clean build/checksum
  evidence; `git diff --check`.
- **Exit criteria:** review/audit PASS, plan removed before merge, branch
  untouched, vendor files untouched.
- **Status:** In progress — audit PASS; cleanup and authorized merge pending.

## 5. Stage gates

Every phase follows: Research -> Planning -> Implement -> Review -> Audit.
No phase is marked Done without evidence; cleanup happens only after audit PASS
and maintainer merge approval (given after verification).

## 6. Deliverables and acceptance criteria

1. `check_c_naming.py` detects violations for NAM-01..NAM-04 with clear
   diagnostics and nonzero exit; `--list-rules` lists rules.
2. Default scope excludes vendor files from `Platform/THIRD_PARTY.md` and
   respects documented naming exceptions.
3. Self-tests cover each rule and exclusions; actual repo scan has 0
   violations.
4. Existing checks/tests still pass; no runtime/vendor files changed unless a
   genuine naming violation is found and approved.
5. Plan audit PASS; cleanup in separate commit; merge `--no-ff` after
   verification; no tags without explicit authorization.

What must not happen:

- Editing vendor files or adding exceptions silently.
- False-positive-heavy heuristics that block valid standard code.
- Mixing naming-fix code changes with tool implementation without evidence.
- Merging the plan into `master` or deleting another task's plan/branch.

## 7. Evidence plan

- Naming checker tests: `python -m unittest discover -s Tools/standards -p "test_*.py"`.
- Actual scan: `python Tools/standards/check_c_naming.py` -> 0 violations.
- Existing checks: `python Tools/run_host_tests.py`,
  `python -m unittest discover -s Tools/build -p 'test_*.py'`,
  `python Tools/logic_sr/test_logic_sr.py`,
  `python Tools/standards/check_c_style.py`, `python Tools/check_docs.py`,
  `git diff --check`.
- Target builds if C/build files change: `python Tools/build/build_project.py
  --runs 2 --require-clean`, `CHECKSUM MATCH (content)`.
- Closeout: plan cleanup commit, merge `--no-ff`, branch left intact.

## 8. Risks, rollback, and dependencies

- Risk: C parser heuristics can produce false positives; use conservative
  token/declaration handling and tests on the actual repository; document
  limits.
- Risk: vendor scope mismatch; derive/verify against `Platform/THIRD_PARTY.md`
  and exclude only vendor paths.
- Rollback: revert tool/test/docs commits; no production behavior changes.
- Dependencies: branch `refactor/variable-scope-policy` at `9a74151` and
  D-034; tooling baseline; user merge authorization after verification.

## 9. Plan maintenance and lifecycle

Created before implementation on the existing branch as directed; update
status at phase boundaries; promote durable decisions to official docs; delete
only this plan in a separate cleanup commit before merge; leave branch intact;
tags only with explicit authorization.

## 10. Audit record

- Date: 2026-12-20
- Auditor: solo self-review (developer); separate human/independent review not
  performed
- Review type: solo self-review against repository tooling, vendor scope, and
  naming policy; no findings remaining. Initial false-positive cases in the
  top-level declaration parser (multi-line prototypes, same-line array
  initializers, ops-table collection) were corrected before commit.
- Policy/tool evidence: `Tools/standards/check_c_naming.py` implements
  NAM-01 file names, NAM-02 file-scope `s`/`g` prefixes, NAM-03 external
  globals plus exported `*_Ops` exception, NAM-04 lower_snake_case variable/
  parameter/field/function-local naming (no Hungarian), and NAM-05 static/
  static-inline function naming with public layer-prefixed inline API
  exception; `--list-rules`, path errors, vendor-path exclusion, and
  `stm32f446xx.h` register-map exception verified.
- Test/verification evidence: `Tools/standards` self-tests 60 tests OK;
  `check_c_naming.py` scans 71 project-owned files with 0 violations;
  `check_c_style.py` 71 files 0 violations; host tests 8/8; Tools/build 51
  tests OK; logic_sr 19 tests OK; docs 62 files/281 links 0 broken; `git diff
  --check` clean; vendor-path diff empty; `standards/c/naming.md`,
  `standards/c/checks.md`, and `Tools/standards/README.md` updated. Final
  clean two-run target build and merge evidence to be recorded in merge
  commit after cleanup.
- Commit/tag state: plan `8209b4a`; tool/test/docs `b2f0d35`; cleanup and
  merge pending; no tags created.
- Result: **PASS** — tool is implemented, tested, and verified; cleanup and
  authorized merge follow.
