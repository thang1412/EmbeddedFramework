#!/usr/bin/env python3
"""Stage firmware artifacts, rename them canonically, and write checksums.

Called by the per-MCU Build_<MCU>.bat wrapper after an IDE build. The wrapper
owns device-specific settings; this script owns the common artifact and hash
logic.
"""

from __future__ import annotations

import argparse
import json
import re
import shutil
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]


def git_value(*args: str) -> str:
    try:
        return subprocess.check_output(
            ["git", "-C", str(REPO_ROOT), *args],
            text=True,
            stderr=subprocess.DEVNULL,
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return ""


def git_metadata() -> dict[str, object]:
    commit = git_value("rev-parse", "HEAD")
    describe = git_value("describe", "--tags", "--always", "--dirty")
    dirty = bool(git_value("status", "--porcelain"))
    return {
        "commit": commit or "unknown",
        "describe": describe or "unknown",
        "dirty": dirty,
    }


def safe_name(value: str) -> str:
    keep = []
    for ch in value:
        if ch.isalnum() or ch in ("-", "_", "."):
            keep.append(ch)
        else:
            keep.append("_")
    return "".join(keep).strip("_") or "unknown"


def xor16_file(path: Path) -> str:
    """Return the XOR of little-endian 16-bit words over the raw file bytes."""
    checksum = 0
    with path.open("rb") as handle:
        for chunk in iter(lambda: handle.read(1024 * 1024), b""):
            if len(chunk) % 2:
                chunk += b"\x00"
            for offset in range(0, len(chunk), 2):
                checksum ^= int.from_bytes(chunk[offset : offset + 2], "little")
    return f"{checksum:04X}"


def read_manifest(path: Path) -> dict[str, str]:
    entries: dict[str, str] = {}
    if not path.is_file():
        return entries
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split(maxsplit=1)
        if len(parts) == 2:
            entries[parts[1].lstrip("*")] = parts[0].lower()
    return entries


def find_artifact(source: Path, base: str, suffixes: tuple[str, ...]) -> Path | None:
    for suffix in suffixes:
        candidate = source / f"{base}{suffix}"
        if candidate.is_file():
            return candidate
    return None


def model_version_suffix(model_header: Path) -> str:
    """Return MODEL_VERSION_YEAR/MONTH/DAY/BUILD packed as YYMMDDBB digits.

    Reads the project Src/model_defines.h so firmware artifact names carry the
    compiled-in model version. Raises ValueError when the header is missing,
    a version field is missing, or a field is not a valid packed-BCD byte.
    """
    if not model_header.is_file():
        raise ValueError(f"model header not found: {model_header}")
    text = model_header.read_text(encoding="utf-8")

    fields = [
        "MODEL_VERSION_YEAR",
        "MODEL_VERSION_MONTH",
        "MODEL_VERSION_DAY",
        "MODEL_VERSION_BUILD",
    ]
    digits: list[str] = []
    for field in fields:
        match = re.search(
            rf"^\s*#define\s+{field}\s+(0[xX][0-9A-Fa-f]+|[0-9]+)[uUlL]*\b",
            text,
            re.MULTILINE,
        )
        if match is None:
            raise ValueError(f"missing {field} in {model_header}")
        value = int(match.group(1), 0)
        high = (value >> 4) & 0xF
        low = value & 0xF
        if value > 0xFF or high > 9 or low > 9:
            raise ValueError(
                f"{field} value {match.group(1)} is not a packed-BCD byte in {model_header}"
            )
        digits.append(f"{value:02X}")
    return "".join(digits)

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--toolchain", required=True)
    parser.add_argument("--role", default="app")
    parser.add_argument("--mcu", required=True)
    parser.add_argument("--board", required=True)
    parser.add_argument("--artifact-base", required=True)
    parser.add_argument(
        "--model-header",
        required=True,
        help="project Src/model_defines.h whose MODEL_VERSION_* fields are used in artifact names",
    )
    parser.add_argument("--source", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()

    source = args.source.resolve()
    output = args.output.resolve()
    if not source.is_dir():
        print(f"ERROR: artifact source directory not found: {source}", file=sys.stderr)
        return 1

    hex_file = find_artifact(source, args.artifact_base, (".hex",))
    exe_file = find_artifact(source, args.artifact_base, (".axf", ".elf"))
    map_file = find_artifact(source, args.artifact_base, (".map",))

    if hex_file is None:
        print(f"ERROR: no {args.artifact_base}.hex in {source}", file=sys.stderr)
        return 1
    if exe_file is None:
        print(
            f"ERROR: no {args.artifact_base}.axf or .elf in {source}",
            file=sys.stderr,
        )
        return 1

    git = git_metadata()
    base_stem = safe_name(args.artifact_base)
    try:
        model_suffix = model_version_suffix(Path(args.model_header))
    except (OSError, ValueError) as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 1
    hex_checksum = xor16_file(hex_file)
    exe_checksum = xor16_file(exe_file)
    modelversion_checksum = f"{model_suffix}_{hex_checksum}"
    hex_name = f"{base_stem}_{model_suffix}_{hex_checksum}.hex"
    exe_name = f"{base_stem}_{model_suffix}_{exe_checksum}{exe_file.suffix}"
    map_name = f"{base_stem}_{model_suffix}_{hex_checksum}.map" if map_file is not None else ""

    output.mkdir(parents=True, exist_ok=True)
    manifest = output / "checksums.xor16"
    previous_manifest = output / "checksums.previous.xor16"
    info = output / "build-info.json"

    previous = read_manifest(manifest)
    previous_artifacts: list[str] = []
    if info.is_file():
        try:
            previous_doc = json.loads(info.read_text(encoding="utf-8"))
            previous_artifacts = [
                str(item.get("name", ""))
                for item in previous_doc.get("artifacts", [])
                if isinstance(item, dict)
            ]
        except (OSError, json.JSONDecodeError):
            previous_artifacts = []
    if manifest.is_file():
        shutil.copyfile(manifest, previous_manifest)
        for name in [*previous, *previous_artifacts]:
            if name and Path(name).name == name:
                (output / name).unlink(missing_ok=True)
                (output / f"{name}.sha256").unlink(missing_ok=True)
    for stale in (
        "hex.sha256",
        "checksums.sha256",
        "checksums.previous.sha256",
        "checksums.xor32",
        "checksums.previous.xor32",
        "checksum-compare.txt",
    ):
        (output / stale).unlink(missing_ok=True)

    artifacts = [
        (hex_file, output / hex_name, hex_checksum),
        (exe_file, output / exe_name, exe_checksum),
    ]
    if map_file is not None:
        artifacts.append((map_file, output / map_name, ""))

    records = []
    hashable = {}
    for source_path, output_path, checksum in artifacts:
        shutil.copyfile(source_path, output_path)
        if checksum:
            hashable[output_path.name] = checksum
        records.append(
            {
                "name": output_path.name,
                "source": str(source_path),
                "size": output_path.stat().st_size,
                "xor16": checksum,
            }
        )

    manifest.write_text(
        "".join(f"{checksum} *{name}\n" for name, checksum in hashable.items()),
        encoding="utf-8",
    )

    current = read_manifest(manifest)
    if not previous:
        compare = "BASELINE_CREATED"
    elif sorted(current.values()) == sorted(previous.values()):
        compare = "MATCH"
    else:
        compare = "DIFF"

    document = {
        "schema": 2,
        "mcu": args.mcu,
        "board": args.board,
        "toolchain": args.toolchain,
        "role": args.role,
        "artifact_stem": base_stem,
        "model_version": model_suffix,
        "modelversion_checksum": modelversion_checksum,
        "git": git,
        "timestamp_utc": datetime.now(timezone.utc).isoformat(),
        "checksum_algorithm": "XOR-16",
        "checksum_scope": "raw file bytes",
        "checksum_word_order": "little-endian 16-bit",
        "artifact_manifest": manifest.name,
        "previous_compare": compare,
        "artifacts": records,
    }
    info.write_text(json.dumps(document, indent=2) + "\n", encoding="utf-8")

    print(f"Artifact staging complete: {args.toolchain}")
    print(f"  MCU:      {args.mcu}")
    print(f"  Board:    {args.board}")
    print(f"  Version:  {model_suffix}")
    print(f"  Git:      {git['describe']} ({str(git['commit'])[:12]})")
    print(f"  Output:   {output}")
    print(f"  Manifest: {manifest.name}")
    print(f"  Compare:  {compare}")
    for name, checksum in hashable.items():
        print(f"  {checksum} *{name}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
