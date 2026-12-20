# Stage Gates — Advanced C Format and API Documentation Checker

This task follows [../../rules/team-loop.md](../../rules/team-loop.md) and
[../../rules/build-rules.md](../../rules/build-rules.md).

Branch: `feat/format-checker`. Plan cleanup is a separate commit before merge;
branch deletion is left to the user.

| Stage | Required output | Evidence |
| ----- | --------------- | -------- |
| Task start | Plan committed first; branch created from master | Plan commit |
| Research | Rules, checker design, false-positive constraints recorded | PLAN.md section 3 |
| Implement | CST-11..CST-15, tests, docs, any required style fixes | Diff and test output |
| Review | Findings resolved/deferred; vendor untouched | Review record |
| Audit | Acceptance criteria verified with evidence | Audit record |
| Plan cleanup | Only this plan deleted before merge | Cleanup commit |
| Merge | `--no-ff` after verification | Merge commit |
