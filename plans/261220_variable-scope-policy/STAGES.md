# Stage Gates — Variable Scope and Naming Policy

This task follows [../../rules/team-loop.md](../../rules/team-loop.md) and
[../../rules/build-rules.md](../../rules/build-rules.md).

## 1. Lifecycle

```text
Task start -> Research -> Planning -> Implement -> Review -> Audit
                                         -> Plan cleanup -> Merge (no-ff)
```

Branch: `refactor/variable-scope-policy`. Plan cleanup is a separate commit
before merge; branch deletion is left to the user.

## 2. Stage requirements

| Stage       | Required output | Evidence |
| ----------- | --------------- | -------- |
| Task start  | Plan committed first; branch created from trunk | Plan commit |
| Research    | Current standards, decisions, code patterns, debugger constraints, and proposed `s`/`g` convention recorded | Research section in PLAN.md |
| Planning    | Phases, policy options, risks, rollback, acceptance criteria defined | This plan |
| Implement   | Approved policy documented; approved code/docs/tests updated without behavior change | Standards/decision docs, diffs, checks |
| Review      | Findings resolved or deferred; layer/ownership/debug rules checked | Review evidence in PLAN.md |
| Audit       | Acceptance criteria verified with evidence | Audit record |
| Plan cleanup | Only this plan deleted on task branch before merge | Cleanup commit |
| Merge       | `--no-ff` merge after maintainer authorization | Merge commit and authorized tags |

## 3. Audit criteria

1. Policy defines file-scope `static` (`s...`), external globals (`g...`),
   function-local `static`, automatic locals, and const/table cases, including
   casing and declaration/definition rules.
2. The no-Hungarian-notation and public-variable rules are reconciled through
   an explicit decision-log entry.
3. Ownership/lifetime, ISR/task synchronization, and debug-observability rules
   align with CR-03, CR-08, and D-033.
4. Approved Framework app/dev scope is compliant or has a recorded
   migration/no-change outcome, with no runtime behavior change.
5. Host/tool/style/docs/whitespace checks pass; target builds/checksum
   evidence and D-015 trailers exist if any C/build configuration changes.
6. Plan cleanup, merge, and tags follow authorization and team-loop rules;
   other plans and branches are untouched.
