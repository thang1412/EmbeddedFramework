# M0 — Bootstrap Task Plan

- **Plan ID:** `261213_bootstrap`
- **Task:** M0 — repository bootstrap and audit
- **Status:** Active — implementation complete; audit PASS; formal close pending
- **Owner:** maintainer
- **Current trunk:** `Initial` (temporary; merge into `master`, D-014)
- **Task branch:** none — documented no-branch exception on the temporary
  trunk. M1 onward uses a task branch.
- **Started:** 2026-12-13
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

This plan is the first commit of the task. Implementation commits follow it.
The plan starts with audit `PENDING` and is updated only at phase boundaries.

## 1. Goal and success definition

Finish and audit the repository foundation before any driver code is imported:
structure, architecture docs, rules, standards, plans, build scaffolding, and
Git hygiene.

Success means:

- the repository tree matches the documented target layout;
- architecture, rules, standards, and roadmap are internally consistent;
- link and plan-policy checks pass;
- no build output, binary, secret, or IDE-local file is introduced;
- the M0 audit record contains evidence and a final decision.

M1 must not start until M0 audit PASS. Before that gate, only research or
inventory preparation explicitly authorized by the maintainer is allowed.

## 2. Scope and non-goals

In scope:

- Layer/platform/BSP/project/test/tool directory skeleton.
- Architecture, dependency, HAL, build, layout, workflow, and decision docs.
- Rules and standards, including team loop and plan lifecycle.
- Stable roadmap separate from transient task plans.
- CMake scaffolding, toolchain definitions, Python tooling, and documentation
  checker.
- Editor/Git configuration and link hygiene.
- M0 audit record and bootstrap closure.

Out of scope:

- Driver import, HAL implementation, firmware build targets, CMake targets.
- Chip configuration, board bring-up, or application behavior.
- Committing or tagging without explicit maintainer authorization.
- M1 task plan or M1 branch creation.

## 3. Inputs and prerequisites

- Existing Git repository with the initial placeholder commit.
- The architecture proposal and layer/dependency decisions.
- Git, Python 3.11+, and `uv` for tooling.
- No firmware toolchain is required for M0; CMake and Arm toolchains are not
  validated in this task.
- Trunk decision: `Initial` is temporary; `master` is the target trunk (D-014).

## 4. Phase plan

M0 is delivered in six phases. Each phase has an objective, work breakdown,
deliverables, evidence, and exit criteria.

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, plan, and repository research | Plan and constraints recorded | Done |
| P1 | Repository skeleton and hygiene | Tree and local checks pass | Done |
| P2 | Architecture and roadmap docs | Docs link and stay plan-agnostic | Done |
| P3 | Rules, standards, and agent guidance | Governance docs consistent | Done |
| P4 | Build and Python tooling scaffolding | Scaffolding and checker runnable | Done |
| P5 | Final evidence, review, and audit | Audit record and sign-off | In progress |

### Phase P0 — Task setup and research

- **Objective:** establish the task plan, trunk/branch state, and constraints.
- **Entry criteria:** repository exists; maintainer has provided the
  architecture direction.
- **Work breakdown:**
  - [x] Read the architecture proposal, rules direction, and repository state.
  - [x] Record the M0 no-branch exception and temporary trunk.
  - [x] Create the task plan with phases and evidence requirements.
  - [x] Identify M0 non-goals and the M1 gate.
- **Deliverables:** this plan, stage-gate document, plan template.
- **Evidence:** plan content, trunk/branch decision, review questions.
- **Exit criteria:** plan and scope are reviewable; no implementation required
  for this phase.
- **Status:** Done.

### Phase P1 — Repository skeleton and hygiene

- **Objective:** create the architecture-shaped tree and repository hygiene.
- **Entry criteria:** P0 exit.
- **Work breakdown:**
  - [x] Create `Framework/`, `Platform/`, `BSP/`, `Projects/`, `Tests/`,
        `Tools/`, `Documents/`, `rules/`, `standards/`, `plans/`, `cmake/`.
  - [x] Add `.gitkeep` placeholders for empty leaves.
  - [x] Add `.gitignore`, `.gitattributes`, `.editorconfig`, `.clang-format`.
  - [x] Add Python cache/venv ignore rules and LF line-ending policy.
- **Deliverables:** directory skeleton and hygiene files.
- **Evidence:** `find` tree, `git status`, diff review.
- **Exit criteria:** structure matches the target layout; no generated output
  is tracked.
- **Status:** Done.

### Phase P2 — Architecture and roadmap documentation

- **Objective:** document architecture, dependencies, HAL contract, build
  direction, layout, workflow, decisions, and stable roadmap.
- **Entry criteria:** P1 exit.
- **Work breakdown:**
  - [x] Add Documents 01–07 (architecture through decision log).
  - [x] Add Documents 08 roadmap with M0–M10, dependencies, exit criteria, and
        open decisions.
  - [x] Keep live status and plan paths out of official docs.
  - [x] Document CubeIDE → Keil → CMake direction (D-013) and `master` trunk
        (D-014).
  - [x] Update repository layout to include Python tooling files.
- **Deliverables:** Documents baseline and stable roadmap.
- **Evidence:** document index, relative links, decision entries.
- **Exit criteria:** docs are internally consistent and official-to-plan policy
  is respected.
- **Status:** Done.

### Phase P3 — Rules, standards, and agent guidance

- **Objective:** define mandatory rules and detailed engineering standards.
- **Entry criteria:** architecture direction from P2 is available.
- **Work breakdown:**
  - [x] Add team-loop, plan, documentation, architecture, coding, and build
        rules.
  - [x] Add C, HAL, error, Doxygen, CMake, and Git standards.
  - [x] Add `AGENTS.md` operational guidance and change-reporting format.
  - [x] Define plan lifecycle: plan first, merge or formal close, cleanup.
- **Deliverables:** rules/, standards/, AGENTS.md.
- **Evidence:** rules index, cross-document consistency review.
- **Exit criteria:** rules and standards cover architecture, implementation,
  review, build, Git, and plan lifecycle.
- **Status:** Done.

### Phase P4 — Build and Python tooling scaffolding

- **Objective:** add unvalidated build scaffolding and runnable documentation
  tooling without claiming firmware build capability.
- **Entry criteria:** P3 exit for rule references.
- **Work breakdown:**
  - [x] Add top-level `CMakeLists.txt` with no firmware target.
  - [x] Add GCC Arm and experimental ARMClang toolchain files.
  - [x] Add `pyproject.toml`/`uv.lock` for host-side Python tools.
  - [x] Add `Tools/check_docs.py` and its README.
  - [x] Add `framework_headers` to the planned CMake target model.
- **Deliverables:** build/tool scaffolding and docs checker.
- **Evidence:** tool source, `python Tools/check_docs.py` and `uv run` output.
- **Exit criteria:** checker runs; no firmware build is implied or claimed.
- **Status:** Done.

### Phase P5 — Final evidence, review, and audit

- **Objective:** verify the complete M0 tree, record review/audit evidence, and
  prepare formal closure.
- **Entry criteria:** P0–P4 deliverables exist.
- **Work breakdown:**
  - [x] Run the documentation checker and diff hygiene checks.
  - [x] Record scope limits: checker PASS is not whole-M0 proof.
  - [x] Record solo self-review vs independent review.
  - [x] Record review evidence and audit decision in this plan.
  - [x] Record final audit result and plan-first commit series.
  - [ ] Maintainer sign-off / formal close.
  - [ ] Delete this plan only after merge or formal close.
- **Deliverables:** evidence record and audit decision.
- **Evidence:** commands and outputs below; plan-first commit series; merge
  record.
- **Exit criteria:** audit PASS, merge into `master`, and formal close.
- **Status:** Done.

## 5. Stage gates

Every phase passes research → planning → implement → review → audit. M0 uses
the detailed gate definitions in [STAGES.md](STAGES.md).

| Stage     | M0 evidence                                                        |
| --------- | ------------------------------------------------------------------ |
| Research  | Repository/tool inspection, architecture reading, constraints      |
| Planning  | This phase plan, scope, deliverables, evidence plan                |
| Implement | Phase deliverables and commits                                     |
| Review    | Checker/diff evidence, consistency review, solo self-review record |
| Audit     | Audit record with PENDING/PASS/RETURN decision                     |

## 6. Deliverables and acceptance criteria

Deliverables:

- Repository tree matching the documented target layout.
- `README.md`, `AGENTS.md`, `Documents/`, `rules/`, `standards/`, `plans/`.
- CMake/toolchain scaffolding.
- Stable roadmap at `Documents/08-roadmap.md`.
- Documentation checker and Python tooling project.
- No production firmware code.

Acceptance criteria:

1. Every planned directory/file exists or is explicitly future work.
2. Relative documentation links resolve.
3. No official file links to or hardcodes a specific path under `plans/`.
4. No official file records current task status, gate status, active branch, or
   trunk state.
5. The roadmap remains valid without any task plan present.
6. Rules and standards are internally consistent.
7. No build output, binary, secret, or IDE-local file is introduced.
8. The branch/trunk state is recorded in this task plan.
9. Commit evidence is recorded if commits are authorized; otherwise the clean
   diff and pending state are recorded.
10. The audit record is complete.

## 7. Evidence plan and current evidence

Planned checks:

- `python Tools/check_docs.py` and `uv run python Tools/check_docs.py`.
- `git diff HEAD --check`.
- Markdown fence balance and trailing-whitespace scan.
- Manual official/plan policy review beyond the checker.
- Commit series inspection before merge.

Current evidence:

- Docs checker: 30 Markdown files, 208 relative links, 0 broken, 0
  plan-policy violations.
- `git diff HEAD --check`: clean.
- No firmware build or host test exists yet; tooling caveat recorded.
- CMake is not installed on the current machine; scaffolding is unvalidated.
- Git state: plan-first commit series; no tag is created.

## 8. Risks, rollback, and dependencies

Risks:

- Docs/plan lifecycle drift: controlled by RP rules and the checker.
- Stale status in official docs: checked before audit.
- Accidental build artifacts or Python caches: covered by `.gitignore`.
- Commit ordering can drift from the plan: verify plan-first ordering and
  re-run checks before merge.
- Checker PASS is not full M0 proof: the audit record states its scope
  explicitly.

Rollback:

- All changes are in Git; split commits can be inspected and reverted before
  merge. No hardware or firmware state is changed by M0.

Dependencies:

- Maintainer decision on trunk (`master`, D-014).
- Maintainer authorization for commits, tag, and merge.

## 9. Decisions and open questions

- D-013: STM32CubeIDE transitional; Keil target; CMake long-term.
- D-014: `master` is the stable trunk.
- No local open decision is required for M0 closure.
- M1 decisions remain in the roadmap open-decision table.

## 10. Review focus

Review and audit verify:

- repository structure and target layout;
- architecture, rules, standards, and roadmap consistency;
- separation of official docs from task plans;
- relative links, plan-policy rules, fences, and whitespace;
- absence of build output, secrets, and IDE-local files;
- commit ordering: plan first, implementation commits after;
- evidence completeness and the final audit decision.

## 11. Audit record

- Date: 2026-12-13
- Auditor: Claude Code (solo self-audit, requested by the maintainer)
- Review type: solo self-audit (not independent)
- Acceptance criteria: pass
- Link/format evidence: `python Tools/check_docs.py` — 30 files, 208 links,
  0 broken, 0 plan-policy violations; `git diff HEAD --check` clean; fences and
  whitespace pass
- Checker scope note: the checker pass covers link integrity and the
  official/plan policy only. It does not by itself prove every M0 acceptance
  criterion.
- Build/test evidence: not applicable; no firmware targets yet
- Documentation updated: yes
- Branch/trunk decision: `Initial` merges into `master`; `master` is the
  stable trunk (D-014)
- Commit state: plan-first commit series; merge pending
- Independent review: not performed; this is a solo self-audit
- Formal close: pending merge into `master`
- Plan cleanup: pending formal close
- Result: **PASS — solo self-audit; formal close pending merge into `master`**

### Final sign-off checklist

- [x] Repository structure and target layout documented.
- [x] Architecture, rules, and standards internally consistent.
- [x] Stable roadmap separated from transient task plans.
- [x] Relative links, fences, and whitespace checks pass.
- [x] No official file links to or hardcodes a specific plan path.
- [x] No official file records live task status, branch, or trunk state.
- [x] Roadmap valid without any task plan.
- [x] No build output, binary, secret, or IDE-local file introduced.
- [x] Branch/trunk state recorded in this task plan.
- [x] Maintainer authorized final audit, commit split, and merge into `master`.
- [x] Audit result changed from PENDING to PASS.
- [x] Plan-first commit series created; hashes reported in the task summary.
- [ ] Formal close and plan cleanup after merge.

## 12. Lifecycle and exit actions

1. The plan is the first commit; implementation commits follow.
2. Confirm acceptance criteria and evidence.
3. Record split-commit hashes and merge into `master`.
4. Merge into `master`; formal close follows the merge.
5. Delete only this plan directory after merge/formal close; leave branch
   deletion to the user.
6. Create the M1 task plan and branch only after M0 PASS.
