# Engineering Standards

Standards describe **how** code and changes are written. [Rules](../rules/README.md)
describe **what is mandatory**; [Documents](../Documents/README.md) explain
**why** the architecture works this way.

## Index

| Standard                                             | Covers                                                                 |
| ---------------------------------------------------- | ---------------------------------------------------------------------- |
| [c-coding-standard.md](c-coding-standard.md)         | Formatting, naming, headers, types, statements, preprocessor            |
| [hal-api-standard.md](hal-api-standard.md)           | HAL interface anatomy, parameters, ownership, testing seam             |
| [error-handling.md](error-handling.md)               | Framework status type, propagation, validation, ISR errors             |
| [doxygen-comments.md](doxygen-comments.md)           | File/API documentation, tags, required contract notes                  |
| [cmake-conventions.md](cmake-conventions.md)         | Target structure, scoping, toolchains, tests, anti-patterns             |
| [git-workflow.md](git-workflow.md)                   | Branches, commit messages, atomic changes, tags, review                |

## Applicability

- New code MUST follow these standards.
- Refactored code MUST follow these standards from the first refactor commit.
- Imported legacy code is exempt only until its module is refactored; it is
  never exempt from the architecture rules.
- A standard that conflicts with a rule: the rule wins. Fix the standard.

## Tooling source of truth

| Concern                 | Tool / file                                  |
| ----------------------- | -------------------------------------------- |
| C formatting            | [../.clang-format](../.clang-format)         |
| Whitespace / encoding   | [../.editorconfig](../.editorconfig)         |
| Line endings            | [../.gitattributes](../.gitattributes)       |
| Ignored files           | [../.gitignore](../.gitignore)               |
| Build conventions       | [cmake-conventions.md](cmake-conventions.md) |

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
