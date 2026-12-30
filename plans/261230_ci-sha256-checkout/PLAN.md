# CI SHA-256 Checkout Fix Task Plan

- **Plan ID:** `261230_ci-sha256-checkout`
- **Task:** Fix the M4-A GitHub Actions host workflow so `actions/checkout` initializes a SHA-256 repository and can fetch commits from this SHA-256 Git repository, then document the requirement for users and agents.
- **Status:** Active — fix implemented and locally verified; audit PASS; cleanup/merge pending; remote re-run pending authorized push
- **Owner:** maintainer
- **Task branch:** `fix/ci-sha256-checkout` (from `master` `ed4bfd4`)
- **Stable trunk:** `master` (SHA-256 object format)
- **Started:** 2026-12-30
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

Make the GitHub Actions `Host tests` workflow check out this SHA-256 repository
successfully and run its static-check and host-test jobs on the pushed commit,
with no change to host build behavior or firmware artifacts.

Observable success:

- Pushed commit triggers workflow run where checkout succeeds and both
  `static-checks` and `host-tests` jobs execute their commands.
- Workflow includes the documented SHA-256 Git initialization step before
  `actions/checkout` in every job.
- Local repository remains clean/consistent; SHA-256 commit hashes and existing
  M4-A host/firmware behavior are unchanged.

## 2. Scope and non-goals

In scope:

- Add a pre-checkout step in both workflow jobs to configure
  `git config --global init.defaultObjectFormat sha256` (and display Git
  version/config for diagnostics), preserving pinned `actions/checkout` SHA and
  least-privilege permissions.
- Update CI guidance (`Documents/04-build-system.md` section 11.1, `AGENTS.md`)
  explaining why SHA-256 repositories need this configuration and that it must
  be preserved when editing workflow files.
- Record the durable constraint in `Documents/07-decision-log.md` (D-036).
- Verify locally by reproducing the SHA-1-initialized fetch failure and the
  SHA-256-initialized fetch success with actions/checkout's exact fetch
  refspec, plus existing static/host checks.

Out of scope:

- Changing repository object format or rewriting history.
- Changing `actions/checkout` pin/version, workflow command parity, host CMake
  targets, firmware sources, or CubeIDE/Keil builds.
- Pushing commits/tags to remote unless explicitly authorized by the
  maintainer.

## 3. Inputs and prerequisites

- Failed GitHub Actions run:
  `https://github.com/thang1412/EmbeddedFramework/actions/runs/52767454595`
  (both jobs failed in `Run actions/checkout` with
  `couldn't find remote ref ed4bfd4...`, exit code 128).
- Local reproduction:
  - `git init` (SHA-1) + `git fetch origin +<64-char-sha>:refs/remotes/origin/master`
    fails with the same `couldn't find remote ref ...` error.
  - Running actions/checkout's exact fetch refspec after
    `git init` with `init.defaultObjectFormat=sha256` succeeds; checkout of
    `ed4bfd4...` succeeds.
- D-035, M4-A workflow `.github/workflows/host-tests.yml`, M4-A docs/guides.
- Local standalone host tools: CMake/CTest 4.5.2, Ninja 1.13.2, GCC 15.2.0,
  Python 3.12.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Reproduce failure and plan fix | Root cause and fix design recorded | Done |
| P1 | Fix workflow and update CI guidance/decision record | Workflow/docs updated; local simulation and repo checks pass | Done (audit PASS) |
| P2 | Verify, review/audit, cleanup, merge, remote check | Audit PASS; local master merged; remote workflow re-run verified after authorized push | In progress (audit PASS; cleanup/merge pending; remote run pending push) |

### Phase P0 — Research and reproduction

- **Objective:** confirm root cause of the failed checkout.
- **Entry criteria:** workflow run failure observed on pushed `ed4bfd4`.
- **Work breakdown:**
  - [x] Inspect run/job HTML/log annotations: both jobs fail at
    `actions/checkout` with remote-ref error for 64-char commit hash.
  - [x] Inspect actions/checkout v4.4.0 source: it runs `git init` without
    object format, then fetches `+<commit>:refs/remotes/origin/master`.
  - [x] Reproduce exact failure with SHA-1 repo and success with SHA-256 init
    config in a temporary directory (no repo changes).
  - [x] Read rules for CI trust boundary and plan workflow; create branch and
    commit this plan first.
- **Deliverables:** this plan/STAGES and active plans row.
- **Evidence/verification:** failed run URL, error message, local fetch probes.
- **Exit criteria:** cause and minimal fix identified.
- **Status:** Done.

### Phase P1 — Workflow fix, guidance, and decision record

- **Objective:** configure SHA-256 init before checkout and document it.
- **Entry criteria:** P0 complete.
- **Work breakdown:**
  - [x] In both `.github/workflows/host-tests.yml` jobs, add a step before
    `actions/checkout`:
    - show `git --version`;
    - run `git config --global init.defaultObjectFormat sha256` and print the
      configured value.
  - [x] Keep pinned `actions/checkout` SHA, `permissions: contents: read`,
    timeouts, triggers, and job commands unchanged.
  - [x] Update `Documents/04-build-system.md` section 11.1 and `AGENTS.md` with
    the SHA-256 checkout prerequisite for GitHub Actions; add D-036 to
    `Documents/07-decision-log.md`.
  - [x] Verify workflow review and local simulation of checkout (SHA-1
    failure vs SHA-256 init fetch/checkout success); run `check_c_style.py`,
    `check_c_naming.py`, `check_docs.py`, host CTest, and `git diff --check`.
- **Deliverables:** workflow pre-step, docs/AGENTS updates, D-036.
- **Evidence/verification:** command output and file review.
- **Exit criteria:** workflow has SHA-256 init before every checkout; guidance
  and decision record updated; local checks pass.
- **Rollback:** revert the workflow/docs commit.
- **Status:** Done — audit PASS; workflow pre-step, guidance, and D-036
  verified (`db8191a`, `7dd11b8`).

### Phase P2 — Verify, audit, cleanup, merge, remote verification

- **Objective:** close the fix locally and verify the remote workflow after
  push authorization.
- **Entry criteria:** P1 complete.
- **Work breakdown:**
  - [x] Run full relevant local checks; review/audit changes.
  - [x] Record audit PASS; cleanup/merge follow in this fix cycle in separate
    cleanup commit before local merge.
  - [ ] After maintainer-authorized push, inspect new GitHub Actions run:
    checkout succeeds and both jobs pass; record result. If remote still fails,
    return to implementation with logs.
- **Deliverables:** local merge commit, remote run result.
- **Evidence/verification:** command outputs, workflow run status.
- **Exit criteria:** audit PASS; remote workflow verified green (or blocker
  recorded honestly if push not yet authorized).
- **Status:** In progress — audit PASS; cleanup/merge pending; remote re-run
  pending authorized push.

## 5. Stage gates

Research -> Planning -> Implement -> Review -> Audit -> Cleanup -> Merge.
No phase Done without evidence. Remote verification requires explicit push
authorization; never claim remote success without an actual run.

## 6. Deliverables and acceptance criteria

- Workflow checks out SHA-256 repository successfully and both jobs run.
- SHA-256 init step present before checkout in both jobs; permissions/pinned
  action/timeouts preserved.
- Documentation for users and agents explains the constraint and agent rule to
  preserve it; D-036 recorded.
- Local repository checks and host CTest pass; no firmware/source behavior
  changes; no tags created.
- `git diff --check` clean; plan removed before merge.

## 7. Evidence plan

- Failure reproducer:
  `git init` (SHA-1) + `git fetch --depth=1 origin +<64sha>:refs/remotes/origin/master`
  -> fatal remote-ref error.
- Fix simulator with `init.defaultObjectFormat=sha256` -> fetch/checkout of
  commit succeeds.
- Static checks: `python Tools/standards/check_c_style.py`,
  `python Tools/standards/check_c_naming.py`, `python Tools/check_docs.py`,
  `git diff --check`, host CTest.
- Remote: inspect Actions run page/API/HTML after authorized push; record job
  conclusions.

## 8. Risks, rollback, dependencies

- **Runner Git version risk:** SHA-256 support requires recent Git on the
  GitHub runner (`init.defaultObjectFormat`); workflow prints `git --version`
  for diagnostics. If remote runner Git cannot support SHA-256, alternative is
  manual SHA-256 `git clone` checkout steps or revisit repo object format; that
  would require maintainer decision.
- **actions/checkout SHA assumptions:** v4.4.0 source has a 40-char SHA regex
  only for explicit SHA inputs/PR telemetry; default `refs/heads/master` path
  uses commit from context and exact fetch refspec tested locally.
- **Push authorization:** local fix can be merged locally; remote workflow
  verification requires maintainer push authorization. Do not push or create
  tags without explicit permission.
- **Rollback:** revert workflow/docs commit.

## 9. Plan maintenance and lifecycle

- Plan commit is first on `fix/ci-sha256-checkout`.
- Update statuses at phase boundaries; promote durable facts to official docs
  and decision log.
- After audit PASS and approval, delete only this plan in a separate cleanup
  commit; merge `--no-ff`; leave branch; tags only with explicit authorization.

## 10. Audit record

- Date: 2026-12-30
- Auditor: solo self-review by author (no independent human review; no separate
  review agent required for this one-step CI fix; action/source inspection and
  local reproduction recorded)
- Review type: root-cause review of failed run `52767454595` plus local
  checkout simulation and repository checks. Finding: both jobs failed in
  `actions/checkout@v4.4.0` because its `git init` defaults to SHA-1 while the
  remote repository is SHA-256 (`couldn't find remote ref ed4bfd4...`, exit
  128). Exact fetch refspec reproduced the failure in a SHA-1-initialized temp
  repository and succeeded in a SHA-256-initialized repository; fix adds
  `init.defaultObjectFormat=sha256` pre-step to both jobs and preserves pinned
  action SHA/permissions/timeouts.
- Rule/test evidence: `.github/workflows/host-tests.yml` sets
  `git config --global init.defaultObjectFormat sha256` before
  `actions/checkout` in `static-checks` and `host-tests`;
  `Documents/04-build-system.md` section 11.1, `AGENTS.md`, and D-036 document
  the requirement. Local checks: `check_docs.py` 62 Markdown/281 links 0
  broken/plan-policy; `check_c_style.py` 71/0; `check_c_naming.py` 71/0; host
  CTest 8/8; `git diff --check` clean. SHA-256 checkout simulation against
  `origin/master` `ed4bfd4...` succeeded (exact actions/checkout fetch refspec;
  checkout HEAD `ed4bfd4...`). No firmware/build source changed; checksum
  trailers reuse verified tree checksums `3A40`/`414E`.
- Repository verification evidence: initial GitHub Actions run
  `https://github.com/thang1412/EmbeddedFramework/actions/runs/52767454595`
  failed both jobs at checkout; remote re-run after push of this fix is
  pending maintainer push authorization and must be recorded with actual job
  conclusions when available. Local master merge follows with plan cleanup; no
  tags.
- Commit/tag state: plan `8c73859`; workflow fix `db8191a`; docs `7dd11b8`;
  audit/cleanup/merge pending in this cycle; no tags created; branch left
  intact.
- Result: **PASS (local fix)** — root cause reproduced, workflow/docs fixed
  and locally verified; remote workflow re-run pending push authorization.
