# M4-D Production Architecture Baseline Task Plan

- **Plan ID:** `261231_architecture-baseline`
- **Task:** Establish the production Portable Embedded Software Platform architecture baseline and canonical `Documents/Architecture/` documentation set, closing the OS Interface revision gating conditions without changing production code.
- **Status:** Active — Audit PASS for M4-D P1/P2 implementation; plan cleanup/merge pending prerequisite merge and maintainer approval
- **Owner:** maintainer
- **Task branch:** `docs/architecture-baseline` (rebased on `feature/platform-timebase` `2f27b71`; prerequisite branch holds accepted D-037/D-038/D-039 and roadmap M4-D; merge/rebase onto updated `master` after prerequisite merge)
- **Stable trunk:** `master` (SHA-256 object format; baseline commit `0d85740`)
- **Started:** 2026-12-31
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Research note:** [RESEARCH.md](RESEARCH.md)
- **Prerequisite task plan:** `feature/platform-timebase` plan under `plans/261230_platform-timebase/` (not on `master`)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

Formalize the production architecture direction — **hardware-independent
application, OS-independent application logic, platform-specific
implementation** — before OS Interface, M7-A, M9-B, or later product
implementation begins.

Success means:

- `Documents/Architecture/` contains the five canonical reviewed documents:
  1. `01-system-architecture.md`
  2. `02-hardware-abstraction.md`
  3. `03-os-abstraction.md`
  4. `04-execution-model.md`
  5. `05-architectural-decisions.md`
- The five guiding principles are explicit and enforced:
  hardware independence, OS independence, explicit composition,
  capability-driven behavior, and production contracts.
- Hardware HAL Interface and OS Interface are documented as independent ports;
  bare-metal is an official OS backend with explicit semantics/capabilities;
  RTOS environments (FreeRTOS/TizenRT/other) are execution-environment adapters
  under `Platform/OS/<ENV>/`; no RTOS/SDK headers or vendor APIs appear in
  `Framework/`.
- The M4-D gating conditions from independent senior review are closed:
  - M4-D milestone, dependencies, and exit criteria are in the stable roadmap
    (RP-02/RP-09) and M5-A P1/M7-A/M9-B depend on it;
  - the legal bare-metal OS Time vs Hardware timebase composition seam is
    decided and documented;
  - M7-A has a legal Manager path to M6 watchdog/reset-cause through a Device
    API/Common contract or approved injected service; OS mechanism vs Manager
    policy boundary is explicit;
  - D-037's evolution/supersession of D-024 wording and D-023 explicit
    timestamp option are recorded in the decision/ADR crosswalk;
  - OS handle binding/initialization/composition flow, invariants, AGENTS.md,
    and README diagram are consistent for both port families;
  - the 12-ADR/decision crosswalk, production requirements PR-01..PR-12 rule
    mapping, capability/build validation, and Unit/Contract/Platform/
    Integration test strategy are recorded.
- Existing architecture/decision documents are migrated/redirected with one
  source of truth; all repository links and documentation checks pass.
- No production source, build configuration, or firmware behavior is changed.

## 2. Scope and non-goals

In scope:

- Canonical production architecture documentation under `Documents/Architecture/`.
- Five guiding principles, two-port architecture (Hardware HAL + OS Interface),
  execution contexts (Main/Task/ISR), initialization lifecycle, capability
  declaration, explicit composition, ownership/concurrency/error contracts.
- Architecture decision/ADR crosswalk to existing D-001..D-039 and new D-040+
  proposals for OS Interface, execution model, capability, build configuration,
  and Manager/service boundaries.
- Production requirements PR-01..PR-12 mapped to mandatory rules (`rules/`) and
  standards; add missing rule entries with stable IDs without duplicating
  existing CR/AR/BR/DR rules.
- Target repository layout (`Framework/Inc/os/`, `Platform/OS/`,
  `Platform/Integrations/`, `Tests/Contract/`), OS Interface prefix/module
  naming recommendation, public vs private SDK-header visibility, type
  ownership, and dependency-matrix updates.
- Documentation migration map from `Documents/01-architecture.md`,
  `02-layer-dependencies.md`, `03-hal-design.md`, and `07-decision-log.md` to
  the five Architecture documents (05 is the single canonical full decision
  log; 01 holds the single authoritative dependency matrix), with concise
  redirect stubs and link updates across `Documents/`, `rules/`, `standards/`,
  `README.md`, `AGENTS.md`, `plans/README.md`, and `rules/README.md`.
- OS naming/tooling consistency updates: D-006/CR-16/naming standard,
  type-ownership/header tables, exported ops naming, and
  `Tools/standards/check_c_naming.py` allowlist + self-tests for `OS_*`.
- Updated roadmap/OD-13/OD-14 references, M4-D gate wording, build-configuration
  and test-strategy requirements (documentation only; no build targets/tests
  implemented here).

Explicitly deferred / out of scope:

- Implementing OS Interface headers/adapters, FreeRTOS/TizenRT/ESP-IDF support,
  bare-metal OS backend code, or the TIM5 timebase backend (M5-A/M7/M9 tasks).
- Runtime scheduler/watchdog/OTA implementation, communication HAL work,
  build/CMake/IDE target changes, or `Tests/Contract/` executable tests.
- Production C/platform/build source changes; only the Python naming-checker
  allowlist/self-tests needed to recognize `OS_*` are in scope in P2.
- Renaming existing `HAL_*`, `FW_*`, `Dev_*`, `Mng_*`, `App_*`, `BSP_*`
  identifiers or changing `FW_STATUS_NOT_SUPPORTED`.
- Creating empty `Framework/Inc/os/`, `Platform/OS/`, or `Tests/Contract/`
  directories before implementation tasks add real content.
- Choosing TizenRT target hardware or committing to unsupported ESP32-S3 port;
  OD-13 remains the decision record for that evaluation.

## 3. Inputs and prerequisites

- Governing rules/standards:
  - [rules/README.md](../../rules/README.md),
    [rules/team-loop.md](../../rules/team-loop.md),
    [rules/plan-rules.md](../../rules/plan-rules.md),
    [rules/documentation-rules.md](../../rules/documentation-rules.md),
    [rules/architecture-rules.md](../../rules/architecture-rules.md),
    [rules/coding-rules.md](../../rules/coding-rules.md),
    [rules/build-rules.md](../../rules/build-rules.md).
  - [Documents/08-roadmap.md](../../Documents/08-roadmap.md) (M4-D added;
    M5/M6/M7/M9/M10, OD-13/OD-14),
    [Documents/01-architecture.md](../../Documents/01-architecture.md),
    [Documents/02-layer-dependencies.md](../../Documents/02-layer-dependencies.md),
    [Documents/03-hal-design.md](../../Documents/03-hal-design.md),
    [Documents/05-repository-layout.md](../../Documents/05-repository-layout.md),
    [Documents/07-decision-log.md](../../Documents/07-decision-log.md),
    [standards/README.md](../../standards/README.md).
- Prerequisite accepted decisions on `feature/platform-timebase` (maintainer
  approved 2026-12-31; D-037/D-038/D-039 Accepted, D-028 and timeout standards
  updated):
  - D-037 (two portability axes; OS Interface first-class port; bare-metal
    official backend; 5 principles; TizenRT evaluation scope),
  - D-038 (OS Interface mechanisms vs Manager policy; M5/M6/M7/M9/M10 scope),
  - D-039 (OS Interface Time boundary, TIM5 hardware backend, timeout
    convention, D-028 clarification).
  - Plan/research under `plans/261230_platform-timebase/` (prerequisite branch
    only; not linked from official files).
- Senior architecture manager proposal/input from maintainer:
  - five principles (hardware independence, OS independence, explicit
    composition, capability-driven, production contracts);
  - target layered + ports/adapters architecture (Application, Manager, Device,
    Hardware HAL Interface, OS Interface, Common; hardware and OS backends
    independent; BSP; Projects composition);
  - 12 ADR topics (platform/OS independence, dependency direction, DI ops
    tables, OS abstraction subsystem, bare-metal official backend, execution
    model, static allocation, per-API thread safety, composition root,
    hardware/OS backend independence, build platform configuration, capability
    declaration);
  - production requirements PR-01..PR-12, initialization lifecycle, and
    Unit/Contract/Platform/Integration testing strategy.
- Independent review record:
  - `feature/platform-timebase` plan section 11 records verdict **APPROVED WITH
    CONDITIONS — architecture-baseline gated**, findings C1–C5 and retained
    timebase hardware approval; no production code/build/target tests run.
- Repository state: branch `docs/architecture-baseline` rebased on
  `feature/platform-timebase` `2f27b71`; `master` baseline `0d85740`; no
  production code changes in this task. A fresh BR-19 firmware baseline is not
  required until a later code/build task.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Research, decision resolution, and migration/crosswalk design | All M4-D conditions C1–C5 have approved resolutions; doc/ADR/rule/test maps ready | Done |
| P1 | Write the five canonical `Documents/Architecture/` documents | 5 docs complete, self-contained, link-clean | Done |
| P2 | Migrate legacy docs, rules, standards, README/AGENTS/roadmap links; verify one source of truth | No duplicate/contradictory official statements; check_docs/diff checks pass | Done |
| P3 | Independent review, audit, plan cleanup, and merge decision | Review/audit PASS; only this plan removed before merge; branch left intact | In progress |

### Phase P0 — Research, decision resolution, and migration design

- **Objective:** resolve architecture choices and document migration before
  writing the five canonical documents; close reviewer gating conditions.
- **Entry criteria:** branch created from prerequisite commit; roadmap M4-D
  exists; D-037/D-038/D-039 accepted on the prerequisite branch.
- **Work breakdown:**
  - [x] Create branch and commit this plan first.
  - [x] Complete P0 option analysis in [RESEARCH.md](RESEARCH.md) covering C2
    bare-metal Time seam, OS Interface prefix/module/capability, C3 Manager
    watchdog path/OS policy boundary, C4 ADR/decision crosswalk D-040..D-044,
    C5 migration map, PR-01..PR-12 rules, test tiers, and build capability
    validation.
  - [x] Resolve P0 review conditions F1–F5 in RESEARCH.md/PLAN.md: canonical
    full decision log in 05 (07 redirect stub), bare-metal Critical Section
    injected primitive seam, single build-visible capability header/descriptor,
    single authoritative dependency matrix with provider/adapter rows, and
    OS naming/tooling migration list.
  - [ ] Confirm mainline branch base once `feature/platform-timebase` is
    merged; record any rebase/merge prerequisite.
  - [x] Obtain explicit maintainer acceptance of D-037/D-038/D-039: accepted
    2026-12-31 on `feature/platform-timebase`; promoted Proposed -> Accepted,
    D-028 wording and HAL/error timeout standards updated; this branch rebased
    on `2f27b71`.
  - [x] Approve A1–A10 recommendations in RESEARCH.md (OS Interface prefix/
    modules/capability, C2 Time + Critical Section injected seams, C3 Device
    Manager watchdog path/OS policy boundary, C4 canonical decision/ADR
    crosswalk D-040..D-044, C5 migration/matrix map, PR rules/tests/build
    capability validation) and record any amendments: maintainer instructed
    full M4-D completion on 2026-12-31.
  - [x] Keep D-xxx canonical in `05-architectural-decisions.md` (07 redirect
    stub); record D-037 evolution of D-024 and D-023 timestamp option; allocate
    D-040..D-044 scopes without overlap.
  - [x] Confirm OS Interface prefix/tooling updates and `Platform/OS`/
    `Platform/Integrations` layout; define single authoritative dependency
    matrix provider/adapter rows in 01.
  - [x] Confirm production requirements PR-01..PR-12 mapping index
    (`rules/production-rules.md` added to `rules/README.md`), four test tiers,
    and build configuration/capability single-source validation contract.
  - [x] Confirm C1 roadmap gate/dependencies, C5 OS handle invariants/
    composition flow updates, README diagram/layout consistency, and retained
    timebase hardware conditions.
- **Deliverables:** [RESEARCH.md](RESEARCH.md) decision-resolution notes;
  ADR/decision crosswalk; migration map; rule/test mapping; maintainer approval
  note.
- **Evidence/verification:** links to official docs, `python
  Tools/check_docs.py`, `git diff --check`; no code edits.
- **Exit criteria:** C1–C5 resolutions are explicit and approved; naming/layout
  and migration approach fixed; no unresolved open question blocks P1.
- **Status:** Done.

### Phase P1 — Canonical Architecture documents

- **Objective:** write the five canonical `Documents/Architecture/` documents
  with consistent terminology and sources of truth.
- **Entry criteria:** P0 exit criteria met; maintainer approval of architecture
  decisions.
- **Work breakdown:**
  - [x] Write `01-system-architecture.md`: five principles, layered + ports/
    adapters model, hardware vs OS axes, system context, composition root,
    portability matrix, **single authoritative full dependency matrix** with
    provider/adapter rows, capability-driven behavior, production contract
    expectations, repository layout overview.
  - [x] Write `02-hardware-abstraction.md`: Hardware HAL contract anatomy,
    resource identity/config, ops/handle/binding, capability/NULL-op
    semantics, fakes/contract tests, HAL lifecycle, hardware backend layout;
    links to the authoritative dependency matrix in 01; absorb hardware content
    from old `03-hal-design.md`/`02-layer-dependencies.md`.
  - [x] Write `03-os-abstraction.md`: OS Interface behavior contracts
    (Time, Critical Section, Task/Executor, Sync, Event, Queue, Timer,
    capability), bare-metal vs RTOS semantics/`NOT_SUPPORTED`, abstract
    behavior not vendor API, static allocation, injected bare-metal Time +
    Critical Section primitive seams, single build-visible capability header/
    descriptor, public/private SDK-header rules, `Platform/OS` adapters /
    integration adapter exception, OS contract tests, mechanism vs policy
    boundary; links to matrix in 01.
  - [x] Write `04-execution-model.md`: Main/Task/ISR contexts, context/blocking/
    reentrancy/ISR matrix, initialization and lifecycle order (kernel init vs
    scheduler start), cooperative superloop/executor, RTOS task model,
    deferred ISR processing, timebase/timeouts, watchdog/reset-cause and
    update/recovery policy boundaries, callback/ISR/blocking semantics.
  - [x] Write `05-architectural-decisions.md`: **single canonical full decision
    log** (D-001..D-044 entries) + ADR-01..12 crosswalk/index, status
    convention, rationale/consequences, D-024/D-023 evolution, OD-13/OD-14
    pointers; old `07-decision-log.md` becomes concise redirect stub.
- **Deliverables:** five Architecture documents.
- **Evidence/verification:** `python Tools/check_docs.py`, `git diff --check`,
  manual cross-reference/source-of-truth review.
- **Exit criteria:** five docs are complete, internally consistent, link-clean,
  and cover all P0-approved decisions; no production code changed.
- **Status:** Done.

### Phase P2 — Documentation migration, rules, and consistency

- **Objective:** migrate/redirect legacy docs and align rules, standards,
  roadmap, layout, README/AGENTS with the new canonical Architecture set.
- **Entry criteria:** P1 exit criteria met.
- **Work breakdown:**
  - [x] Migrate/redirect `Documents/01-architecture.md`,
    `Documents/02-layer-dependencies.md`, `Documents/03-hal-design.md`, and
    `Documents/07-decision-log.md` to concise redirect stubs according to the
    P0 map; 05 holds canonical full decision log, 01 holds single authoritative
    dependency matrix; update all internal links to canonical locations.
  - [x] Update `Documents/04-build-system.md`, `05-repository-layout.md`,
    `06-development-workflow.md`, `08-roadmap.md`, `09-project-creation-guide.md`,
    `10-vendor-low-level-setup.md`, `Documents/README.md`, `README.md`, and
    `AGENTS.md` where architecture, layout, build-configuration, capability,
    or test-strategy references change; update README layout tree with planned
    `Framework/Inc/os/`, `Platform/OS/`, `Platform/Integrations/`,
    `Tests/Contract/` without creating empty dirs.
  - [x] Update `rules/architecture-rules.md`, `rules/coding-rules.md`,
    `rules/build-rules.md`, `rules/documentation-rules.md` and add
    `rules/production-rules.md` as PR-01..PR-12 mapping/index with only missing
    normative requirements plus `rules/README.md` index; update AR-01 for
    provider/adapter rows, CR-16/D-006 for `OS_*` prefix; do not renumber
    existing rule IDs.
  - [x] Update `standards/hal-api-standard.md`, `standards/error-handling.md`,
    `standards/cmake-conventions.md`, `standards/c/naming.md`, and any other
    affected standard for OS Interface contracts, timeout/`FW_WAIT_FOREVER`,
    capability single-source validation, and four test tiers; update
    type-ownership/header tables and exported ops naming; do not duplicate the
    same requirement across docs (DR-05).
  - [x] Update `Tools/standards/check_c_naming.py` allowlist/rules and
    self-tests for `OS_*` prefix; run Python checker tests; verify no existing
    naming behavior regresses.
  - [x] Update `Documents/08-roadmap.md`/OD-13/OD-14/M4-D dependencies and
    `Documents/05-repository-layout.md` target tree as documentation only;
    update `plans/README.md` references from `07-decision-log.md` to canonical
    decision document.
  - [x] Run `python Tools/check_docs.py`, `git diff --check`, and repository
    static checks relevant to docs/tooling; verify no official file links to
    plans and no duplicate matrix/decision content.
- **Deliverables:** migrated canonical docs, updated official/rules/standards,
  redirects/link updates, rule/test mapping evidence.
- **Evidence/verification:** check_docs output, diff check, manual link/source-
  of-truth audit, no duplicate decision entries.
- **Exit criteria:** all repository documentation is consistent with the five
  Architecture documents; no stale links or duplicate source of truth; no
  source/build changes.
- **Status:** Done.

### Phase P3 — Review, audit, cleanup, and merge

- **Objective:** complete the team loop and close this task cleanly.
- **Entry criteria:** P1/P2 complete with evidence.
- **Work breakdown:**
  - [x] Obtain independent senior architecture manager review of the complete
    five-doc/migration/rules diff; resolve blocking findings and record verdict.
  - [x] Complete audit record tracing acceptance criteria to evidence.
  - [ ] Delete only this plan directory in a separate cleanup commit on the
    task branch; leave the branch intact; merge with `--no-ff` only after
    maintainer approval; push/tag only when authorized.
- **Deliverables:** review/audit record, cleanup commit, merge decision.
- **Evidence/verification:** check_docs/diff output, review record, audit
  record, final repository state.
- **Exit criteria:** audit PASS; no plan enters `master`; branch/tags handled
  per maintainer decision.
- **Status:** In progress.

## 5. Stage gates

Every phase follows `Research -> Planning -> Implement -> Review -> Audit` from
[../../rules/team-loop.md](../../rules/team-loop.md). Architecture-level
changes require maintainer approval before implementation; the M4-D baseline
gate must pass before M5-A P1, M7-A, or M9-B implementation.

| Gate         | Required output                                              | Evidence                                      |
| ------------ | ------------------------------------------------------------ | --------------------------------------------- |
| Task start   | Branch/plan first commit; prerequisite recorded              | This plan commit on `docs/architecture-baseline` |
| Research     | Rules, proposal, review findings, code/docs inventory read   | PLAN.md sections 3 and P0                     |
| Planning     | C1–C5 resolutions, ADR/migration/rule/test maps approved     | P0 approval note + decision log               |
| Implement    | Five Architecture docs + migrations/rules/docs complete      | Diff, check_docs, diff check                  |
| Review       | Independent review findings resolved/deferred; review record | Review record in this plan                    |
| Audit        | Acceptance criteria traced to evidence                       | Audit record in this plan                     |
| Plan cleanup | Only this plan deleted before merge                          | Separate cleanup commit on task branch        |
| Merge        | Maintainer-approved `--no-ff` merge; branch left intact      | Merge commit; tags/push only if authorized    |

## 6. Deliverables and acceptance criteria

Deliverables:

- Five canonical `Documents/Architecture/` documents.
- Decision/ADR crosswalk and production-rule/test mapping.
- Migrated/redirected legacy architecture/decision docs and updated official,
  rules, standards, README, AGENTS references.
- Review/audit record and clean task branch ready for merge decision.

Acceptance criteria:

1. Five Architecture documents exist, are self-contained, link-clean, and
   describe the five principles, two independent ports, bare-metal official
   backend, capability-driven behavior, production contracts, execution model,
   lifecycle, and test strategy.
2. C1–C5 and P0 review conditions F1–F5 are closed with explicit evidence:
   canonical full decision log in 05 (07 redirect stub), bare-metal Time +
   Critical Section injected seams, single build-visible capability source,
   single authoritative dependency matrix with provider/adapter rows, Manager
   watchdog/reset-cause Device path, and OS naming/tooling updates.
3. Dependency matrix, layout, type ownership, composition flow/invariants,
   AGENTS/README, and rules/standards are consistent with the Architecture set;
   no duplicate or contradictory source of truth remains; four test tiers
   (Unit/Contract/Platform/Integration) align across docs.
4. 12-ADR crosswalk, D-040..D-044 scope allocation, and PR-01..PR-12
   mapping/index are complete, with no duplicate decision system or renumbered
   existing rule IDs; `rules/production-rules.md` is indexed in
   `rules/README.md`.
5. `python Tools/check_docs.py`, `git diff --check`, naming checker self-tests,
   and relevant static documentation checks pass; no official-to-plan links
   exist.
6. No production source, build configuration, vendor file, or firmware
   artifact changes; only approved Python naming-tool updates; no unapproved
   push/tag/branch deletion/merge.
7. Independent review and audit PASS; only this plan is deleted before merge.

What must not happen:

- Implementing OS Interface code/adapters, runtime/watchdog/OTA, communication
  HAL, build targets, or tests in this task.
- Treating any new M4-D decisions as accepted without maintainer approval
  (D-037/D-038/D-039 are already Accepted on the prerequisite branch).
- Creating a second parallel decision log or duplicating requirements across
  multiple official documents in contradictory wording.
- Renaming existing public APIs/prefixes (`HAL_*`, `FW_*`,
  `FW_STATUS_NOT_SUPPORTED`) without an explicit decision.
- Copying vendor/TizenRT source into the repository or assuming ESP32-S3
  TizenRT support.
- Committing plans into `master`, modifying vendor files, or changing CI/build
  behavior.

## 7. Evidence plan

- `python Tools/check_docs.py`: all Markdown links valid, no official-to-plan
  links, plan policy clean.
- `git diff --check`: whitespace clean; `.gitattributes` line-ending policy
  respected.
- Manual source-of-truth audit: one canonical location per architecture topic;
  decision IDs/crosswalk traceable; PR/rule mapping complete.
- Rule/standard review: no conflicting CR/AR/BR/DR statements; existing IDs
  preserved.
- Independent senior architecture manager read-only review and recorded verdict.
- No build/test/hardware execution is required for this documentation-only
  task; if any source/build file is accidentally touched, stop and re-plan.

## 8. Risks, rollback, and dependencies

- **Prerequisite branch risk:** D-037/D-038/D-039 are Accepted on
  `feature/platform-timebase` `2f27b71`, but that branch is not yet merged to
  `master`; do not start M4-D doc migration against `master` until the
  prerequisite is merged or rebase/merge is recorded.
- **Branch stacking risk:** branch is based on `feature/platform-timebase`
  `2f27b71` because roadmap M4-D/revised decisions are not yet on `master`;
  record the dependency and rebase/merge after the prerequisite merges.
- **Decision-scope risk:** choosing OS Interface prefix/seam/Manager path is
  architecture-level; keep options and rationale in P0, get maintainer
  approval, and avoid inventing conflicting rules in later tasks.
- **Documentation duplication risk:** moving architecture content into five new
  docs can leave stale copies in old `Documents/01/02/03/07`; use explicit
  migration/redirect and source-of-truth audit.
- **Link/reference risk:** many files link to `07-decision-log.md`/architecture
  docs; update all links and run `check_docs` after migration.
- **Scope-creep risk:** architecture baseline is documentation/decisions only;
  implementation belongs to M5-A P1/P2, architecture baseline follow-up
  implementation tasks, M7, M9, M10.
- **Rollback:** documentation-only commits can be reverted per commit; no
  production code or vendor files affected; no build artifacts created.
- **Dependencies:** D-037/D-038/D-039 accepted; maintainer approval of new
  M4-D architecture decisions; prerequisite `feature/platform-timebase` branch
  merge; existing static checkers and docs tooling.

## 9. Plan maintenance and lifecycle

- This plan is the first commit of `docs/architecture-baseline`; implementation
  commits follow it.
- Status and audit are updated at phase boundaries with concrete evidence.
- Durable decisions are promoted to official docs/decision log before cleanup.
- After audit PASS and maintainer approval of merge/formal close, delete only
  this plan directory in a separate cleanup commit on the task branch; never
  delete another task's plan or the branch. Tags, pushes, and history changes
  require explicit authorization.

## 10. Audit record

- Date: 2026-12-31
- Auditor: independent senior embedded firmware architecture manager
- Review type: independent read-only review/audit — APPROVED, Audit PASS for
  M4-D P1/P2 documentation/tooling implementation
- Rule/test evidence: `python Tools/check_docs.py` (72 Markdown files, 554
  relative links, 0 broken, 0 plan-policy violations); `git diff --check`
  clean; `python -m unittest discover -s Tools/standards -p "test_*.py"` (86
  tests OK); `check_c_naming.py` (71 files, 0 violations);
  `check_c_style.py` (71 files, 0 violations); migrated D-001..D-039 content
  verified (link-only updates); see section 11.
- Repository verification evidence: five canonical Architecture docs,
  redirect stubs, rules/standards/tooling/README/AGENTS/plans updates present;
  no production C/build/firmware changes; no builds/target tests run
  (documentation/tooling-only task). Prerequisite
  `feature/platform-timebase` `2f27b71` is not merged to `master`; this
  branch remains stacked on it.
- Commit/tag state: implementation changes to be committed in logical follow-up
  commits on `docs/architecture-baseline`; plan cleanup and merge not yet
  authorized/performed.
- Result: **PASS** for M4-D P1/P2 implementation; plan cleanup/merge remains
  pending prerequisite merge and maintainer approval.

## 11. Review record

### Independent Review Record (M4-D Architecture Baseline P0)

- Date: 2026-12-31
- Reviewer: independent senior embedded firmware architecture manager
  (read-only review)
- Scope: `docs/architecture-baseline` `d0afb7d` (rebased on
  `feature/platform-timebase` `2f27b71`); `plans/261231_architecture-baseline/
  {PLAN.md,RESEARCH.md,STAGES.md}`; accepted D-037/D-038/D-039; roadmap M4-D;
  referenced architecture/rules/standards docs. No production code/build
  changes.
- Verification: `git diff`/`status`; `python Tools/check_docs.py` (66 Markdown
  files, 320 relative links, 0 broken, 0 plan-policy violations);
  `git diff --check` clean; D-037/D-038/D-039 and D-028/timeout standards
  verified; no builds/flashes/target tests run (documentation-only task).
- Decision verdicts: A1–A4 APPROVE WITH CONDITIONS; A5–A6 APPROVE; A7–A10
  APPROVE WITH CONDITIONS.
- Verdict: **APPROVED WITH CONDITIONS**.
- Conditions (resolved in RESEARCH.md/PLAN.md after review):
  1. F1 canonical decision/ADR source: `05-architectural-decisions.md` is the
     single canonical full decision log + ADR crosswalk; old `07` becomes a
     concise redirect stub; D-040..D-044 scopes allocated without overlap.
  2. F2 bare-metal Critical Section injected primitive seam defined analogous
     to injected Time source, with provider/adapter rows, or explicit
     capability/NOT_SUPPORTED limits.
  3. F4 single authoritative dependency matrix in `01-system-architecture.md`
     with platform provider row and OS backend public/private SDK-header rules;
     update AR-01 and verify build isolation.
  4. F3 single build-visible capability header/mask source shared by configure/
     build validation and runtime descriptor; contract tests verify declared
     bits vs NULL-op/NOT_SUPPORTED behavior.
  5. F5 OS_* naming/tooling updates across D-006/CR-16/naming standard/type
     ownership/ops naming/`Tools/standards/check_c_naming.py` + self-tests.
  6. Minor consistency: four test tiers Unit/Contract/Platform/Integration
     aligned across roadmap/PR-09/PLAN; `rules/production-rules.md` added to
     `rules/README.md` as mapping/index; STAGES base commit fixed;
     `plans/README.md` canonical decision-doc link update in P2.
- Status: all F1–F5 conditions are reflected in RESEARCH.md and PLAN.md P0/P1/
  P2 work breakdown; P0 exit/P1 implementation remains gated on maintainer
  approval of A1–A10 and prerequisite branch merge. Audit remains PENDING.


### Independent Review / Audit Record (M4-D P1/P2 — final)

- Date: 2026-12-31
- Reviewer: independent senior embedded firmware architecture manager
  (read-only review/audit)
- Scope: `docs/architecture-baseline` working tree on `d68b4f4`/`d29e498`
  (stacked on `feature/platform-timebase` `2f27b71`):
  `Documents/Architecture/01-05`, legacy redirect stubs,
  rules/standards/tooling, README/AGENTS/plans/repository-layout updates, and
  `plans/261231_architecture-baseline`.
- Verification: `python Tools/check_docs.py` (72 Markdown files, 554 relative
  links, 0 broken, 0 plan-policy violations); `git diff --check` clean; naming
  tests 86/86 OK; `check_c_naming.py` 71 files 0 violations;
  `check_c_style.py` 71 files 0 violations; migrated D-001..D-039 content
  verified (link-only updates); no production C/build/firmware changes, no
  builds/target tests run.
- Prior findings closure: B1 resolved with portable `os_lifecycle.h` contract
  and consistent 9-step initialization order; B2 resolved by separating
  configure/build diagnostics from runtime `FW_Status_t` validation in PR-07;
  B3 resolved by provider capability leaf headers + derived generic BareMetal
  capability mask; B4 resolved by D-006 `OS_` update and AR-01/03/05/09/11/12
  alignment; B5 resolved by platform-private timebase/clock helper path for
  HAL backends.
- Verdict: **APPROVED**.
- Audit result: **PASS** for M4-D P1/P2 documentation/tooling implementation.
- Blocking findings: none remaining.
- Follow-up before cleanup/merge: keep plan until audit PASS + maintainer
  approval; delete only this plan directory in a separate cleanup commit on
  the task branch; leave branch intact; tags/push only if authorized.
  Prerequisite `feature/platform-timebase` (2f27b71) is not merged to master;
  docs/architecture-baseline is stacked on it. Merge the prerequisite first or
  record an approved rebase/stacked-merge sequence.
