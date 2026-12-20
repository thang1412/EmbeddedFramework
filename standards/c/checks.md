# C Checks, Scope, and Definition of Done

Part of the [C Coding Standard](../c-coding-standard.md). Load this file when
verifying C changes, running style tools, or deciding which files the standard
covers.

## Definition of Done and checks

Before reporting a code task as finished:

- [ ] Only files inside the task scope were changed.
- [ ] Every new/changed file has the Doxygen file header and unique guard.
- [ ] Every new/changed public prototype has a complete doc block per
      [doxygen-comments.md](../doxygen-comments.md), and its `.c` implementation
      does not duplicate it.
- [ ] New/changed numeric literals follow [practices.md](practices.md);
      raw magic numbers were replaced by the owning macro where one exists.
- [ ] Inline comments follow [formatting.md](formatting.md); no
      commented-out code remains.
- [ ] No trailing whitespace, repeated blank lines, or line over 120 columns
      (TAB = 4); LF endings with one final newline; changed C files pass
      `Tools/standards/fmt_c_style.py` (CST-10) and `check_c_style.py`.
- [ ] The C style checker and its self-tests were run and their real output is
      recorded in the task report.
- [ ] Relevant build/tests and documentation were updated in the same change.

The formatter is `Tools/standards/fmt_c_style.py`. The automated checker lives
at `Tools/standards/check_c_style.py`; the naming checker lives at
`Tools/standards/check_c_naming.py`. Their default scope is all project-owned
`.c`/`.h` files under `Framework/`, `Platform/`, `BSP/`, `Projects/`, and
`Tests/`, excluding third-party vendor files. Rules:

| ID     | Automated check |
| ------ | --------------- |
| CST-01 | UTF-8, LF endings, exactly one final newline |
| CST-02 | TAB indentation (no space indentation), no trailing whitespace, <=120 columns, no repeated blank lines |
| CST-03 | Doxygen file header with matching `@file`, non-empty `@brief`, and `@ingroup` |
| CST-04 | Header guard (`#ifndef`/`#define`, matching named `#endif`) |
| CST-05 | Include spacing, no `..` relative include, no forbidden Framework include |
| CST-06 | Hex literal shape (lowercase `0x`, uppercase digits, even digit count) |
| CST-07 | Integer suffix rules (`U` where required, no `L`/`UL`/`LL`) |
| CST-08 | Inline comment shape (`// text` or `//N. text`) and owned `TODO(owner)` |
| CST-09 | Numbered step comments `//N.` start at 1 and increment inside each function |
| CST-10 | TAB column alignment follows `Tools/standards/fmt_c_style.py` |
| NAM-01 | Project-owned C/H file names use lowercase snake_case; examples use `NN_<name>.c` |
| NAM-02 | File-scope `static` variables use `s` + PascalCase |
| NAM-03 | External global variables use `g` + PascalCase (exported `*_Ops` tables excepted) |
| NAM-04 | Variables, parameters, struct fields, and function-local statics use lower_snake_case (no Hungarian prefixes) |
| NAM-05 | Static/static-inline functions use lower_snake_case (public layer-prefixed inline APIs excepted) |

The naming checker skips vendor paths from `Platform/THIRD_PARTY.md`, skips
register-map field shapes in `stm32f446xx.h`, and accepts exported ops tables
and public layer-prefixed static-inline APIs as documented exceptions. Use
`python Tools/standards/check_c_naming.py --list-rules` for the rule summary.

Run:

```sh
python Tools/standards/fmt_c_style.py --write
python Tools/standards/check_c_style.py --fix
uv run python Tools/standards/check_c_style.py
python Tools/standards/check_c_naming.py
python -m unittest discover -s Tools/standards -p "test_*.py"
```

`fmt_c_style.py --write` (and `check_c_style.py --fix`) automatically repairs
the mechanical format rules: BOM/CRLF/final newline, trailing whitespace,
TAB indentation, repeated blank lines, 120-column TAB alignment, include
spacing, literal shape/suffix normalization, and `//` comment shape. The
checker still reports content/semantic findings that need human judgement
(missing or wrong file header/@ingroup, guard, forbidden/relative include,
line over 120 columns, empty comment, TODO owner, step numbering, macro-group
semantics, API documentation).

## Scope, third-party files, and changes

- All project-owned C files under `Framework/`, `Platform/`, `BSP/`,
  `Projects/`, and `Tests/` MUST comply with this standard. The driver, example, system, and
  runtime code in this repository is project-owned and is held to the same
  rules as framework code; there is no class of repository code exempt from the
  standard.
- Third-party vendor files recorded in `Platform/THIRD_PARTY.md` (for example
  CMSIS and the GCC/Newlib `syscalls.c`/`sysmem.c` runtime) keep their upstream
  style and are outside this standard; do not edit them without recording the
  modification and provenance.
- Comments describe the current contract and future-compatible behaviour. Do
  not put task-plan phases, steps, milestones, or historical background in
  code or documentation; use version control history when the past is needed.
- When changing code, bring the touched block to the standard in the same
  change. Do not mix a repository-wide reformat into an unrelated behaviour
  change.
- A known pre-existing violation is recorded as debt in the active plan; a
  change must not add or worsen it.
