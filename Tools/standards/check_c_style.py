#!/usr/bin/env python3
"""Check project-owned C sources against the EmbeddedFramework C standard.

The checks apply the repository C standard (Doxygen file headers, LF, TAB
layout rules, 120 columns). Third-party vendor files recorded in
Platform/THIRD_PARTY.md are out of scope.

Default scope: all C/H files under Framework/, Platform/, BSP/, Projects/,
and Tests/, excluding third-party vendor paths.

Usage:
    python Tools/standards/check_c_style.py [path ...]
    uv run python Tools/standards/check_c_style.py [path ...]

Exit code 0 when no rule fails, 1 otherwise.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

import fmt_c_style as formatter

ROOT = Path(__file__).resolve().parents[2]
OWNED_DIRS = ("Framework", "Platform", "BSP", "Projects", "Tests")
FRAMEWORK_DIR = ROOT / "Framework"
MAX_COLUMNS = 120

RULES = {
    "CST-01": "UTF-8, no BOM, LF line endings, exactly one final newline",
    "CST-02": "layout: TAB indentation, no trailing whitespace, <=120 columns, no repeated blank lines",
    "CST-03": "Doxygen file header with matching @file, @brief, and @ingroup",
    "CST-04": "header guard (#ifndef/#define name, matching named final #endif)",
    "CST-05": "include spacing, no relative '..' include, no forbidden Framework include",
    "CST-06": "hex literal shape (lowercase 0x, uppercase digits, even digit count)",
    "CST-07": "integer suffix rules (uppercase U only; no L/UL/LL; shift-left U; large hex U)",
    "CST-08": "inline comment shape (// text or //N. text) and owned TODO(owner)",
    "CST-09": "numbered step comments //N. start at 1 and increment inside each function",
    "CST-10": "TAB column alignment follows Tools/standards/fmt_c_style.py",
    "CST-11": "Allman brace placement and mandatory braces for control statements",
    "CST-12": "one statement/declaration per line, pointer star binding, cast/operator spacing",
    "CST-13": "include group order (matching header, C standard, Framework/public, platform/private, vendor)",
    "CST-14": "public header API Doxygen blocks have @brief, every @param named (no unknown names), and @return for non-void functions",
    "CST-15": "no file-scope static variables in headers; no blank line directly after '{' or before '}'",
}

HEX_RE = re.compile(r"(?<![\w.])0([xX])([0-9A-Fa-f]+)([uUlL]*)\b")
DEC_SUFFIX_RE = re.compile(r"(?<![\w.])[0-9]+([uUlL]+)\b")
SHIFT_LEFT_RE = re.compile(r"(?<![\w.])(0[xX][0-9A-Fa-f]+|\d+)([uUlL]*)\s*<<")
INCLUDE_RE = re.compile(r"^\s*#\s*include\s*([<\"])([^>\"]+)[>\"]")
FORBIDDEN_INCLUDE_RE = re.compile(
    r"(^|/)(Platform|CMSIS|STM32|ESP-IDF)(/|$)|stm32|cmsis|esp_|driver/",
    re.IGNORECASE,
)
TODO_OWNER_RE = re.compile(r"TODO\([^)]+\):")
LINE_COMMENT_SHAPE_RE = re.compile(r"^(?: [^\s].*|\d+\. .*)$")
STEP_COMMENT_RE = re.compile(r"^(\d+)\. ")
GUARD_IFNDEF_RE = re.compile(r"^#\s*ifndef\s+([A-Za-z_][A-Za-z0-9_]*)$")
GUARD_ENDIF_RE = re.compile(r"^#\s*endif\b")


def _line_of(text: str, pos: int) -> int:
    return text.count("\n", 0, pos) + 1


def _is_third_party(path: Path) -> bool:
    """Vendor/generated third-party files keep their upstream style."""
    try:
        rel = path.resolve().relative_to(ROOT.resolve()).as_posix()
    except ValueError:
        return False
    return rel.startswith("Platform/Common/Runtime/GCC/Newlib/") or rel.startswith("Platform/CMSIS/")


def _scan_c(text: str) -> tuple[str, str, list[tuple[int, str, str]]]:
    """Return (code, code_without_literals, comments).

    `code` has comments blanked and string/char literals preserved.
    `code_without_literals` also blanks string/char literal contents.
    Both outputs preserve line breaks and character offsets.
    `comments` holds (start_line, kind, content) where kind is "line" or
    "block"; content excludes the comment delimiters.
    """
    code: list[str] = []
    bare: list[str] = []
    comments: list[tuple[int, str, str]] = []
    comment_buf: list[str] = []
    comment_start = 1
    comment_kind = ""
    line = 1
    state = "code"
    i = 0
    n = len(text)

    def emit_comment() -> None:
        nonlocal comment_buf
        if comment_kind:
            comments.append((comment_start, comment_kind, "".join(comment_buf)))
        comment_buf = []

    while i < n:
        ch = text[i]
        nxt = text[i + 1] if i + 1 < n else ""
        if state == "code":
            if ch == "/" and nxt == "/":
                code.extend([" ", " "])
                bare.extend([" ", " "])
                state = "line_comment"
                comment_kind = "line"
                comment_start = line
                comment_buf = []
                i += 2
                continue
            if ch == "/" and nxt == "*":
                code.extend([" ", " "])
                bare.extend([" ", " "])
                state = "block_comment"
                comment_kind = "block"
                comment_start = line
                comment_buf = []
                i += 2
                continue
            if ch == '"':
                code.append(ch)
                bare.append(" ")
                state = "string"
                i += 1
                continue
            if ch == "'":
                code.append(ch)
                bare.append(" ")
                state = "char"
                i += 1
                continue
            if ch == "\n":
                line += 1
            code.append(ch)
            bare.append(ch)
            i += 1
            continue
        if state == "line_comment":
            if ch == "\\" and nxt == "\n":
                code.extend([" ", " "])
                bare.extend([" ", " "])
                comment_buf.append("\n")
                line += 1
                i += 2
                continue
            if ch == "\n":
                emit_comment()
                state = "code"
                line += 1
                code.append("\n")
                bare.append("\n")
                i += 1
                continue
            comment_buf.append(ch)
            code.append(" ")
            bare.append(" ")
            i += 1
            continue
        if state == "block_comment":
            if ch == "*" and nxt == "/":
                emit_comment()
                state = "code"
                code.extend([" ", " "])
                bare.extend([" ", " "])
                i += 2
                continue
            if ch == "\n":
                line += 1
                code.append("\n")
                bare.append("\n")
            else:
                code.append(" ")
                bare.append(" ")
            comment_buf.append(ch)
            i += 1
            continue
        # string or char literal
        quote = '"' if state == "string" else "'"
        if ch == "\\" and i + 1 < n:
            nxt_ch = text[i + 1]
            code.append(ch)
            bare.append(" ")
            if nxt_ch == "\n":
                line += 1
                code.append("\n")
                bare.append("\n")
            else:
                code.append(nxt_ch)
                bare.append(" ")
            i += 2
            continue
        if ch == quote:
            code.append(ch)
            bare.append(" ")
            state = "code"
            i += 1
            continue
        if ch == "\n":
            line += 1
            code.append("\n")
            bare.append("\n")
        else:
            code.append(ch)
            bare.append(" ")
        i += 1

    if state in ("line_comment", "block_comment"):
        emit_comment()
    return "".join(code), "".join(bare), comments


def _doxygen_header_check(path: Path, lines: list[str], require_group: bool) -> list[tuple[str, int, str]]:
    errors: list[tuple[str, int, str]] = []
    if not lines or not lines[0].startswith("/**"):
        errors.append(("CST-03", 1, "file must start with /** Doxygen file header"))
        return errors
    end = None
    for index, line in enumerate(lines[:40]):
        if "*/" in line:
            end = index
            break
    if end is None:
        errors.append(("CST-03", 1, "unterminated Doxygen file header"))
        return errors
    block = "\n".join(lines[: end + 1])
    file_re = r"@file[ \t]+" + re.escape(path.name) + r"(?![A-Za-z0-9_])"
    if not re.search(file_re, block):
        errors.append(("CST-03", 1, "@file must name this file: " + path.name))
    if not re.search(r"@brief[ \t]+\S", block):
        errors.append(("CST-03", 1, "@brief must be present and non-empty"))
    if require_group and not re.search(r"@ingroup[ \t]+\S", block):
        errors.append(("CST-03", 1, "@ingroup must be present and non-empty"))
    return errors


def _file_header_check(path: Path, lines: list[str]) -> list[tuple[str, int, str]]:
    return _doxygen_header_check(path, lines, require_group=True)


def _guard_check(original: list[str], code_lines: list[str]) -> list[tuple[str, int, str]]:
    errors: list[tuple[str, int, str]] = []
    directives = [
        (i, line.strip())
        for i, line in enumerate(code_lines)
        if line.lstrip().startswith("#")
    ]
    if not directives:
        return [("CST-04", 1, "header has no #ifndef guard")]
    first_i, first = directives[0]
    match = GUARD_IFNDEF_RE.match(first)
    if not match:
        return [("CST-04", first_i + 1, "first preprocessor directive must be #ifndef <GUARD>")]
    guard = match.group(1)
    if len(directives) < 2:
        errors.append(("CST-04", first_i + 1, "header guard has no matching #define"))
    else:
        second_i, second = directives[1]
        if not re.match(r"^#\s*define\s+" + re.escape(guard) + r"$", second):
            errors.append(("CST-04", second_i + 1, "#ifndef guard must be followed by matching #define"))
    last_i, last = directives[-1]
    if not GUARD_ENDIF_RE.match(last):
        errors.append(("CST-04", last_i + 1, "header must end with #endif for guard " + guard))
    elif not re.search(r"\b" + re.escape(guard) + r"\b", original[last_i]):
        errors.append(("CST-04", last_i + 1, "#endif should name the guard " + guard))
    return errors


def _step_comment_check(code_without_literals: str, comments: list[tuple[int, str, str]]) -> list[tuple[str, int, str]]:
    errors: list[tuple[str, int, str]] = []
    by_line: dict[int, list[str]] = {}
    for start_line, kind, content in comments:
        if kind == "line":
            by_line.setdefault(start_line, []).append(content)
    lines = code_without_literals.split("\n")
    depth = 0
    expected = 1
    for line_no, line in enumerate(lines, 1):
        for comment in by_line.get(line_no, []):
            match = STEP_COMMENT_RE.match(comment)
            if not match:
                continue
            number = int(match.group(1))
            if depth == 0:
                errors.append(("CST-09", line_no, "numbered step comment outside a function body"))
                continue
            if number != expected:
                errors.append(("CST-09", line_no, f"step comment //{number}. expected //{expected}."))
            expected = number + 1
        for ch in line:
            if ch == "{":
                if depth == 0:
                    expected = 1
                depth += 1
            elif ch == "}":
                if depth > 0:
                    depth -= 1
                if depth == 0:
                    expected = 1
    return errors



C_CONTROL_KEYWORDS = ("if", "for", "while", "switch")
CONTROL_START_RE = re.compile(r"^(else\s+if|else|if|for|while|switch|do)\b")
DECL_TYPE_PATTERN = (
    r"(?:(?:const|volatile|restrict|signed|unsigned|short|long)\s+)*"
    r"(?:(?:struct|enum|union)\s+[A-Za-z_]\w*|void|char|short|int|long|float|double|bool|unsigned|signed|[A-Za-z_]\w*_t)"
    r"(?:\s+(?:const|volatile|restrict))*"
)
TYPE_PTR_RE = re.compile(
    r"\b(" + DECL_TYPE_PATTERN + r")([ \t]*)(\*+)([ \t]*)([A-Za-z_]\w*)"
)
CAST_SPACE_RE = re.compile(
    r"(?<![\w])\(\s*" + DECL_TYPE_PATTERN + r"(?:\s*\*+)?\s*\)[ \t]+"
)
BINARY_OP_RE = re.compile(
    r"(?<![=!<>+\-*/%&|^:~])(<<=|>>=|==|!=|<=|>=|&&|\|\||\+=|-=|\*=|/=|%=|&=|\|=|\^=|<<|>>|=)(?![=>])"
)
UNARY_PREFIX_CHARS = "([{,;=!<>+-*/%&|^?:~"
CAST_END_RE = re.compile(
    r"(?<![\w])\(\s*" + DECL_TYPE_PATTERN + r"(?:\s*\*+)?\s*\)[ \t]*$"
)
UNARY_PREFIX_WORDS = ("return", "case", "sizeof", "else", "typeof")
DECL_COMMA_RE = re.compile(
    r"^\s*(?:const\s+|volatile\s+|static\s+|unsigned\s+|signed\s+)*"
    r"(?:struct\s+\w+|enum\s+\w+|[A-Za-z_]\w*_t|void|char|short|int|long|bool)\s+"
    r"\*?[A-Za-z_]\w*[^;(){}]*,[^;(){}]*;"
)
STANDARD_HEADERS = {
    "assert.h", "complex.h", "ctype.h", "errno.h", "fenv.h", "float.h",
    "inttypes.h", "iso646.h", "limits.h", "locale.h", "math.h", "setjmp.h",
    "signal.h", "stdalign.h", "stdarg.h", "stdatomic.h", "stdbool.h",
    "stddef.h", "stdint.h", "stdio.h", "stdlib.h", "stdnoreturn.h",
    "string.h", "tgmath.h", "threads.h", "time.h", "uchar.h", "wchar.h", "wctype.h",
}


def _next_code_line(lines: list[str], start: int) -> int | None:
    for idx in range(start + 1, len(lines)):
        stripped = lines[idx].strip()
        if stripped and not stripped.startswith("#"):
            return idx
    return None


def _matching_paren(lines: list[str], line_idx: int, open_col: int) -> tuple[int, int] | None:
    depth = 0
    for idx in range(line_idx, len(lines)):
        line = lines[idx]
        col = open_col if idx == line_idx else 0
        for pos in range(col, len(line)):
            ch = line[pos]
            if ch == "(":
                depth += 1
            elif ch == ")":
                depth -= 1
                if depth == 0:
                    return idx, pos
    return None


def _brace_style_check(code_lines: list[str]) -> list[tuple[str, int, str]]:
    errors: list[tuple[str, int, str]] = []
    in_preproc = False
    for line_no, line in enumerate(code_lines, 1):
        stripped = line.strip()
        if stripped.startswith("#"):
            in_preproc = stripped.endswith("\\")
            continue
        if in_preproc:
            in_preproc = stripped.endswith("\\")
            continue
        brace_pos = line.find("{")
        if brace_pos >= 0:
            prefix = line[:brace_pos].rstrip()
            if (prefix.strip() and not prefix.endswith("=")
                    and not CAST_END_RE.search(prefix)):
                errors.append(("CST-11", line_no, "opening '{' must be on its own line (Allman style)"))

    # Find the `while` tail lines of do-while loops so they are not treated as
    # independent while statements with a body.
    do_while_tails: set[int] = set()
    for idx, line in enumerate(code_lines):
        stripped = line.strip()
        if not re.match(r"^do\b", stripped):
            continue
        after = stripped[2:].strip()
        brace_line: int | None = None
        if after.startswith("{"):
            brace_line = idx
        elif not after:
            nxt = _next_code_line(code_lines, idx)
            if nxt is not None and code_lines[nxt].strip().startswith("{"):
                brace_line = nxt
        if brace_line is not None:
            depth = 0
            for j in range(brace_line, len(code_lines)):
                for ch in code_lines[j]:
                    if ch == "{":
                        depth += 1
                    elif ch == "}" and depth > 0:
                        depth -= 1
                if depth == 0:
                    nxt = _next_code_line(code_lines, j)
                    if nxt is not None and re.match(r"^while\b", code_lines[nxt].strip()):
                        do_while_tails.add(nxt)
                    break
        else:
            do_indent = len(line) - len(line.lstrip())
            for j in range(idx + 1, len(code_lines)):
                text = code_lines[j].strip()
                if not text:
                    continue
                if re.match(r"^while\b", text):
                    do_while_tails.add(j)
                    break
                indent = len(code_lines[j]) - len(code_lines[j].lstrip())
                if text.startswith("}") and indent <= do_indent:
                    break

    def check_control(idx: int, kw_col: int, keyword: str) -> None:
        line = code_lines[idx]
        if keyword == "else":
            rest = line[kw_col + 4:].strip()
            if rest.startswith("if"):
                if_col = line.find("if", kw_col + 4)
                if if_col >= 0:
                    check_control(idx, if_col, "if")
                return
            if rest:
                if not rest.startswith("{"):
                    errors.append(("CST-11", idx + 1, "else body must be braced"))
            else:
                nxt = _next_code_line(code_lines, idx)
                if nxt is None:
                    errors.append(("CST-11", idx + 1, "else body must be braced"))
                else:
                    nxt_text = code_lines[nxt].strip()
                    if not (nxt_text.startswith("{") or nxt_text.startswith("if")):
                        errors.append(("CST-11", idx + 1, "else body must be braced"))
            return
        if keyword == "do":
            rest = line[kw_col + 2:].strip()
            if rest:
                if not rest.startswith("{"):
                    errors.append(("CST-11", idx + 1, "do body must be braced"))
            else:
                nxt = _next_code_line(code_lines, idx)
                if nxt is None or not code_lines[nxt].strip().startswith("{"):
                    errors.append(("CST-11", idx + 1, "do body must be braced"))
            return
        open_col = line.find("(", kw_col)
        if open_col < 0:
            return
        close = _matching_paren(code_lines, idx, open_col)
        if close is None:
            return
        close_idx, close_col = close
        tail = code_lines[close_idx][close_col + 1:].strip()
        if tail:
            if not tail.startswith("{"):
                errors.append(("CST-11", close_idx + 1, f"{keyword} body must be braced"))
        else:
            nxt = _next_code_line(code_lines, close_idx)
            if nxt is None or not code_lines[nxt].strip().startswith("{"):
                errors.append(("CST-11", close_idx + 1, f"{keyword} body must be braced"))

    in_preproc = False
    for idx, line in enumerate(code_lines):
        stripped = line.strip()
        if stripped.startswith("#"):
            in_preproc = stripped.endswith("\\")
            continue
        if in_preproc:
            in_preproc = stripped.endswith("\\")
            continue
        if not stripped:
            continue
        base = len(line) - len(line.lstrip())
        if stripped.startswith("}"):
            trailing = re.match(
                r"^}\s*(else\s+if|else|if|for|while|switch|do)\b", stripped
            )
            if trailing:
                errors.append((
                    "CST-11",
                    idx + 1,
                    "closing '}' and control statement must be on separate lines",
                ))
                control = trailing.group(1)
                kw_col = base + trailing.start(1)
                if control == "while":
                    # This is the tail of a do-while statement, not a loop body.
                    continue
                if control == "else":
                    check_control(idx, kw_col, "else")
                elif control == "else if":
                    if_col = line.find("if", kw_col)
                    if if_col >= 0:
                        check_control(idx, if_col, "if")
                else:
                    check_control(idx, kw_col, control)
            continue
        if idx in do_while_tails:
            continue
        match = CONTROL_START_RE.match(stripped)
        if not match:
            continue
        kind = match.group(1)
        if kind == "else":
            check_control(idx, base, "else")
        elif kind == "else if":
            if_col = line.find("if", base)
            if if_col >= 0:
                check_control(idx, if_col, "if")
        else:
            check_control(idx, base, kind)
    return errors


def _is_unary_operator(line: str, pos: int) -> bool:
    """Return True when the operator at pos is unary or part of ++/--/->."""
    if pos + 1 < len(line) and line[pos] == line[pos + 1] and line[pos] in "+-":
        return True
    if pos > 0 and line[pos - 1] == line[pos] and line[pos] in "+-":
        return True
    if line[pos] == ">" and pos > 0 and line[pos - 1] == "-":
        return True
    idx = pos - 1
    while idx >= 0 and line[idx] in " \t":
        idx -= 1
    if idx < 0:
        return True
    if line[idx] in UNARY_PREFIX_CHARS:
        return True
    if line[idx] == ")" and CAST_END_RE.search(line[: pos]):
        return True
    end = idx + 1
    while idx >= 0 and (line[idx].isalnum() or line[idx] == "_"):
        idx -= 1
    word = line[idx + 1:end]
    return word in UNARY_PREFIX_WORDS


C_TYPE_WORDS = {
    "void", "char", "short", "int", "long", "float", "double", "bool",
    "unsigned", "signed", "const", "volatile", "struct", "enum", "union",
    "FILE",
}


def _in_function_signature_params(line: str, pos: int) -> bool:
    """Return True when pos is inside a function declaration's parameter list."""
    open_paren = line.find("(")
    if open_paren < 0 or pos < open_paren:
        return False
    prefix = line[:open_paren].strip()
    if not prefix or "=" in prefix:
        return False
    if re.match(r"^(?:if|for|while|switch|return|sizeof|do|else)\b", prefix):
        return False
    if not re.match(r"^(?:[A-Za-z_]\w*[ \t]+)+(?:\*+[ \t]*)?[A-Za-z_]\w*[ \t]*$", prefix):
        return False
    depth = 0
    for idx in range(open_paren, len(line)):
        if line[idx] == "(":
            depth += 1
        elif line[idx] == ")":
            depth -= 1
            if depth == 0:
                return pos < idx
    return False


def _looks_like_declaration_star(line: str, pos: int) -> bool:
    """Return True for a declaration-shaped prefix such as `mytype *name;`."""
    raw_prefix = line[:pos]
    if not raw_prefix or raw_prefix[-1] not in " \t":
        return False
    prefix = raw_prefix.strip()
    if not prefix:
        return False
    return bool(re.match(
        r"^(?:(?:static|extern|register|inline|const|volatile|signed|unsigned|short|long|struct|enum|union)\s+)*"
        r"[A-Za-z_]\w*(?:\s+(?:const|volatile|restrict))?$",
        prefix,
    ))


def _is_pointer_declarator_star(line: str, pos: int) -> bool:
    """Return True for a declarator star such as `Type *name` or `Type **name`."""
    nxt = line[pos + 1] if pos + 1 < len(line) else ""
    if nxt in ")]" or nxt == "[":
        return True
    if _in_function_signature_params(line, pos):
        return True
    if _looks_like_declaration_star(line, pos):
        return True
    for match in TYPE_PTR_RE.finditer(line):
        if match.start(3) <= pos < match.end(3):
            return True
    idx = pos - 1
    while idx >= 0 and line[idx] in " \t":
        idx -= 1
    if idx < 0:
        return False
    # A cast directly before the star is not a binary multiplication.
    if line[idx] == ")" and CAST_END_RE.search(line[: pos]):
        return True
    end = idx + 1
    while idx >= 0 and (line[idx].isalnum() or line[idx] == "_"):
        idx -= 1
    word = line[idx + 1:end]
    if word in C_TYPE_WORDS or word.endswith("_t"):
        return True
    if word and word[0].isupper():
        prefix = line[: idx + 1].rstrip()
        if not prefix:
            return True
        return all(tok in {"static", "const", "volatile", "extern", "register", "inline"}
                   for tok in prefix.split())
    return False


def _binary_operator_spacing(line: str) -> list[str]:
    """Return messages for single-character binary operators missing spaces."""
    messages: list[str] = []
    for pos, ch in enumerate(line):
        if ch not in "+-*/%&|^<>":
            continue
        prev = line[pos - 1] if pos > 0 else ""
        nxt = line[pos + 1] if pos + 1 < len(line) else ""
        if nxt == "=" or prev == "=":
            continue
        if ch in "+-":
            if prev == ch or nxt == ch:
                continue
        if ch == "-" and nxt == ">":
            continue
        if ch == "*":
            if ch == nxt or ch == prev:
                continue
            if _is_pointer_declarator_star(line, pos):
                continue
        if ch == "!" or ch == "~":
            continue
        if ch == "/" and (prev == "/" or nxt == "/" or prev == "*" or nxt == "*"):
            continue
        if ch == "&" and nxt == "&":
            continue
        if ch == "|" and nxt == "|":
            continue
        if ch == "<" and (prev == "<" or nxt == "<"):
            continue
        if ch == ">" and (prev == ">" or nxt == ">"):
            continue
        if _is_unary_operator(line, pos):
            continue
        if prev not in " \t" or nxt not in " \t":
            messages.append(f"spaces required around binary operator '{ch}'")
    return messages


def _spacing_check(code_lines: list[str], literal_lines: list[str]) -> list[tuple[str, int, str]]:
    errors: list[tuple[str, int, str]] = []
    in_preproc = False
    paren_depth = 0
    for line_no, line in enumerate(code_lines, 1):
        literal_line = literal_lines[line_no - 1] if line_no - 1 < len(literal_lines) else line
        stripped = line.strip()
        if stripped.startswith("#"):
            in_preproc = stripped.endswith("\\")
            continue
        if in_preproc:
            in_preproc = stripped.endswith("\\")
            continue
        if not stripped:
            continue
        # One statement per line: semicolons at top level, ignoring for headers
        # and other parenthesized expressions that continue across lines.
        semis = 0
        for ch in line:
            if ch == "(":
                paren_depth += 1
            elif ch == ")" and paren_depth > 0:
                paren_depth -= 1
            elif ch == ";" and paren_depth == 0:
                semis += 1
        if semis > 1:
            errors.append(("CST-12", line_no, "one statement per line"))
        if DECL_COMMA_RE.match(line):
            errors.append(("CST-12", line_no, "one declaration per line"))
        for match in TYPE_PTR_RE.finditer(line):
            gap_before, stars, gap_after, name = match.group(2), match.group(3), match.group(4), match.group(5)
            if name in ("const", "volatile", "static", "extern", "return"):
                continue
            if not gap_before or gap_after != "":
                errors.append(("CST-12", line_no, f"pointer star must bind to name: {match.group(0)}"))
        for match in CAST_SPACE_RE.finditer(literal_line):
            if not line[match.start():match.end()].strip():
                continue
            after = literal_line[match.end():].lstrip()
            if after.startswith("{"):
                continue
            prefix = literal_line[:match.start()].rstrip()
            if re.search(r"\b(?:sizeof|_Alignof|alignof)\s*$", prefix):
                continue
            errors.append(("CST-12", line_no, "no space after cast"))
        for match in BINARY_OP_RE.finditer(line):
            before = line[match.start() - 1] if match.start() > 0 else " "
            after = line[match.end()] if match.end() < len(line) else " "
            if before not in " \t" or after not in " \t":
                errors.append(("CST-12", line_no, f"spaces required around binary operator '{match.group(1)}'"))
        for message in _binary_operator_spacing(line):
            errors.append(("CST-12", line_no, message))
    return errors


def _include_category(path: Path, angle: bool, header: str) -> int:
    if not angle and path.suffix == ".c" and Path(header).name == path.stem + ".h":
        return 0
    if header in STANDARD_HEADERS:
        return 1
    if not angle:
        if header.startswith(("common/", "hal/", "dev/", "mng/", "app/")):
            return 2
        base = Path(header).name
        if base.startswith(("common_", "hal_", "dev_", "mng_", "app_", "model_")):
            return 2
        return 3
    return 4


def _include_order_check(path: Path, lines: list[str], code_lines: list[str]) -> list[tuple[str, int, str]]:
    errors: list[tuple[str, int, str]] = []
    includes: list[tuple[int, int, str]] = []
    for line_no, line in enumerate(code_lines, 1):
        match = INCLUDE_RE.match(line)
        if not match:
            continue
        angle = match.group(1) == "<"
        header = match.group(2)
        includes.append((line_no, _include_category(path, angle, header), header))
    previous: tuple[int, int, str] | None = None
    for item in includes:
        line_no, category, header = item
        if previous is not None:
            prev_line, prev_cat, prev_header = previous
            if category < prev_cat:
                errors.append(("CST-13", line_no, f"include {header} is in the wrong group order"))
            elif category > prev_cat:
                between = lines[prev_line:line_no - 1]
                if not any(not value.strip() for value in between):
                    errors.append(("CST-13", line_no, f"groups must be separated by a blank line before {header}"))
        previous = item
    return errors


STATIC_DECL_RE = re.compile(r"^(?:(?:const|volatile|inline)\s+)*static\b")


def _is_static_variable_declaration(stripped: str) -> bool:
    """Best-effort distinction of a file-scope static object from a static function."""
    if not STATIC_DECL_RE.match(stripped):
        return False
    if re.search(r"\bstatic\b", stripped) and re.search(r"\binline\b", stripped):
        return False
    paren = stripped.find("(")
    if paren >= 0:
        before = stripped[:paren].rstrip()
        after = stripped[paren + 1:].lstrip()
        if "=" in before or after.startswith("*"):
            return True
        if re.search(r"[A-Za-z_]\w*$", before):
            return False
    return True


def _header_contents_check(path: Path, code_lines: list[str], original_lines: list[str]) -> list[tuple[str, int, str]]:
    errors: list[tuple[str, int, str]] = []
    if path.suffix == ".h":
        depth = 0
        for line_no, line in enumerate(code_lines, 1):
            stripped = line.strip()
            if stripped.startswith("#"):
                continue
            if depth == 0 and _is_static_variable_declaration(stripped):
                errors.append(("CST-15", line_no, "no file-scope static variables in headers"))
            depth += line.count("{") - line.count("}")
            if depth < 0:
                depth = 0
    for line_no in range(1, len(original_lines) + 1):
        code_line = code_lines[line_no - 1].strip() if line_no - 1 < len(code_lines) else ""
        if code_line.startswith("#"):
            continue
        if code_line.endswith("{"):
            if line_no < len(original_lines) and not original_lines[line_no].strip():
                errors.append(("CST-15", line_no + 1, "blank line directly after '{'"))
        if code_line.startswith("}"):
            if line_no > 1 and not original_lines[line_no - 2].strip():
                errors.append(("CST-15", line_no - 1, "blank line directly before '}'"))
    return errors


PARAM_DOC_RE = re.compile(r"@param(?:\s*\[[^\]]*\])?[ \t]+([A-Za-z_]\w*)")
BRIEF_DOC_RE = re.compile(r"@brief[ \t]+\S")
PARAM_TYPE_KEYWORDS = {
    "void", "const", "volatile", "struct", "enum", "unsigned", "signed",
    "int", "char", "short", "long", "float", "double", "bool", "...",
}


def _strip_leading_attributes(sig: str) -> str:
    """Remove leading __attribute__((...))/__declspec(...) groups from a signature."""
    while True:
        match = re.match(r"^(?:__attribute__|__declspec)\s*\(", sig)
        if not match:
            return sig
        depth = 0
        end = -1
        for pos in range(match.end() - 1, len(sig)):
            if sig[pos] == "(":
                depth += 1
            elif sig[pos] == ")":
                depth -= 1
                if depth == 0:
                    end = pos
                    break
        if end < 0:
            return sig
        sig = sig[end + 1:].lstrip()


def _function_from_signature(sig: str) -> tuple[str, str, list[str]] | None:
    """Extract (name, return_type, param_names) from a top-level function signature."""
    sig = _strip_leading_attributes(sig.strip())
    if not sig or sig.startswith("typedef") or "=" in sig:
        return None
    open_idx = sig.find("(")
    if open_idx < 0:
        return None
    prefix = sig[:open_idx].strip()
    if not prefix or prefix.endswith((".", "->")):
        return None
    # A function-pointer variable/typedef looks like: Type (*name)(...)
    if re.match(r"^\s*\*", sig[open_idx + 1:]):
        return None
    name_match = re.search(r"([A-Za-z_]\w*)\s*$", prefix)
    if not name_match:
        return None
    name = name_match.group(1)
    if name in ("if", "for", "while", "switch", "return", "sizeof", "typedef", "struct", "enum", "union"):
        return None
    return_type = prefix[: name_match.start()].strip()
    if not return_type:
        return None
    depth = 0
    close_idx = -1
    for pos in range(open_idx, len(sig)):
        if sig[pos] == "(":
            depth += 1
        elif sig[pos] == ")":
            depth -= 1
            if depth == 0:
                close_idx = pos
                break
    if close_idx < 0:
        return None
    ptext = sig[open_idx + 1:close_idx]
    parts: list[str] = []
    depth = 0
    last = 0
    for pos, ch in enumerate(ptext):
        if ch in "([":
            depth += 1
        elif ch in ")]":
            depth -= 1
        elif ch == "," and depth == 0:
            parts.append(ptext[last:pos])
            last = pos + 1
    if ptext.strip():
        parts.append(ptext[last:])
    params: list[str] = []
    for part in parts:
        part = part.strip()
        if not part or part == "void":
            continue
        fp = re.search(r"\(\s*\*\s*([A-Za-z_]\w*)\s*\)", part)
        if fp:
            params.append(fp.group(1))
            continue
        cleaned = re.sub(r"\[[^\]]*\]\s*$", "", part).strip()
        ids = re.findall(r"[A-Za-z_]\w*", cleaned)
        if not ids:
            continue
        candidate = ids[-1]
        if candidate in PARAM_TYPE_KEYWORDS:
            continue
        params.append(candidate)
    return name, return_type, params


def _is_void_return(return_type: str) -> bool:
    tokens = [tok for tok in return_type.split()
              if tok not in ("static", "inline", "extern", "__weak", "_Noreturn")]
    return tokens == ["void"]


def _preceding_doc_block(original_lines: list[str], start_line: int) -> tuple[str | None, int]:
    """Return (block_text, start_line) for the comment block above start_line."""
    idx = start_line - 2
    while idx >= 0:
        text = original_lines[idx].strip()
        if not text or text.startswith("#"):
            idx -= 1
            continue
        break
    if idx < 0 or not original_lines[idx].strip().endswith("*/"):
        return None, start_line
    end_idx = idx
    while idx >= 0 and "/*" not in original_lines[idx]:
        idx -= 1
    if idx < 0:
        return None, start_line
    return "\n".join(original_lines[idx:end_idx + 1]), idx + 1


def _api_doc_check(path: Path, original_lines: list[str], bare_lines: list[str]) -> list[tuple[str, int, str]]:
    errors: list[tuple[str, int, str]] = []
    if path.suffix != ".h":
        return errors
    candidates: list[tuple[int, str]] = []
    depth = 0
    in_preproc = False
    acc: list[str] = []
    acc_start = 0

    def add_candidate(sig: str) -> None:
        if sig:
            candidates.append((acc_start, sig))

    for line_no, line in enumerate(bare_lines, 1):
        stripped = line.strip()
        if stripped.startswith("#"):
            in_preproc = stripped.endswith("\\")
            continue
        if in_preproc:
            in_preproc = stripped.endswith("\\")
            continue
        if depth > 0:
            depth += line.count("{") - line.count("}")
            if depth < 0:
                depth = 0
            continue
        if not stripped:
            continue
        if not acc:
            acc_start = line_no
        acc.append(stripped)
        # Find the first top-level terminating token on this line.
        stop_pos = len(line)
        kind = ""
        for pos, ch in enumerate(line):
            if ch == ";":
                stop_pos = pos
                kind = ";"
                break
            if ch == "{":
                stop_pos = pos
                kind = "{"
                break
        if not kind:
            continue
        before = " ".join(part.strip() for part in acc[:-1]) + " " + line[:stop_pos].strip()
        before = before.strip()
        if kind == "{":
            if "(" in before:
                add_candidate(before)
            depth = 1 + line[stop_pos + 1:].count("{") - line[stop_pos + 1:].count("}")
            if depth < 0:
                depth = 0
        else:
            if "(" in before:
                add_candidate(before)
        acc = []

    for start_line, signature in candidates:
        parsed = _function_from_signature(signature)
        if parsed is None:
            continue
        name, return_type, params = parsed
        block, _ = _preceding_doc_block(original_lines, start_line)
        if block is None or "@file" in block:
            errors.append(("CST-14", start_line, f"public function {name} needs a preceding Doxygen doc block"))
            continue
        if not block.lstrip().startswith("/**"):
            errors.append(("CST-14", start_line, f"{name} doc block must use /** ... */"))
        if not BRIEF_DOC_RE.search(block):
            errors.append(("CST-14", start_line, f"{name} doc block missing @brief"))
        doc_params = PARAM_DOC_RE.findall(block)
        for param in params:
            if param not in doc_params:
                errors.append(("CST-14", start_line, f"{name} doc block missing @param for {param}"))
        for documented in doc_params:
            if documented not in params:
                errors.append(("CST-14", start_line, f"{name} doc block names unknown parameter {documented}"))
        if not _is_void_return(return_type) and not re.search(r"@return\b", block):
            errors.append(("CST-14", start_line, f"{name} doc block missing @return for non-void function"))
    return errors


def check_source(path: Path, raw: bytes) -> list[tuple[str, int, str]]:
    if _is_third_party(path):
        return []
    errors: list[tuple[str, int, str]] = []
    if raw.startswith(b"\xef\xbb\xbf"):
        errors.append(("CST-01", 1, "UTF-8 BOM is not allowed"))
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        return errors + [("CST-01", 1, f"not UTF-8: {exc}")]

    if b"\r" in raw:
        cr_lines = [i + 1 for i, line in enumerate(text.split("\n")) if "\r" in line]
        errors.append(("CST-01", cr_lines[0] if cr_lines else 1, "CR line ending found; use LF"))
    if not raw.endswith(b"\n"):
        errors.append(("CST-01", len(text.split("\n")), "file must end with one newline"))
    if raw.endswith(b"\n\n"):
        errors.append(("CST-01", len(text.split("\n")) - 1, "file must end with exactly one newline"))

    lines = text.split("\n")
    if lines and lines[-1] == "":
        lines.pop()

    blank_run = 0
    for i, line in enumerate(lines, 1):
        if re.match(r"^( +)([^ *].*)$", line):
            errors.append(("CST-02", i, "space indentation; use TAB (TAB = 4 columns)"))
        if line != line.rstrip(" \t"):
            errors.append(("CST-02", i, "trailing whitespace"))
        if len(line) > MAX_COLUMNS:
            errors.append(("CST-02", i, f"line is {len(line)} columns (max {MAX_COLUMNS})"))
        if not line.strip():
            blank_run += 1
            if blank_run >= 2:
                errors.append(("CST-02", i, "two or more consecutive blank lines"))
        else:
            blank_run = 0

    errors.extend(_file_header_check(path, lines))
    code_with_literals, code_without_literals, comments = _scan_c(text)
    code_lines = code_with_literals.split("\n")
    if code_lines and code_lines[-1] == "":
        code_lines.pop()
    if path.suffix == ".h":
        errors.extend(_guard_check(lines, code_lines))

    in_framework = False
    try:
        path.resolve().relative_to(FRAMEWORK_DIR.resolve())
        in_framework = True
    except ValueError:
        pass
    for i, line in enumerate(code_lines, 1):
        if not re.match(r"^\s*#\s*include\b", line):
            continue
        if not re.match(r"^\s*#\s*include [<\"]", line):
            errors.append(("CST-05", i, "#include needs one space before the header delimiter"))
        match = INCLUDE_RE.match(line)
        if match:
            header = match.group(2)
            if in_framework and FORBIDDEN_INCLUDE_RE.search(header):
                errors.append(("CST-05", i, f"forbidden Framework include: {header}"))
            if "../" in header or "..\\" in header:
                errors.append(("CST-05", i, "relative include path with '..' is forbidden"))

    for match in HEX_RE.finditer(code_without_literals):
        line_no = _line_of(code_without_literals, match.start())
        prefix, digits, suffix = match.group(1), match.group(2), match.group(3)
        if prefix != "x":
            errors.append(("CST-06", line_no, "hex prefix must be lowercase 0x"))
        if any(ch in "abcdef" for ch in digits):
            errors.append(("CST-06", line_no, "hex digits must be uppercase"))
        if len(digits) % 2 != 0:
            errors.append(("CST-06", line_no, "hex literal must have an even number of digits"))
        if suffix not in ("", "U"):
            errors.append(("CST-07", line_no, "integer suffix must be empty or U (no L/UL/LL)"))
        if suffix == "" and int(digits, 16) >= 0x80000000:
            errors.append(("CST-07", line_no, "hex value >= 0x80000000 requires U suffix"))
    for match in DEC_SUFFIX_RE.finditer(code_without_literals):
        if match.group(1) != "U":
            errors.append(("CST-07", _line_of(code_without_literals, match.start()), "decimal suffix must be uppercase U only"))
    for match in SHIFT_LEFT_RE.finditer(code_without_literals):
        if match.group(2) != "U":
            errors.append(("CST-07", _line_of(code_without_literals, match.start()), "left operand of << must carry U"))

    for start_line, kind, content in comments:
        if kind == "line" and not LINE_COMMENT_SHAPE_RE.match(content):
            errors.append(("CST-08", start_line, "// comment must look like '// text' or '//N. text'"))
        for todo in re.finditer(r"\bTODO\b", content):
            if not TODO_OWNER_RE.match(content, todo.start()):
                line_no = start_line + content[: todo.start()].count("\n")
                errors.append(("CST-08", line_no, "TODO must name an owner: TODO(owner): action"))

    errors.extend(_step_comment_check(code_without_literals, comments))
    bare_lines = code_without_literals.split("\n")
    if bare_lines and bare_lines[-1] == "":
        bare_lines.pop()
    literal_lines = code_with_literals.split("\n")
    if literal_lines and literal_lines[-1] == "":
        literal_lines.pop()
    errors.extend(_brace_style_check(bare_lines))
    errors.extend(_spacing_check(bare_lines, literal_lines))
    errors.extend(_include_order_check(path, lines, literal_lines))
    errors.extend(_header_contents_check(path, bare_lines, lines))
    errors.extend(_api_doc_check(path, lines, bare_lines))

    formatted = formatter.format_lines(lines)
    if formatted != lines:
        first_diff = 1
        for idx, (got, want) in enumerate(zip(lines, formatted), 1):
            if got != want:
                first_diff = idx
                break
        else:
            first_diff = min(len(lines), len(formatted)) + 1
        errors.append((
            "CST-10",
            first_diff,
            "layout differs from TAB rules; run Tools/standards/fmt_c_style.py --write",
        ))
    errors.sort(key=lambda item: (item[1], item[0], item[2]))
    return errors


def iter_files(paths: list[str]) -> tuple[list[Path], list[str]]:
    if not paths:
        files: list[Path] = []
        for name in OWNED_DIRS:
            root = ROOT / name
            if root.exists():
                files.extend(root.rglob("*.c"))
                files.extend(root.rglob("*.h"))
        return sorted(p for p in set(files) if p.is_file() and not _is_third_party(p)), []
    out: list[Path] = []
    missing: list[str] = []
    for raw in paths:
        p = Path(raw)
        if not p.is_absolute():
            p = (Path.cwd() / p).resolve()
        if p.is_dir():
            out.extend(p.rglob("*.c"))
            out.extend(p.rglob("*.h"))
        elif p.is_file():
            out.append(p)
        else:
            missing.append(raw)
    return sorted(p for p in set(out) if p.is_file() and not _is_third_party(p)), missing


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Check EmbeddedFramework C style rules.")
    parser.add_argument("paths", nargs="*", help="files or directories to check")
    parser.add_argument("--list-rules", action="store_true", help="print rule ids and exit")
    parser.add_argument("--fix", action="store_true", help="auto-fix formatting with fmt_c_style.py first")
    args = parser.parse_args(argv)
    if args.list_rules:
        for rule_id, description in RULES.items():
            print(f"{rule_id}: {description}")
        return 0
    files, missing = iter_files(args.paths)
    for raw in missing:
        print(f"error: path not found: {raw}", file=sys.stderr)
    if not files:
        print("No C files found.")
        return 1 if missing else 0
    if args.fix:
        for path in files:
            changed, error = formatter.format_path(path, write=True)
            if error is not None:
                print(f"{path}: error: {error}", file=sys.stderr)
            elif changed:
                print(f"fixed: {Path(path).as_posix()}")
    total = len(missing)
    for path in files:
        try:
            raw = path.read_bytes()
        except OSError as exc:
            print(f"{path}: error: {exc}")
            total += 1
            continue
        errors = check_source(path, raw)
        rel = path.resolve()
        try:
            rel = rel.relative_to(ROOT.resolve())
        except ValueError:
            pass
        shown = Path(rel).as_posix()
        for rule, line, msg in errors:
            print(f"{shown}:{line}: {rule} {msg}")
            total += 1
    print(f"Checked {len(files)} files: {total} violation(s).")
    return 1 if total else 0


if __name__ == "__main__":
    raise SystemExit(main())
