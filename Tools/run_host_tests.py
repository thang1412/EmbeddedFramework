#!/usr/bin/env python3
"""Build and run host unit tests for framework code.

The M2 Common tests are standalone C programs compiled with the host C
compiler. CMake/CTest will own the host test build from M4; until then this
script provides one repeatable command for local verification.

Usage:
    python Tools/run_host_tests.py

Set the CC environment variable to select the host compiler (default: gcc).
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FRAMEWORK_INC = ROOT / "Framework" / "Inc"
TESTS = (
    {
        "name": "common",
        "source": ROOT / "Tests" / "Unit" / "test_common.c",
        "extra_flags": [],
    },
    {
        "name": "common_assert_disabled",
        "source": ROOT / "Tests" / "Unit" / "test_common_assert_disabled.c",
        "extra_flags": ["-DFW_ASSERT_ENABLED=0"],
    },
)


def find_compiler() -> str:
    requested = os.environ.get("CC", "gcc")
    resolved = shutil.which(requested)
    if resolved is None:
        raise SystemExit(f"host compiler not found: {requested} (set CC)")
    return resolved


def main() -> int:
    compiler = find_compiler()
    exe_suffix = ".exe" if os.name == "nt" else ""
    failures = 0

    with tempfile.TemporaryDirectory(prefix="ef_host_tests_") as tmp:
        build_dir = Path(tmp)
        for test in TESTS:
            output = build_dir / f"{test['name']}{exe_suffix}"
            command = [
                compiler,
                "-std=c11",
                "-Wall",
                "-Wextra",
                "-Werror",
                "-pedantic",
                "-I",
                str(FRAMEWORK_INC),
                *test["extra_flags"],
                str(test["source"]),
                "-o",
                str(output),
            ]
            compile_result = subprocess.run(command, capture_output=True, text=True, check=False)
            if compile_result.returncode != 0:
                print(f"FAIL compile {test['name']}")
                if compile_result.stdout:
                    print(compile_result.stdout.rstrip())
                if compile_result.stderr:
                    print(compile_result.stderr.rstrip())
                failures += 1
                continue

            run_result = subprocess.run([str(output)], capture_output=True, text=True, check=False)
            if run_result.returncode != 0:
                print(f"FAIL run {test['name']} (exit {run_result.returncode})")
                if run_result.stdout:
                    print(run_result.stdout.rstrip())
                if run_result.stderr:
                    print(run_result.stderr.rstrip())
                failures += 1
                continue

            print(f"PASS {test['name']}")

    if failures:
        print(f"{failures} host test(s) failed")
        return 1

    print(f"All {len(TESTS)} host tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
