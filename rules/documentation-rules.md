# Documentation Rules

Documentation is part of the engineering contract. These rules apply to
README files, `Documents/`, `rules/`, `standards/`, `AGENTS.md`, and plan
documents.

## DR-01 — Describe the current or intended future state

Official documentation MUST describe:

- how the system works now;
- how it is intended to work at a named milestone;
- the rules that apply going forward.

Official documentation MUST NOT contain:

- change logs or review diaries;
- "previously / originally / revised / superseded" narratives;
- a list of findings that were incorporated;
- a diff or review artifact embedded as documentation.

Git history is the record of changes. This rule keeps documents from drifting
away from the present design and avoids conflicting timelines.

## DR-02 — Decisions are current statements

A decision entry states the decision that applies now, its rationale, and its
consequences. It does not narrate the drafting history or compare old wording.
When a decision changes, update the current decision or add a new decision that
states the current rule.

## DR-03 — Plans are dynamic working documents

Task plans under `plans/` are allowed to contain live status, phase status,
evidence, and audit state because they exist only during the task. They still
MUST NOT contain a change log, a review diary, or a historical diff artifact.

## DR-04 — Official docs and plans are separate

Official files MUST NOT link to or name a specific task-plan file. They may
refer to `plans/` as a directory. Plans may link to official docs and to each
other. See [plan-rules.md](plan-rules.md).

## DR-05 — One topic, one source of truth

Each durable requirement has one authoritative official location. Do not copy
the same rule into several docs where the copies can drift. Link to the source
instead.

## DR-06 — Documentation changes with the code

An interface, build behavior, or rule change updates its document in the same
change set. A stale document is a defect.

## DR-07 — Language, links, and checks

- Documentation and code identifiers are English.
- Relative Markdown links must resolve.
- Run `python Tools/check_docs.py` after documentation changes.
- Use the checked-in plan template for task plans; do not invent a flat
  checklist when a phase plan is required.

## DR-08 — Reviewable, not exhaustive

A document should be long enough to be actionable and short enough to be
reviewed. Prefer explicit contracts, tables, and examples over narrative
history.
