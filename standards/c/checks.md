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
| CST-11 | Allman brace placement; every `if`/`else`/`for`/`while`/`switch`/`do` body is braced |
| CST-12 | One statement/declaration per line; pointer `*` binds to the name; no space after a cast; spaces around binary operators |
| CST-13 | Include groups in order (matching header, C standard, Framework public, platform/private, vendor/CMSIS) separated by blank lines |
| CST-14 | Public header function doc blocks use Doxygen `/** ... */`, include `@brief`, document every parameter with `@param` without naming unknown parameters, and include `@return` for non-void functions |
| CST-15 | No file-scope `static` variables in headers outside `static inline` functions; no blank line directly after `{` or before `}` |
| NAM-01 | Project-owned C/H file names use lowercase snake_case; examples use `NN_<name>.c` |
| NAM-02 | File-scope `static` variables use `s` + PascalCase |
| NAM-03 | External global variables use `g` + PascalCase (exported `*_Ops` tables and `OS_*_Capabilities` descriptors excepted) |
| NAM-04 | Variables, parameters, struct fields, and function-local statics use lower_snake_case (no Hungarian prefixes) |
| NAM-05 | Static/static-inline functions use lower_snake_case (public layer-prefixed inline APIs excepted) |
| NAM-06 | OS Interface public headers use `OS_`-prefixed public names (functions, types, enumerators, macros) |

The naming checker skips vendor paths from `Platform/THIRD_PARTY.md`, skips
register-map field shapes in `stm32f446xx.h`, and accepts exported HAL ops
tables (`PREFIX_Peripheral_Ops`), exported OS ops tables
(`OS_<Backend>_<Module>_Ops`), exported OS capability descriptors
(`OS_<Backend>_Capabilities`), and public layer-prefixed static-inline APIs
(including `OS_*`) as documented exceptions. Public headers under
`Framework/Inc/os/` must use the `OS_` layer prefix for public functions,
types, enumerators, and macros. Use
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
semantics, Allman/mandatory braces, statement/declaration/operator/cast
spacing, include group order, header API documentation, and header static
state or brace padding). CST-11..CST-15 are conservative token/line-based
checks for the documented violations; they are not a full C parser, so
unusual syntax may be skipped to avoid false positives.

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
