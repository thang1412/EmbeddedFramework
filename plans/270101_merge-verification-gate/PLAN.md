# Merge Verification Gate Rule Task Plan

- **Plan ID:** `270101_merge-verification-gate`
- **Task:** Make the pre-merge local + remote verification requirement explicit and mandatory in the repository rules, standards, and agent instructions so every agent runs both locally and in GitHub Actions on the task branch before merging into `master`.
- **Status:** Active — P0/P1 complete; P2 review/audit PASS; cleanup + remote branch CI + merge pending
- **Owner:** maintainer
- **Task branch:** `docs/merge-verification-gate` (from `master` `c45a57f`)
- **Stable trunk:** `master` (`c45a57f`, synced with `origin/master`)
- **Started:** 2027-01-01
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

On 2027-01-01 the maintainer identified a process gap: M5-A was merged and
pushed to `master` before a remote GitHub Actions run had verified the task
branch. The only related sentence was a short line in
`standards/git-workflow.md` ("CI must be green before merge..."), while
`AGENTS.md`/CI guidance allowed remote status to be recorded as pending/not run
in local-only mode without an explicit merge gate or waiver. That ambiguity let
an agent treat remote verification as post-merge confirmation.

Success means:

- A mandatory pre-merge verification rule exists in `rules/` (`BR-20` plus a
  `team-loop` gate), clearly requiring local verification **and** remote
  GitHub Actions success on the **exact task-branch HEAD commit to be merged**
  (including the plan-cleanup commit).
- Standards and agent instructions (`standards/git-workflow.md`, `AGENTS.md`,
  `Documents/04-build-system.md`, `Documents/06-development-workflow.md`,
  `rules/README.md`, `plans/PLAN-TEMPLATE.md`) state the same gate without
  contradiction, including that a `master` push is not the first remote CI run
  and that a local-only/offline exception requires an explicit maintainer
  waiver recorded in the task plan.
- All affected links are valid; the change itself follows the rule: local
  checks pass, remote CI on this task branch's final HEAD (after plan cleanup)
  succeeds **before** merge, then the docs merge into `master` and push master
  with the remote result recorded.

## 2. Scope and non-goals

In scope:

- Add `BR-20 — Local and remote verification before merge` to
  `rules/build-rules.md`.
- Add the pre-merge verification stage/gate (`TL-08`) and update the stage
  summary/fast-path notes in `rules/team-loop.md`.
- Replace the vague CI-before-merge sentence with an explicit pre-merge
  verification gate in `standards/git-workflow.md`; update its PR checklist.
- Update `AGENTS.md` workflow, CI section, and Definition of Done checklist.
- Align `Documents/04-build-system.md`, `Documents/06-development-workflow.md`,
  `rules/README.md`, and `plans/PLAN-TEMPLATE.md`.
- Follow this rule for this task: local verification, push task branch, wait
  for remote CI on the final task-branch HEAD after plan cleanup, then merge
  and push master.

Out of scope / non-goals:

- Changing workflow triggers, jobs, checkout pin, commands, or any CI trust
  boundary.
- Changing firmware/code/build configuration or checksums.
- Creating/pushing tags (remains maintainer-authorized separately).
- Revising past commits or M5-A history; the rule applies from its merge
  forward to all agents and tasks.

## 3. Inputs and prerequisites

- Clean `master` and `origin/master` at `c45a57f`; no active plan.
- Existing governing text reviewed:
  - `rules/team-loop.md` TL-03/TL-05/TL-07, stage summary, fast path.
  - `rules/build-rules.md` BR-13/BR-18/BR-19 and missing explicit pre-merge
    local+remote gate.
  - `standards/git-workflow.md` section 5 weak sentence: "CI must be green
    before merge. If CI does not exist yet, the local build and hardware
    verification replace it..." with no exact-HEAD task-branch requirement.
  - `AGENTS.md` section 6 workflow, section 8 CI expectations, section 12 DoD.
  - `Documents/04-build-system.md` section 11.1; `Documents/06-development-workflow.md`
    section 2 and review checklist.
  - `plans/PLAN-TEMPLATE.md` stage gates.
- Existing host CI workflow `.github/workflows/host-tests.yml` runs
  `static-checks` and `host-tests` on push/pull_request using pinned
  `actions/checkout@v7.0.1` and SHA-256 pre-step; branch pushes are authorized
  for verification by the maintainer's instruction.
- Maintainer instruction: run local and remote tests on the task branch before
  merge; never merge into `master` and run remote CI afterward; encode this in
  rules for consistency across all agents.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Research, rule gap analysis, and plan | Branch/plan committed; current wording and gap recorded | Done |
| P1 | Rules and instructions update | All identified rule/standard/agent/template docs updated consistently; local checks pass | Done |
| P2 | Review, audit, and local verification | Solo self-review and audit PASS; local checks recorded | Done |
| P3 | Plan cleanup, remote branch CI, merge, and push | Final task-branch HEAD remote CI green; merge --no-ff; master pushed and confirmed | Planned |

### Phase P0 — Research, rule gap analysis, and plan

- **Objective:** confirm where the existing requirement lives and define exact
  consistent rule wording before editing.
- **Entry criteria:** `master` clean at `c45a57f`; user feedback recorded.
- **Work breakdown:**
  - [x] Inspect rules, standards, AGENTS, workflow docs, and plan template.
  - [x] Record the exact gap: weak sentence in `standards/git-workflow.md`; no
    explicit BR/TL gate; ambiguous local-only pending language.
  - [x] Create task branch and detailed plan; commit plan first.
- **Deliverables:** branch, plan, gap analysis.
- **Evidence/verification:** read-only inspection; `git status`; plan commit.
- **Exit criteria:** plan committed first on task branch; rule wording scope
  clear.
- **Status:** Done — affected files and exact gaps recorded in sections 1/3;
  branch created and plan committed first.

### Phase P1 — Rules and instructions update

- **Objective:** make the pre-merge local + remote verification gate explicit
  and identical across all authoritative sources.
- **Entry criteria:** P0 complete.
- **Work breakdown:**
  - [x] Add `BR-20 — Local and remote verification before merge` to
    `rules/build-rules.md`.
  - [x] Add `TL-08 — Pre-merge verification gate` and update flow/stage
    summary/fast-path text in `rules/team-loop.md`.
  - [x] Replace the weak line in `standards/git-workflow.md` with the explicit
    gate and update the pull-request checklist.
  - [x] Update `AGENTS.md` section 6 workflow, section 8 CI, and section 12
    Definition of Done.
  - [x] Update `Documents/04-build-system.md` section 11.1,
    `Documents/06-development-workflow.md` section 2/checklist,
    `rules/README.md`, and `plans/PLAN-TEMPLATE.md`.
- **Deliverables:** rule/standard/agent/doc update commit `d1773dd`.
- **Evidence/verification:** consistency grep finds BR-20/TL-08/exact-HEAD
  wording in all 8 updated official/template files; `check_c_style.py` /
  `check_c_naming.py` 85 files 0 violations; `check_docs.py` 68 files/519 links
  0 broken; Python suites standards 86/build 63/hw 61/logic_sr 19 OK; host
  CTest 13/13; `git diff --check` clean.
- **Exit criteria:** all authoritative docs state local + remote exact-HEAD
  gate; no contradictions; docs link-clean.
- **Status:** Done

### Phase P2 — Review, audit, and local verification

- **Objective:** review the rule change and complete the audit record with
  local verification evidence.
- **Entry criteria:** P1 complete.
- **Work breakdown:**
  - [x] Separate solo self-review pass over rule wording consistency,
    contradictions, and scope.
  - [x] Complete audit record tracing acceptance criteria to evidence.
  - [x] Confirm no code/build config/workflow change.
- **Deliverables:** review and audit records.
- **Evidence/verification:** local command outputs; diff review (only 8
  docs/rules/AGENTS/template files plus plan files; no workflow/C code/project
  changes; firmware artifacts untouched).
- **Exit criteria:** no blocking findings; audit PASS recorded.
- **Status:** Done

### Phase P3 — Plan cleanup, remote branch CI, merge, and push

- **Objective:** apply the new rule to this task: clean up plan, verify remote
  CI on exact final task-branch HEAD, then merge/push master.
- **Entry criteria:** P2 audit PASS; maintainer merge approval.
- **Work breakdown:**
  - [ ] Delete only `plans/270101_merge-verification-gate/` and reset
    `plans/README.md` in a separate cleanup commit on the task branch.
  - [ ] Push the task branch; wait for GitHub Actions on the exact cleanup HEAD
    and verify both `static-checks` and `host-tests` succeed with zero
    annotations; record run ID/URL.
  - [ ] Merge `--no-ff` into `master`; push `master`; record master CI
    confirmation run ID/URL.
  - [ ] Keep branches intact; no tags/push except authorized master.
- **Deliverables:** cleanup commit, branch CI run evidence, merge commit,
  master CI evidence.
- **Evidence/verification:** GitHub Actions API run/job/annotation outputs.
- **Exit criteria:** remote CI green on exact final task-branch HEAD before
  merge; merge --no-ff; origin/master updated; branch preserved.
- **Status:** Planned

## 5. Stage gates

| Gate | Required output | Evidence |
| ---- | --------------- | -------- |
| Task start | Branch and detailed plan committed first | Plan commit on `docs/merge-verification-gate` |
| Research | Gap and affected docs identified | Section 3 and P0 |
| Implement | Rules/standards/AGENTS/docs aligned; local checks pass | P1 diff and command outputs |
| Review | Separate solo self-review pass recorded | Review record |
| Audit | Acceptance criteria traced to evidence | Audit record |
| Pre-merge verification | Local checks pass and remote CI on exact final task-branch HEAD succeeds | Local outputs and GitHub run ID/URL |
| Plan cleanup | Only this plan deleted before merge | Separate cleanup commit |
| Merge | `--no-ff` merge; push master; branch intact; no unauthorized tags | Merge commit, origin/master |

## 6. Deliverables and acceptance criteria

Deliverables:

- Explicit mandatory merge verification gate in `rules/build-rules.md` (BR-20)
  and `rules/team-loop.md` (TL-08).
- Aligned wording in `standards/git-workflow.md`, `AGENTS.md`,
  `Documents/04-build-system.md`, `Documents/06-development-workflow.md`,
  `rules/README.md`, and `plans/PLAN-TEMPLATE.md`.
- Plan, review/audit record, cleanup commit, remote branch CI evidence, merge
  commit, and master CI evidence.

Acceptance criteria:

1. BR-20/TL-08 require local verification and remote GitHub Actions success on
   the exact task-branch HEAD to be merged (including cleanup commit), forbid
   using master push as first remote run, and define the local-only/offline
   exception as requiring explicit maintainer waiver recorded in the plan.
2. All listed standards/AGENTS/workflow/plan-template documents use consistent
   wording and links; no contradiction with local-only mode or CI trust rules.
3. Local checks pass and docs are link-clean.
4. Review/audit PASS recorded.
5. Plan removed in separate cleanup commit before merge.
6. Remote CI succeeds on exact final task-branch HEAD **before** merge; merge
   `--no-ff` into master and push master; branch intact; no unauthorized tags.

What must not happen:

- Weakening local-only/no-network operation without an explicit recorded waiver.
- Changing workflow files/CI behavior or code/build config.
- Merging to master before remote CI on the exact task branch HEAD is green.
- Creating tags or deleting/pushing unrelated branches without authorization.

## 7. Evidence plan

- Local: `python Tools/standards/check_c_style.py`,
  `python Tools/standards/check_c_naming.py`, `python Tools/check_docs.py`,
  Python unittest suites (standards/build/hw), `python
  Tools/logic_sr/test_logic_sr.py`, `ctest --preset host --output-on-failure`,
  `git diff --check`.
- Consistency: grep for `BR-20`, `TL-08`, "exact task-branch HEAD",
  "pre-merge verification" across rules/standards/AGENTS/Documents/plans
  template.
- Remote: GitHub Actions API run on final task-branch HEAD after cleanup; both
  jobs success and annotations 0; after merge/ push query master confirmation
  run.

## 8. Risks, rollback, and dependencies

- **Rule ambiguity risk:** avoid conflicting wording with existing local-only
  mode; explicitly define maintainer-waiver exception and never claim pass
  without a run.
- **Scope creep risk:** documentation/rule change only; no code/workflow/CI
  action modifications.
- **Rollback:** revert the docs commit; no runtime/firmware impact.
- **Dependencies:** maintainer requested rule; GitHub Actions branch push
  authorized for verification; merge/push master after remote green and
  maintainer approval per team loop.

## 9. Plan maintenance and lifecycle

- First commit of `docs/merge-verification-gate`; updated at phase boundaries.
- Promote durable rule text to rules/standards/AGENTS before cleanup; delete
  only this plan in a separate cleanup commit before merge; branch preserved.
- Apply the new rule to this task's own merge: remote CI on exact final branch
  HEAD before merge; no tags unless separately authorized.

## 10. Audit record

- Date: 2027-01-01
- Auditor: task coordinator audit using separate solo self-review pass and
  local verification evidence
- Review type: solo self-review (not independent review)
- Rule/test evidence: `rules/build-rules.md` BR-20 and `rules/team-loop.md`
  TL-08 require local + remote exact-task-branch-HEAD verification before merge;
  consistent wording in `standards/git-workflow.md`, `AGENTS.md`,
  `Documents/04-build-system.md`, `Documents/06-development-workflow.md`,
  `rules/README.md`, and `plans/PLAN-TEMPLATE.md`. Local checks:
  style/naming 85 files 0 violations; docs 68 files/519 links 0 broken; Python
  suites standards 86/build 63/hw 61/logic_sr 19 OK; host CTest 13/13; `git
  diff --check` clean. No code/build config/workflow/firmware changes.
- Acceptance criteria traceability:
  1. BR-20/TL-08 require local verification and remote GitHub Actions success
     on exact task-branch HEAD including cleanup commit, forbid master push as
     first remote run, and require recorded maintainer waiver for local-only
     merge -> satisfied in rule files and consistency grep.
  2. Standards/AGENTS/workflow/template wording aligned, no contradiction with
     local-only mode -> satisfied (reviewed diff; links clean).
  3. Local checks pass and docs link-clean -> satisfied (outputs above).
  4. Review/audit PASS recorded -> satisfied (section 11 and this record).
  5. Plan removed in separate cleanup commit before merge -> pending P3 step.
  6. Remote CI on exact final task-branch HEAD (after cleanup commit) succeeds
     before merge; merge --no-ff and push master; branch intact; no
     unauthorized tags -> pending P3 steps under maintainer approval; this task
     applies its own rule.
- Repository evidence: branch `docs/merge-verification-gate` at `d1773dd`;
  commit `d1773dd` rules/docs; plan commit `0aafb11`; base/master `c45a57f`;
  no workflow/code changes; no tags.
- Commit/tag state: task branch active; plan cleanup/remote CI/merge/push
  pending; branch left intact; no tags authorized.
- Result: **PASS** for rule/docs implementation and local verification;
  cleanup, exact-HEAD remote CI, merge, and push are the gated P3 steps.

## 11. Review record

### Solo Self-Review Pass (Merge verification gate rule)

- Date: 2027-01-01
- Reviewer: task coordinator (separate solo self-review pass; explicitly not an
  independent review)
- Scope: commits `0aafb11`..`d1773dd`, diff of `rules/build-rules.md`,
  `rules/team-loop.md`, `rules/README.md`, `standards/git-workflow.md`,
  `AGENTS.md`, `Documents/04-build-system.md`,
  `Documents/06-development-workflow.md`, `plans/PLAN-TEMPLATE.md`, and plan.
- Checklist:
  - Existing requirement gap honestly recorded (weak sentence in
    standards/git-workflow only; no BR/TL gate; ambiguous local-only path).
  - BR-20/TL-08 cover local verification, remote exact-HEAD including cleanup
    commit, failure re-run, no master-first CI, and maintainer-waived
    local-only/offline exception.
  - No contradictions across rules/standards/AGENTS/docs/template; fast path
    still requires pre-merge verification.
  - No workflow files, CI behavior, code, build config, or firmware changed.
  - Links/docs check clean.
- Findings: none blocking; no follow-up nit required.
- Status: review complete; audit PASS recorded in section 10.
