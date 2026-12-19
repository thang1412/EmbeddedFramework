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
