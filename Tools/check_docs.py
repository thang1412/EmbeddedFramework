#!/usr/bin/env python3
"""Validate Markdown links and the official-doc/plan separation rules.

Checks:
1. Every relative Markdown link resolves to an existing path.
2. Official files do not link to a specific path under plans/. A link to the
   plans/ directory itself is allowed (RP-06).
3. Official files do not hardcode a dated plan directory such as
   plans/261213_bootstrap (RP-01).

Official files: README.md, AGENTS.md, Documents/**, rules/**, standards/**.
Plan files: plans/**.

Usage:
    python Tools/check_docs.py
"""

from __future__ import annotations

import re
import sys
from pathlib import Path
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parent.parent
PLANS_DIR = (ROOT / "plans").resolve()

OFFICIAL_FILES = {(ROOT / "README.md").resolve(), (ROOT / "AGENTS.md").resolve()}
OFFICIAL_DIRS = [(ROOT / name).resolve() for name in ("Documents", "rules", "standards")]

LINK_RE = re.compile(r"\[[^\]]*\]\(([^)]+)\)")
SPECIFIC_PLAN_RE = re.compile(r"plans/\d{6}_[A-Za-z0-9_-]+")
SKIP_PREFIXES = ("http://", "https://", "mailto:", "#")


def iter_markdown_files() -> list[Path]:
    files: list[Path] = []
    for path in ROOT.rglob("*.md"):
        parts = set(path.parts)
        if ".git" in parts or "build" in parts:
            continue
        files.append(path)
    return sorted(files)


def is_official(path: Path) -> bool:
    resolved = path.resolve()
    if resolved in OFFICIAL_FILES:
        return True
    return any(resolved.is_relative_to(directory) for directory in OFFICIAL_DIRS)


def strip_fenced_code(text: str) -> str:
    """Remove fenced code blocks so example links are not treated as real."""
    kept: list[str] = []
    in_fence = False
    for line in text.splitlines():
        if line.lstrip().startswith("```"):
            in_fence = not in_fence
            continue
        if not in_fence:
            kept.append(line)
    return "\n".join(kept)


def resolve_link(source: Path, raw_target: str) -> Path | None:
    target = raw_target.strip()
    if target.startswith("<") and target.endswith(">"):
        target = target[1:-1]
    if target.startswith(SKIP_PREFIXES):
        return None
    path_part = target.split("#", 1)[0]
    if not path_part:
        return None
    path_part = unquote(path_part)
    candidate = Path(path_part)
    if candidate.is_absolute():
        return candidate
    return (source.parent / candidate).resolve()


def main() -> int:
    broken: list[tuple[Path, str, str]] = []
    policy: list[tuple[Path, str, str]] = []
    links_checked = 0
    files = iter_markdown_files()

    for source in files:
        text = strip_fenced_code(source.read_text(encoding="utf-8"))
        official = is_official(source)

        if official:
            match = SPECIFIC_PLAN_RE.search(text)
            if match:
                policy.append((source, match.group(0), "official doc hardcodes a dated plan path (RP-01)"))

        for match in LINK_RE.finditer(text):
            raw_target = match.group(1)
            resolved = resolve_link(source, raw_target)
            if resolved is None:
                continue
            links_checked += 1

            if not resolved.exists():
                broken.append((source, raw_target, "target does not exist"))
                continue

            if official and resolved.is_relative_to(PLANS_DIR) and resolved != PLANS_DIR:
                policy.append((source, raw_target, "official doc links to a specific plan path (RP-06)"))

    for source, target, reason in broken:
        print(f"BROKEN  {source.relative_to(ROOT)} -> {target}: {reason}")
    for source, target, reason in policy:
        print(f"PLAN    {source.relative_to(ROOT)} -> {target}: {reason}")

    print(
        f"Checked {len(files)} Markdown files and {links_checked} relative links: "
        f"{len(broken)} broken, {len(policy)} plan-policy violations."
    )
    return 1 if broken or policy else 0


if __name__ == "__main__":
    sys.exit(main())
