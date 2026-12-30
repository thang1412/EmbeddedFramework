#!/usr/bin/env python3
"""Run the host CMake/CTest suite through the repository host preset.

This compatibility wrapper delegates to the canonical CMake preset commands
used by CI; it no longer owns a test list or compiler invocation.

Usage:
    python Tools/run_host_tests.py

Prerequisites: standalone CMake/CTest >=3.22 (with ctest), Ninja, and a host C
compiler on PATH. Set CC to select the host compiler for a clean configure
(remove build/host before changing CC, because CMake caches the compiler).
"""

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
COMMANDS = (
    ("cmake", ("--preset", "host")),
    ("cmake", ("--build", "--preset", "host")),
    ("ctest", ("--preset", "host", "--output-on-failure")),
)


def main() -> int:
    for tool in ("cmake", "ctest", "ninja"):
        if shutil.which(tool) is None:
            print(
                f"{tool} not found on PATH; install standalone CMake/CTest >=3.22, "
                "Ninja, and a host C compiler.",
                file=sys.stderr,
            )
            return 1

    for tool, args in COMMANDS:
        result = subprocess.run([tool, *args], cwd=ROOT, check=False)
        if result.returncode != 0:
            return result.returncode

    return 0


if __name__ == "__main__":
    sys.exit(main())
