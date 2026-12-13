#!/usr/bin/env python3
"""Print commit/tag checksum trailers from build-info.json files.

Usage:
    python Tools/build/checksum_trailer.py <output-dir-or-build-info.json> ...

Each maintained toolchain writes an Output/build-info.json. This tool turns
those records into trailer lines for a code-change commit or merge tag.
"""

from __future__ import annotations

import json
import sys
from pathlib import Path


def info_files(paths: list[str]) -> list[Path]:
    found: list[Path] = []
    for argument in paths:
        path = Path(argument)
        if path.is_dir():
            candidate = path / "build-info.json"
            if candidate.is_file():
                found.append(candidate)
        elif path.is_file():
            found.append(path)
    return found


def main() -> int:
    if len(sys.argv) < 2:
        print(
            "Usage: checksum_trailer.py <output-dir-or-build-info.json> ...",
            file=sys.stderr,
        )
        return 2

    lines: list[str] = []
    for info_path in info_files(sys.argv[1:]):
        document = json.loads(info_path.read_text(encoding="utf-8"))
        toolchain = document.get("toolchain", "unknown")
        config = document.get("config", "unknown")
        for artifact in document.get("artifacts", []):
            checksum = artifact.get("xor16") or artifact.get("sha256")
            if not checksum:
                continue
            name = artifact.get("name", "")
            suffix = Path(name).suffix.lower()
            if suffix not in (".hex", ".axf", ".elf"):
                continue
            algorithm = "xor16" if artifact.get("xor16") else "sha256"
            lines.append(
                f"Checksum: {toolchain} {config} {name} {algorithm}={checksum}"
            )

    if not lines:
        print("ERROR: no artifact checksums found", file=sys.stderr)
        return 1

    for line in sorted(lines):
        print(line)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
