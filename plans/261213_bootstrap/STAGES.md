# Stage Gates — M0 Bootstrap Task

This task uses the team loop in
[../../rules/team-loop.md](../../rules/team-loop.md). The M0 task plan holds
the evidence; the stable milestone roadmap is
[../../Documents/08-roadmap.md](../../Documents/08-roadmap.md).

## 1. Task lifecycle

```text
Task start -> Research -> Planning -> Implement -> Review -> Audit
                    ^                      |
                    +---- re-plan ---------+
Audit -> Formal close (maintainer) -> Plan cleanup
```

M0 has a documented no-branch exception and runs on the temporary trunk
`Initial`. It has no task branch to merge. M0 is closed by maintainer sign-off,
not by a branch merge. M1 onward creates a task branch and its own task plan at
task start.

## 2. Stage requirements

| Stage        | Required output                                                | Evidence                                                        |
| ------------ | -------------------------------------------------------------- | --------------------------------------------------------------- |
| Task start   | Detailed M0 plan committed first; trunk state recorded          | Plan commit; branch/trunk note                                  |
| Research     | Requirements, architecture constraints, tool availability       | Review notes, repository inspection                             |
| Planning     | Scope, deliverables, acceptance criteria, evidence plan         | Updated task plan                                               |
| Implement    | Structure, docs, rules, standards, build scaffolding            | File tree, checks, diffs                                        |
| Review       | Findings against rules/standards; solo review explicitly marked | Review evidence in the task plan                                 |
| Audit        | Acceptance criteria verified, evidence and commit state checked | Audit record                                                    |
| Formal close | Maintainer sign-off, audit PASS, durable outcomes preserved     | Maintainer sign-off; formal close reference                     |
| Plan cleanup | Delete only the completed task plan; branch untouched           | Cleanup record                                                  |

## 3. Review rules

- Prefer an independent reviewer.
- If no second person is available, a solo maintainer may perform a **separate
  self-review pass** using this checklist and record the evidence.
- A solo self-review satisfies the gate but must not be labeled "independent
  review".
- No reviewer or process requirement may force a false claim of independent
  review.

## 4. M0 audit criteria

1. Repository structure and target layout are documented.
2. Architecture, rules, and standards are internally consistent.
3. Stable roadmap and transient task plans are separated.
4. Relative links, code fences, and whitespace checks pass.
5. `python Tools/check_docs.py` reports 0 broken links and 0 plan-policy
   violations.
6. No official file links to or hardcodes a specific plan path, and no official
   file records execution status, active branch, or trunk state.
7. The roadmap remains valid without any task plan present.
8. No build output, binary, secret, or IDE-local file is introduced.
9. The branch/trunk decision is recorded in this task plan.
10. Commit evidence is recorded if commits are authorized; otherwise the clean
    diff and pending-commit state are recorded.
11. The audit record contains a PENDING, PASS, or RETURN decision.

M0 can pass audit without a commit. Commit and tag creation remain subject to
explicit maintainer authorization.

## 5. Fast path

Not applicable. M0 establishes the repository baseline and is not a trivial
documentation change.

## 6. Audit record template

```text
## Audit record
- Date:
- Auditor:
- Review type: independent / solo self-review
- Acceptance criteria: pass / fail (list exceptions)
- Link/format evidence:
- Build/test evidence:
- Branch/trunk decision:
- Commit state: authorized and recorded / pending authorization
- Documentation updated:
- Open debt:
- Result: PENDING / PASS / RETURN TO REVIEW / RETURN TO IMPLEMENTATION
- Formal close reference:
- Plan cleanup reference:
- Branch disposition: left to the user
```

Result meanings:

- `PENDING`: no final maintainer decision yet; the task stays open.
- `PASS`: the maintainer accepted the audit; formal close may proceed.
- `RETURN TO REVIEW` / `RETURN TO IMPLEMENTATION`: the task returns to the
  named stage and must be re-audited.
