# Plans

Living execution plans for EmbeddedFramework. A plan describes **when** and
**in what order** work happens. Architecture and rules remain normative; a plan
cannot override them.

Official files must not link to or name specific files in this directory; see
[../rules/plan-rules.md](../rules/plan-rules.md). Plans may freely link to
official docs and to each other.

## Layout convention

```text
plans/
├── PLAN-TEMPLATE.md       # Required plan structure
└── <YYMMDD>_<short-name>/
    ├── PLAN.md            # Detailed phase plan, status, evidence, audit
    ├── STAGES.md          # Stage-gate evidence for this plan (optional)
    └── phases/            # Optional separate phase files
        ├── 00-<name>.md
        ├── 01-<name>.md
        └── ...
```

- `<YYMMDD>` is the plan start date. Example: `261213` = 2026-12-13.
- `<short-name>` is lowercase kebab-case: `bootstrap`, `driver-intake`,
  `gpio-slice`.
- A task plan MUST be detailed enough to execute phase by phase: goal,
  non-goals, inputs, phases with entry/exit criteria, work breakdown,
  deliverables, evidence, risks, rollback, stage gates, and audit record.
- Phases may be inline in `PLAN.md` or split into `phases/`; either way, every
  phase links to its evidence.
- `PLAN.md` is the first commit of the task branch. Implementation commits
  follow it.
- Task plans are temporary. Delete only the plan directory created for that
  task in a separate cleanup commit on the task branch before merge (or at
  formal close). The plan must not enter the trunk. Never delete another
  task's plan.
- Branch deletion is the user's decision; automation must not delete branches.
- Before deleting a plan, promote durable decisions and requirements to the
  official docs or decision log. Git history and official docs are the durable
  record, not completed plans.
- A new task starts a new dated directory. Do not turn one plan into an
  unfocused backlog.

## Required plan content

Use [PLAN-TEMPLATE.md](PLAN-TEMPLATE.md). A plan is not ready to start until it
contains:

1. Goal and observable success definition.
2. Scope, non-goals, inputs, and prerequisites.
3. A phase table with objective, exit gate, and status for every phase.
4. Per-phase work breakdown, deliverables, evidence, exit criteria, and
   rollback.
5. Stage gates for research, planning, implementation, review, and audit.
6. Acceptance criteria and an evidence plan.
7. Risks, dependencies, decisions, and plan lifecycle/cleanup rules.

A plan with only a flat checklist or only a roadmap is not a task plan.

## Task plan lifecycle

1. **Task start:** create the task branch (or documented no-branch exception)
   and a detailed task plan under `plans/`. Record the goal, scope, phases,
   owner, and acceptance criteria. Commit the plan first.
2. **Research/planning/implementation:** fill in the plan, evidence, and audit
   record. Update phase status only at phase boundaries. Do not edit another
   task's plan.
3. **Audit:** verify acceptance criteria and evidence.
4. **Cleanup before merge/formal close:** after audit PASS and maintainer
   approval of the merge (or formal close without a merge), delete only this
   task's plan directory in a separate cleanup commit on the task branch; the
   plan must not enter the trunk. If commits are not authorized, record the
   pending cleanup commit.
5. **Merge or formal close:** the user/maintainer decides when and how the task
   is merged or closed.
6. **Branch:** leave it in place. The user decides whether to delete it.

If a task is abandoned without a merge, ask the user before deleting its plan.

## Active plans

| Plan                                                           | Status                                              | Scope                                                        |
| -------------------------------------------------------------- | --------------------------------------------------- | ------------------------------------------------------------ |
| [261230_ci-sha256-checkout](261230_ci-sha256-checkout/PLAN.md)  | Active — audit PASS; cleanup/merge pending; remote re-run pending push | Fix GitHub Actions checkout for SHA-256 repo and document CI requirement |

Milestone definitions live in the stable
[Documents/08-roadmap.md](../Documents/08-roadmap.md), not in this directory.

Do not create placeholder plans for future tasks.

## How a plan is used

1. Read `PLAN.md` for task scope, status, and acceptance criteria.
2. Read any task/phase document in the plan for detailed work breakdown.
3. Follow the team loop in [../rules/team-loop.md](../rules/team-loop.md):
   research → planning → implement → review → audit.
4. Update checkboxes and evidence in the task plan as work progresses.
5. Update the plan status only when the stage gate changes.
6. Record architecture decisions in
   [../Documents/07-decision-log.md](../Documents/07-decision-log.md), not in
   the plan.
7. Before merge (or at formal close), delete this task's plan only in a
   separate cleanup commit on the task branch; never another task's plan.

## Status and gate rules

- A phase cannot be marked `Done` until its audit gate passes.
- A phase in `Review` or `Audit` has its implementation checkbox list complete.
- A blocked phase records the blocker, owner, and needed decision in the phase
  file.
- Plan retention on the task branch before merge/formal close requires an
  explicit user decision; the default is deletion before merge, and the plan
  must not enter the trunk.
- The current milestone is visible in the active plan and in the root
  [README.md](../README.md) roadmap.
