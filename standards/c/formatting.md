# C Formatting and Header Files

Part of the [C Coding Standard](../c-coding-standard.md). Load this file when
writing or changing C layout, files, headers, includes, comments, macro blocks,
or TAB alignment.

- **Language:** C11
- **Formatting source of truth:** [../Tools/standards/fmt_c_style.py](../../Tools/standards/fmt_c_style.py) (TAB = 4 columns)
- **Mandatory constraints:** [../rules/coding-rules.md](../../rules/coding-rules.md),
  [../rules/architecture-rules.md](../../rules/architecture-rules.md)

## Formatting

- Indentation: TAB with TAB width 4 columns; one level = one TAB. Never use
  spaces for indentation or alignment.
- Braces: Allman style (opening brace on its own line) for functions, structs,
  enums, and control statements.
- Braces are always required, even for one-line bodies.
- Maximum line length: 120 columns (TAB = 4 columns).
- One statement per line; one declaration per line.
- Pointer star binds to the name: `void *context`, `HAL_GPIO_Handle_t *handle`.
- Spaces around binary operators; no space after a cast: `(uint8_t)value`.
- Use `NULL` for null pointers in framework code (`stddef.h`).
- Files use LF line endings and end with exactly one newline.
- No trailing whitespace, no repeated blank lines, and no blank-line padding
  directly after `{` or before `}`.
- `#include <...>` and `#include "..."` have one space after `#include`.
- Run `python Tools/standards/fmt_c_style.py --write` on changed C files before
  commit. Do not hand-fight the formatter; the formatter is the layout source of
  truth and `.clang-format` is intentionally disabled to protect TAB alignment.

## Header files

### Header guards

Use a unique guard derived from layer, module, and file:

```c
#ifndef HAL_GPIO_H
#define HAL_GPIO_H

/* ... */

#endif /* HAL_GPIO_H */
```

OS Interface public headers use the OS layer guard, for example `OS_TIME_H`.
Private platform headers include the MCU prefix, for example
`STM32F4_HAL_GPIO_H`. Do not use `#pragma once` in portable framework headers.

### Header contents

- Public headers declare the public API only. Implementation details stay in
  `.c` or private headers beside it.
- Public headers are self-contained and include every dependency.
- Do not expose internal struct fields unless callers must allocate the object;
  if they must, document the fields that are not for public use.
- No `static` variables in headers (except intentional `static inline`
  functions).
- No executable code in headers except `static inline` dispatch helpers and
  constant definitions.

### Include order

Groups separated by one blank line, in this order:

1. The matching header of the `.c` file (if any).
2. C standard headers (`<stdint.h>`, `<stddef.h>`, `<stdbool.h>`).
3. Framework public headers (`"common_*.h"`, `"hal_*.h"`, `"os_*.h"`, `"dev_*.h"`, ...).
4. Platform/private headers.
5. Vendor/CMSIS headers (platform code only).

Never use relative paths such as `"../hal/hal_gpio.h"`. Include directories are
part of the build target contract. Do not rely on transitive includes
(CR-15).

### File header and comment templates

Every new `.c` and `.h` file starts with the Doxygen file block from
[doxygen-comments.md](../doxygen-comments.md):

```c
/**
 * @file    model_defines.h
 * @brief   NUCLEO-F446RE project model values.
 */
```

- The header and public API documentation templates live in
  [doxygen-comments.md](../doxygen-comments.md). Public API documentation appears
  only in the header; do not duplicate a full doc block in the `.c` file.
- Private helpers use a one-line `/** @brief ... */` or a short `/* ... */`
  comment explaining the reason for the helper.
- Implementation comments use `// text` or numbered steps `//1. text`,
  `//2. text` (consecutive inside one function). Use `//` for a short note and
  `/* ... */` for a short block; explain **why**, not what the code already
  says.
- Comments that mention a register field or bit name it with the owning macro
  (for example `SYSTICK_CTRL_ENABLE`), never a raw bit number.
- Do not leave commented-out code. Open work uses `// TODO(owner): action`.
- Use section labels and macro-group comments only when they group several
  related declarations; do not invent decorative banners or repeated columns.
- A macro group (several `#define`s with one meaning, for example bit masks or
  option values) gets a short block comment naming the group and the valid
  values. The comment starts with a `@GROUP_TAG` line and is followed by one
  blank line before the first `#define`. A member value that comes from a group
  says which group it belongs to.
- Macros with different meaning (for example version fields, permission counts,
  hardware addresses, feature flags) MUST be split into separate blocks
  separated by a blank line; never align unrelated macros as one block. Each
  block is aligned independently by the TAB alignment rules below.
- Struct and enum members are documented with a short `//` comment explaining
  meaning, valid range, or unit when the name is not self-explanatory. Keep the
  comment on the same line as the member or directly above it, never as
  commented-out code.
- Public callbacks and function-pointer table entries document their contract
  (parameters, ownership, context) in the header the same way as functions.

### When documentation must be updated

Documentation changes with the code in the same change set:

| Code change | Documentation to update |
| ----------- | ----------------------- |
| Add/change/remove a prototype in a `.h` | The doc block of that API in the same `.h` |
| Change boundary condition, blocking/ISR context, side effect, or parameter name | `@brief`, `@note`, affected `@param` entries, and comments naming the old parameter |
| Add/change/remove a macro group or value | The group comment and affected member comments |
| Add a `.c`/`.h` file | File header, guard, and file-level context |
| Add a non-obvious static helper | One-line brief explaining its role |
| Remove a function or macro | Remove its doc block and group/member references; leave no orphan comment |
| Behavior not yet verified | `// TODO(owner): verify: <question>`; do not guess in comments |

- `@brief` states what the function does, its relevant boundary conditions,
  blocking context, and side effects; it must not be filler or repeat the code.
- Comments about a register bit or field name the owning macro, not a raw bit
  number.
- When documentation contradicts the code outside the current task scope,
  record it as debt in the active plan instead of silently rewriting unrelated
  code.

### Alignment of macros, members, and comments (TAB rules)

TAB is the indentation and alignment character; TAB width is 4 columns and TAB
stops are every 4 columns (1, 5, 9, 13, ...). Spaces are never used to align
code, macro values, member names, or trailing comments. The rules are:

- Indentation is one TAB per level. Continuation lines forced right by wrapping
  may use spaces only beyond the leading TAB indentation.
- `#define` block: align the values in one column. For a block of consecutive
  `#define`s, let `n_max` be the longest `#define <name>` prefix; the value
  column is `V = 4 * (n_max // 4 + 2) + 1`. The longest line carries exactly
  **2 TABs**; shorter names carry more TABs to reach the same column, never
  fewer. Do not use spaces to reach `V`.
- Trailing `//` comments of a `#define` block start in one column `K`: the
  first TAB stop after the longest value that actually carries a comment. A
  line without a comment does not move `K`. If the comment would push the line
  beyond 120 columns (TAB = 4), move it to its own `//` line above the macro.
- Struct/enum members: align the type/name columns and the trailing comment
  column with TABs. Let `n_max_type` be the longest type prefix and
  `n_max_member` the longest member text through `;`; the name column is
  `N = 4 * (n_max_type // 4 + 1) + 1` and the comment column is
  `C = 4 * (n_max_member // 4 + 4) + 1` (the longest member carries 4 TABs
  before its comment). If a comment would exceed 120 columns, move it above the
  member.
- Enum constants with explicit `=`: align the `=` signs in one column. The
  longest constant name carries exactly **1 TAB** after the name; shorter names
  carry more TABs to reach the same column.
- Multi-line macros: continuation lines start at the value column of their own
  first line.
- A trailing `//` comment starts at a TAB stop after the code part. Adjacent
  commented code lines share one comment column (the first TAB stop after the
  longest code part) only while every code part ends within one TAB stop
  (4 columns) of the longest; a line whose code part is further away keeps its
  own next TAB stop instead of receiving a long run of TABs. A blank line, a
  line without a trailing comment, a standalone comment, or a `/* ... */`
  block breaks a group; each group is aligned on its own.
- A blank line breaks a macro/member block; each block is aligned on its own.

Example (TAB shown as `→`):

```c
#define MODEL_PROJECT_ID→→0x00044601U
#define MODEL_VERSION_YEAR→→0x26U
#define MODEL_LED_COUNT→→→2U
```

`Tools/standards/fmt_c_style.py --write` applies these rules; the checker's
CST-10 reports any difference. Run the formatter after adding macros/members or
trailing comments.
