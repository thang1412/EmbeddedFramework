# Advanced C Format and API Documentation Checker Task Plan

- **Plan ID:** `261220_format-checker`
- **Task:** Extend `Tools/standards/check_c_style.py` with automated CST-11..CST-15 checks for the remaining formatting and public API documentation rules in the C standard.
- **Status:** Active — P0 research complete; P1 implementation pending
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
| P1 | Implement CST-11..CST-15, tests, docs, and any required code fixes | New checks/tests pass; repository passes all checks | Planned |
| P2 | Verify, review, audit, cleanup, and authorized merge | All checks/builds pass; audit PASS; plan removed before merge | Planned |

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
  - [ ] Add CST-11 brace style/required braces check to `check_c_style.py`.
  - [ ] Add CST-12 declaration/statement/pointer/operator/cast spacing check.
  - [ ] Add CST-13 include group order check.
  - [ ] Add CST-14 public API Doxygen block check.
  - [ ] Add CST-15 header static-variable/blank-line brace padding check.
  - [ ] Add positive/negative fixtures to `test_check_c_style.py` for each new
    rule and edge cases.
  - [ ] Fix real project-owned violations if found; do not touch vendor files.
  - [ ] Update `standards/c/checks.md`, `Tools/standards/README.md`, and
    `check_c_style.py` RULES/help text.
- **Deliverables:** extended checker, tests, docs, compliance fixes if needed.
- **Evidence/verification:** `python -m unittest discover -s Tools/standards -p
  "test_*.py"`; `python Tools/standards/check_c_style.py --list-rules`;
  `python Tools/standards/check_c_style.py`; existing checks/tests.
- **Exit criteria:** all rules tested; maintained repo passes with 0
  violations; no vendor files changed.
- **Rollback:** revert checker/test/doc/format-fix commits; no runtime changes.
- **Status:** Planned.

### Phase P2 — Verify, review, audit, cleanup, merge

- **Objective:** verify, review, audit, close and merge.
- **Entry criteria:** P1 complete.
- **Work breakdown:**
  - [ ] Run full verification suite and final clean two-run builds.
  - [ ] Solo self-review or independent review; fix findings.
  - [ ] Record audit PASS in this plan.
  - [ ] Cleanup plan in a separate commit; reset plans index.
  - [ ] Merge `--no-ff` into `master` after verification; branch left intact;
    tags only with explicit authorization.
- **Deliverables:** verification/audit/cleanup/merge evidence.
- **Evidence/verification:** command output, clean build checksums, `git diff
  --check`.
- **Exit criteria:** audit PASS, plan removed before merge, branch untouched,
  vendor files untouched.
- **Status:** Planned.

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
- Auditor: pending
- Review type: pending
- Rule/test evidence: pending
- Repository verification evidence: pending
- Commit/tag state: plan commit follows; implementation/cleanup/merge pending
- Result: **PENDING**
