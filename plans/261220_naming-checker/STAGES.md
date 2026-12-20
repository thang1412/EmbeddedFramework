# Stage Gates — C Naming Checker

This task follows [../../rules/team-loop.md](../../rules/team-loop.md) and
[../../rules/build-rules.md](../../rules/build-rules.md).

Branch: `refactor/variable-scope-policy` (maintainer-directed continuation).
Plan cleanup is a separate commit before merge; branch deletion is left to the
user.

| Stage | Required output | Evidence |
| ----- | --------------- | -------- |
| Task start | Plan committed first on existing branch | Plan commit |
| Research | Existing checker gaps, D-034 rules, vendor scope recorded | PLAN.md section 3 |
| Implement | `check_c_naming.py`, tests, docs | Tool diff and test output |
| Review | Findings resolved/deferred; vendor untouched | Review record |
| Audit | Acceptance criteria verified with evidence | Audit record |
| Plan cleanup | Only this plan deleted before merge | Cleanup commit |
| Merge | `--no-ff` after verification and maintainer authorization | Merge commit |
