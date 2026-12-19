# Engineering Standards

Standards describe **how** code and changes are written. [Rules](../rules/README.md)
describe **what is mandatory**; [Documents](../Documents/README.md) explain
**why** the architecture works this way.

## Index

| Standard                                             | Covers                                                                 |
| ---------------------------------------------------- | ---------------------------------------------------------------------- |
| [c-coding-standard.md](c-coding-standard.md)         | C standard entry point and selector into `c/`                         |
| [c/](c/)                                            | Focused C standard topics; load only the one you need                  |
| [c/formatting.md](c/formatting.md)                   | C layout, files/headers, comments, includes, TAB alignment             |
| [c/naming.md](c/naming.md)                           | C file, function, type, macro, enum, guard, and variable naming        |
| [c/language.md](c/language.md)                       | C types, declarations, functions, statements, preprocessor             |
| [c/practices.md](c/practices.md)                     | Memory/error/concurrency practices, numeric literals, full example     |
| [c/checks.md](c/checks.md)                           | C definition of done, checker rules, commands, third-party scope       |
| [hal-api-standard.md](hal-api-standard.md)           | HAL interface anatomy, parameters, ownership, testing seam             |
| [error-handling.md](error-handling.md)               | Framework status type, propagation, validation, ISR errors             |
| [doxygen-comments.md](doxygen-comments.md)           | File/API documentation, tags, required contract notes                  |
| [cmake-conventions.md](cmake-conventions.md)         | Target structure, scoping, toolchains, tests, anti-patterns             |
| [git-workflow.md](git-workflow.md)                   | Branches, commit messages, atomic changes, tags, review                |

## Applicability

- All project-owned code MUST follow these standards.
- Third-party vendor files (recorded in `Platform/THIRD_PARTY.md`) keep their
  upstream style.
- A standard that conflicts with a rule: the rule wins. Fix the standard.

## Tooling source of truth

| Concern                 | Tool / file                                  |
| ----------------------- | -------------------------------------------- |
| C formatting            | [../Tools/standards/fmt_c_style.py](../Tools/standards/fmt_c_style.py) |
| Whitespace / encoding   | [../.editorconfig](../.editorconfig)         |
| Line endings            | [../.gitattributes](../.gitattributes)       |
| Ignored files           | [../.gitignore](../.gitignore)               |
| Build conventions       | [cmake-conventions.md](cmake-conventions.md) |
| C style checks          | [../Tools/standards/check_c_style.py](../Tools/standards/check_c_style.py) |

When this prose and a formatter disagree, the formatter output wins for
whitespace, and the prose wins for naming, ownership, and API design.

## Changing a standard

1. State the concrete problem and show a short before/after example.
2. Prefer the smallest change; do not reset the whole style.
3. Update the code and the standard in the same change set.
4. If the change affects an architecture boundary or a mandatory rule, add a
   decision-log entry.
5. Review before merge.

Standards are enforced by review first, then by automation. A standard that
cannot be followed in practice should be revised — not silently ignored.
