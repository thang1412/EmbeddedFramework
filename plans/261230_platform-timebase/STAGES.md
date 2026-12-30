# Stage Gates — M5-A Platform Timebase Foundation

This task follows [../../rules/team-loop.md](../../rules/team-loop.md) and
[../../rules/build-rules.md](../../rules/build-rules.md).

Branch: `feature/platform-timebase`. Plan cleanup is a separate commit before
merge; branch deletion is left to the user.

| Stage | Required output | Evidence |
| ----- | --------------- | -------- |
| Task start | Plan committed first; branch created from master | This plan commit on `feature/platform-timebase` |
| Research | Rules, architecture, drivers, clock/SysTick ownership, reference research, and baseline recorded | PLAN.md section 3 and P0 |
| Planning | Roadmap/architecture alignment and timebase contract/timer decisions approved | Official docs/decision log and P0 approval note |
| Implement | Timebase contract, fake, host tests, STM32F446RE backend, target verification | Diff, host test/build output, target observation log |
| Review | Findings resolved/deferred; independent or labeled solo self-review recorded | Review record in PLAN.md |
| Audit | Acceptance criteria verified with evidence | Audit record in PLAN.md |
| Plan cleanup | Only this plan deleted before merge | Separate cleanup commit on task branch |
| Merge | `--no-ff` after verification; branch left intact; tags/pushes only if authorized | Merge commit |
