# CI Checkout Node.js 24 Update Task Plan

- **Plan ID:** `270101_ci-checkout-node24`
- **Task:** Update the host-tests workflow checkout action from `actions/checkout@v4.4.0` (Node.js 20) to the pinned `actions/checkout@v7.0.1` release commit (Node.js 24), preserving the SHA-256 repository pre-step and CI behavior.
- **Status:** Active — P0/P1 complete; P2 branch CI green; cleanup/merge/master CI pending; audit PASS recorded
- **Owner:** maintainer
- **Task branch:** `chore/ci-checkout-node24` (from `master` `a81001a`)
- **Stable trunk:** `master` (`a81001a`, pushed to `origin/master`)
- **Started:** 2027-01-01
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

GitHub Actions run `53098040543` on master `a81001a` succeeded in both jobs
but reported two Node.js 20 deprecation annotations because
`actions/checkout@11d5960a326750d5838078e36cf38b85af677262` (`v4.4.0`) declares
`using: node20` and runners now force Node.js 24.

Success means:

- Both `static-checks` and `host-tests` jobs pin `actions/checkout` to the
  immutable `v7.0.1` release commit
  `3d3c42e5aac5ba805825da76410c181273ba90b1` (`using: node24`).
- The Git SHA-256 pre-step (`git config --global init.defaultObjectFormat
  sha256`), permissions (`contents: read`), job names, triggers, timeouts, and
  all static-check/host-test commands remain unchanged.
- A real GitHub Actions run on the task branch succeeds with no Node.js 20
  deprecation annotations; after merge/push, the master workflow run succeeds.
- Official documentation is updated, the plan is removed before merge, and no
  unrelated code or firmware artifacts change.

## 2. Scope and non-goals

In scope:

- `.github/workflows/host-tests.yml`: update the two `actions/checkout` pins
  and version comments to `v7.0.1`.
- `Documents/04-build-system.md`: update the workflow checkout version/Node.js
  note while keeping the SHA-256 pre-step requirement.
- Host-side static/documentation/CMake checks and real GitHub Actions
  verification on the task branch and final master.
- Task plan, review/audit record, plan cleanup commit, and merge into `master`.

Explicitly out of scope / non-goals:

- Changing workflow triggers, job names, permissions, timeouts, toolchain
  setup, CMake commands, test selection, or repository secrets.
- Weakening the SHA-256 `init.defaultObjectFormat` pre-step or adding CI-only
  flags/source switches.
- Changing firmware code, CubeIDE/Keil configuration, or checksums.
- Creating or pushing tags (requires separate maintainer authorization under
  D-015/D-017).
- Modifying vendor files or unrelated architecture decisions.

## 3. Inputs and prerequisites

- Local `master` and `origin/master` at `a81001a`; working tree clean.
- GitHub Actions run `53098040543` (success) and its two Node.js 20
  annotations for `actions/checkout@11d5960a326750d5838078e36cf38b85af677262`.
- Verified upstream release data (2027-01-01):
  - `actions/checkout` latest release `v7.0.1` (2026-07-20), tag commit
    `3d3c42e5aac5ba805825da76410c181273ba90b1`, `action.yml` `using: node24`.
  - `v5.0.0` was the first node24 version; `v6.0.0` persists credentials to a
    separate file; `v7.0.0` blocks fork PR checkout for
    `pull_request_target`/`workflow_run` and moves to ESM.
- Governing rules: [../../AGENTS.md](../../AGENTS.md) sections 7/8/9/10,
  [../../rules/build-rules.md](../../rules/build-rules.md),
  [../../rules/team-loop.md](../../rules/team-loop.md), D-036 in
  [../../Documents/Architecture/05-architectural-decisions.md](../../Documents/Architecture/05-architectural-decisions.md),
  and [../../Documents/04-build-system.md](../../Documents/04-build-system.md)
  section 11.
- Maintainer approval: 2027-01-01 user approved updating to pinned `v7.0.1`,
  creating the task branch/plan, verifying real CI on the branch, then merging
  and pushing master (tag creation not included).

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, research, and approval record | Branch/plan committed; upstream pin verified; approval recorded | Done |
| P1 | Workflow pin and documentation update | Two workflow pins and docs updated; local checks pass | Done |
| P2 | Real CI verification and merge | Branch workflow run succeeds without Node20 annotations; master workflow succeeds after push | In progress — branch CI success with 0 annotations; cleanup/merge/master CI pending |
| P3 | Review, audit, cleanup, and close | Solo self-review/audit PASS recorded; plan removed in separate cleanup commit before merge | Review/audit PASS recorded; cleanup/merge pending |

### Phase P0 — Task setup, research, and approval record

- **Objective:** establish the task branch/plan and record the inspected
  warning and verified upstream checkout pin.
- **Entry criteria:** `master` clean at `a81001a`; maintainer reported Node.js
  20 annotations and approved the v7.0.1 update route.
- **Work breakdown:**
  - [x] Create branch and detailed task plan; commit the plan first.
  - [x] Inspect `.github/workflows/host-tests.yml` pins and docs references.
  - [x] Verify upstream `actions/checkout` tags, Node runtime, and release
    notes/PIN SHA; record evidence in this plan.
- **Deliverables:** task branch, plan, approval/research record.
- **Evidence/verification:** `git status` clean at branch creation;
  `.github/workflows/host-tests.yml:20,34` both pinned
  `actions/checkout@11d5960a... # v4.4.0`; GitHub API `releases/latest` ->
  `v7.0.1` (published 2026-07-20, not draft/prerelease); tag ref
  `v7.0.1` -> `3d3c42e5aac5ba805825da76410c181273ba90b1`; raw `action.yml` for
  v4.4.0 `using: node20`, for v5.0.0/v6.0.0/v7.0.1 `using: node24`; release
  notes checked (v5 Node24, v6 credential file, v7 fork-PR checks/ESM);
  maintainer approved v7.0.1 route on 2027-01-01.
- **Exit criteria:** plan committed first on task branch; pin details verified.
- **Status:** Done

### Phase P1 — Workflow pin and documentation update

- **Objective:** update the CI checkout action pin to Node.js 24 without
  changing workflow behavior.
- **Entry criteria:** P0 exit criteria met.
- **Work breakdown:**
  - [x] Replace both `actions/checkout@11d5960a... # v4.4.0` occurrences in
    `.github/workflows/host-tests.yml` with
    `actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1 # v7.0.1`.
  - [x] Keep the SHA-256 `init.defaultObjectFormat` pre-step, job names,
    triggers, permissions, timeouts, and commands unchanged.
  - [x] Update `Documents/04-build-system.md` workflow description from
    `actions/checkout@v4` to the pinned `v7.0.1` Node.js 24 action.
  - [x] Run documentation, style/naming, Python-suite, host CTest, and
    `git diff --check` verification.
- **Deliverables:** workflow and build-system doc update commit.
- **Evidence/verification:** commit `7f029ae`: diff only two workflow pins and
  doc paragraph; grep shows both pins `3d3c42e5... # v7.0.1`; upstream
  `action.yml` `using: node24`; SHA-256 pre-step and permissions untouched.
  Local checks: `check_c_style.py` / `check_c_naming.py` 85 files 0
  violations; `check_docs.py` 68 files/522 links 0 broken; Python suites
  standards 86/build 63/hw 61/logic_sr 19 OK; host CTest 13/13; `git diff
  --check` clean.
- **Exit criteria:** workflow/doc updates complete; local checks pass; no
  firmware or unrelated changes.
- **Status:** Done

### Phase P2 — Real CI verification and merge

- **Objective:** prove the updated workflow on GitHub Actions before merging
  to `master`.
- **Entry criteria:** P1 exit criteria met; maintainer approved branch push
  for CI verification and conditional merge/push after green.
- **Work breakdown:**
  - [x] Push `chore/ci-checkout-node24` and wait for its workflow run.
  - [x] Verify both jobs succeed and no Node.js 20 deprecation annotations
    appear.
  - [x] Record run ID/URL/result in this plan.
  - [ ] After review/audit/cleanup, merge `--no-ff` into `master`, push
    `master`, and verify the master workflow run succeeds.
- **Deliverables:** branch and master workflow evidence; merge commit.
- **Evidence/verification:** branch run `53104038700` on `36dc335`
  (https://github.com/thang1412/EmbeddedFramework/actions/runs/53104038700):
  completed **success**; jobs `static-checks` success and `host-tests`
  success; checkout step
  `Run actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1` success in
  both jobs (including Post step); GitHub check-runs API:
  `annotations_count 0` for both `host-tests` and `static-checks` (no Node.js
  20 deprecation annotations). Master run/push evidence will be recorded in
  the merge commit message and final report after cleanup.
- **Exit criteria:** branch and master `Host tests` runs completed success
  without Node.js 20 annotations; `origin/master` updated.
- **Status:** In progress — branch evidence complete; cleanup/merge/master CI
  pending maintainer conditional approval already recorded.

### Phase P3 — Review, audit, cleanup, and close

- **Objective:** complete review/audit and remove only this task's plan before
  merge.
- **Entry criteria:** P1/P2 implementation and CI evidence complete.
- **Work breakdown:**
  - [x] Perform a separate solo self-review pass (or independent review) of
    workflow/doc diff, scope, and CI evidence; record findings.
  - [x] Complete audit record with criterion-to-evidence traceability.
  - [ ] Delete only `plans/270101_ci-checkout-node24/` and reset
    `plans/README.md` in a separate cleanup commit on the task branch.
  - [ ] Merge `--no-ff` into `master` and push master; keep branch intact;
    no tags/push of tags/branch deletion.
- **Deliverables:** review/audit record, cleanup commit, merge/push evidence.
- **Evidence/verification:** `check_docs.py`, `git diff --check`, CI runs.
- **Exit criteria:** audit PASS; plan removed before merge; branch intact; no
  unauthorized tags/history changes.
- **Status:** Review/audit PASS recorded; cleanup/merge pending.

## 5. Stage gates

| Gate | Required output | Evidence |
| ---- | --------------- | -------- |
| Task start | Branch created; detailed plan committed first | Plan commit on `chore/ci-checkout-node24` |
| Research | Warning cause, upstream pin/Node runtime, and docs impact verified | Section 3 and P0 |
| Implement | Workflow and docs updated with minimal diff | P1 diff and local checks |
| Review | Separate solo self-review pass recorded | Review record in this plan |
| Audit | Acceptance criteria traced to evidence | Audit record in this plan |
| CI verify | Real branch and master workflow runs green with no Node20 annotations | GitHub Actions API output |
| Plan cleanup | Only this plan deleted before merge | Separate cleanup commit |
| Merge | Maintainer-approved `--no-ff` merge; branch preserved; no tag/push except authorized master | Merge commit and `origin/master` |

## 6. Deliverables and acceptance criteria

Deliverables:

- Updated `.github/workflows/host-tests.yml` with both `actions/checkout` pins
  at `v7.0.1` commit `3d3c42e5aac5ba805825da76410c181273ba90b1`.
- Updated `Documents/04-build-system.md` checkout version description.
- Task plan, review/audit record, cleanup commit, merge commit, and CI run
  evidence.

Acceptance criteria:

1. Both jobs pin the v7.0.1 commit; workflow `using: node24`; SHA-256 pre-step
   and all behavior remain intact.
2. Local static/Python/host checks pass and `git diff --check` is clean.
3. Real GitHub Actions run on the task branch succeeds for both jobs without
   Node.js 20 deprecation annotations.
4. Merge into `master` is `--no-ff`, pushed using maintainer approval; master
   CI run succeeds; branch kept; no tags/branch deletion/unrelated changes.
5. Plan removed in separate cleanup commit before merge; official docs updated
   and link-clean.

What must not happen:

- Removing/changing the SHA-256 init pre-step, permissions, triggers, job
  names, or test commands.
- Changing firmware code/config or checksums.
- Pushing without maintainer approval, creating tags without explicit
  authorization, deleting branches, or committing build output.

## 7. Evidence plan

- Local: `python Tools/standards/check_c_style.py`,
  `python Tools/standards/check_c_naming.py`, `python Tools/check_docs.py`,
  Python unittest suites (standards/build/hw), `python
  Tools/logic_sr/test_logic_sr.py`, `cmake --preset host`,
  `cmake --build --preset host`, `ctest --preset host --output-on-failure`,
  `git diff --check`.
- Workflow: grep both pins/comments, verify SHA-256 pre-step and `permissions:
  contents: read` untouched, validate workflow file diff.
- CI: query GitHub Actions API for branch run and annotations; after merge/push
  query master run; record run IDs, URLs, job conclusions, annotations.
- Hardware: not applicable (CI workflow only; no firmware/hardware changes).

## 8. Risks, rollback, and dependencies

- **Major-version behavior risk:** checkout v7.0.1 is a major bump from v4.4.0
  (Node 24, ESM, separate credential file, fork-PR URL checks). Mitigation:
  workflow already uses only default checkout with `contents: read`, pinned
  immutable SHA, no secrets, no `pull_request_target`; real branch CI verifies.
- **SHA-256 repository compatibility risk:** v7 must still honor the global
  `init.defaultObjectFormat=sha256` pre-step; branch CI verifies fetching the
  64-character SHA-256 commit.
- **CI trust boundary:** workflow change is limited to the action pin; no
  permission/trigger/secret/command changes.
- **Rollback:** revert the workflow/docs commit to restore the previous v4.4.0
  pin (warning remains); feature branch/plan can be abandoned without merge;
  branch left intact for maintainer decision.
- **Dependencies:** GitHub Actions availability; maintainer conditional
  approval already recorded; no local hardware/toolchain required beyond host
  Python/CMake/Ninja/GCC.

## 9. Plan maintenance and lifecycle

- This plan is the first commit of `chore/ci-checkout-node24`.
- Status is updated at phase boundaries with concrete evidence.
- After audit PASS and maintainer conditional merge approval, delete only
  `plans/270101_ci-checkout-node24/` in a separate cleanup commit on the task
  branch before merge; never delete another plan or the branch.
- Merge `--no-ff` into `master`; tag creation and branch deletion remain
  maintainer decisions.

## 10. Audit record

- Date: 2027-01-01
- Auditor: task coordinator audit using separate solo self-review pass and
  GitHub Actions branch run evidence
- Review type: solo self-review (not independent review); maintainer approval
  for v7.0.1 route recorded 2027-01-01
- Rule/test evidence: workflow diff in commit `7f029ae` changes only two
  `actions/checkout` pins from `11d5960a... # v4.4.0` to
  `3d3c42e5... # v7.0.1`; SHA-256 pre-step, triggers, permissions, jobs,
  timeouts, and commands unchanged; upstream `action.yml` `using: node24`;
  docs updated. Local checks: style/naming 85 files 0 violations;
  `check_docs.py` 68 files/522 links 0 broken; Python suites standards 86,
  build 63, hw 61, logic_sr 19 OK; host CTest 13/13; `git diff --check` clean.
  Branch CI run `53104038700` on `36dc335`: completed success; both jobs
  success; checkout v7.0.1 step success; `annotations_count 0` for both jobs
  (Node.js 20 warnings gone).
- Acceptance criteria traceability:
  1. Both jobs pin v7.0.1 commit `3d3c42e5aac5ba805825da76410c181273ba90b1`
     (`using: node24`); SHA-256 pre-step and behavior intact -> satisfied
     (workflow diff, upstream action.yml, CI step output).
  2. Local static/Python/host checks pass and `git diff --check` clean ->
     satisfied (outputs above).
  3. Real GitHub Actions task-branch run succeeds both jobs without Node.js 20
     annotations -> satisfied (run `53104038700`, 0 annotations).
  4. Merge `--no-ff` into master, push approved, master CI success, branch
     kept, no tags/branch deletion/unrelated changes -> pending cleanup/merge/
     push step immediately after audit; conditional maintainer approval
     recorded; branch/worktree contain only intended changes.
  5. Plan removed in separate cleanup commit before merge; docs updated and
     link-clean -> cleanup commit follows; docs check passes.
- Repository verification evidence: branch `chore/ci-checkout-node24` at
  `36dc335`; commit `7f029ae` workflow/docs; plan commits `3d99338`,
  `36dc335`; local `master`/`origin/master` at `a81001a`; no tags created.
- Commit/tag state: task branch active and pushed for CI; cleanup/merge/push
  pending; branch to be left intact; no tags authorized.
- Result: **PASS** for pre-merge implementation and branch CI; cleanup, merge,
  master CI, and push are the recorded next steps under maintainer approval.

## 11. Review record

### Solo Self-Review Pass (CI checkout Node.js 24 update)

- Date: 2027-01-01
- Reviewer: task coordinator (separate solo self-review pass; explicitly not
  an independent review)
- Scope: commits `3d99338`..`36dc335`, diff
  `.github/workflows/host-tests.yml`, `Documents/04-build-system.md`,
  `plans/README.md`, `plans/270101_ci-checkout-node24/PLAN.md`.
- Checklist:
  - Both checkout pins match upstream immutable `v7.0.1` tag commit
    `3d3c42e5aac5ba805825da76410c181273ba90b1` and comment `# v7.0.1`.
  - Upstream `action.yml` uses `node24`; release is not draft/prerelease.
  - No changes to triggers, jobs, permissions, timeouts, SHA-256 pre-step,
    or test commands; no secrets or CI-only flags.
  - Only workflow/docs/plan files changed; no firmware/C/project/checksum
    changes; no vendor files touched.
  - Local checks and branch CI run evidence verified; Node.js 20 annotations
    count is 0.
- Findings: none blocking; no follow-up nit required.
- Status: review complete; audit PASS recorded in section 10.
