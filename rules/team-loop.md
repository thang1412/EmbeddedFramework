# Team Loop Rules

Mandatory workflow for every non-trivial task: **task start → research →
planning → implement → review → audit → plan cleanup → pre-merge verification →
merge**. The loop exists so that a task is understood, planned, verified, and
traceable — not merely "code that compiles". Only the task owner's plan is
deleted in a separate cleanup commit on the task branch before merge (or at
formal close); the plan must not enter the trunk, and the branch is left to the
user.

A plan may add phase-specific gates in its own documents. Those gates may be
stricter, never looser than these rules; they must not be the only place a
stable requirement is defined (see [plan-rules.md](plan-rules.md)).

## 1. Stage definitions

### TL-01 — Research

**Goal:** understand the problem and the system before changing it.

Required:

- Read the relevant rules, standards, architecture docs, and the active phase
  plan.
- Locate the affected code and call sites.
- For hardware work, read the reference manual, datasheet, and errata sections
  that govern the behavior.
- Identify affected layers, interfaces, tests, and documentation.
- List unknowns and resolve them or record them as explicit spikes.

Forbidden:

- Production code edits during research.
- Guessing register behavior, timing, or ownership without a source.

Output: a research note (in the phase file, PR description, or task note) with
file/line references and hardware/document references.

Exit: the problem and constraints are understood well enough to plan.

### TL-02 — Planning

**Goal:** define what will change and how success is proven before writing code.

Required:

- Scope and non-goals.
- Files/modules affected and layer boundaries.
- Interface changes and ownership/lifetime.
- Error, ISR, and concurrency behavior.
- Test plan (host and target).
- Risks, rollback, and acceptance criteria.
- Plan for build/documentation updates.

For architecture-, HAL-, bootloader-, or CI-level changes, the plan requires a
review/approval before implementation. Non-trivial work does not start from an
unwritten plan.

Output: updated phase file (or task note) with actionable tasks and acceptance
criteria.

Exit: plan approved; dependencies and open decisions are identified.

### TL-03 — Implement

**Goal:** execute the plan in small, reviewable, verifiable changes.

Required:

- Follow the approved plan; stop and re-plan if scope changes.
- Keep moves, refactors, behavior changes, tests, and docs in separate logical
  changes.
- Add or update tests with the behavior change.
- Keep the build green in every maintained environment.
- Update plan checkboxes and evidence as work progresses.
- Create commits, tags, and pushes only when the maintainer authorizes them. If
  authorization is absent, record the planned commit grouping and pending state
  instead of performing Git history operations.
- Do not silently fix unrelated problems; record them as separate tasks.

Forbidden:

- Mixing a mechanical move with a behavior change.
- Disabling tests or warnings to make a build pass.
- Adding features not covered by the plan without re-planning.

Output: code, tests, build files, and documentation in reviewable changes.

Exit: implementation tasks complete; local build/tests pass; evidence recorded.

### TL-04 — Review

**Goal:** find defects and rule violations before they become history.

Required:

- Review the diff, not just the summary.
- Check layer dependencies and forbidden includes.
- Check interface contracts, status propagation, ISR/task context, and
  ownership.
- Check tests actually exercise the change and fail before a fix.
- Check build files in every maintained environment.
- Check docs and decision log updates.
- Record each finding as resolved or explicitly deferred with an owner and
  milestone.

Review ownership:

- Prefer an independent reviewer.
- If no second person is available, the author performs a **separate
  self-review pass** against the same checklist and records the evidence.
- That pass satisfies the review gate but must be labeled `solo self-review`,
  never `independent review`.
- A review performed by the author is not an independent review, regardless of
  timing or tooling.

This applies equally to architecture, HAL, bootloader, security, and CI
changes: prefer independence, allow a labeled solo pass, and never claim a
separation that did not happen.

Output: review checklist and finding resolution.

Exit: no unresolved blocking findings; deferrals are recorded.

### TL-05 — Audit

**Goal:** verify the task against its acceptance criteria and evidence, then
close it.

Required:

- Verify every acceptance criterion with a concrete artifact or observation.
- Trace plan task → commit → test/evidence.
- Confirm no unowned TODO, debug code, stale doc, or unexplained exception.
- Confirm hardware evidence where the task affects target behavior.
- Confirm checksum/manifest/merge evidence where the task affects firmware
  artifacts or bootloader output.
- Update plan status and audit record.
- Return to review or implementation on failure.

Only the audit closes the technical work. "It works on my machine" is not audit
evidence.

Output: audit record with PENDING, PASS, or RETURN decision.

Exit: PASS → technical work complete; proceed to merge/formal close and plan
cleanup. FAIL → recorded return path and owner.

## 1a. Task lifecycle

The five stages run inside a task. Two lifecycle actions surround them.

### TL-06 — Task start

Before starting work:

- Create or confirm the task branch, or record a documented no-branch exception.
- Create a detailed task plan under `plans/` using the plan template in that
  directory: goal, non-goals, scope, inputs, phases with entry/exit criteria,
  work breakdown, deliverables, evidence plan, risks, rollback, and stage gates.
- Commit the plan first. Implementation commits follow it.
- The plan belongs to this task. Do not edit, move, or delete another task's
  plan.
- Research and planning fill in the plan; they do not replace it.

### TL-07 — Pre-merge / formal close cleanup

After audit PASS and before merging the task branch into the trunk (or after a
maintainer-approved formal close when no merge is used):

- Confirm audit PASS and the maintainer's merge or formal-close approval;
  preserve the evidence.
- Delete only the plan directory created for this task in a separate cleanup
  commit on the task branch; the plan must not enter the trunk. If commits are
  not authorized, record the pending cleanup commit and leave the plan in the
  working tree until cleanup can be committed.
- Never delete another task's plan.
- Do not delete the branch. Branch deletion is the user's decision.
- If the task is abandoned, ask the user; do not silently delete the plan.

A task is not fully closed until its plan is removed, unless the user explicitly
says to keep it.

### TL-08 — Pre-merge verification gate

After plan cleanup and before merging the task branch into `master` (or at
formal close when no merge is used), the exact task-branch HEAD commit to be
merged MUST pass local verification and, when remote CI is configured and
pushing the task branch is authorized, remote GitHub Actions verification
(BR-20).

Required:

- Run the required local verification on the exact task-branch HEAD: static
  and Python checks, host CMake/CTest, maintained target builds with the
  two-run checksum gate, and hardware verification when target behavior
  changed. Record the real command output and checksums.
- When remote CI is configured and branch push is authorized, push the task
  branch and wait until every required workflow job on that exact HEAD commit
  completes with success. Record the run ID/URL and job results. A green run on
  an earlier commit does not cover a later cleanup or review-fix commit.
- Only after both pass merge `--no-ff` into `master` and push; never merge into
  `master` first and use the master push as the first remote CI run.
- On failure, return to implementation or plan cleanup on the task branch,
  fix, repeat local verification, push, and wait for remote success again.
- If remote CI is unavailable or branch push is not authorized, record the
  remote status as not run/blocked in the plan and obtain explicit maintainer
  waiver before merging; never claim remote CI passed without an actual
  successful workflow run.

Forbidden:

- Merging a task branch into `master` while remote CI on the exact branch HEAD
  is pending, failed, running on an older commit, or not run without a recorded
  maintainer waiver.
- Bypassing, disabling, or weakening checks to get green.

## 2. Stage-gate summary

| Gate       | Cannot pass unless                                              |
| ---------- | --------------------------------------------------------------- |
| Task start | Branch/exception and detailed phase plan exist; plan committed first |
| Research   | Sources read; affected system identified; unknowns recorded      |
| Planning   | Scope, tests, risks, acceptance criteria approved                |
| Implement  | Code/tests/docs complete; local build green                     |
| Review     | Findings resolved or deferred; independent or labeled solo review|
| Audit      | Acceptance criteria verified with evidence; plan/docs updated    |
| Pre-merge / formal close | Only this task's plan is deleted before merge or at formal close; branch is left to the user |
| Pre-merge verification | Local verification passes and remote CI on the exact task-branch HEAD (including cleanup commit) succeeds before merge; master is not the first remote run |

## 3. Roles

| Role              | Responsibility                                                   |
| ----------------- | ---------------------------------------------------------------- |
| Author            | Research, plan, implement, test, maintain evidence               |
| Reviewer          | Correctness/rule review; independent when available, otherwise a labeled solo pass by the author |
| Auditor           | Final acceptance and traceability check                          |
| User / maintainer | Merge decision, branch deletion, plan-retention exceptions       |

One person may hold more than one role, but a self-review must be recorded as
`solo self-review`, not as independent review. For architecture, HAL interface,
bootloader, security, or CI changes, prefer an independent reviewer; when none
is available, the separate solo pass above is permitted and must be recorded
with its checklist evidence.

## 4. Evidence and records

Keep evidence close to the work; do not create a parallel bureaucracy:

- Phase file: task checkboxes, decisions, verification notes, audit record.
- Commit message: what changed, why, hardware/test evidence for platform code.
- PR/review note: findings and resolution.
- CI artifacts: build logs, test reports, checksum manifests, firmware images.
- Merge and cleanup evidence: merge commit/PR and the plan-deletion cleanup
  commit.

Every claim of "tested" or "verified" links to a log, commit, screenshot, scope
capture, or observation note. If evidence cannot be produced, the item is not
audited.

## 5. Fast path

A trivial documentation, comment, or formatting change may use:

```text
Task start (brief plan) → Research (brief) → Implement → Self-review → Audit
```

Conditions:

- No production behavior, interface, build configuration, hardware access,
  bootloader, or CI behavior changes.
- The fast path is stated in the task/PR.
- Task start and pre-merge cleanup still apply; the task plan may be brief.
- Local verification and remote CI on the exact task-branch HEAD (TL-08/BR-20)
  still apply before merge, unless the maintainer-waived local-only exception
  is recorded.
- Architecture, HAL, bootloader, and CI changes are never fast-path.

## 6. Exceptions

An exception to a stage gate requires:

1. A recorded reason and compensating evidence.
2. An owner and an end milestone.
3. Approval by the maintainer for architecture/HAL/bootloader/CI changes.

An exception is not a silent skip. If the loop is repeatedly bypassed because
it is heavy, fix the loop or the tooling — do not normalize the bypass.

## 7. Relationship to other rules

- [coding-rules.md](coding-rules.md), [architecture-rules.md](architecture-rules.md),
  and [build-rules.md](build-rules.md) define implementation constraints.
- [../Documents/06-development-workflow.md](../Documents/06-development-workflow.md)
  describes module migration in practice.
- [../standards/git-workflow.md](../standards/git-workflow.md) defines branches,
  commits, and review mechanics.
