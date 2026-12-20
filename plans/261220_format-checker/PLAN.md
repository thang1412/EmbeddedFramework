# Advanced C Format and API Documentation Checker Task Plan

- **Plan ID:** `261220_format-checker`
- **Task:** Extend `Tools/standards/check_c_style.py` with automated CST-11..CST-15 checks for the remaining formatting and public API documentation rules in the C standard.
- **Status:** Active — P1 implemented; review/audit PASS; cleanup/merge pending
- **Owner:** maintainer
- **Task branch:** `feat/format-checker` (from `master` `b407827`)
- **Stable trunk:** `master`
- **Started:** 2026-12-20
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

Make the remaining C formatting and API documentation rules executable and
repeatable instead of manual-review-only:

- Add checker rules CST-11..CST-15 to `Tools/standards/check_c_style.py` and
  self-tests with positive/negative fixtures.
- Bring any real repository violation into compliance or explicitly record
  debt in this plan; the maintained repository must pass all checks.
- Update `standards/c/checks.md` and `Tools/standards/README.md`.
- Keep vendor files untouched; verify all existing tests/builds and merge after
  review/audit.

## 2. Scope and non-goals

In scope:

- CST-11: Allman brace placement for functions/structs/enums/control
  statements; braces required for every control statement.
- CST-12: one declaration/statement per line (excluding `for` headers), pointer
  star binds to the name, spaces around binary operators, no space after cast.
- CST-13: `#include` group order (matching header, C standard, Framework
  public, platform/private, vendor/CMSIS) with group separation.
- CST-14: Doxygen public API block completeness in headers (preceding doc
  block has `@brief`, every parameter named by `@param`, and `@return` for
  non-void functions).
- CST-15: no file-scope `static` variables in headers outside `static inline`
  functions; no blank line directly after `{` or before `}`.
- Fix existing project-owned code/doc violations uncovered by the new rules.
- Tests and documentation for all new rules.

Out of scope:

- Naming rules already covered by `check_c_naming.py` (NAM-01..NAM-05).
- Auto-fix support for new rules unless a rule is already mechanical and safe;
  checker diagnostics are the primary deliverable.
- Semantic API behavior changes, architecture changes, vendor file edits.
- Full C grammar; use conservative token/line-based checks with tests and
  documented limits to avoid false positives.

## 3. Inputs and prerequisites

- Standard rules: [standards/c/formatting.md](../../standards/c/formatting.md),
  [standards/doxygen-comments.md](../../standards/doxygen-comments.md), and
  [standards/c/checks.md](../../standards/c/checks.md).
- Existing token/comment scanner and checker: `Tools/standards/check_c_style.py`
  (CST-01..CST-10) and `Tools/standards/fmt_c_style.py`.
- Repository baseline on `master` `b407827`: host 8/8, Tools/build 51,
  logic_sr 19, Tools/standards 60, style 71/0, naming 71/0, docs pass; clean
  two-run builds `3A40`/`350A` CubeIDE and `414E`/`F5E8` Keil.
- Vendor scope from [Platform/THIRD_PARTY.md](../../Platform/THIRD_PARTY.md).

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Research existing rules, checker structure, and violation baseline | Rule mapping and design recorded | Done |
| P1 | Implement CST-11..CST-15, tests, docs, and any required code fixes | New checks/tests pass; repository passes all checks | Done (audit PASS) |
| P2 | Verify, review, audit, cleanup, and authorized merge | All checks/builds pass; audit PASS; plan removed before merge | In progress (audit PASS; cleanup/merge pending) |

### Phase P0 — Research and design

- **Objective:** map manual standard rules to safe automated checks.
- **Entry criteria:** master baseline clean; existing naming checker merged.
- **Work breakdown:**
  - [x] Review formatting.md/doxygen-comments.md/check_c_style.py and existing
    test patterns.
  - [x] Survey repository style to avoid false positives and identify reusable
    tokenizer/comment output (`_scan_c`).
  - [x] Define CST-11..CST-15 and conservative exceptions.
  - [x] Commit this plan before implementation.
- **Deliverables:** plan/STAGES and plans index entry.
- **Evidence/verification:** standards and existing checker inspection.
- **Exit criteria:** rule set, tests, and verification criteria recorded.
- **Status:** Done — research recorded; implementation follows.

### Phase P1 — Implement checks, tests, docs, fixes

- **Objective:** add automated checks and ensure repository compliance.
- **Entry criteria:** P0 complete.
- **Work breakdown:**
  - [x] Add CST-11 brace style/required braces check to `check_c_style.py`.
  - [x] Add CST-12 declaration/statement/pointer/operator/cast spacing check.
  - [x] Add CST-13 include group order check.
  - [x] Add CST-14 public API Doxygen block check.
  - [x] Add CST-15 header static-variable/blank-line brace padding check.
  - [x] Add positive/negative fixtures to `test_check_c_style.py` for each new
    rule and edge cases.
  - [x] Fix real project-owned violations if found; do not touch vendor files.
  - [x] Update `standards/c/checks.md`, `Tools/standards/README.md`, and
    `check_c_style.py` RULES/help text.
- **Deliverables:** extended checker, tests, docs, compliance fixes if needed.
- **Evidence/verification:** `python -m unittest discover -s Tools/standards -p
  "test_*.py"` -> 83 tests OK; `python Tools/standards/check_c_style.py
  --list-rules` lists CST-01..CST-15; `python
  Tools/standards/check_c_style.py` -> 71 files, 0 violations;
  `python Tools/standards/check_c_naming.py` -> 71 files, 0 violations.
  Compliance edits cover BSP/Platform headers and sources, examples, integration
  tests, and host tests; vendor paths untouched; behavior-preserving HEX
  checksums unchanged (CubeIDE 3A40, Keil 414E).
- **Exit criteria:** all rules tested; maintained repo passes with 0
  violations; no vendor files changed.
- **Rollback:** revert checker/test/doc/format-fix commits; no runtime changes.
- **Status:** Done — audit PASS; compliance fixes and review findings verified.

### Phase P2 — Verify, review, audit, cleanup, merge

- **Objective:** verify, review, audit, close and merge.
- **Entry criteria:** P1 complete.
- **Work breakdown:**
  - [x] Run full verification suite and final clean two-run builds.
  - [x] Solo self-review or independent review; fix findings.
  - [x] Record audit PASS in this plan.
  - [ ] Cleanup plan in a separate commit; reset plans index.
  - [ ] Merge `--no-ff` into `master` after verification; branch left intact;
    tags only with explicit authorization.
- **Deliverables:** verification/audit/cleanup/merge evidence.
- **Evidence/verification:** command output, clean build checksums, `git diff
  --check`; see the audit record below.
- **Exit criteria:** audit PASS, plan removed before merge, branch untouched,
  vendor files untouched.
- **Status:** In progress — audit PASS; cleanup and authorized merge pending.

## 5. Stage gates

Research -> Planning -> Implement -> Review -> Audit. No phase Done without
evidence; cleanup only after audit PASS and merge approval after verification.

## 6. Deliverables and acceptance criteria

1. CST-11..CST-15 implemented in `check_c_style.py` with clear diagnostics,
   `--list-rules` entries, and tests.
2. Existing repository passes all style/naming/tool/host/doc checks; any real
   formatting/doc fix is behavior-preserving and documented.
3. Vendor files untouched; no false-positive suppression without explicit
   documented exception.
4. Review/audit PASS; plan cleanup commit separate; merge `--no-ff` after
   verification; no tags without explicit authorization.

What must not happen:

- Editing vendor files or runtime/vendor paths.
- Adding overly broad regex suppressions that hide real violations.
- Changing runtime behavior or API semantics for formatting.
- Merging the plan into master or deleting another task's plan/branch.

## 7. Evidence plan

- Standards tests: `python -m unittest discover -s Tools/standards -p "test_*.py"`.
- Checker: `python Tools/standards/check_c_style.py --list-rules` and default
  scan -> 0 violations; `check_c_naming.py` -> 0 violations.
- Full suite: `python Tools/run_host_tests.py`,
  `python -m unittest discover -s Tools/build -p 'test_*.py'`,
  `python Tools/logic_sr/test_logic_sr.py`, `python Tools/check_docs.py`,
  `git diff --check`.
- Target builds if C/build files change: `python
  Tools/build/build_project.py --runs 2 --require-clean`, `CHECKSUM MATCH
  (content)`; record in merge commit.
- Closeout: plan cleanup commit, merge `--no-ff`, branch left intact.

## 8. Risks, rollback, and dependencies

- Risk: regex heuristics for brace/operator/include/doc checks may false
  positive; use tokenizer/comment-aware scanning, conservative exceptions,
  fixtures, and run against the entire repository; document limits.
- Risk: existing docs may have gaps exposed by CST-14; fix docs only, do not
  weaken rule silently.
- Rollback: revert checker/test/docs/fix commits; no runtime behavior change.
- Dependencies: `master` `b407827`, D-034 naming checker, existing style
  checker/test suite.

## 9. Plan maintenance and lifecycle

Created before implementation; update statuses at boundaries; promote durable
facts to official docs; delete only this plan in a separate cleanup commit
before merge; leave branch intact; tags only explicitly authorized.

## 10. Audit record

- Date: 2026-12-20
- Auditor: solo self-review by author plus separate review-agent pass (not an
  independent human review)
- Review type: separate review-agent pass against rules/standards and diff;
  findings resolved before audit. Findings fixed with regression tests:
  CST-15 static-variable detection bypassed by parenthesized initializers,
  function-pointer objects, and tab-separated declarations; CST-11 missed
  controls sharing a line with a closing `}` and emitted a duplicate
  do-while-tail error; CST-14 misclassified `_Static_assert`, macro
  invocations, leading attributes, preprocessor-guarded prototypes, and
  `_Noreturn void`; CST-12 pointer/operator heuristics had lowercase-typedef,
  `(A*B)`, and post-type qualifier gaps, and cast checks falsely flagged
  spaced compound literals while missing multi-word/qualified and repeated
  cast forms; CST-13 missed `<tgmath.h>`; CST-14 rule wording was aligned in
  docs. Re-verified after fixes: all findings closed.
- Rule/test evidence: `check_c_style.py` implements CST-11 Allman/mandatory
  braces (including trailing controls and do-while tails), CST-12 one
  statement/declaration per line, pointer star binding, cast/operator spacing
  (unary/binary and compound-literal/sizeof contexts), CST-13 include group
  order/separation with all C11 standard headers including `<tgmath.h>`, CST-14
  Doxygen header/API completeness (`@brief`, every parameter and no unknown
  `@param`, `@return` for non-void, leading attributes/`_Static_assert`/macros/
  preprocessor-separated blocks handled), and CST-15 header static variables
  (structural variable/function distinction) plus brace padding; self-tests
  83 tests OK; actual workspace scan 71 files, 0 violations; naming scan 71
  files, 0 violations.
- Repository verification evidence: actual workspace `Tools/run_host_tests.py`
  8/8 PASS; `Tools/logic_sr/test_logic_sr.py` 19 tests OK;
  `Tools/check_docs.py` 62 Markdown files/283 links, 0 broken/0 plan-policy
  violations; `git diff --check` clean; `Tools/build` suite 51 tests OK and
  clean two-run `build_project.py --require-clean` in an isolated clean copy
  of the branch tree (pre-existing uncommitted user
  `Projects/NUCLEO_F446RE/Keil/NUCLEO_F446RE.uvprojx` kept untouched): CubeIDE
  0 errors/0 warnings, run 2 `CHECKSUM MATCH (content)` (3A40.hex/84BE.elf);
  Keil 0 errors/0 warnings, run 2 `CHECKSUM MATCH (content)`
  (414E.hex/D7B4.axf). HEX checksums match the pre-change baseline
  (CubeIDE 3A40, Keil 414E), confirming behavior preservation. In the actual
  working tree the same builds pass 0 errors/0 warnings and run 2 matches
  (CubeIDE 3A40.hex/9110.elf; Keil current user configuration 7302.hex/1C67.axf
  builds test_baseline and is not the canonical branch artifact). The
  pre-existing dirty Keil project file also makes the actual working-tree
  `Tools/build` run fail one fixture assertion on renamed example entries;
  the isolated clean copy with HEAD wrappers passes all 51 tests.
- Commit/tag state: plan `95acc29`; tool/tests/docs `2b7a4e8`; compliance fixes
  `463aaac`; cleanup and merge pending; no tags created.
- Result: **PASS** — checker, tests, docs, and behavior-preserving compliance
  fixes verified; cleanup and authorized merge follow.
