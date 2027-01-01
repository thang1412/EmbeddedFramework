#!/usr/bin/env python3
"""Check project-owned C sources against the EmbeddedFramework naming policy.

Rules implement standards/c/naming.md, D-034, and the OS_ layer prefix
conventions of D-040.  Vendor files recorded in Platform/THIRD_PARTY.md are out
of scope, and the memory-mapped register field names in stm32f446xx.h are kept
as the documented exception.

Usage:
    python Tools/standards/check_c_naming.py [path ...]
    python Tools/standards/check_c_naming.py --list-rules

Exit code 0 when no rule fails, 1 otherwise.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import check_c_style as style  # noqa: E402

ROOT = style.ROOT
OWNED_DIRS = style.OWNED_DIRS

# Vendor/generated paths keep their upstream style (Platform/THIRD_PARTY.md).
VENDOR_PREFIXES = (
    "Platform/CMSIS/",
    "Platform/Common/Runtime/GCC/Newlib/",
    "Platform/STM32/STM32F4/STM32F446RE/Startup/",
    "Platform/STM32/STM32F4/STM32F446RE/Linker/",
)
REGISTER_MAP_HEADER = "Platform/STM32/STM32F4/STM32F446RE/Driver/Inc/stm32f446xx.h"

C_KEYWORDS = {
    "auto", "break", "case", "char", "const", "continue", "default", "do",
    "double", "else", "enum", "extern", "float", "for", "goto", "if",
    "inline", "int", "long", "register", "restrict", "return", "short",
    "signed", "sizeof", "static", "struct", "switch", "typedef", "union",
    "unsigned", "void", "volatile", "while", "_Bool", "bool", "true", "false",
    "NULL", "_Static_assert", "static_assert",
}
STANDARD_IDENTIFIERS = {
    "FILE", "EOF", "SEEK_SET", "SEEK_CUR", "SEEK_END", "stdin", "stdout",
    "stderr", "printf", "fprintf", "sprintf", "snprintf", "puts", "putchar",
    "fputc", "fgetc", "getchar", "strlen", "strcmp", "strncmp", "strncpy",
    "strcpy", "memcpy", "memmove", "memset", "memcmp", "malloc", "free",
    "size_t", "ssize_t", "ptrdiff_t", "uintptr_t", "intptr_t",
    "EF_EXPECTED_PROJECT_ID",
}

RULES = {
    "NAM-01": "project-owned file names use lowercase snake_case; examples use NN_name.c",
    "NAM-02": "file-scope static variables use s + PascalCase",
    "NAM-03": "external global variables use g + PascalCase (exported *_Ops tables and OS_*_Capabilities descriptors excepted)",
    "NAM-04": "variables, parameters, struct fields, and function-local statics use lower_snake_case (no Hungarian prefixes)",
    "NAM-05": "static/static-inline functions use lower_snake_case (public layer-prefixed inline APIs excepted)",
    "NAM-06": "OS Interface public headers use OS_ prefixed public names (functions, types, enumerators, macros)",
}

OS_PUBLIC_HEADER_PREFIX = "Framework/Inc/os/"
OS_PUBLIC_NAME_RE = re.compile(r"^OS_[A-Z][A-Za-z0-9_]*$")
STATIC_VAR_RE = re.compile(r"^s[A-Z][A-Za-z0-9]*$")
EXTERNAL_VAR_RE = re.compile(r"^g[A-Z][A-Za-z0-9]*$")
EXPORTED_HAL_OPS_RE = re.compile(r"^(?!OS_)[A-Z][A-Z0-9]*_[A-Z][A-Za-z0-9]*_Ops$")
EXPORTED_OS_OPS_RE = re.compile(r"^OS_[A-Z][A-Za-z0-9]*_[A-Z][A-Za-z0-9]*_Ops$")
EXPORTED_OS_CAPABILITIES_RE = re.compile(r"^OS_[A-Z][A-Za-z0-9]*_Capabilities$")
LOWER_SNAKE_RE = re.compile(r"^[a-z][a-z0-9_]*$")
PUBLIC_INLINE_FUNC_RE = re.compile(
    r"^(?:FW|HAL|OS|Dev|Mng|App|BSP|STM32F4|STM32G4|ESP32S3)_[A-Z][A-Za-z0-9_]*$"
)
EXAMPLE_FILE_RE = re.compile(r"^\d{2}_[a-z0-9]+(?:_[a-z0-9]+)*\.c$")
SNAKE_FILE_RE = re.compile(r"^[a-z][a-z0-9_]*\.(?:c|h)$")
IDENT_RE = re.compile(r"\b([A-Za-z_]\w*)\b")
DEFINE_RE = re.compile(r"#\s*define\s+([A-Za-z_]\w*)")
ENUM_BLOCK_RE = re.compile(r"\benum\b[^{;]*\{([^}]*)\}", re.S)
TYPEDEF_FUNC_PTR_RE = re.compile(
    r"\btypedef\b[^;]*?\(\s*\*\s*([A-Za-z_]\w*)\s*\)\s*\([^;]*;", re.S
)
STATIFY_FUNC_RE = re.compile(
    r"^\s*static\s+(?:inline\s+)?(?!assert\b)(?:[A-Za-z_]\w*[\s\*]+)*([A-Za-z_]\w*)\s*\("
)


def _rel_posix(path: Path, root: Path) -> str | None:
    try:
        return path.resolve().relative_to(root.resolve()).as_posix()
    except ValueError:
        return None


def is_exported_data_name(name: str) -> bool:
    """Return True for documented exported ops tables and OS capability descriptors."""
    return bool(
        EXPORTED_HAL_OPS_RE.match(name)
        or EXPORTED_OS_OPS_RE.match(name)
        or EXPORTED_OS_CAPABILITIES_RE.match(name)
    )


def is_vendor(path: Path, root: Path = ROOT) -> bool:
    rel = _rel_posix(path, root)
    if rel is None:
        return False
    return rel.startswith(VENDOR_PREFIXES)


def iter_files(paths: list[str], root: Path = ROOT) -> tuple[list[Path], list[str]]:
    if not paths:
        files: list[Path] = []
        for name in OWNED_DIRS:
            base = root / name
            if base.exists():
                files.extend(base.rglob("*.c"))
                files.extend(base.rglob("*.h"))
        result = sorted({p for p in files if p.is_file() and not is_vendor(p, root)})
        return result, []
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
    result = sorted({p for p in out if p.is_file() and not is_vendor(p, root)})
    return result, missing


def _remove_trailing_declaration_tail(line: str) -> str:
    for pos, ch in enumerate(line):
        if ch in "=[;,":
            return line[:pos]
    return line


def _declaration_name(line: str) -> str | None:
    head = _remove_trailing_declaration_tail(line).strip()
    # Drop common qualifiers and the type; the last identifier is the name.
    head = re.sub(r"\b(?:const|volatile|static|extern|unsigned|signed|struct|enum|union)\b", " ", head)
    # Remove pointer stars attached to either side.
    tokens = re.findall(r"[A-Za-z_]\w*", head)
    if len(tokens) < 2:
        return None
    return tokens[-1]


def _top_level_variables(bare: str) -> list[tuple[int, str, str]]:
    """Return (line_no, storage, name) for simple file-scope declarations."""
    out: list[tuple[int, str, str]] = []
    depth = 0
    paren = 0
    for line_no, line in enumerate(bare.splitlines(), 1):
        code = line.strip()
        opens = line.count("{")
        closes = line.count("}")
        if depth == 0 and paren == 0 and code and not code.startswith("#"):
            if code.startswith("static "):
                if "(" not in code and not re.match(r"^static\s+inline\b", code):
                    name = _declaration_name(code)
                    if name is not None and name not in ("const", "volatile"):
                        out.append((line_no, "static", name))
            elif code.startswith("extern "):
                if "(" not in code:
                    name = _declaration_name(code)
                    if name is not None:
                        out.append((line_no, "extern", name))
            elif (
                "(" not in code
                and not code.startswith(("typedef ", "struct ", "union ", "enum ", "}", "{"))
                and (code.endswith(";") or "=" in code)
            ):
                name = _declaration_name(code)
                if name is not None and not code.startswith("static_assert"):
                    out.append((line_no, "extern", name))
        depth += opens - closes
        paren += line.count("(") - line.count(")")
        if depth < 0:
            depth = 0
        if paren < 0:
            paren = 0
    return out


def _collect_allowed(files: list[Path], root: Path) -> tuple[set[str], set[str], set[str]]:
    allowed = set(C_KEYWORDS) | set(STANDARD_IDENTIFIERS)
    scoped: set[str] = set()
    register_tokens: set[str] = set()
    for path in files:
        try:
            raw = path.read_bytes()
            text = raw.decode("utf-8")
        except (OSError, UnicodeDecodeError):
            continue
        code, bare, _ = style._scan_c(text)
        allowed.update(DEFINE_RE.findall(code))
        for match in ENUM_BLOCK_RE.finditer(code):
            for part in match.group(1).split(","):
                item = re.match(r"\s*([A-Za-z_]\w*)", part)
                if item:
                    allowed.add(item.group(1))
        allowed.update(re.findall(r"\b([A-Za-z_]\w*_t)\b", bare))
        allowed.update(TYPEDEF_FUNC_PTR_RE.findall(code))
        allowed.update(re.findall(r"[\(\{*]\s*([A-Za-z_]\w*)\s*\)", bare))
        allowed.update(re.findall(r"\b([A-Za-z_]\w*)\s*\(", bare))
        if _rel_posix(path, root) == REGISTER_MAP_HEADER:
            register_tokens.update(re.findall(r"\b[A-Z][A-Z0-9_]*\b", bare))
        for token in re.findall(r"\b[A-Za-z_]\w*\b", bare):
            if is_exported_data_name(token):
                allowed.add(token)
        for _, _, name in _top_level_variables(bare):
            scoped.add(name)
    allowed.update(register_tokens)
    return allowed, scoped, register_tokens


def _file_name_errors(rel: str | None, path: Path) -> list[tuple[str, int, str]]:
    if rel is None:
        return []
    name = Path(rel).name
    if "/Examples/" in f"/{rel}":
        if not EXAMPLE_FILE_RE.match(name):
            return [("NAM-01", 1, f"example file name must match NN_<name>.c: {name}")]
    elif not SNAKE_FILE_RE.match(name):
        return [("NAM-01", 1, f"file name must be lowercase snake_case: {name}")]
    return []


def _static_function_errors(bare: str) -> list[tuple[str, int, str]]:
    errors: list[tuple[str, int, str]] = []
    for line_no, line in enumerate(bare.splitlines(), 1):
        if "static" not in line or "(" not in line:
            continue
        if "=" in line and line.index("=") < line.index("("):
            continue
        match = STATIFY_FUNC_RE.match(line)
        if not match:
            continue
        name = match.group(1)
        if LOWER_SNAKE_RE.match(name) or PUBLIC_INLINE_FUNC_RE.match(name):
            continue
        errors.append(("NAM-05", line_no, f"static function must be lower_snake_case: {name}"))
    return errors


def _line_number(text: str, pos: int) -> int:
    return text.count("\n", 0, pos) + 1


def _typedef_declarations(bare: str) -> list[tuple[int, str]]:
    out: list[tuple[int, str]] = []
    for match in re.finditer(r"\btypedef\b", bare):
        depth = 0
        end = -1
        for pos in range(match.end(), len(bare)):
            ch = bare[pos]
            if ch == "{":
                depth += 1
            elif ch == "}":
                depth = max(0, depth - 1)
            elif ch == ";" and depth == 0:
                end = pos
                break
        if end < 0:
            continue
        stmt = bare[match.start():end + 1]
        name: str | None = None
        func_ptr = re.search(r"\(\s*\*\s*([A-Za-z_]\w*)\s*\)", stmt)
        if func_ptr:
            name = func_ptr.group(1)
        else:
            close = re.search(r"}\s*([A-Za-z_]\w*)\s*;$", stmt)
            if close:
                name = close.group(1)
            else:
                ids = re.findall(r"[A-Za-z_]\w*", stmt[len("typedef"):-1])
                if ids:
                    name = ids[-1]
        if name is not None:
            out.append((_line_number(bare, match.start()), name))
    return out


def _enum_constants(bare: str) -> list[tuple[int, str]]:
    out: list[tuple[int, str]] = []
    for match in ENUM_BLOCK_RE.finditer(bare):
        base = match.start(1)
        offset = 0
        for part in match.group(1).split(","):
            item = re.match(r"\s*([A-Za-z_]\w*)", part)
            if item:
                lead = len(part) - len(part.lstrip())
                out.append((_line_number(bare, base + offset + lead), item.group(1)))
            offset += len(part) + 1
    return out


def _macro_names(bare: str) -> list[tuple[int, str]]:
    out: list[tuple[int, str]] = []
    for match in re.finditer(r"#\s*define\s+([A-Za-z_]\w*)", bare):
        out.append((_line_number(bare, match.start(1)), match.group(1)))
    return out


def _public_function_declarations(bare: str) -> list[tuple[int, str]]:
    out: list[tuple[int, str]] = []
    depth = 0
    in_define = False
    pattern = re.compile(
        r"^(?:(?:static|inline|extern|const|volatile|unsigned|signed)\s+)*"
        r"(?:[A-Za-z_]\w*[\s\*]+)+([A-Za-z_]\w*)\s*\("
    )
    for line_no, line in enumerate(bare.splitlines(), 1):
        stripped = line.strip()
        if in_define:
            in_define = stripped.endswith("\\")
            continue
        if stripped.startswith("#"):
            in_define = stripped.endswith("\\")
            continue
        if depth == 0 and stripped and not stripped.startswith("typedef") and "(*" not in stripped:
            match = pattern.match(stripped)
            if match:
                name = match.group(1)
                if name not in C_KEYWORDS:
                    out.append((line_no, name))
        depth += line.count("{") - line.count("}")
        if depth < 0:
            depth = 0
    return out


def _os_public_name_errors(bare: str) -> list[tuple[str, int, str]]:
    errors: list[tuple[str, int, str]] = []
    declarations: list[tuple[int, str, str]] = []
    declarations.extend((line, "macro", name) for line, name in _macro_names(bare))
    declarations.extend((line, "enumerator", name) for line, name in _enum_constants(bare))
    declarations.extend((line, "type", name) for line, name in _typedef_declarations(bare))
    declarations.extend((line, "function", name) for line, name in _public_function_declarations(bare))
    for line_no, kind, name in declarations:
        if not OS_PUBLIC_NAME_RE.match(name):
            errors.append(("NAM-06", line_no, f"OS Interface public {kind} must use OS_ prefix: {name}"))
    return errors


def check_source(path: Path, raw: bytes, root: Path = ROOT,
                 allowed: set[str] | None = None,
                 scoped: set[str] | None = None) -> list[tuple[str, int, str]]:
    rel = _rel_posix(path, root)
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        return [("NAM-01", 1, f"cannot decode UTF-8: {exc}")]
    errors = _file_name_errors(rel, path)
    if rel == REGISTER_MAP_HEADER:
        return errors
    _, bare, _ = style._scan_c(text)
    if allowed is None or scoped is None:
        allowed, scoped, _ = _collect_allowed([path], root)
    local_scoped = scoped | {name for _, _, name in _top_level_variables(bare)}

    for line_no, storage, name in _top_level_variables(bare):
        if storage == "static":
            if not STATIC_VAR_RE.match(name):
                errors.append(("NAM-02", line_no, f"file-scope static variable must be s + PascalCase: {name}"))
        else:
            if not (EXTERNAL_VAR_RE.match(name) or is_exported_data_name(name)):
                errors.append(("NAM-03", line_no, f"external global must be g + PascalCase or an exported ops/capability name: {name}"))

    errors.extend(_static_function_errors(bare))
    if rel is not None and rel.startswith(OS_PUBLIC_HEADER_PREFIX) and rel.endswith(".h"):
        errors.extend(_os_public_name_errors(bare))

    # Reject any remaining non-snake identifier that is not a known macro,
    # enum constant, type, function, keyword, standard name, or valid scoped
    # file-scope variable. Comments/literals were already blanked.
    for line_no, line in enumerate(bare.splitlines(), 1):
        for match in IDENT_RE.finditer(line):
            token = match.group(1)
            if token in allowed or token in local_scoped:
                continue
            if token.startswith("__"):
                continue
            if LOWER_SNAKE_RE.match(token):
                continue
            if token.endswith("_t"):
                continue
            errors.append(("NAM-04", line_no, f"identifier must be lower_snake_case: {token}"))
    # Deduplicate repeated diagnostics on the same line/token.
    seen: set[tuple[str, int, str]] = set()
    unique: list[tuple[str, int, str]] = []
    for item in sorted(errors, key=lambda e: (e[1], e[0], e[2])):
        if item not in seen:
            seen.add(item)
            unique.append(item)
    return unique


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Check EmbeddedFramework C naming rules.")
    parser.add_argument("paths", nargs="*", help="files or directories to check")
    parser.add_argument("--list-rules", action="store_true", help="print rule ids and exit")
    parser.add_argument("--root", default=None, help="repository root override (testing)")
    args = parser.parse_args(argv)
    if args.list_rules:
        for rule_id, description in RULES.items():
            print(f"{rule_id}: {description}")
        return 0
    root = Path(args.root).resolve() if args.root else ROOT
    files, missing = iter_files(args.paths, root)
    for raw in missing:
        print(f"error: path not found: {raw}", file=sys.stderr)
    if not files:
        print("No C files found.")
        return 1 if missing else 0
    allowed, scoped, _ = _collect_allowed(files, root)
    total = len(missing)
    for path in files:
        try:
            raw = path.read_bytes()
        except OSError as exc:
            print(f"{path}: error: {exc}")
            total += 1
            continue
        errors = check_source(path, raw, root, allowed, scoped)
        rel = _rel_posix(path, root)
        shown = rel if rel is not None else Path(path).as_posix()
        for rule, line, message in errors:
            print(f"{shown}:{line}: {rule} {message}")
            total += 1
    print(f"Checked {len(files)} files: {total} violation(s).")
    return 1 if total else 0


if __name__ == "__main__":
    raise SystemExit(main())
