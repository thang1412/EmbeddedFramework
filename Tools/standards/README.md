# C Style Checks

Host-side checker and self-tests for the repository C coding standard
([../../standards/c-coding-standard.md](../../standards/c-coding-standard.md)).

## Run

From the repository root:

```sh
python Tools/standards/fmt_c_style.py --write
python Tools/standards/check_c_style.py --fix
uv run python Tools/standards/check_c_style.py
python Tools/standards/check_c_naming.py
python -m unittest discover -s Tools/standards -p "test_*.py"
```

`fmt_c_style.py` is the formatter for project-owned C (`TAB = 4` columns,
TAB layout formulas for `#define` values/comments, enum `=`, members, trailing
comments, and TAB indentation). Dry run is the default;
`--write` applies the TAB layout rules. `check_c_style.py --fix` runs the same
formatter on the checked files before checking.

Auto-fixed by the formatter (`fmt_c_style.py --write` or `check_c_style.py --fix`):

- BOM removal, CRLF -> LF, one final newline, trailing whitespace removal;
- TAB indentation, no repeated blank lines, 120-column TABS layout alignment;
- include spacing (`#include<...>` -> `#include <...>`);
- hex/decimal literal normalization (`0X3` -> `0x03`, lowercase hex digits
  uppercase, `U` added for large hex/shift-left/decimal suffix, `L/UL` -> `U`);
- `//` comment shape (`//bad` -> `// bad`, `//1.text` -> `//1. text`).

Not auto-fixed (the checker reports them for manual correction): missing or
wrong Doxygen file header/@ingroup, missing header guard, forbidden or `..`
relative includes, lines over 120 columns, empty comments, TODO without owner,
step numbering, Allman/mandatory control braces, statement/declaration/pointer/
cast/operator spacing, include group order, public header API documentation,
and header static-variable/brace-padding rules (CST-11..CST-15).

Paths may be passed explicitly to check files or directories. Default scope is
all project-owned `.c`/`.h` files under `Framework/`, `Platform/`, `BSP/`,
`Projects/`, and `Tests/`, excluding the third-party vendor paths below.

## Scope

- **Project-owned C files (strict):** Doxygen `@file`/`@brief`/`@ingroup`
  header, LF, TAB indentation, 120-column TAB layout fixed-point (CST-10). This
  applies to all project-owned code under `Framework/`, `Platform/`,
  `Projects/`, and `Tests/`.
- **Third-party vendor files out of scope:** `Platform/CMSIS/**` and
  `Platform/Common/Runtime/GCC/Newlib/**` (recorded in
  `Platform/THIRD_PARTY.md`).

## Rules

| ID | Rule |
| -- | ---- |
| CST-01 | UTF-8, LF endings, exactly one final newline |
| CST-02 | TAB indentation (no space indentation), no trailing whitespace, <=120 columns, no repeated blank lines |
| CST-03 | Doxygen file header with matching `@file`, non-empty `@brief`, and `@ingroup` |
| CST-04 | Header guard (`#ifndef`/`#define`, matching named final `#endif`) |
| CST-05 | Include spacing, no `..` relative include, no forbidden Framework include |
| CST-06 | Hex literal shape (lowercase `0x`, uppercase digits, even digit count) |
| CST-07 | Integer suffix rules (`U` where required, no `L`/`UL`/`LL`) |
| CST-08 | Inline comment shape (`// text` or `//N. text`) and owned `TODO(owner)` |
| CST-09 | Numbered step comments `//N.` start at 1 and increment inside each function |
| CST-10 | TAB column alignment follows `Tools/standards/fmt_c_style.py` |
| CST-11 | Allman brace placement and mandatory braces for control statements |
| CST-12 | One statement/declaration per line, pointer star binding, cast/operator spacing |
| CST-13 | Include group order (matching header, C standard, Framework public, platform/private, vendor/CMSIS) with blank-line separation |
| CST-14 | Public header function doc blocks use Doxygen `/** ... */`, `@brief`, every parameter named by `@param` with no unknown names, and `@return` for non-void functions |
| CST-15 | No file-scope `static` variables in headers outside `static inline` functions; no blank line directly after `{` or before `}` |

`check_c_naming.py` separately checks the naming policy in
[../../standards/c/naming.md](../../standards/c/naming.md) and D-034. It reports
`NAM-01` through `NAM-06`, exits non-zero on violations, and supports
`--list-rules`. Project-owned files under `Framework/`, `Platform/`, `BSP/`,
`Projects/`, and `Tests/` are checked; vendor paths from
`Platform/THIRD_PARTY.md` are skipped, and the memory-mapped register fields in
`stm32f446xx.h`, exported `*_Ops` tables, and exported OS capability
descriptors keep their documented exceptions. Public headers under
`Framework/Inc/os/` must use `OS_`-prefixed public names.

Exit code is non-zero when any violation is found. The checks implement this
repository's C standard; the formatter is the layout source of truth.

The self-test suite uses intentionally broken fixtures for every rule plus
positive fixtures (valid comments, literals inside strings, CLI exit codes,
missing paths, and `--list-rules`) to verify the checker itself.
