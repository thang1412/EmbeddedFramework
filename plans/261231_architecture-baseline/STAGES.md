# Stage Gates — M4-D Production Architecture Baseline

This task follows [../../rules/team-loop.md](../../rules/team-loop.md) and
[../../rules/plan-rules.md](../../rules/plan-rules.md).

Branch: `docs/architecture-baseline` (from `feature/platform-timebase`
`d40e7b2`; prerequisite merge/rebase required). Plan cleanup is a separate
commit before merge; branch deletion is left to the user.

| Stage | Required output | Evidence |
| ----- | --------------- | -------- |
| Task start | Plan committed first; branch created; prerequisite recorded | This plan commit on `docs/architecture-baseline` |
| Research | Rules, 5 principles, 12 ADR proposal, review C1–C5 findings, docs migration inventory | PLAN.md section 3 and P0 |
| Planning | OS Interface seam/prefix/Manager path decisions and migration/rule/test maps approved | P0 approval note + decision log |
| Implement | Five Architecture docs, migrated links/docs, rules/standards updates | Diff, `check_docs.py`, `git diff --check` |
| Review | Independent senior architecture review; findings resolved/deferred | Review record in PLAN.md |
| Audit | Acceptance criteria verified with evidence | Audit record in PLAN.md |
| Plan cleanup | Only this plan deleted before merge | Separate cleanup commit on task branch |
| Merge | `--no-ff` after maintainer approval; branch left intact; tags/push only if authorized | Merge commit |
