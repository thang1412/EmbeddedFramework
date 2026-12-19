# C Coding Standard

This is the entry point for the repository C standard. Load the topic file
matching the work at hand instead of reading every rule:

| Topic | File | Use when |
| ----- | ---- | -------- |
| Formatting, headers, comments, TAB alignment | [c-formatting.md](c/formatting.md) | Writing or changing C layout, file headers, guards, includes, macro groups, or trailing comments |
| Naming | [c-naming.md](c/naming.md) | Naming files, functions, types, macros, enums, guards, or variables |
| Language and declarations | [c-language.md](c/language.md) | Declaring types, functions, statements, or preprocessor constructs |
| Practices, literals, example | [c-practices.md](c/practices.md) | Writing numeric literals, memory/error/concurrency logic, or checking the complete example |
| Checks, scope, done | [c-checks.md](c/checks.md) | Verifying a change, running style tools, or checking third-party scope |

- **Language:** C11
- **Formatting source of truth:** [../Tools/standards/fmt_c_style.py](../Tools/standards/fmt_c_style.py)
- **Automated checker:** [../Tools/standards/check_c_style.py](../Tools/standards/check_c_style.py)
- **Mandatory constraints:** [../rules/coding-rules.md](../rules/coding-rules.md),
  [../rules/architecture-rules.md](../rules/architecture-rules.md)
- **Complementary standards:** [doxygen-comments.md](doxygen-comments.md),
  [error-handling.md](error-handling.md),
  [hal-api-standard.md](hal-api-standard.md)
