#!/usr/bin/env python3
"""Compare two checksum manifests by content checksum, not by artifact name.

The manifests use the sha256sum-style form:
    <checksum> *<filename>

A rename changes the filename but not the firmware content. This tool compares
the multiset of checksum values so the result answers the real question: are
the built bytes identical according to the selected local checksum?
"""

from __future__ import annotations

import sys
from pathlib import Path


def read_hashes(path: Path) -> list[str]:
    hashes: list[str] = []
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split(maxsplit=1)
        if len(parts) == 2:
            hashes.append(parts[0].lower())
    return sorted(hashes)


def main() -> int:
    if len(sys.argv) != 3:
        print(f"Usage: {Path(sys.argv[0]).name} <manifest_a> <manifest_b>", file=sys.stderr)
        return 2

    a = Path(sys.argv[1])
    b = Path(sys.argv[2])
    for path in (a, b):
        if not path.is_file():
            print(f"ERROR: manifest not found: {path}", file=sys.stderr)
            return 2

    hashes_a = read_hashes(a)
    hashes_b = read_hashes(b)
    if hashes_a == hashes_b:
        print("CHECKSUM MATCH (content)")
        return 0

    print("CHECKSUM MISMATCH (content)")
    only_a = [value for value in hashes_a if value not in hashes_b]
    only_b = [value for value in hashes_b if value not in hashes_a]
    for value in only_a:
        print(f"  only in {a.name}: {value}")
    for value in only_b:
        print(f"  only in {b.name}: {value}")
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
