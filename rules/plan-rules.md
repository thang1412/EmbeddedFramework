# Plan File Rules

Plans are living, dated execution documents. Official documentation is the
stable source of truth. Keeping the two directions separate prevents stale
links and mismatch when a plan is renamed, archived, or replaced.

**Official files** for this rule:

- `README.md`
- `AGENTS.md`
- everything under `Documents/`
- everything under `rules/`
- everything under `standards/`

**Plan files** are everything under `plans/`.

## RP-01 — Official files must not reference specific plan files

Official files MUST NOT link to, name, or hardcode a specific plan directory or
file under `plans/`.

They MAY:

- Refer to `plans/` as a directory.
- Refer generically to "the active plan".
- Describe the plan convention at a high level.

Bad: an official document linking directly to a phase document under `plans/`.

Good:

```markdown
Checksum and bootloader requirements are defined in rules/build-rules.md.
Implementation timing is tracked in the active plan under plans/.
```

## RP-02 — Stable requirements live in official files

Architecture, rules, standards, and stable requirements belong in official
files. Plans may reference them; official files MUST NOT depend on a plan to be
correct or complete.

If a plan produces a durable decision, record it in
[../Documents/Architecture/05-architectural-decisions.md](../Documents/Architecture/05-architectural-decisions.md)
or the
relevant official document. Do not leave the only statement of a requirement
inside a plan and link to it from official documentation.

## RP-03 — Dependencies point from plans to official docs

Allowed:

```text
plans/**  --->  Documents/**, rules/**, standards/**
plans/**  --->  plans/** (its own plan documents)
```

Forbidden:

```text
official file  --->  specific plan file
```

Official documentation must remain valid if a plan is completed, renamed,
archived, or deleted.

## RP-04 — Discovery is plan-owned

The plan area documents its own structure, active plan, and phase details.
Official files may say that plans exist under `plans/`; they must not duplicate
the plan index or freeze a plan path. How to find the active plan is documented
inside the plan area.

## RP-05 — A plan outcome must be promoted

When a plan item changes an interface, rule, build requirement, or architecture
decision, promote the result:

1. Update the official document or decision log.
2. Make the plan reference that official statement.
3. Do not make official docs reference the plan as the only source.

## RP-06 — Link checks

The repository checker is `Tools/check_docs.py`; CI MUST run it. It flags links
from official files into a specific path under `plans/`, and hardcoded dated plan
paths. A plan-to-plan or plan-to-official link is valid. An official-to-plan
link is a violation, even if the target exists at review time.

## RP-07 — Task plans are temporary

- A task creates its branch (or records a documented no-branch exception) and
  its own task plan under `plans/` before work starts.
- The plan is the first commit of the task branch. Implementation commits follow
  it. The plan is scoped to that task; do not edit, move, or delete another
  task's plan.
- After audit PASS and before merging the task branch into the trunk (or upon
  maintainer-approved formal close when no merge is used), delete only the plan
  directory created for that task in a separate cleanup commit on the task
  branch. The plan must not enter the trunk. If commits are not authorized,
  record the pending cleanup commit.
- Never delete the branch. Branch deletion is the user's decision.
- If a task is abandoned or closed without a merge or formal close, ask the user
  before deleting its plan.

## RP-08 — Promote durable outcomes before deletion

Before deleting a task plan, move every durable decision, requirement, and
interface outcome into the official documents or
[../Documents/Architecture/05-architectural-decisions.md](../Documents/Architecture/05-architectural-decisions.md).
Plan
deletion must not remove the only record of a requirement.

## RP-09 — Long-term roadmaps live in official docs

Milestone sequences, dependencies, and long-term exit criteria belong in
[../Documents/08-roadmap.md](../Documents/08-roadmap.md), not in `plans/`.

- A task plan is scoped to one task and is deleted in a cleanup commit on the task branch before merge or at formal close.
- A roadmap is retained and must remain valid without any task plan.
- Task plans may reference the roadmap; the roadmap must not reference a
  specific task plan file.

## RP-10 — Official docs define rules, not live execution status

Official files MUST NOT record the current task, audit/gate status, active
branch, trunk state, or next action. Those belong to the active task plan under
`plans/`.

Official files MAY define stable dependencies and gates ("M1 depends on the M0
audit", "bootloader artifacts must be verified"). They MUST NOT say "M0 audit is
pending" or name the current branch.

This keeps README, AGENTS.md, rules, standards, and architecture docs valid
without edits every time a task advances.

## RP-11 — Task plans are detailed and phase-based

A task plan MUST use the plan template under `plans/` and contain:

1. Goal and observable success definition.
2. Scope, non-goals, inputs, and prerequisites.
3. A phase table with objective, exit gate, and status for every phase.
4. Per-phase work breakdown, deliverables, evidence, exit criteria, and
   rollback.
5. Stage gates for research, planning, implementation, review, and audit.
6. Acceptance criteria, evidence plan, risks, dependencies, and decisions.
7. Plan lifecycle and cleanup rules.

A flat checklist or a multi-month roadmap is not a valid task plan. The plan
must be detailed enough that another engineer can execute and audit each phase
without reconstructing the intent from chat.

## Enforcement

- Code/document review checks this rule.
- A planned CI check distinguishes official files from plan files and rejects
  official-to-plan links.
- Temporary exceptions require a decision-log entry and an end milestone.

## Related

- [team-loop.md](team-loop.md) — stage workflow.
- [README.md](README.md) — rules index.
- [../plans/](../plans/) — living plans.
