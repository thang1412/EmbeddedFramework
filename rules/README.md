# Project Rules

Rules are **mandatory constraints** on the repository. Code, build files,
tests, and documentation must comply. A rule is not a suggestion and not a
style preference; detailed style lives in [../standards/](../standards/README.md).

## Language

- Rules use **MUST**, **MUST NOT**, **SHOULD**, and **MAY** as in RFC 2119.
- A deviation from a MUST requires an accepted decision-log entry and an end
  milestone. There are no permanent silent exceptions.
- Rule IDs are stable. Do not renumber an existing rule; deprecate it and add a
  replacement.

## Rule files

| File                                             | Scope                                                                 |
| ------------------------------------------------ | --------------------------------------------------------------------- |
| [team-loop.md](team-loop.md)                     | Task start, research → planning → implement → review → audit, pre-merge plan cleanup and verification gate |
| [plan-rules.md](plan-rules.md)                   | Detailed phase plans, official-doc separation, and cleanup lifecycle     |
| [documentation-rules.md](documentation-rules.md) | Current/future documentation, no change logs, one source of truth        |
| [architecture-rules.md](architecture-rules.md)   | Layers, dependency direction, platform isolation, composition         |
| [coding-rules.md](coding-rules.md)               | C11, memory, globals, status, ISR safety, warnings, public APIs        |
| [production-rules.md](production-rules.md)       | Production API contracts, capability and validation, testing tiers, traceability |
| [build-rules.md](build-rules.md)                 | Build-system independence, toolchains, checksums, bootloader artifacts, CI parity, pre-merge local + remote verification |

Related material:

- [../Documents/Architecture/01-system-architecture.md](../Documents/Architecture/01-system-architecture.md)
  — why the architecture is shaped this way and the single authoritative
  dependency matrix.
- [../Documents/Architecture/02-hardware-abstraction.md](../Documents/Architecture/02-hardware-abstraction.md)
  — Hardware HAL Interface contract anatomy and rules.
- [../Documents/Architecture/03-os-abstraction.md](../Documents/Architecture/03-os-abstraction.md)
  — OS Interface contracts, OS backends, and capabilities.
- [../Documents/Architecture/04-execution-model.md](../Documents/Architecture/04-execution-model.md)
  — execution contexts, initialization lifecycle, and timeouts.
- [../Documents/Architecture/05-architectural-decisions.md](../Documents/Architecture/05-architectural-decisions.md)
  — canonical architectural decision log.
- [../standards/README.md](../standards/README.md) — how to write compliant code.
- `plans/` — living plans; the active plan's own index provides current
  milestones and open decisions.

## Enforcement

| Mechanism                          | Status                                                        |
| ---------------------------------- | ------------------------------------------------------------- |
| Team-loop stage gates              | Active; evidence recorded in plan phase files                  |
| Pre-merge verification gate        | Active: BR-20/TL-08 require local verification and remote GitHub Actions success on the exact task-branch HEAD before merge; local-only waiver must be recorded |
| Task plan lifecycle                | Active; detailed plan first; delete only own plan before merge/at formal close |
| Code review checklist              | Active from the first code change                             |
| Architecture baseline and PR index | Active: five Architecture documents and `rules/production-rules.md`; review-enforced |
| CMake target include scoping       | Planned, M4; mechanically blocks forbidden framework includes |
| Forbidden-include / include-graph scan | Planned, M4, under `Tools/` and CI                        |
| Official-to-plan link check        | Active: `Tools/check_docs.py`; CI runs it when CI exists        |
| Host tests and target builds       | Planned, M4                                                   |
| Contract test suites               | Planned with each port implementation; backend support requires the shared suite (PR-09) |
| Static analysis (`clang-tidy`)     | Planned, M10                                                  |

A rule that cannot be checked mechanically is still binding. If a rule is
repeatedly violated because it is hard to check, improve the tooling or revise
the rule — do not ignore it.

## Changing a rule

1. Explain the problem the change solves.
2. Check whether an existing rule or standard already covers it.
3. Propose the smallest change; keep rule IDs stable.
4. Add or update the decision-log entry when the change affects architecture.
5. Update affected code and documentation in the same change set.
6. Obtain review before merging.

Rules may be stricter than current code only if the gap is recorded as debt in
the active plan under `plans/`. A rule must never describe behavior the project
has already decided to abandon.
