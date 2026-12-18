#!/usr/bin/env python3
"""Format EmbeddedFramework project-owned C using the repository TAB layout rules.

Implements this repository's TAB layout rules: TAB = 4 columns, column
formulas for `#define` blocks, enum constants, struct/enum members, adjacent
trailing comments, and TAB indentation. Line endings use LF; file headers and
comments use Doxygen.

The formatter is idempotent. It does not review code or rewrite content.

Usage (from repository root):
    python Tools/standards/fmt_c_style.py             # dry run
    python Tools/standards/fmt_c_style.py --write     # apply
    python Tools/standards/fmt_c_style.py --write path/to/file.c
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OWNED_DIRS = ("Framework", "Platform", "BSP", "Projects", "Tests")
T = "\t"
MAX_COLUMNS = 120
changed: dict[str, int] = {}


def bump(key: str, count: int = 1) -> None:
    if count:
        changed[key] = changed.get(key, 0) + count


def tabs_to(cur: int, target: int) -> int:
    stop = 4 * (cur // 4 + 1)
    if target < stop:
        return 1
    return max(1, (target - stop) // 4 + 1)


def comment_start(line: str) -> int:
    in_str = False
    i = 0
    while i < len(line) - 1:
        ch = line[i]
        if ch == "\\" and in_str:
            i += 2
            continue
        if ch == '"':
            in_str = not in_str
        elif not in_str and ch == "/" and line[i + 1] == "/":
            return i
        i += 1
    return -1


def cut(line: str) -> tuple[str, str]:
    i = comment_start(line)
    return (line, "") if i < 0 else (line[:i], line[i:])


def trailing_comment(line: str) -> tuple[str, str] | None:
    i = comment_start(line)
    if i < 0:
        return None
    code = line[:i].rstrip(T + " ")
    if not code:
        return None
    return code, line[i:]


def p_trailing_ws(lines: list[str]) -> list[str]:
    out = []
    for line in lines:
        stripped = line.rstrip(" " + T)
        if stripped != line:
            bump("trailing whitespace")
        out.append(stripped)
    return out


def p_indent(lines: list[str]) -> list[str]:
    out = []
    for line in lines:
        match = re.match(r"^( +)([^ *" + T + r"].*)$", line)
        if match:
            bump("space indentation")
            line = T * max(1, (len(match.group(1)) + 3) // 4) + match.group(2)
        out.append(line)
    return out


def p_blanks(lines: list[str]) -> list[str]:
    out = []
    for line in lines:
        if not line.strip() and out and not out[-1].strip():
            bump("extra blank line")
            continue
        out.append(line)
    while out and not out[-1].strip():
        out.pop()
        bump("blank line at end of file")
    return out


def p_align_defines(lines: list[str]) -> list[str]:
    out, i = list(lines), 0
    while i < len(out):
        if not re.match(r"^#define\s+\S", out[i]):
            i += 1
            continue
        j, items = i, []
        while j < len(out):
            match = re.match(r"^#define\s+(\S+)[ \t]*(.*)$", out[j])
            if not match:
                break
            items.append(("d", match.group(1), match.group(2).rstrip()))
            j += 1
            while j < len(out) and out[j].strip() and not out[j].startswith("#define"):
                last = items[-1][2] if items[-1][0] == "d" else items[-1][1]
                if not last.rstrip().endswith("\\"):
                    break
                items.append(("c", out[j].strip(), ""))
                j += 1
        fmax = max((8 + len(item[1])) // 4 for item in items if item[0] == "d")
        vcol = 4 * (fmax + 2) + 1
        pre = []
        for item in items:
            if item[0] == "c":
                pre.append(None)
                continue
            left = "#define " + item[1]
            code, com = cut(item[2])
            code = re.sub(r"[" + T + r" ]{2,}", " ", code.strip())
            code = re.sub(r"\([ \t]+(?=\S)", "(", code)
            code = re.sub(r"(?<=\S)[ \t]+\)", ")", code)
            pre.append((left + T * tabs_to(len(left), vcol - 1) + code, com))
        width = max([len(p[0].expandtabs(4)) for p in pre if p and p[1]], default=0)
        ccol = 4 * (width // 4) + 4
        new, cont_t = [], fmax + 2
        for item, p in zip(items, pre):
            if item[0] == "c":
                new.append(T * cont_t + item[1])
                continue
            cont_t = tabs_to(0, vcol - 1)
            if not item[2]:
                new.append("#define " + item[1])
                continue
            line, com = p
            if com:
                com = re.sub(r"[" + T + r" ]{2,}", " ", com.strip())
                cand = line + T * tabs_to(len(line.expandtabs(4)), ccol)
                if len(cand.expandtabs(4)) + len(com) <= MAX_COLUMNS:
                    line = cand + com
                else:
                    new.append("// " + com[2:].strip())
                    bump("define comment moved above")
            new.append(line)
        for k in range(min(len(new), j - i)):
            if new[k] != out[i + k]:
                bump("#define alignment")
        out[i:j] = new
        i += len(new)
    return out


def p_align_enums(lines: list[str]) -> list[str]:
    out, i = list(lines), 0
    enum_re = re.compile(r"^\t(\w[\w_]*)[ \t]*=[ \t]*\d+")
    while i < len(out):
        if not enum_re.match(out[i]):
            i += 1
            continue
        j, run = i, []
        while j < len(out) and enum_re.match(out[j]):
            run.append((out[j], out[j].index("=")))
            j += 1
        if len(run) > 1:
            names = []
            for line, eq in run:
                name_end = eq
                while name_end > 0 and line[name_end - 1] in " \t":
                    name_end -= 1
                names.append((line[1:name_end], line[eq:]))
            max_name = max(len(name) for name, _tail in names)
            col = 4 * ((4 + max_name) // 4 + 1)
            new = []
            for name, tail in names:
                new.append("\t" + name + T * tabs_to(4 + len(name), col) + tail)
            for k in range(min(len(new), j - i)):
                if new[k] != out[i + k]:
                    bump("enum alignment")
            out[i:j] = new
        i = j if j > i else i + 1
    return out


def p_align_members(lines: list[str]) -> list[str]:
    out, i = list(lines), 0
    in_struct = False
    mem = re.compile(r"^(" + T + r"+)([^" + T + r"].*?;)((?:\s*//.*)?)$")
    while i < len(out):
        line = out[i]
        if re.match(r"^typedef\s+(struct|enum)\s*$", line):
            in_struct = True
            i += 1
            continue
        if in_struct and line.startswith("}"):
            in_struct = False
        if not in_struct or not mem.match(line):
            i += 1
            continue
        j, run = i, []
        while j < len(out):
            match = mem.match(out[j])
            if not match:
                break
            run.append((len(match.group(1)), match.group(2), match.group(3).strip()))
            j += 1
        parts = []
        for tabs, text, com in run:
            s = text.rstrip()
            m2 = re.search(r"[ " + T + r"]+(\S+)$", s)
            pre = s[: m2.start()] if m2 else ""
            name = m2.group(1).rstrip() if m2 else s
            while pre.rstrip().endswith("*"):
                pre = pre.rstrip()
                name = pre[-1] + name
                pre = pre[:-1]
            parts.append((tabs, pre.rstrip(), name, com))
        base = [4 * p[0] + len(p[1]) for p in parts]
        ncol = 4 * (max(base) // 4 + 1)
        cur = [ncol + len(p[2]) for p in parts]
        ccol = 4 * (max(cur) // 4 + 4)
        new = []
        for (tabs, pre, name, com), b, c0 in zip(parts, base, cur):
            line = T * tabs + pre + T * tabs_to(b, ncol) + name
            if not com:
                new.append(line)
                continue
            cand = line + T * tabs_to(c0, ccol) + com
            if len(cand.expandtabs(4)) > MAX_COLUMNS:
                new.append(T * tabs + "// " + com[2:].strip())
                new.append(line)
                bump("member comment moved above")
            else:
                new.append(cand)
        for k in range(min(len(new), j - i)):
            if new[k] != out[i + k]:
                bump("member alignment")
        out[i:j] = new
        i += len(new)
    return out


def p_include_spacing(lines: list[str]) -> list[str]:
    out = []
    for line in lines:
        new = re.sub(r"^(\s*)#\s*include\s*", r"\1#include ", line)
        if new != line:
            bump("include spacing")
        out.append(new)
    return out


def _norm_code(text: str) -> str:
    def hexfix(match: re.Match[str]) -> str:
        digits = match.group(1).upper()
        if len(digits) % 2:
            digits = "0" + digits
        suffix = match.group(2)
        value = int(digits, 16)
        is_shift = text[match.end():].lstrip().startswith("<<")
        force_u = bool(suffix) or value >= 0x80000000 or is_shift
        return "0x" + digits + ("U" if force_u else "")

    result = re.sub(r"0[xX]([0-9A-Fa-f]+)([uUlL]*)", hexfix, text)

    def decfix(match: re.Match[str]) -> str:
        return match.group(1) + "U"

    result = re.sub(r"(?<![\w.])(\d+)([uUlL]+)\b", decfix, result)
    result = re.sub(
        r"(?<![\w.])(\d+)([uUlL]*)(\s*<<)",
        lambda match: match.group(1) + "U" + match.group(3),
        result,
    )
    return result


def _p_literals(line: str, in_block: bool) -> tuple[str, bool]:
    out: list[str] = []
    code: list[str] = []
    changed = False
    j = 0
    n = len(line)
    in_str = False

    def flush() -> None:
        nonlocal changed
        if code:
            raw = "".join(code)
            code.clear()
            new = _norm_code(raw)
            if new != raw:
                changed = True
            out.append(new)

    while j < n:
        if in_block:
            if line.startswith("*/", j):
                flush()
                out.append("*/")
                in_block = False
                j += 2
            else:
                out.append(line[j])
                j += 1
            continue
        ch = line[j]
        if in_str:
            out.append(ch)
            if ch == "\\" and j + 1 < n:
                out.append(line[j + 1])
                j += 2
                continue
            if ch == '"':
                in_str = False
            j += 1
            continue
        if ch == '"':
            flush()
            in_str = True
            out.append(ch)
            j += 1
        elif line.startswith("/*", j):
            flush()
            out.append("/*")
            in_block = True
            j += 2
        elif line.startswith("//", j):
            flush()
            out.append(line[j:])
            break
        else:
            code.append(ch)
            j += 1
    flush()
    if changed:
        bump("numeric literal")
    return "".join(out), in_block


def p_spacing(line: str) -> str:
    match = re.match(r"^([" + T + r"]*)(.*)$", line)
    if not match:
        return line
    indent, rest = match.group(1), match.group(2)
    code, tail = cut(rest)
    if code.lstrip().startswith("#") or not code.strip() or code.lstrip().startswith("*"):
        return line
    original = code
    code = re.sub(r"\([ \t]+(?=\S)", "(", code)
    code = re.sub(r"(?<=\S)[ \t]+\)", ")", code)
    code = re.sub(r"[" + T + r" ]{2,}", " ", code)
    code = re.sub(r"[ \t]+([;,])", r"\1", code)
    if code != original:
        bump("expression spacing")
    return indent + code + tail


def p_slash_shape(line: str) -> str:
    indent = re.match(r"^[" + T + r" ]*", line).group(0)
    body = line[len(indent):]
    if body.startswith("//"):
        match = re.match(r"^//[ \t]*(\d+)[ \t]*\.[ \t]*(.*)$", body)
        if match and match.group(2):
            new = indent + "//" + match.group(1) + ". " + match.group(2).strip()
        else:
            match2 = re.match(r"^//[ \t]*(\S.*)$", body)
            if not match2:
                return line
            new = indent + "// " + match2.group(1).strip()
        if new != line:
            bump("// shape")
        return new
    code, tail = cut(line)
    if not tail:
        return line
    match = re.match(r"^//[ \t]*(\d+)[ \t]*\.[ \t]*(.*)$", tail)
    if match and match.group(2):
        new_tail = "//" + match.group(1) + ". " + match.group(2).strip()
    else:
        match2 = re.match(r"^//[ \t]*(\S.*)$", tail)
        if not match2:
            return line
        new_tail = "// " + match2.group(1).strip()
    new = code.rstrip() + (" " if code.strip() else "") + new_tail
    if new != line:
        bump("// shape")
    return new


def _comment_slots(lines: list[str]) -> list[bool]:
    slots = [False] * len(lines)
    in_block = False
    in_struct = False
    struct_re = re.compile(r"^typedef\s+(?:struct|union|enum)\b")
    for k, line in enumerate(lines):
        s = line.strip()
        if in_block:
            if "*/" in s:
                in_block = False
            continue
        if s.startswith("/*"):
            if "*/" not in s[2:]:
                in_block = True
            continue
        if in_struct:
            if s.startswith("}"):
                in_struct = False
            continue
        if struct_re.match(line):
            if "}" not in line:
                in_struct = True
            continue
        if s.startswith("#"):
            continue
        slots[k] = trailing_comment(line) is not None
    return slots


COMMENT_ALIGN_SPREAD = 4


def _comment_width(line: str) -> int:
    part = trailing_comment(line)
    return len(part[0].expandtabs(4)) if part is not None else 0


def _align_comment_run(run: list[str]) -> list[str]:
    parts = [trailing_comment(line) for line in run]
    width = max(len(c.expandtabs(4)) for c, _m in parts if c is not None)
    col = 4 * (width // 4 + 1)
    cmax = max(len(m) for _c, m in parts if m is not None)
    new = []
    if col + cmax > MAX_COLUMNS:
        for code, com in parts:
            if code is None or com is None:
                continue
            new.append(code[: len(code) - len(code.lstrip(T))] + com)
            new.append(code)
        return new
    for code, com in parts:
        if code is None or com is None:
            continue
        new.append(code + T * tabs_to(len(code.expandtabs(4)), col) + com)
    return new


def p_align_comments(lines: list[str]) -> list[str]:
    slots = _comment_slots(lines)
    out = []
    i = 0
    while i < len(lines):
        if not slots[i]:
            out.append(lines[i])
            i += 1
            continue
        j = i
        while j < len(lines) and slots[j]:
            j += 1
        start = i
        while start < j:
            end = start + 1
            lo = hi = _comment_width(lines[start])
            while end < j:
                width = _comment_width(lines[end])
                nlo = min(lo, width)
                nhi = max(hi, width)
                if nhi - nlo > COMMENT_ALIGN_SPREAD:
                    break
                lo, hi = nlo, nhi
                end += 1
            updated = _align_comment_run(lines[start:end])
            if updated != lines[start:end]:
                bump("trailing comment alignment")
            out.extend(updated)
            start = end
        i = j
    return out


def format_lines(lines: list[str]) -> list[str]:
    result = [line.rstrip("\r") for line in lines]
    if result and result[0].startswith("\ufeff"):
        result[0] = result[0][1:]
    while result and not result[-1]:
        result.pop()
    result = p_trailing_ws(result)
    result = p_indent(result)
    result = p_blanks(result)
    result = p_include_spacing(result)
    literals = []
    in_block = False
    for line in result:
        normalized, in_block = _p_literals(line, in_block)
        literals.append(normalized)
    result = literals
    result = [p_spacing(line) for line in result]
    result = [p_slash_shape(line) for line in result]
    result = p_align_defines(result)
    result = p_align_enums(result)
    result = p_align_members(result)
    result = p_align_comments(result)
    result = p_blanks(result)
    return result


def format_path(path: Path, write: bool) -> tuple[bool, str | None]:
    raw = path.read_bytes()
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        return False, str(exc)
    lines = text.replace("\r\n", "\n").replace("\r", "\n").split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    formatted = format_lines(lines)
    normalized = ("\n".join(formatted) + "\n") if formatted else ""
    out_bytes = normalized.encode("utf-8")
    changed = raw != out_bytes
    if write and changed:
        path.write_bytes(out_bytes)
    return changed, None


def _is_third_party(path: Path) -> bool:
    try:
        rel = path.resolve().relative_to(ROOT.resolve()).as_posix()
    except ValueError:
        return False
    return rel.startswith("Platform/Common/Runtime/GCC/Newlib/") or rel.startswith("Platform/CMSIS/")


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
        path = Path(raw)
        if not path.is_absolute():
            path = (Path.cwd() / path).resolve()
        if path.is_dir():
            out.extend(path.rglob("*.c"))
            out.extend(path.rglob("*.h"))
        elif path.is_file():
            out.append(path)
        else:
            missing.append(raw)
    return sorted(p for p in set(out) if p.is_file() and not _is_third_party(p)), missing


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Format hand-written C with TAB layout rules.")
    parser.add_argument("paths", nargs="*", help="files or directories to format")
    parser.add_argument("--write", action="store_true", help="apply changes (default is dry run)")
    args = parser.parse_args(argv)
    files, missing = iter_files(args.paths)
    for raw in missing:
        print(f"error: path not found: {raw}", file=sys.stderr)
    if not files:
        print("No C files found.")
        return 1 if missing else 0
    pending = 0
    for path in files:
        changed, error = format_path(path, args.write)
        if error is not None:
            print(f"{path}: error: {error}", file=sys.stderr)
            pending += 1
            continue
        if changed:
            pending += 1
            rel = path.resolve()
            try:
                rel = rel.relative_to(ROOT.resolve())
            except ValueError:
                pass
            action = "formatted" if args.write else "needs formatting"
            print(f"{Path(rel).as_posix()}: {action}")
    summary = "formatted" if args.write else "need formatting"
    print(f"Checked {len(files)} files: {pending} {summary}.")
    return 1 if pending and not args.write else (0 if not missing else 1)


if __name__ == "__main__":
    raise SystemExit(main())
