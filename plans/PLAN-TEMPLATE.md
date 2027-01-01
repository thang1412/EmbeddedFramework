# <Task> Task Plan — Template

- **Plan ID:** `<YYMMDD>_<task-name>`
- **Task:** one sentence
- **Status:** Planned / Active / Review / Audit / Closed
- **Owner:** maintainer
- **Task branch:** `<branch>` or `documented no-branch exception`
- **Stable trunk:** `master`
- **Started:** YYYY-MM-DD
- **Stable roadmap:** `../Documents/08-roadmap.md` (adjust depth when copied)
- **Stage gates:** `STAGES.md`
- **Team loop:** `../rules/team-loop.md` (adjust depth when copied)

## 1. Goal and success definition

What outcome does this task deliver? State the success condition in observable
terms. A plan that cannot say what "done" looks like is not ready.

## 2. Scope and non-goals

- In scope:
- Out of scope:
- Explicitly deferred:

## 3. Inputs and prerequisites

- Code, hardware, documents, or artifacts required.
- Required decisions from the roadmap.
- Toolchain, board, or environment prerequisites.
- Known constraints.

## 4. Phase plan

A task plan is divided into phases. Each phase has an objective, work
breakdown, deliverables, evidence, and an exit criterion. A phase is not a
roadmap milestone; milestones live in the stable roadmap.

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0    | Task setup and research | Plan and inputs ready | Planned |
| P1    | Implementation phase 1 | Deliverable/evidence complete | Planned |
| P2    | Implementation phase 2 | Deliverable/evidence complete | Planned |
| P3    | Review and audit preparation | Audit evidence complete | Planned |

### Phase P0 — Task setup and research

- **Objective:**
- **Entry criteria:**
- **Work breakdown:**
  - [ ] Create branch and task plan; commit the plan first.
  - [ ] Read rules, standards, architecture, roadmap, and related code.
  - [ ] Record constraints, unknowns, and inputs.
- **Deliverables:**
- **Evidence/verification:**
- **Exit criteria:**
- **Status:**

### Phase P1 — <name>

Repeat the same structure for every phase. Keep phases small enough to audit.

## 5. Stage gates

Every phase passes:

```text
Task start -> Research -> Planning -> Implement -> Review -> Audit
           -> Plan cleanup -> Pre-merge verification (local + remote)
           -> Merge or formal close
```

For a no-branch task, use the documented formal-close path. Record the evidence
for each stage in the phase section. The task cannot be marked complete before
audit. Before merging, local verification and remote GitHub Actions CI on the
exact task-branch HEAD to be merged (including the plan-cleanup commit) must
pass; never merge into `master` first and run remote CI only afterward. A
local-only/offline exception requires an explicit maintainer waiver recorded in
this plan.

## 6. Deliverables and acceptance criteria

- Deliverables:
- Acceptance criteria:
- What must not happen (regression/scope guard):

## 7. Evidence plan

- Build/test commands and expected results.
- Hardware verification and measurement method.
- Documentation/link checks.
- Artifacts to retain or delete.

## 8. Risks, rollback, and dependencies

- Risks:
- Rollback:
- Dependencies:
- Decisions required before implementation:

## 9. Plan maintenance and lifecycle

- The task plan is created before work starts and is the first commit of the
  task branch.
- The plan starts with audit `PENDING`; it is updated at phase boundaries.
- The final accepted state records audit `PASS` and evidence.
- After merge or formal close, delete only this task's plan; never another
  task's plan. Branch deletion is the user's decision.
- Promote durable outcomes to official docs or the decision log before cleanup.
