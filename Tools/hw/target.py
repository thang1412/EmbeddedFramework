#!/usr/bin/env python3
"""Reusable STM32 target tool built on STM32CubeProgrammer CLI.

Provides probe/device info, firmware flashing, read-only SWD memory/core
register access, and a blink observation helper. No option-byte, read-out
protection, mass-erase, unlock, or register/memory write operation is
implemented; reads use STM32CubeProgrammer ``mode=HOTPLUG`` and issue no
halt/reset/write command. STM32CubeProgrammer/CoreSight may still perform
brief debug access for ``info`` or ``regs``, so do not treat those commands as
guaranteed halt-free on timing-sensitive targets. Firmware load addresses are
validated to stay inside the STM32 main flash window
``0x08000000..0x081FFFFF`` (2 MiB); option-byte/SYSTEM memory/OTP addresses
are rejected before the programmer is started.

Usage:
    python Tools/hw/target.py --programmer-cli <PATH_TO_STM32_Programmer_CLI> info
    python Tools/hw/target.py flash <FIRMWARE.hex> --dry-run
    python Tools/hw/target.py flash <FIRMWARE.hex> --confirm
    python Tools/hw/target.py flash <FIRMWARE.bin> --address 0x08000000 --confirm
    python Tools/hw/target.py read32 0x40020014 [--count N]
    python Tools/hw/target.py regs
    python Tools/hw/target.py blink [--address 0x40020014 --mask 0x20]

Programmer executable resolution (first match wins):
    1. --programmer-cli PATH            full executable path
    2. EF_STM32_PROGRAMMER_CLI          full executable path
    3. EF_STM32_PROGRAMMER_PATH         install directory (or its bin/)
    4. STM32_Programmer_CLI on PATH
    5. EF_CUBEIDE_EXE                   CubeIDE executable; bundled plugin is
                                        derived from its sibling plugins/
    6. Standard install locations (standalone STM32CubeProgrammer and
       CubeIDE-bundled plugins), newest natural version order

Safety:
    - Reads (info/read32/regs/blink) use SWD HOTPLUG and issue no halt/reset/
      write command; info/regs may still trigger brief debug access inside
      STM32CubeProgrammer/CoreSight on timing-sensitive targets.
    - flash only writes an explicit firmware file (.hex, .bin, .elf); .bin
      requires a 4-byte aligned --address, and every load address (bin address,
      Intel HEX data records, ELF PT_LOAD segments) must stay inside the STM32
      main flash window 0x08000000..0x081FFFFF (2 MiB). It never issues
      option-byte/RDP/unlock/erase-all/register-write commands. In
      non-interactive mode it refuses to run without --confirm; --dry-run only
      prints the command.

Exit codes:
    0 success / blink PASS; 1 tool failure / target error / blink FAIL;
    2 usage, validation, discovery error or refused/declined flash;
    3 blink INCONCLUSIVE.
"""

from __future__ import annotations

import argparse
import glob
import os
import re
import shutil
import struct
import subprocess
import sys
import threading
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Callable, Iterable, Mapping, Sequence, TextIO

EXIT_OK = 0
EXIT_FAILURE = 1
EXIT_USAGE = 2
EXIT_INCONCLUSIVE = 3

PROGRAMMER_CLI_NAMES = ("STM32_Programmer_CLI.exe", "STM32_Programmer_CLI")

ALLOWED_FIRMWARE_SUFFIXES = frozenset({".hex", ".bin", ".elf"})
MAX_32BIT = 0xFFFFFFFF
ADDRESS_ALIGNMENT = 4
MAX_READ_WORDS = 64
STM32_FLASH_START = 0x08000000
STM32_FLASH_END = 0x08200000
ELF_PT_LOAD = 1

READ_TIMEOUT_S = 30.0
INFO_TIMEOUT_S = 30.0
FLASH_TIMEOUT_S = 600.0

NUCLEO_F446RE_LD2_ADDRESS = "0x40020014"
NUCLEO_F446RE_LD2_MASK = "0x20"

MIN_BLINK_TRANSITIONS = 3
MIN_FAIL_INTERVALS = 3
PASS_TOLERANCE_RATIO = 0.30
FAIL_WINDOW_LOW_RATIO = 0.50
FAIL_WINDOW_HIGH_RATIO = 3.00
MAX_BLINK_SAMPLES = 5000
BLINK_DURATION_MIN_MS = 100
BLINK_DURATION_MAX_MS = 60000
HALF_PERIOD_MIN_MS = 10
HALF_PERIOD_MAX_MS = 30000

FAILURE_MARKERS = (
    "no stm32 target found",
    "unable to get core id",
    "unable to connect",
    "no device found",
    "verification failed",
    "download failed",
)
ERROR_LINE_RE = re.compile(r"(?im)^\s*(?:error|fatal)\s*:")
READ32_LINE_RE = re.compile(r"^\s*0x([0-9A-Fa-f]{1,8})\s*:(.*)$")
READ32_VALUE_RE = re.compile(r"^(?:0x)?([0-9A-Fa-f]{1,8})$")


class TargetError(RuntimeError):
    """A programmer invocation or target observation failed."""


@dataclass(frozen=True)
class ProgrammerLocation:
    path: Path
    source: str


@dataclass(frozen=True)
class RunResult:
    returncode: int | None
    output: str
    error: str | None = None

    @property
    def ok(self) -> bool:
        return self.error is None and self.returncode == 0


# ---------------------------------------------------------------------------
# Programmer CLI discovery
# ---------------------------------------------------------------------------


def natural_key(value: str) -> list[tuple[int, object]]:
    return [
        (0, int(part)) if part.isdigit() else (1, part.lower())
        for part in re.split(r"(\d+)", value)
    ]


def newest_existing(candidates: Iterable[Path]) -> Path | None:
    existing: dict[str, Path] = {}
    for path in candidates:
        if path.is_file():
            existing.setdefault(os.path.normcase(str(path.resolve())), path)
    if not existing:
        return None
    return max(
        existing.values(), key=lambda path: (natural_key(str(path)), str(path))
    )


def collect_existing_files(patterns: Iterable[str | Path]) -> list[Path]:
    found: dict[str, Path] = {}
    for pattern in patterns:
        expanded = os.path.expandvars(os.path.expanduser(str(pattern)))
        for match in glob.glob(expanded):
            path = Path(match)
            if not path.is_file():
                continue
            found.setdefault(os.path.normcase(str(path.resolve())), path)
    return list(found.values())


def programmer_search_patterns(
    env: Mapping[str, str] | None = None,
    platform_name: str | None = None,
    home: Path | None = None,
    *,
    system_roots: bool = True,
) -> list[str]:
    """Return glob patterns for standard STM32CubeProgrammer installs.

    ``system_roots=False`` keeps only user/home and environment-derived roots;
    it is intended for tests with temporary directories.
    """
    env = os.environ if env is None else env
    platform_name = sys.platform if platform_name is None else platform_name
    home = Path.home() if home is None else home
    patterns: list[str] = []

    def add_standalone(bin_dir: Path) -> None:
        for name in PROGRAMMER_CLI_NAMES:
            patterns.append(str(bin_dir / name))

    def add_plugin(plugins_dir: Path) -> None:
        plugin_glob = "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer*"
        for name in PROGRAMMER_CLI_NAMES:
            patterns.append(str(plugins_dir / plugin_glob / "tools" / "bin" / name))

    if platform_name.startswith("win"):
        program_files = [
            Path(env[key])
            for key in ("ProgramFiles", "ProgramFiles(x86)")
            if env.get(key)
        ]
        if not program_files:
            program_files = [
                Path("C:/Program Files"),
                Path("C:/Program Files (x86)"),
            ]
        for base in program_files:
            add_standalone(
                base / "STMicroelectronics" / "STM32Cube" / "STM32CubeProgrammer" / "bin"
            )
            add_plugin(
                base
                / "STMicroelectronics"
                / "STM32Cube"
                / "STM32CubeIDE_*"
                / "STM32CubeIDE"
                / "plugins"
            )
            add_plugin(
                base
                / "STMicroelectronics"
                / "STM32Cube"
                / "STM32CubeIDE_*"
                / "plugins"
            )
        add_standalone(home / "ST" / "STM32CubeProgrammer" / "bin")
        add_standalone(home / "ST" / "stm32cubeprogrammer" / "bin")
        cubeide_roots: list[Path] = [home / "ST", home]
        if system_roots:
            cubeide_roots.insert(0, Path("C:/ST"))
            add_standalone(Path("C:/ST/STM32CubeProgrammer/bin"))
            add_standalone(Path("C:/ST/stm32cubeprogrammer/bin"))
        for base in cubeide_roots:
            add_plugin(base / "STM32CubeIDE_*" / "STM32CubeIDE" / "plugins")
            add_plugin(base / "STM32CubeIDE_*" / "plugins")
    elif platform_name == "darwin":
        app_dirs: list[Path] = [home / "Applications"]
        if system_roots:
            app_dirs.insert(0, Path("/Applications"))
        for app_dir in app_dirs:
            add_plugin(
                app_dir / "STM32CubeIDE.app" / "Contents" / "Eclipse" / "plugins"
            )
            add_standalone(
                app_dir
                / "STMicroelectronics"
                / "STM32Cube"
                / "STM32CubeProgrammer"
                / "STM32CubeProgrammer.app"
                / "Contents"
                / "MacOS"
                / "bin"
            )
            add_standalone(
                app_dir
                / "STMicroelectronics"
                / "STM32Cube"
                / "STM32CubeProgrammer"
                / "bin"
            )
        add_standalone(
            home / "STMicroelectronics" / "STM32Cube" / "STM32CubeProgrammer" / "bin"
        )
        if system_roots:
            for base in (Path("/opt/st"), Path("/opt/ST")):
                add_standalone(base / "stm32cubeprogrammer" / "bin")
                add_standalone(base / "STM32CubeProgrammer" / "bin")
                add_plugin(base / "stm32cubeide_*" / "plugins")
                add_plugin(base / "stm32cubeide_*" / "STM32CubeIDE" / "plugins")
                add_plugin(base / "STM32CubeIDE_*" / "plugins")
    else:
        bases: list[Path] = []
        if system_roots:
            bases.extend([Path("/opt/st"), Path("/opt/ST")])
            add_standalone(
                Path("/usr/local/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin")
            )
        for base in bases:
            add_standalone(base / "stm32cubeprogrammer" / "bin")
            add_standalone(base / "STM32CubeProgrammer" / "bin")
        for base in (home / "ST", home):
            add_standalone(base / "stm32cubeprogrammer" / "bin")
            add_standalone(base / "STM32CubeProgrammer" / "bin")
        add_standalone(
            home
            / "STMicroelectronics"
            / "STM32Cube"
            / "STM32CubeProgrammer"
            / "bin"
        )
        for base in [home / "ST", home, *bases]:
            add_plugin(base / "stm32cubeide_*" / "plugins")
            add_plugin(base / "stm32cubeide_*" / "STM32CubeIDE" / "plugins")
            add_plugin(base / "STM32CubeIDE_*" / "plugins")
            add_plugin(base / "STM32CubeIDE_*" / "STM32CubeIDE" / "plugins")
    return list(dict.fromkeys(patterns))


def _require_programmer_file(path: Path, source: str) -> Path:
    if path.is_dir():
        raise ValueError(
            f"{source} is a directory, expected the STM32_Programmer_CLI "
            f"executable: {path}"
        )
    if not path.is_file():
        raise ValueError(f"{source} is not a file: {path}")
    return path


def _find_programmer_in_directory(directory: Path) -> Path | None:
    if directory.is_file():
        if directory.name not in PROGRAMMER_CLI_NAMES:
            raise ValueError(
                "EF_STM32_PROGRAMMER_PATH must point to a directory containing "
                "STM32_Programmer_CLI or to STM32_Programmer_CLI itself: "
                f"{directory}"
            )
        return directory
    if not directory.is_dir():
        return None
    candidates: list[Path] = []
    for base in (directory, directory / "bin"):
        for name in PROGRAMMER_CLI_NAMES:
            candidate = base / name
            if candidate.is_file():
                candidates.append(candidate)
    return newest_existing(candidates)


def _plugin_patterns_for_dir(plugins_dir: Path) -> list[str]:
    plugin_glob = "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer*"
    return [
        str(plugins_dir / plugin_glob / "tools" / "bin" / name)
        for name in PROGRAMMER_CLI_NAMES
    ]


def find_cubeide_bundled_programmer(cubeide_exe: Path) -> Path | None:
    if not cubeide_exe.is_file():
        return None
    parent = cubeide_exe.parent
    plugin_dirs = [
        parent / "plugins",
        parent / "STM32CubeIDE" / "plugins",
        parent / "Eclipse" / "plugins",
        parent.parent / "Eclipse" / "plugins",
    ]
    patterns: list[str] = []
    for plugins_dir in plugin_dirs:
        patterns.extend(_plugin_patterns_for_dir(plugins_dir))
    return newest_existing(collect_existing_files(patterns))


def missing_programmer_message(patterns: Sequence[str]) -> str:
    lines = [
        "STM32_Programmer_CLI was not found. Use one of:",
        "  --programmer-cli <PATH>          full path to STM32_Programmer_CLI(.exe)",
        "  EF_STM32_PROGRAMMER_CLI=<PATH>   full path to STM32_Programmer_CLI(.exe)",
        "  EF_STM32_PROGRAMMER_PATH=<DIR>   STM32CubeProgrammer install directory (or bin/)",
        "  EF_CUBEIDE_EXE=<PATH>            CubeIDE executable; bundled programmer derived from plugins/",
        "  PATH                             add STM32_Programmer_CLI to PATH",
        "Install STM32CubeProgrammer or STM32CubeIDE, or set one of the overrides above.",
    ]
    if patterns:
        lines.append("Searched standard locations:")
        lines.extend(f"  {pattern}" for pattern in patterns)
    return "\n".join(lines)


def find_programmer_cli(
    explicit: str | None = None,
    env: Mapping[str, str] | None = None,
    *,
    which: Callable[[str], str | None] | None = None,
    platform_name: str | None = None,
    home: Path | None = None,
    search_patterns: Sequence[str] | None = None,
) -> ProgrammerLocation:
    env = os.environ if env is None else env
    platform_name = sys.platform if platform_name is None else platform_name
    home = Path.home() if home is None else home
    which_fn = shutil.which if which is None else which

    if explicit:
        path = _require_programmer_file(Path(explicit), "--programmer-cli")
        return ProgrammerLocation(path, "--programmer-cli")
    env_cli = env.get("EF_STM32_PROGRAMMER_CLI", "").strip()
    if env_cli:
        path = _require_programmer_file(Path(env_cli), "EF_STM32_PROGRAMMER_CLI")
        return ProgrammerLocation(path, "EF_STM32_PROGRAMMER_CLI")
    env_path = env.get("EF_STM32_PROGRAMMER_PATH", "").strip()
    if env_path:
        directory = Path(env_path)
        if not directory.exists():
            raise ValueError(
                f"EF_STM32_PROGRAMMER_PATH does not exist: {env_path}"
            )
        found = _find_programmer_in_directory(directory)
        if found is None:
            raise ValueError(
                "EF_STM32_PROGRAMMER_PATH does not contain STM32_Programmer_CLI "
                f"(checked the directory and its bin/): {env_path}"
            )
        return ProgrammerLocation(found, "EF_STM32_PROGRAMMER_PATH")
    for name in ("STM32_Programmer_CLI", "STM32_Programmer_CLI.exe"):
        on_path = which_fn(name)
        if on_path:
            path = Path(on_path)
            if path.is_file():
                return ProgrammerLocation(path, "PATH")
    cubeide_exe = env.get("EF_CUBEIDE_EXE", "").strip()
    if cubeide_exe:
        derived = find_cubeide_bundled_programmer(Path(cubeide_exe))
        if derived is not None:
            return ProgrammerLocation(derived, "EF_CUBEIDE_EXE plugins")
    patterns = (
        list(search_patterns)
        if search_patterns is not None
        else programmer_search_patterns(env, platform_name, home)
    )
    found = newest_existing(collect_existing_files(patterns))
    if found is not None:
        return ProgrammerLocation(found, "auto-discovery")
    raise ValueError(missing_programmer_message(patterns))


# ---------------------------------------------------------------------------
# Commands and validation
# ---------------------------------------------------------------------------


def swd_hotplug_connect() -> list[str]:
    return ["-c", "port=SWD", "mode=HOTPLUG"]


def info_command(exe: Path) -> list[str]:
    return [str(exe), *swd_hotplug_connect()]


def flash_command(
    exe: Path,
    firmware: Path,
    *,
    address: int | None,
    port: str = "SWD",
    verify: bool = True,
    reset: bool = True,
) -> list[str]:
    command = [str(exe), "-c", f"port={port}", "-w", str(firmware)]
    if address is not None:
        command.append(f"0x{address:08X}")
    if verify:
        command.append("-v")
    if reset:
        command.append("-rst")
    return command


def read32_command(exe: Path, address: int, count: int = 1) -> list[str]:
    return [
        str(exe),
        *swd_hotplug_connect(),
        "-r32",
        f"0x{address:08X}",
        str(count * 4),
    ]


def regs_command(exe: Path) -> list[str]:
    return [str(exe), *swd_hotplug_connect(), "-coreReg"]


def format_command(command: Sequence[str]) -> str:
    return " ".join(
        f'"{argument}"' if " " in argument else argument for argument in command
    )


def parse_uint(text: str, name: str) -> int:
    value = text.strip()
    if re.fullmatch(r"0[xX][0-9A-Fa-f]+", value):
        return int(value, 16)
    if re.fullmatch(r"[0-9]+", value):
        return int(value, 10)
    raise ValueError(
        f"{name} must be a decimal or 0x-prefixed hexadecimal number: {text!r}"
    )


def validate_address(value: int, name: str = "address") -> int:
    if value < 0 or value > MAX_32BIT:
        raise ValueError(
            f"{name} is outside the 32-bit address range "
            f"0x00000000..0x{MAX_32BIT:08X}: {value}"
        )
    if value % ADDRESS_ALIGNMENT:
        raise ValueError(
            f"{name} must be {ADDRESS_ALIGNMENT}-byte aligned: 0x{value:08X}"
        )
    return value


def parse_address(text: str, name: str = "address") -> int:
    return validate_address(parse_uint(text, name), name)


def parse_mask(text: str) -> int:
    value = parse_uint(text, "mask")
    if value == 0 or value > MAX_32BIT:
        raise ValueError(f"mask must be a nonzero 32-bit value: {text!r}")
    return value


def validate_count(count: int, name: str = "count") -> int:
    if count < 1 or count > MAX_READ_WORDS:
        raise ValueError(
            f"{name} must be between 1 and {MAX_READ_WORDS}: {count}"
        )
    return count


def parse_count(text: str) -> int:
    return validate_count(parse_uint(text, "count"))


def validate_read_range(address: int, count: int) -> None:
    validate_address(address)
    validate_count(count)
    end = address + count * 4
    if end > MAX_32BIT + 1:
        raise ValueError(
            f"read range 0x{address:08X}..0x{end - 1:08X} exceeds the 32-bit "
            "address space"
        )


def parse_bounded_int(
    text: str, name: str, minimum: int, maximum: int
) -> int:
    value = parse_uint(text, name)
    if value < minimum or value > maximum:
        raise ValueError(
            f"{name} must be between {minimum} and {maximum}: {value}"
        )
    return value


def validate_firmware_file(file_value: str | Path) -> Path:
    path = Path(file_value)
    if not path.exists():
        raise ValueError(f"firmware file not found: {path}")
    if path.is_dir():
        raise ValueError(f"firmware path is a directory, not a file: {path}")
    if not path.is_file():
        raise ValueError(f"firmware path is not a regular file: {path}")
    suffix = path.suffix.lower()
    if suffix not in ALLOWED_FIRMWARE_SUFFIXES:
        allowed = ", ".join(sorted(ALLOWED_FIRMWARE_SUFFIXES))
        shown = path.suffix or "(none)"
        raise ValueError(
            f"unsupported firmware extension {shown!r}; allowed extensions: "
            f"{allowed}"
        )
    try:
        size = path.stat().st_size
    except OSError as exc:
        raise ValueError(f"cannot read firmware file size {path}: {exc}") from exc
    if size <= 0:
        raise ValueError(f"firmware file is empty: {path}")
    return path


def validate_flash_range(start: int, size: int, source: str) -> None:
    if size <= 0:
        raise ValueError(f"{source} has an empty load range: 0x{start:08X}")
    end = start + size
    if start < STM32_FLASH_START or end > STM32_FLASH_END:
        raise ValueError(
            f"{source} load range 0x{start:08X}..0x{end - 1:08X} is outside "
            f"the allowed STM32 main flash window "
            f"0x{STM32_FLASH_START:08X}..0x{STM32_FLASH_END - 1:08X}; "
            "option-byte/system-memory/OTP writes are rejected"
        )


def intel_hex_data_ranges(path: Path) -> list[tuple[int, int]]:
    try:
        text = path.read_text(encoding="ascii")
    except (OSError, UnicodeDecodeError) as exc:
        raise ValueError(f"cannot read Intel HEX firmware {path}: {exc}") from exc
    ranges: list[tuple[int, int]] = []
    base = 0
    eof_seen = False
    for line_no, raw_line in enumerate(text.splitlines(), start=1):
        line = raw_line.strip()
        if not line:
            continue
        if eof_seen:
            raise ValueError(
                f"Intel HEX record after EOF at line {line_no} in {path}"
            )
        if not line.startswith(":"):
            raise ValueError(f"invalid Intel HEX line {line_no} in {path}")
        digits = line[1:]
        if len(digits) < 10 or len(digits) % 2 != 0 or re.fullmatch(
            r"[0-9A-Fa-f]+", digits
        ) is None:
            raise ValueError(f"malformed Intel HEX line {line_no} in {path}")
        record = bytes.fromhex(digits)
        count = record[0]
        if len(record) != count + 5:
            raise ValueError(
                f"Intel HEX byte count mismatch at line {line_no} in {path}"
            )
        if sum(record) & 0xFF:
            raise ValueError(
                f"Intel HEX checksum mismatch at line {line_no} in {path}"
            )
        address = (record[1] << 8) | record[2]
        record_type = record[3]
        payload = record[4:-1]
        if record_type == 0x00:
            if count > 0:
                start = base + address
                ranges.append((start, start + count))
        elif record_type == 0x01:
            if count != 0:
                raise ValueError(
                    f"invalid Intel HEX EOF record at line {line_no} in {path}"
                )
            eof_seen = True
        elif record_type == 0x02:
            if count != 2:
                raise ValueError(
                    f"invalid Intel HEX segment record at line {line_no} in {path}"
                )
            base = ((payload[0] << 8) | payload[1]) << 4
        elif record_type == 0x04:
            if count != 2:
                raise ValueError(
                    f"invalid Intel HEX linear record at line {line_no} in {path}"
                )
            base = ((payload[0] << 8) | payload[1]) << 16
        elif record_type in (0x03, 0x05):
            if count != 4:
                raise ValueError(
                    f"invalid Intel HEX start record at line {line_no} in {path}"
                )
        else:
            raise ValueError(
                f"unsupported Intel HEX record type 0x{record_type:02X} at "
                f"line {line_no} in {path}"
            )
    if not eof_seen:
        raise ValueError(f"Intel HEX file has no EOF record: {path}")
    if not ranges:
        raise ValueError(f"Intel HEX file contains no data records: {path}")
    return ranges


def elf_load_ranges(path: Path) -> list[tuple[int, int]]:
    try:
        data = path.read_bytes()
    except OSError as exc:
        raise ValueError(f"cannot read ELF firmware {path}: {exc}") from exc
    if len(data) < 16 or data[:4] != b"\x7fELF":
        raise ValueError(f"not an ELF file: {path}")
    elf_class = data[4]
    if data[5] != 1:
        raise ValueError(f"only little-endian ELF is supported: {path}")
    if elf_class == 1:
        if len(data) < 52:
            raise ValueError(f"truncated ELF32 header: {path}")
        e_phoff = struct.unpack_from("<I", data, 28)[0]
        e_phentsize = struct.unpack_from("<H", data, 42)[0]
        e_phnum = struct.unpack_from("<H", data, 44)[0]
        header_format = "<8I"
        min_phentsize = 32
        p_offset_index = 1
        p_paddr_index = 3
        p_filesz_index = 4
    elif elf_class == 2:
        if len(data) < 64:
            raise ValueError(f"truncated ELF64 header: {path}")
        e_phoff = struct.unpack_from("<Q", data, 32)[0]
        e_phentsize = struct.unpack_from("<H", data, 54)[0]
        e_phnum = struct.unpack_from("<H", data, 56)[0]
        header_format = "<IIQQQQQQ"
        min_phentsize = 56
        p_offset_index = 2
        p_paddr_index = 4
        p_filesz_index = 5
    else:
        raise ValueError(f"unsupported ELF class {elf_class} in {path}")
    if e_phnum == 0 or e_phentsize < min_phentsize:
        raise ValueError(f"ELF has no valid program headers: {path}")
    if e_phoff + e_phnum * e_phentsize > len(data):
        raise ValueError(f"ELF program header table is out of range: {path}")
    ranges: list[tuple[int, int]] = []
    for index in range(e_phnum):
        offset = e_phoff + index * e_phentsize
        fields = struct.unpack_from(header_format, data, offset)
        if fields[0] != ELF_PT_LOAD:
            continue
        p_offset = fields[p_offset_index]
        p_paddr = fields[p_paddr_index]
        p_filesz = fields[p_filesz_index]
        if p_filesz == 0:
            continue
        if p_offset + p_filesz > len(data):
            raise ValueError(
                f"ELF load segment {index} extends past end of file: {path}"
            )
        ranges.append((p_paddr, p_paddr + p_filesz))
    if not ranges:
        raise ValueError(f"ELF file contains no loadable segments: {path}")
    return ranges


def validate_firmware_load_addresses(firmware: Path, address: int | None) -> None:
    size = firmware.stat().st_size
    suffix = firmware.suffix.lower()
    if suffix == ".bin":
        assert address is not None
        validate_flash_range(address, size, "binary image")
        return
    if suffix == ".hex":
        ranges = intel_hex_data_ranges(firmware)
        for start, end in ranges:
            validate_flash_range(start, end - start, "Intel HEX record")
        return
    if suffix == ".elf":
        for start, end in elf_load_ranges(firmware):
            validate_flash_range(start, end - start, "ELF load segment")
        return
    raise ValueError(f"unsupported firmware extension: {firmware.suffix}")


@dataclass(frozen=True)
class FlashRequest:
    firmware: Path
    size: int
    address: int | None
    port: str
    verify: bool
    reset: bool


def prepare_flash(
    file_value: str,
    address_text: str | None,
    port: str,
    *,
    verify: bool = True,
    reset: bool = True,
) -> FlashRequest:
    if port not in ("SWD", "JTAG"):
        raise ValueError(f"--port must be SWD or JTAG: {port!r}")
    firmware = validate_firmware_file(file_value)
    size = firmware.stat().st_size
    if firmware.suffix.lower() == ".bin":
        if address_text is None:
            raise ValueError("--address is required for .bin firmware files")
        address = parse_address(address_text, "--address")
        if address + size > MAX_32BIT + 1:
            raise ValueError(
                f"binary image ({size} bytes) at 0x{address:08X} exceeds the "
                "32-bit address space"
            )
    else:
        if address_text is not None:
            raise ValueError(
                "--address is only valid for .bin firmware files"
            )
        address = None
    validate_firmware_load_addresses(firmware, address)
    return FlashRequest(
        firmware=firmware.resolve(),
        size=size,
        address=address,
        port=port,
        verify=verify,
        reset=reset,
    )


@dataclass(frozen=True)
class BlinkOptions:
    address: int
    mask: int
    duration_ms: int
    pass_half_ms: int
    fail_half_ms: int


def validate_blink_options(
    address_text: str,
    mask_text: str,
    duration_ms_text: str,
    pass_half_ms_text: str,
    fail_half_ms_text: str,
) -> BlinkOptions:
    address = parse_address(address_text, "--address")
    mask = parse_mask(mask_text)
    duration_ms = parse_bounded_int(
        duration_ms_text,
        "--duration-ms",
        BLINK_DURATION_MIN_MS,
        BLINK_DURATION_MAX_MS,
    )
    pass_half_ms = parse_bounded_int(
        pass_half_ms_text,
        "--pass-half-ms",
        HALF_PERIOD_MIN_MS,
        HALF_PERIOD_MAX_MS,
    )
    fail_half_ms = parse_bounded_int(
        fail_half_ms_text,
        "--fail-half-ms",
        HALF_PERIOD_MIN_MS,
        HALF_PERIOD_MAX_MS,
    )
    if fail_half_ms >= pass_half_ms:
        raise ValueError(
            f"--fail-half-ms ({fail_half_ms}) must be smaller than "
            f"--pass-half-ms ({pass_half_ms})"
        )
    return BlinkOptions(
        address=address,
        mask=mask,
        duration_ms=duration_ms,
        pass_half_ms=pass_half_ms,
        fail_half_ms=fail_half_ms,
    )


def parse_read32_output(text: str) -> list[tuple[int, int]]:
    words: list[tuple[int, int]] = []
    for line in text.splitlines():
        match = READ32_LINE_RE.match(line)
        if match is None:
            continue
        address = int(match.group(1), 16)
        for token in match.group(2).split():
            value_match = READ32_VALUE_RE.fullmatch(token)
            if value_match is None:
                continue
            words.append((address, int(value_match.group(1), 16)))
            address += 4
    return words


# ---------------------------------------------------------------------------
# Blink sampling and classification
# ---------------------------------------------------------------------------


@dataclass(frozen=True)
class BlinkClassification:
    status: str
    reason: str
    intervals_ms: tuple[float, ...]
    transition_count: int
    pass_window_ms: tuple[float, float]
    fail_window_ms: tuple[float, float]


def blink_windows(
    pass_half_ms: float, fail_half_ms: float
) -> tuple[tuple[float, float], tuple[float, float]]:
    pass_window = (
        pass_half_ms * (1.0 - PASS_TOLERANCE_RATIO),
        pass_half_ms * (1.0 + PASS_TOLERANCE_RATIO),
    )
    fail_window = (
        fail_half_ms * FAIL_WINDOW_LOW_RATIO,
        fail_half_ms * FAIL_WINDOW_HIGH_RATIO,
    )
    return pass_window, fail_window


def classify_blink_samples(
    samples: Sequence[tuple[float, int]],
    mask: int,
    *,
    pass_half_ms: float = 500.0,
    fail_half_ms: float = 100.0,
) -> BlinkClassification:
    """Classify sampled (time_seconds, raw_value) pairs as PASS/FAIL/INCONCLUSIVE.

    A transition is counted when the masked bit differs from the previous
    sample. The observed half-period intervals must all match the PASS window
    ([0.7, 1.3] x pass_half_ms, at least two intervals) or the FAIL window
    ([0.5, 3.0] x fail_half_ms, at least three intervals), on a sufficiently
    long observation window; anything else is INCONCLUSIVE.
    """
    if mask <= 0 or mask > MAX_32BIT:
        raise ValueError(f"mask must be a nonzero 32-bit value: {mask:#x}")
    if pass_half_ms <= 0 or fail_half_ms <= 0:
        raise ValueError("half periods must be positive")
    if fail_half_ms >= pass_half_ms:
        raise ValueError("fail_half_ms must be smaller than pass_half_ms")
    pass_window, fail_window = blink_windows(pass_half_ms, fail_half_ms)
    pass_low, pass_high = pass_window
    fail_low, fail_high = fail_window

    transitions: list[tuple[float, int]] = []
    previous_state: int | None = None
    previous_time: float | None = None
    for index, sample in enumerate(samples):
        try:
            timestamp, value = sample
        except (TypeError, ValueError) as exc:
            raise ValueError(
                f"sample {index} must be a (time_seconds, value) pair"
            ) from exc
        timestamp = float(timestamp)
        if previous_time is not None and timestamp < previous_time:
            raise ValueError("sample timestamps must be in non-decreasing order")
        state = 1 if (int(value) & mask) else 0
        if previous_state is not None and state != previous_state:
            transitions.append((timestamp, state))
        previous_state = state
        previous_time = timestamp

    intervals = tuple(
        (later[0] - earlier[0]) * 1000.0
        for earlier, later in zip(transitions, transitions[1:])
    )
    transition_count = len(transitions)

    def result(status: str, reason: str) -> BlinkClassification:
        return BlinkClassification(
            status=status,
            reason=reason,
            intervals_ms=intervals,
            transition_count=transition_count,
            pass_window_ms=pass_window,
            fail_window_ms=fail_window,
        )

    if not samples:
        return result("INCONCLUSIVE", "no samples were captured")
    if transition_count < MIN_BLINK_TRANSITIONS:
        return result(
            "INCONCLUSIVE",
            f"only {transition_count} transition(s) observed; at least "
            f"{MIN_BLINK_TRANSITIONS} are required (extend --duration-ms or "
            "check the blink stimulus)",
        )
    span_ms = (float(samples[-1][0]) - float(samples[0][0])) * 1000.0
    min_span_ms = max(pass_half_ms, 2.0 * fail_half_ms)
    if span_ms < min_span_ms:
        return result(
            "INCONCLUSIVE",
            f"observation window {span_ms:.0f} ms is shorter than the required "
            f"{min_span_ms:.0f} ms",
        )

    epsilon = 1e-9
    pass_matches = [
        pass_low - epsilon <= dt <= pass_high + epsilon for dt in intervals
    ]
    fail_matches = [
        fail_low - epsilon <= dt <= fail_high + epsilon for dt in intervals
    ]
    formatted = ", ".join(f"{dt:.0f}" for dt in intervals)
    if all(pass_matches) and not any(fail_matches):
        return result(
            "PASS",
            f"all {len(intervals)} observed half-period interval(s) are within "
            f"the PASS window {pass_low:.0f}-{pass_high:.0f} ms "
            f"(expected {pass_half_ms:g} ms)",
        )
    if all(fail_matches) and not any(pass_matches):
        if len(intervals) < MIN_FAIL_INTERVALS:
            return result(
                "INCONCLUSIVE",
                f"only {len(intervals)} fast interval(s) observed; at least "
                f"{MIN_FAIL_INTERVALS} are required for FAIL evidence",
            )
        return result(
            "FAIL",
            f"all {len(intervals)} observed half-period interval(s) are within "
            f"the FAIL window {fail_low:.0f}-{fail_high:.0f} ms "
            f"(expected {fail_half_ms:g} ms)",
        )
    if all(pass_matches) and all(fail_matches) and intervals:
        reason = (
            f"observed intervals [{formatted}] ms fit both PASS and FAIL "
            f"windows (PASS {pass_low:.0f}-{pass_high:.0f} ms, "
            f"FAIL {fail_low:.0f}-{fail_high:.0f} ms overlap)"
        )
    else:
        reason = (
            f"observed half-period intervals [{formatted}] ms do not "
            f"consistently match the PASS window "
            f"{pass_low:.0f}-{pass_high:.0f} ms or the FAIL window "
            f"{fail_low:.0f}-{fail_high:.0f} ms"
        )
    return result("INCONCLUSIVE", reason)


# ---------------------------------------------------------------------------
# Programmer invocation
# ---------------------------------------------------------------------------


def _to_text(value: object) -> str:
    if value is None:
        return ""
    if isinstance(value, bytes):
        return value.decode("utf-8", errors="replace")
    return str(value)


def run_capture(
    command: Sequence[str], timeout: float | None = READ_TIMEOUT_S
) -> RunResult:
    try:
        completed = subprocess.run(
            list(command),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            errors="replace",
            timeout=timeout,
        )
    except subprocess.TimeoutExpired as exc:
        return RunResult(
            None, _to_text(exc.stdout), f"timed out after {timeout:g} seconds"
        )
    except OSError as exc:
        return RunResult(None, "", f"cannot start {command[0]}: {exc}")
    return RunResult(completed.returncode, completed.stdout or "")


def run_streaming(
    command: Sequence[str], timeout: float | None = None
) -> RunResult:
    try:
        process = subprocess.Popen(
            list(command),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            errors="replace",
        )
    except OSError as exc:
        return RunResult(None, "", f"cannot start {command[0]}: {exc}")

    chunks: list[str] = []

    def pump() -> None:
        assert process.stdout is not None
        for line in process.stdout:
            chunks.append(line)
            sys.stdout.write(line)
            sys.stdout.flush()

    reader = threading.Thread(target=pump, daemon=True)
    reader.start()
    timed_out = False
    try:
        process.wait(timeout=timeout)
    except subprocess.TimeoutExpired:
        timed_out = True
        try:
            process.kill()
        except OSError:
            pass
        process.wait()
    reader.join(timeout=5.0)
    output = "".join(chunks)
    if timed_out:
        return RunResult(
            None, output, f"timed out after {timeout:g} seconds"
        )
    return RunResult(process.returncode, output)


def output_indicates_failure(text: str) -> bool:
    lowered = text.lower()
    if any(marker in lowered for marker in FAILURE_MARKERS):
        return True
    return ERROR_LINE_RE.search(text) is not None


def describe_failure(operation: str, result: RunResult) -> str:
    if result.error:
        return f"{operation} failed: {result.error}"
    if result.returncode != 0:
        return (
            f"{operation} failed: STM32_Programmer_CLI exited with code "
            f"{result.returncode}"
        )
    if output_indicates_failure(result.output):
        return (
            f"{operation} failed: probe/target not detected or programmer "
            "reported an error"
        )
    return ""


def read_word(exe: Path, address: int, *, timeout: float = READ_TIMEOUT_S) -> int:
    command = read32_command(exe, address, 1)
    result = run_capture(command, timeout=timeout)
    message = describe_failure("read32", result)
    if message:
        raise TargetError(message)
    words = parse_read32_output(result.output)
    if len(words) != 1:
        raise TargetError(
            f"read32 failed: expected one word for 0x{address:08X}, parsed "
            f"{len(words)}"
        )
    word_address, value = words[0]
    if word_address != address:
        raise TargetError(
            f"read32 failed: requested address 0x{address:08X}, programmer "
            f"reported 0x{word_address:08X}"
        )
    return value


def capture_blink_samples(
    exe: Path,
    address: int,
    duration_ms: int,
    *,
    clock: Callable[[], float] = time.monotonic,
    read_word_fn: Callable[[Path, int], int] | None = None,
) -> list[tuple[float, int]]:
    if duration_ms <= 0:
        raise ValueError(f"duration_ms must be positive: {duration_ms}")
    reader = read_word if read_word_fn is None else read_word_fn
    start = clock()
    deadline = start + duration_ms / 1000.0
    samples: list[tuple[float, int]] = []
    while not samples or clock() < deadline:
        before = clock()
        value = reader(exe, address)
        after = clock()
        samples.append(((before + after) / 2.0, value))
        if len(samples) >= MAX_BLINK_SAMPLES:
            break
    return samples


# ---------------------------------------------------------------------------
# Command handlers
# ---------------------------------------------------------------------------


def print_programmer(location: ProgrammerLocation) -> None:
    print(f"Programmer CLI: {location.path} ({location.source})")


def resolve_programmer(args: argparse.Namespace) -> ProgrammerLocation:
    return find_programmer_cli(getattr(args, "programmer_cli", None))


def confirm_flash(
    assume_yes: bool,
    *,
    stdin: TextIO | None = None,
    stdout: TextIO | None = None,
) -> bool:
    if assume_yes:
        return True
    input_stream = sys.stdin if stdin is None else stdin
    output_stream = sys.stdout if stdout is None else stdout
    interactive = False
    isatty = getattr(input_stream, "isatty", None)
    if callable(isatty):
        try:
            interactive = bool(isatty())
        except OSError:
            interactive = False
    if not interactive:
        raise ValueError(
            "refusing to flash without confirmation: stdin is not a terminal; "
            "pass --confirm to flash, or --dry-run to preview the command "
            "without touching the target"
        )
    output_stream.write("Type 'yes' to confirm flashing (anything else aborts): ")
    output_stream.flush()
    try:
        answer = input_stream.readline()
    except (OSError, EOFError):
        return False
    if not answer:
        return False
    return answer.strip().lower() == "yes"


def cmd_info(args: argparse.Namespace) -> int:
    location = resolve_programmer(args)
    command = info_command(location.path)
    print_programmer(location)
    print(f"Command: {format_command(command)}")
    if args.dry_run:
        print("Dry run: no hardware access.")
        return EXIT_OK
    result = run_streaming(command, timeout=INFO_TIMEOUT_S)
    message = describe_failure("info", result)
    if message:
        raise TargetError(message)
    return EXIT_OK


def cmd_regs(args: argparse.Namespace) -> int:
    location = resolve_programmer(args)
    command = regs_command(location.path)
    print_programmer(location)
    if args.verbose or args.dry_run:
        print(f"Command: {format_command(command)}")
    if args.dry_run:
        print("Dry run: no hardware access.")
        return EXIT_OK
    result = run_capture(command, timeout=INFO_TIMEOUT_S)
    message = describe_failure("regs", result)
    if message:
        raise TargetError(message)
    if result.output.strip():
        print(result.output.rstrip())
    return EXIT_OK


def cmd_read32(args: argparse.Namespace) -> int:
    address = parse_address(args.address, "address")
    count = parse_count(args.count)
    validate_read_range(address, count)
    location = resolve_programmer(args)
    command = read32_command(location.path, address, count)
    print_programmer(location)
    if args.verbose or args.dry_run:
        print(f"Command: {format_command(command)}")
    if args.dry_run:
        print("Dry run: no hardware access.")
        return EXIT_OK
    result = run_capture(command, timeout=READ_TIMEOUT_S)
    message = describe_failure("read32", result)
    if message:
        raise TargetError(message)
    if args.verbose and result.output.strip():
        print(result.output.rstrip())
    words = parse_read32_output(result.output)
    if len(words) != count:
        raise TargetError(
            f"read32 failed: expected {count} word(s) for 0x{address:08X}, "
            f"parsed {len(words)}"
        )
    expected = address
    for word_address, value in words:
        if word_address != expected:
            raise TargetError(
                f"read32 failed: expected address 0x{expected:08X}, programmer "
                f"reported 0x{word_address:08X}"
            )
        print(f"0x{word_address:08X} = 0x{value:08X}")
        expected += 4
    return EXIT_OK


def cmd_flash(args: argparse.Namespace) -> int:
    request = prepare_flash(
        args.file,
        args.address,
        args.port,
        verify=not args.no_verify,
        reset=not args.no_reset,
    )
    location = resolve_programmer(args)
    command = flash_command(
        location.path,
        request.firmware,
        address=request.address,
        port=request.port,
        verify=request.verify,
        reset=request.reset,
    )
    print_programmer(location)
    print(
        f"Firmware: {request.firmware} ({request.size} bytes, "
        f"{request.firmware.suffix.lower()})"
    )
    if request.address is not None:
        print(f"Flash address: 0x{request.address:08X}")
    print(
        f"Port: {request.port}; verify: {'on' if request.verify else 'off'}; "
        f"reset after flash: {'on' if request.reset else 'off'}"
    )
    print(
        f"Validated load window: STM32 main flash "
        f"0x{STM32_FLASH_START:08X}..0x{STM32_FLASH_END - 1:08X}"
    )
    print(f"Command: {format_command(command)}")
    if args.dry_run:
        print("Dry run: flash not executed; no hardware access.")
        return EXIT_OK
    if not confirm_flash(args.confirm):
        print(
            "Flash cancelled: confirmation was not given; target not modified.",
            file=sys.stderr,
        )
        return EXIT_USAGE
    print("Flashing target...")
    sys.stdout.flush()
    result = run_streaming(command, timeout=FLASH_TIMEOUT_S)
    message = describe_failure("flash", result)
    if message:
        raise TargetError(message)
    verify_note = (
        "verification requested" if request.verify else "verification disabled"
    )
    print(f"Flash result: SUCCESS (programmer exit code 0; {verify_note})")
    return EXIT_OK


def print_blink_observation(
    samples: Sequence[tuple[float, int]],
    mask: int,
    classification: BlinkClassification,
) -> None:
    print(f"Samples ({len(samples)}):")
    if samples:
        start = float(samples[0][0])
        for index, (timestamp, value) in enumerate(samples, start=1):
            offset_ms = (float(timestamp) - start) * 1000.0
            bit = 1 if (int(value) & mask) else 0
            print(
                f"  [{index:>3}] t={offset_ms:8.1f} ms  "
                f"value=0x{int(value) & 0xFFFFFFFF:08X}  bit={bit}"
            )
    print(f"Observed transitions: {classification.transition_count}")
    if classification.intervals_ms:
        intervals = ", ".join(
            f"{dt:.1f}" for dt in classification.intervals_ms
        )
        print(f"Observed half-period intervals (ms): {intervals}")
    else:
        print("Observed half-period intervals (ms): none")
    pass_low, pass_high = classification.pass_window_ms
    fail_low, fail_high = classification.fail_window_ms
    print(
        f"PASS window: {pass_low:.1f}-{pass_high:.1f} ms; "
        f"FAIL window: {fail_low:.1f}-{fail_high:.1f} ms"
    )
    print(f"Blink result: {classification.status} - {classification.reason}")


def cmd_blink(args: argparse.Namespace) -> int:
    options = validate_blink_options(
        args.address,
        args.mask,
        args.duration_ms,
        args.pass_half_ms,
        args.fail_half_ms,
    )
    location = resolve_programmer(args)
    command = read32_command(location.path, options.address, 1)
    print_programmer(location)
    print(
        "Blink observation: "
        f"address=0x{options.address:08X} mask=0x{options.mask:08X} "
        f"duration={options.duration_ms} ms pass_half={options.pass_half_ms} ms "
        f"fail_half={options.fail_half_ms} ms (SWD HOTPLUG, read-only)"
    )
    if args.verbose or args.dry_run:
        print(f"Sample command: {format_command(command)}")
    if args.dry_run:
        print("Dry run: no hardware access.")
        return EXIT_OK
    samples = capture_blink_samples(
        location.path, options.address, options.duration_ms
    )
    classification = classify_blink_samples(
        samples,
        options.mask,
        pass_half_ms=float(options.pass_half_ms),
        fail_half_ms=float(options.fail_half_ms),
    )
    print_blink_observation(samples, options.mask, classification)
    if classification.status == "PASS":
        return EXIT_OK
    if classification.status == "FAIL":
        return EXIT_FAILURE
    return EXIT_INCONCLUSIVE


# ---------------------------------------------------------------------------
# Argument parser and entry point
# ---------------------------------------------------------------------------

SAFETY_EPILOG = (
    "Safety rules:\n"
    "  - info/read32/regs/blink only read the target and issue no halt, reset,\n"
    "    or write commands; all use SWD HOTPLUG. info/regs may still cause\n"
    "    brief debug access inside STM32CubeProgrammer/CoreSight, so avoid\n"
    "    them on timing-sensitive targets.\n"
    "  - flash only writes an explicit .hex/.bin/.elf firmware file whose load\n"
    "    addresses stay inside the STM32 main flash window\n"
    "    0x08000000..0x081FFFFF (2 MiB); .bin requires --address; other memory\n"
    "    regions and extensions are rejected. It never issues --erase-all,\n"
    "    option-byte (-ob), RDP/unlock, or mass-erase commands.\n"
    "  - Non-interactive flash requires --confirm; --dry-run prints the exact\n"
    "    command without touching the target.\n"
    "\n"
    "Exit codes: 0 success/PASS, 1 failure/FAIL, 2 usage/validation/refused\n"
    "flash, 3 blink INCONCLUSIVE."
)


def _common_options() -> argparse.ArgumentParser:
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument(
        "--programmer-cli",
        default=argparse.SUPPRESS,
        metavar="PATH",
        help=(
            "full path to STM32_Programmer_CLI(.exe); overrides environment "
            "and auto-discovery"
        ),
    )
    common.add_argument(
        "--verbose",
        action="store_true",
        default=argparse.SUPPRESS,
        help="print the exact programmer command and raw read output",
    )
    common.add_argument(
        "--dry-run",
        action="store_true",
        default=argparse.SUPPRESS,
        help="print the resolved command without running the programmer",
    )
    return common


def build_parser() -> argparse.ArgumentParser:
    common = _common_options()
    parser = argparse.ArgumentParser(
        prog="target.py",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog=SAFETY_EPILOG,
        parents=[common],
    )
    subparsers = parser.add_subparsers(
        dest="command", required=True, metavar="COMMAND"
    )

    info = subparsers.add_parser(
        "info",
        parents=[common],
        help="connect via SWD HOTPLUG and print probe/device info",
    )
    info.set_defaults(handler=cmd_info)

    flash = subparsers.add_parser(
        "flash",
        parents=[common],
        help="flash an explicit firmware file (destructive overwrite)",
    )
    flash.add_argument("file", metavar="FILE", help="firmware file (.hex, .bin, or .elf)")
    flash.add_argument(
        "--address",
        default=None,
        metavar="ADDR",
        help=(
            "4-byte aligned flash address; required for .bin and rejected for "
            ".hex/.elf"
        ),
    )
    flash.add_argument(
        "--port",
        choices=("SWD", "JTAG"),
        default="SWD",
        help="debug port for flashing (default: SWD)",
    )
    flash.add_argument(
        "--no-verify",
        action="store_true",
        help="omit -v (do not verify the written image)",
    )
    flash.add_argument(
        "--no-reset",
        action="store_true",
        help="omit -rst (do not reset the target after flashing)",
    )
    flash.add_argument(
        "--confirm",
        action="store_true",
        help=(
            "confirm flashing without an interactive prompt (required when "
            "stdin is not a terminal)"
        ),
    )
    flash.set_defaults(handler=cmd_flash)

    read32 = subparsers.add_parser(
        "read32",
        parents=[common],
        help="read 32-bit word(s) with SWD HOTPLUG (read-only)",
    )
    read32.add_argument(
        "address",
        metavar="ADDRESS",
        help="4-byte aligned address (decimal or 0x-prefixed hex)",
    )
    read32.add_argument(
        "--count",
        default="1",
        metavar="N",
        help="number of 32-bit words to read, 1-64 (default: 1)",
    )
    read32.set_defaults(handler=cmd_read32)

    regs = subparsers.add_parser(
        "regs",
        parents=[common],
        help="read core registers with SWD HOTPLUG (read-only; may briefly access core)",
    )
    regs.set_defaults(handler=cmd_regs)

    blink = subparsers.add_parser(
        "blink",
        parents=[common],
        help=(
            "sample a GPIO data register over time and classify a blink "
            "pattern (read-only HOTPLUG)"
        ),
    )
    blink.add_argument(
        "--address",
        default=NUCLEO_F446RE_LD2_ADDRESS,
        metavar="ADDR",
        help=(
            "GPIO output/data register address (default: 0x40020014, "
            "NUCLEO-F446RE GPIOA ODR / LD2)"
        ),
    )
    blink.add_argument(
        "--mask",
        default=NUCLEO_F446RE_LD2_MASK,
        metavar="MASK",
        help=(
            "bit mask inside the register (default: 0x20, NUCLEO-F446RE LD2 "
            "on PA5)"
        ),
    )
    blink.add_argument(
        "--duration-ms",
        default="2000",
        metavar="MS",
        help="total observation duration in ms, 100-60000 (default: 2000)",
    )
    blink.add_argument(
        "--pass-half-ms",
        default="500",
        metavar="MS",
        help="expected PASS half-period in ms (default: 500)",
    )
    blink.add_argument(
        "--fail-half-ms",
        default="100",
        metavar="MS",
        help="expected FAIL half-period in ms (default: 100)",
    )
    blink.set_defaults(handler=cmd_blink)
    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    for name, default in (
        ("programmer_cli", None),
        ("verbose", False),
        ("dry_run", False),
    ):
        if not hasattr(args, name):
            setattr(args, name, default)
    try:
        return args.handler(args)
    except ValueError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return EXIT_USAGE
    except TargetError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return EXIT_FAILURE


if __name__ == "__main__":
    raise SystemExit(main())
