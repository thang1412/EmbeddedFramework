# Stage Gates — M4-A Host CMake Build and CTest

This task follows [../../rules/team-loop.md](../../rules/team-loop.md) and
[../../rules/build-rules.md](../../rules/build-rules.md).

Branch: `feature/cmake-host-build`. Plan cleanup is a separate commit before
merge; branch deletion is left to the user.

| Stage | Required output | Evidence |
| ----- | --------------- | -------- |
| Task start | Plan committed first; branch created from master | Plan commit on `feature/cmake-host-build` |
| Research | Rules, CMake conventions, warning/preset probes, test inventory, toolchain prerequisites, and baseline recorded | PLAN.md sections 3-4 and P0 |
| Implement | CMake targets, presets, warning helper, CTest tests, wrapper, docs, approved CI workflow | Diff, command output, compile-command isolation checks |
| Review | Findings resolved/deferred; review-agent or solo self-review recorded | Review record in PLAN.md |
| Audit | Acceptance criteria verified with evidence | Audit record in PLAN.md |
| Plan cleanup | Only this plan deleted before merge | Separate cleanup commit |
| Merge | `--no-ff` after verification; branch left intact; tags only if authorized | Merge commit |
