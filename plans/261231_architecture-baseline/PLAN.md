# M4-D Production Architecture Baseline Task Plan

- **Plan ID:** `261231_architecture-baseline`
- **Task:** Establish the production Portable Embedded Software Platform architecture baseline and canonical `Documents/Architecture/` documentation set, closing the OS Interface revision gating conditions without changing production code.
- **Status:** Active — P0 research drafted in RESEARCH.md; decision approval and prerequisite branch merge pending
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
    mapping, capability/build validation, and Unit/Contract/Integration test
    strategy are recorded.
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
  the five Architecture documents, with redirects/link updates across
  `Documents/`, `rules/`, `standards/`, `README.md`, and `AGENTS.md`.
- Updated roadmap/OD-13/OD-14 references, M4-D gate wording, build-configuration
  and test-strategy requirements (documentation only; no build targets/tests
  implemented here).

Explicitly deferred / out of scope:

- Implementing OS Interface headers/adapters, FreeRTOS/TizenRT/ESP-IDF support,
  bare-metal OS backend code, or the TIM5 timebase backend (M5-A/M7/M9 tasks).
- Runtime scheduler/watchdog/OTA implementation, communication HAL work,
  build/CMake/IDE target changes, or `Tests/Contract/` executable tests.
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
    Unit/Contract/Integration testing strategy.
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
| P0 | Research, decision resolution, and migration/crosswalk design | All M4-D conditions C1–C5 have approved resolutions; doc/ADR/rule/test maps ready | In progress |
| P1 | Write the five canonical `Documents/Architecture/` documents | 5 docs complete, self-contained, link-clean | Planned |
| P2 | Migrate legacy docs, rules, standards, README/AGENTS/roadmap links; verify one source of truth | No duplicate/contradictory official statements; check_docs/diff checks pass | Planned |
| P3 | Independent review, audit, plan cleanup, and merge decision | Review/audit PASS; only this plan removed before merge; branch left intact | Planned |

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
  - [ ] Confirm mainline branch base once `feature/platform-timebase` is
    merged; record any rebase/merge prerequisite.
  - [x] Obtain explicit maintainer acceptance of D-037/D-038/D-039: accepted
    2026-12-31 on `feature/platform-timebase`; promoted Proposed -> Accepted,
    D-028 wording and HAL/error timeout standards updated; this branch rebased
    on `2f27b71`.
  - [ ] Decide the bare-metal OS Time vs hardware timebase composition seam
    (C2): compare (a) platform-owned hardware timebase implements OS Interface
    Time ops directly as the bare-metal backend, (b) generic bare-metal OS
    backend receives an injected portable time-source ops/context from
    composition, (c) approved integration adapter depends on both platforms.
    Select one, define dependency-matrix/layout/header visibility/type
    ownership/test implications.
  - [ ] Decide OS Interface prefix/module/capability representation (for
    example `OS_*` vs `FW_OS_*`, module set, compile-time/static capability
    declaration), public vs private SDK-header rules for OS adapters, and
    `Platform/OS/<ENV>/` plus `Platform/Integrations/<SDK>/` layout.
  - [ ] Decide Manager access path to M6 watchdog/reset-cause (Device API,
    Common contract, or narrow injected service; C3) and exact OS Interface
    mechanism vs Manager policy boundary (queues, timers, events, executor,
    deferred-work/periodic-job policy, callback/ISR/blocking semantics).
  - [ ] Design ADR/decision crosswalk (C4): map 12 ADR topics to existing
    D-001..D-039 and new proposed D-040+ entries; record D-037 evolution of
    D-024 and D-023 timestamp option; preserve D-xxx IDs as canonical and avoid
    duplicating a second decision log.
  - [ ] Design documentation migration map: old `01-architecture.md`,
    `02-layer-dependencies.md`, `03-hal-design.md`, `07-decision-log.md` to new
    five Architecture documents; redirect/link strategy; impact list across
    `Documents/`, `rules/`, `standards/`, `README.md`, `AGENTS.md`,
    `plans/README.md`.
  - [ ] Map production requirements PR-01..PR-12 to existing CR/AR/BR/DR rules
    and identify any new mandatory rule file/IDs; define Unit/Contract/
    Integration test strategy and capability/build-configuration validation
    requirements.
  - [ ] Confirm C1 roadmap gate/dependencies, C5 OS handle invariants/
    composition flow updates, README diagram/layout consistency, and retained
    timebase hardware conditions.
- **Deliverables:** [RESEARCH.md](RESEARCH.md) decision-resolution notes;
  ADR/decision crosswalk; migration map; rule/test mapping; maintainer approval
  note.
- **Evidence/verification:** links to official docs, `python
  Tools/check_docs.py`, `git diff --check`; no code edits.
- **Exit criteria:** C1–C5 resolutions are explicit and approved; naming/layout
  and migration approach fixed; no unresolved open question blocks P1.
- **Status:** In progress.

### Phase P1 — Canonical Architecture documents

- **Objective:** write the five canonical `Documents/Architecture/` documents
  with consistent terminology and sources of truth.
- **Entry criteria:** P0 exit criteria met; maintainer approval of architecture
  decisions.
- **Work breakdown:**
  - [ ] Write `01-system-architecture.md`: five principles, layered + ports/
    adapters model, hardware vs OS axes, system context, composition root,
    portability matrix, capability-driven behavior, production contract
    expectations, repository layout overview.
  - [ ] Write `02-hardware-abstraction.md`: Hardware HAL contract anatomy,
    resource identity/config, ops/handle/binding, capability/NULL-op
    semantics, fakes/contract tests, HAL lifecycle, hardware backend layout;
    migrate/absorb hardware content from existing `03-hal-design.md` and
    `02-layer-dependencies.md`.
  - [ ] Write `03-os-abstraction.md`: OS Interface behavior contracts
    (Time, Critical Section, Task/Executor, Sync, Event, Queue, Timer,
    capability), bare-metal vs RTOS semantics/`NOT_SUPPORTED`, abstract
    behavior not vendor API, static allocation, public/private header rules,
    `Platform/OS` adapters / integration adapter exception, contract tests.
  - [ ] Write `04-execution-model.md`: Main/Task/ISR contexts, context/blocking/
    reentrancy/ISR matrix, initialization and lifecycle order (kernel init vs
    scheduler start), cooperative superloop/executor, RTOS task model,
    deferred ISR processing, timebase/timeouts, watchdog/reset-cause and
    update/recovery policy boundaries.
  - [ ] Write `05-architectural-decisions.md`: canonical ADR/decision index and
    crosswalk (ADR-01..12 ↔ D-xxx/new D-040+), decision status convention,
    rationale/consequences, D-024/D-023 evolution, open decisions OD-13/OD-14
    pointers; keep decision details non-duplicated with the official decision
    source.
- **Deliverables:** five Architecture documents.
- **Evidence/verification:** `python Tools/check_docs.py`, `git diff --check`,
  manual cross-reference/source-of-truth review.
- **Exit criteria:** five docs are complete, internally consistent, link-clean,
  and cover all P0-approved decisions; no production code changed.
- **Status:** Planned.

### Phase P2 — Documentation migration, rules, and consistency

- **Objective:** migrate/redirect legacy docs and align rules, standards,
  roadmap, layout, README/AGENTS with the new canonical Architecture set.
- **Entry criteria:** P1 exit criteria met.
- **Work breakdown:**
  - [ ] Migrate/redirect `Documents/01-architecture.md`,
    `Documents/02-layer-dependencies.md`, `Documents/03-hal-design.md`, and
    `Documents/07-decision-log.md` according to the P0 map; avoid duplicate
    statements (DR-05); update all internal links to canonical locations.
  - [ ] Update `Documents/04-build-system.md`, `05-repository-layout.md`,
    `06-development-workflow.md`, `08-roadmap.md`, `09-project-creation-guide.md`,
    `10-vendor-low-level-setup.md`, `Documents/README.md`, `README.md`, and
    `AGENTS.md` where architecture, layout, build-configuration, capability,
    or test-strategy references change.
  - [ ] Update `rules/architecture-rules.md`, `rules/coding-rules.md`,
    `rules/build-rules.md`, `rules/documentation-rules.md` (and add mapped
    production rule entries if approved) without renumbering existing rule IDs;
    document mapping from PR-01..PR-12.
  - [ ] Update `standards/hal-api-standard.md`, `standards/error-handling.md`,
    `standards/cmake-conventions.md`, and any other affected standard for OS
    Interface contracts, timeout/`FW_WAIT_FOREVER`, capability, and test tiers;
    do not duplicate the same requirement across docs (DR-05).
  - [ ] Update `Documents/08-roadmap.md`/OD-13/OD-14/M4-D dependencies and
    `Documents/05-repository-layout.md` target tree (`Framework/Inc/os/`,
    `Platform/OS/`, `Platform/Integrations/`, `Tests/Contract/`) as
    documentation only; do not create empty directories.
  - [ ] Run `python Tools/check_docs.py`, `git diff --check`, and repository
    static checks relevant to docs; verify no official file links to plans.
- **Deliverables:** migrated canonical docs, updated official/rules/standards,
  redirects/link updates, rule/test mapping evidence.
- **Evidence/verification:** check_docs output, diff check, manual link/source-
  of-truth audit, no duplicate decision entries.
- **Exit criteria:** all repository documentation is consistent with the five
  Architecture documents; no stale links or duplicate source of truth; no
  source/build changes.
- **Status:** Planned.

### Phase P3 — Review, audit, cleanup, and merge

- **Objective:** complete the team loop and close this task cleanly.
- **Entry criteria:** P1/P2 complete with evidence.
- **Work breakdown:**
  - [ ] Obtain independent senior architecture manager review of the complete
    five-doc/migration/rules diff; resolve blocking findings and record verdict.
  - [ ] Complete audit record tracing acceptance criteria to evidence.
  - [ ] Delete only this plan directory in a separate cleanup commit on the
    task branch; leave the branch intact; merge with `--no-ff` only after
    maintainer approval; push/tag only when authorized.
- **Deliverables:** review/audit record, cleanup commit, merge decision.
- **Evidence/verification:** check_docs/diff output, review record, audit
  record, final repository state.
- **Exit criteria:** audit PASS; no plan enters `master`; branch/tags handled
  per maintainer decision.
- **Status:** Planned.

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
2. C1–C5 review conditions are closed with explicit evidence; bare-metal OS
   Time seam, Manager watchdog/reset-cause path, OS Interface prefix/module/
   capability, public/private header rules, and D-024/D-023 crosswalk are
   documented and approved.
3. Dependency matrix, layout, type ownership, composition flow/invariants,
   AGENTS/README, and rules/standards are consistent with the Architecture set;
   no duplicate or contradictory source of truth remains.
4. 12-ADR crosswalk and PR-01..PR-12 rule mapping are complete, with no
   duplicate decision system or renumbered existing rule IDs.
5. `python Tools/check_docs.py`, `git diff --check`, and relevant static
   documentation checks pass; no official-to-plan links exist.
6. No production source, build configuration, vendor file, or firmware
   artifact changes; no unapproved push/tag/branch deletion/merge.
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
- Auditor: pending
- Review type: pending
- Rule/test evidence: pending
- Repository verification evidence: pending
- Commit/tag state: plan commit follows; implementation/cleanup/merge pending
- Result: **PENDING**
