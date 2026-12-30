# Stage Gates — CI SHA-256 Checkout Fix

This task follows [../../rules/team-loop.md](../../rules/team-loop.md) and
[../../rules/build-rules.md](../../rules/build-rules.md).

Branch: `fix/ci-sha256-checkout`. Plan cleanup is a separate commit before
merge; branch deletion is left to the user.

| Stage | Required output | Evidence |
| ----- | --------------- | -------- |
| Task start | Plan committed first; branch created from master | Plan commit |
| Research | Failed run/logs inspected; failure reproduced locally; fix simulated | PLAN.md P0 |
| Implement | Workflow pre-step, docs/AGENTS guidance, D-036 | Diff and local checks |
| Review | Findings resolved/deferred | Review record in PLAN.md |
| Audit | Acceptance criteria verified with evidence | Audit record in PLAN.md |
| Cleanup | Only this plan deleted before merge | Separate cleanup commit |
| Merge / remote | Local `--no-ff` merge; remote workflow run verified after authorized push | Merge commit and Actions result |
