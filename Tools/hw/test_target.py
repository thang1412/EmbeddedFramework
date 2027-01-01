"""Unit tests for Tools/hw/target.py.

No test starts STM32_Programmer_CLI or touches target hardware; subprocess
entry points are mocked and infrastructure tests use temporary directories.
"""

from __future__ import annotations

import contextlib
import io
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import target  # noqa: E402


def run_tool(*args: str) -> tuple[int, str, str]:
    out = io.StringIO()
    err = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = target.main(list(args))
    return code, out.getvalue(), err.getvalue()


def touch_exe(path: Path) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("", encoding="utf-8")
    return path


def make_firmware(directory: Path, name: str = "fw.hex", data: bytes = b"abc") -> Path:
    path = directory / name
    path.write_bytes(data)
    return path


def ihex_record(record_type: int, address: int, payload: bytes) -> str:
    fields = [len(payload), (address >> 8) & 0xFF, address & 0xFF, record_type]
    fields.extend(payload)
    checksum = (-sum(fields)) & 0xFF
    return ":" + "".join(f"{value:02X}" for value in fields) + f"{checksum:02X}\n"


def valid_ihex(addr: int = 0x08000000, payload: bytes = b"\x00\x01\x02\x03") -> bytes:
    lines = []
    upper = (addr >> 16) & 0xFFFF
    if upper:
        lines.append(ihex_record(0x04, 0, bytes([(upper >> 8) & 0xFF, upper & 0xFF])))
    lines.append(ihex_record(0x00, addr & 0xFFFF, payload))
    lines.append(ihex_record(0x01, 0, b""))
    return "".join(lines).encode("ascii")


def valid_elf32(
    addr: int = 0x08000000,
    payload: bytes = b"\x00\x01\x02\x03",
    paddr: int | None = None,
) -> bytes:
    load_paddr = addr if paddr is None else paddr
    data_offset = 0x100
    header = bytearray(52)
    header[0:4] = b"\x7fELF"
    header[4] = 1
    header[5] = 1
    header[6] = 1
    struct.pack_into("<HHI", header, 16, 2, 40, 1)
    struct.pack_into("<I", header, 28, 52)
    struct.pack_into("<H", header, 40, 52)
    struct.pack_into("<H", header, 42, 32)
    struct.pack_into("<H", header, 44, 1)
    program = struct.pack(
        "<8I", 1, data_offset, addr, load_paddr, len(payload), len(payload), 5, 4
    )
    blob = bytes(header) + program
    blob += b"\x00" * (data_offset - len(blob))
    return blob + payload


def plugin_cli(
    plugins_dir: Path, plugin_name: str, exe_name: str = "STM32_Programmer_CLI.exe"
) -> Path:
    path = plugins_dir / plugin_name / "tools" / "bin" / exe_name
    return touch_exe(path)


def synth_blink(
    half_ms: float,
    duration_ms: float,
    cadence_ms: float,
    mask: int = 0x20,
) -> list[tuple[float, int]]:
    samples: list[tuple[float, int]] = []
    elapsed = 0.0
    while elapsed <= duration_ms:
        on = int(elapsed // half_ms) % 2 == 0
        samples.append((elapsed / 1000.0, mask if on else 0))
        elapsed += cadence_ms
    return samples


class DiscoveryTests(unittest.TestCase):
    def test_explicit_cli_wins_over_environment_and_path(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            explicit = touch_exe(root / "explicit" / "STM32_Programmer_CLI.exe")
            other = touch_exe(root / "other" / "STM32_Programmer_CLI.exe")
            location = target.find_programmer_cli(
                str(explicit),
                env={"EF_STM32_PROGRAMMER_CLI": str(other)},
                which=lambda name: str(other),
                platform_name="win32",
                home=root / "home",
                search_patterns=[],
            )
            self.assertEqual(location.path, explicit)
            self.assertEqual(location.source, "--programmer-cli")

    def test_env_cli_path_is_used(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            env_cli = touch_exe(root / "cli" / "STM32_Programmer_CLI.exe")
            location = target.find_programmer_cli(
                env={"EF_STM32_PROGRAMMER_CLI": str(env_cli)},
                which=lambda name: None,
                platform_name="win32",
                home=root / "home",
                search_patterns=[],
            )
            self.assertEqual(location.path, env_cli)
            self.assertEqual(location.source, "EF_STM32_PROGRAMMER_CLI")

    def test_invalid_explicit_or_env_cli_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            missing = root / "missing.exe"
            with self.assertRaises(ValueError) as caught:
                target.find_programmer_cli(
                    str(missing), env={}, which=lambda name: None, search_patterns=[]
                )
            self.assertIn("--programmer-cli", str(caught.exception))
            with self.assertRaises(ValueError) as caught:
                target.find_programmer_cli(
                    env={"EF_STM32_PROGRAMMER_CLI": str(missing)},
                    which=lambda name: None,
                    search_patterns=[],
                )
            self.assertIn("EF_STM32_PROGRAMMER_CLI", str(caught.exception))
            with self.assertRaises(ValueError) as caught:
                target.find_programmer_cli(
                    str(root),
                    env={},
                    which=lambda name: None,
                    search_patterns=[],
                )
            self.assertIn("directory", str(caught.exception))

    def test_env_programmer_path_accepts_install_dir_bin_dir_or_file(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            direct = touch_exe(root / "direct" / "STM32_Programmer_CLI.exe")
            nested = touch_exe(root / "nested" / "bin" / "STM32_Programmer_CLI.exe")
            for value, expected in (
                (str(root / "direct"), direct),
                (str(root / "nested"), nested),
                (str(root / "nested" / "bin"), nested),
                (str(nested), nested),
            ):
                with self.subTest(value=value):
                    location = target.find_programmer_cli(
                        env={"EF_STM32_PROGRAMMER_PATH": value},
                        which=lambda name: None,
                        search_patterns=[],
                    )
                    self.assertEqual(location.path, expected)
                    self.assertEqual(
                        location.source, "EF_STM32_PROGRAMMER_PATH"
                    )
            with self.assertRaises(ValueError) as caught:
                target.find_programmer_cli(
                    env={"EF_STM32_PROGRAMMER_PATH": str(root / "missing")},
                    which=lambda name: None,
                    search_patterns=[],
                )
            self.assertIn("EF_STM32_PROGRAMMER_PATH", str(caught.exception))
            empty = root / "empty"
            empty.mkdir()
            with self.assertRaises(ValueError) as caught:
                target.find_programmer_cli(
                    env={"EF_STM32_PROGRAMMER_PATH": str(empty)},
                    which=lambda name: None,
                    search_patterns=[],
                )
            self.assertIn("EF_STM32_PROGRAMMER_PATH", str(caught.exception))

    def test_path_lookup_uses_which(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            exe = touch_exe(Path(tmp) / "bin" / "STM32_Programmer_CLI.exe")
            location = target.find_programmer_cli(
                env={},
                which=lambda name: str(exe) if name == "STM32_Programmer_CLI" else None,
                search_patterns=[],
            )
            self.assertEqual(location.path, exe)
            self.assertEqual(location.source, "PATH")

    def test_cubeide_exe_derives_newest_bundled_programmer(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            cubeide = root / "STM32CubeIDE_2.1.1" / "STM32CubeIDE"
            cubeide_exe = touch_exe(cubeide / "stm32cubeidec.exe")
            plugins = cubeide / "plugins"
            old = plugin_cli(
                plugins,
                "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.400.202601091506",
            )
            new = plugin_cli(
                plugins,
                "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.500.202603051304",
            )
            self.assertTrue(old.is_file())
            location = target.find_programmer_cli(
                env={"EF_CUBEIDE_EXE": str(cubeide_exe)},
                which=lambda name: None,
                search_patterns=[],
            )
            self.assertEqual(location.path, new)
            self.assertIn("EF_CUBEIDE_EXE", location.source)

    def test_cubeide_exe_without_plugins_falls_through_to_missing_error(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            cubeide_exe = touch_exe(
                root / "STM32CubeIDE_2.1.1" / "STM32CubeIDE" / "stm32cubeidec.exe"
            )
            with self.assertRaises(ValueError) as caught:
                target.find_programmer_cli(
                    env={"EF_CUBEIDE_EXE": str(cubeide_exe)},
                    which=lambda name: None,
                    search_patterns=[],
                )
            self.assertIn("EF_STM32_PROGRAMMER_CLI", str(caught.exception))

    def test_auto_discovery_win_cubeide_newest_natural_with_temp_dirs(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            home = root / "home"
            env = {
                "ProgramFiles": str(root / "pf"),
                "ProgramFiles(x86)": str(root / "pf86"),
            }
            patterns = target.programmer_search_patterns(
                env, "win32", home, system_roots=False
            )
            old_plugins = (
                home
                / "ST"
                / "STM32CubeIDE_2.9.0"
                / "STM32CubeIDE"
                / "plugins"
            )
            new_plugins = (
                home
                / "ST"
                / "STM32CubeIDE_2.10.0"
                / "STM32CubeIDE"
                / "plugins"
            )
            plugin_cli(
                old_plugins,
                "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.400.20260109",
            )
            new = plugin_cli(
                new_plugins,
                "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.win32_2.2.500.20260305",
            )
            location = target.find_programmer_cli(
                env=env,
                which=lambda name: None,
                platform_name="win32",
                home=home,
                search_patterns=patterns,
            )
            self.assertEqual(location.path, new)
            self.assertEqual(location.source, "auto-discovery")

    def test_auto_discovery_win_standalone_program_files(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            home = root / "home"
            env = {
                "ProgramFiles": str(root / "pf"),
                "ProgramFiles(x86)": str(root / "pf86"),
            }
            patterns = target.programmer_search_patterns(
                env, "win32", home, system_roots=False
            )
            standalone = touch_exe(
                root
                / "pf"
                / "STMicroelectronics"
                / "STM32Cube"
                / "STM32CubeProgrammer"
                / "bin"
                / "STM32_Programmer_CLI.exe"
            )
            location = target.find_programmer_cli(
                env=env,
                which=lambda name: None,
                platform_name="win32",
                home=home,
                search_patterns=patterns,
            )
            self.assertEqual(location.path, standalone)
            self.assertEqual(location.source, "auto-discovery")

    def test_auto_discovery_linux_cubeide_plugin_newest(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            home = root / "home"
            patterns = target.programmer_search_patterns(
                {}, "linux", home, system_roots=False
            )
            plugin_cli(
                home / "stm32cubeide_1.9.0" / "plugins",
                "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.linux_2.2.400",
                exe_name="STM32_Programmer_CLI",
            )
            new = plugin_cli(
                home / "stm32cubeide_1.16.0" / "plugins",
                "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.linux_2.2.500",
                exe_name="STM32_Programmer_CLI",
            )
            location = target.find_programmer_cli(
                env={},
                which=lambda name: None,
                platform_name="linux",
                home=home,
                search_patterns=patterns,
            )
            self.assertEqual(location.path, new)
            self.assertEqual(location.source, "auto-discovery")

    def test_standard_patterns_cover_windows_roots(self) -> None:
        patterns = target.programmer_search_patterns(
            env={"ProgramFiles": "D:/PF", "ProgramFiles(x86)": "D:/PF86"},
            platform_name="win32",
            home=Path("D:/home"),
        )
        normalized = [pattern.replace("\\", "/") for pattern in patterns]
        self.assertIn(
            "C:/ST/STM32CubeIDE_*/STM32CubeIDE/plugins/"
            "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer*/tools/bin/"
            "STM32_Programmer_CLI.exe",
            normalized,
        )
        self.assertIn(
            "D:/PF/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/"
            "STM32_Programmer_CLI.exe",
            normalized,
        )
        self.assertIn(
            "D:/PF86/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/"
            "STM32_Programmer_CLI.exe",
            normalized,
        )
        self.assertIn(
            "D:/home/ST/STM32CubeIDE_*/STM32CubeIDE/plugins/"
            "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer*/tools/bin/"
            "STM32_Programmer_CLI.exe",
            normalized,
        )

    def test_standard_patterns_cover_linux_and_macos_roots(self) -> None:
        linux = [
            pattern.replace("\\", "/")
            for pattern in target.programmer_search_patterns(
                env={}, platform_name="linux", home=Path("/home/u")
            )
        ]
        self.assertIn("/opt/st/stm32cubeprogrammer/bin/STM32_Programmer_CLI", linux)
        self.assertIn(
            "/opt/st/stm32cubeide_*/plugins/"
            "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer*/tools/bin/"
            "STM32_Programmer_CLI",
            linux,
        )
        self.assertIn(
            "/home/u/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin/"
            "STM32_Programmer_CLI",
            linux,
        )
        macos = [
            pattern.replace("\\", "/")
            for pattern in target.programmer_search_patterns(
                env={}, platform_name="darwin", home=Path("/Users/u")
            )
        ]
        self.assertIn(
            "/Applications/STM32CubeIDE.app/Contents/Eclipse/plugins/"
            "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer*/tools/bin/"
            "STM32_Programmer_CLI",
            macos,
        )
        self.assertIn(
            "/Applications/STMicroelectronics/STM32Cube/STM32CubeProgrammer/"
            "STM32CubeProgrammer.app/Contents/MacOS/bin/STM32_Programmer_CLI",
            macos,
        )

    def test_missing_programmer_error_lists_overrides_and_searched_paths(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError) as caught:
                target.find_programmer_cli(
                    env={},
                    which=lambda name: None,
                    platform_name="linux",
                    home=Path(tmp),
                    search_patterns=["/opt/probe/STM32_Programmer_CLI"],
                )
            message = str(caught.exception)
            for token in (
                "--programmer-cli",
                "EF_STM32_PROGRAMMER_CLI",
                "EF_STM32_PROGRAMMER_PATH",
                "EF_CUBEIDE_EXE",
                "PATH",
                "/opt/probe/STM32_Programmer_CLI",
            ):
                self.assertIn(token, message)


class CommandConstructionTests(unittest.TestCase):
    def setUp(self) -> None:
        self.exe = Path("STM32_Programmer_CLI")

    def test_read_commands_use_hotplug_and_never_reset(self) -> None:
        self.assertEqual(
            target.info_command(self.exe),
            [str(self.exe), "-c", "port=SWD", "mode=HOTPLUG"],
        )
        self.assertEqual(
            target.regs_command(self.exe),
            [str(self.exe), "-c", "port=SWD", "mode=HOTPLUG", "-coreReg"],
        )
        self.assertEqual(
            target.read32_command(self.exe, 0x40020014),
            [
                str(self.exe),
                "-c",
                "port=SWD",
                "mode=HOTPLUG",
                "-r32",
                "0x40020014",
                "4",
            ],
        )
        self.assertEqual(
            target.read32_command(self.exe, 0x40020014, 3)[-1],
            "12",
        )
        for command in (
            target.info_command(self.exe),
            target.regs_command(self.exe),
            target.read32_command(self.exe, 0x40020014, 2),
        ):
            for token in (
                "-rst",
                "-hardRst",
                "--erase-all",
                "-ob",
                "-w32",
                "-w16",
                "-w8",
                "-u",
                "RDP",
                "rdp",
            ):
                self.assertNotIn(token, command)

    def test_flash_command_flags(self) -> None:
        firmware = Path("app.hex")
        self.assertEqual(
            target.flash_command(self.exe, firmware, address=None),
            [
                str(self.exe),
                "-c",
                "port=SWD",
                "-w",
                str(firmware),
                "-v",
                "-rst",
            ],
        )
        self.assertEqual(
            target.flash_command(
                self.exe,
                Path("app.bin"),
                address=0x08000000,
                port="JTAG",
                verify=False,
                reset=False,
            ),
            [
                str(self.exe),
                "-c",
                "port=JTAG",
                "-w",
                "app.bin",
                "0x08000000",
            ],
        )

    def test_flash_command_has_no_mass_erase_or_option_byte_flags(self) -> None:
        command = target.flash_command(
            self.exe, Path("app.hex"), address=None
        )
        for token in ("--erase-all", "-ob", "-w32", "-w16", "-w8", "-u", "RDP", "rdp"):
            self.assertNotIn(token, command)


class ValidationTests(unittest.TestCase):
    def test_address_parser_accepts_hex_and_decimal(self) -> None:
        self.assertEqual(target.parse_address("0x40020014"), 0x40020014)
        self.assertEqual(target.parse_address(str(0x40020014)), 0x40020014)
        self.assertEqual(target.parse_address("0X20"), 0x20)

    def test_address_parser_rejects_malformed_unaligned_and_out_of_range(self) -> None:
        for bad in (
            "",
            "0x",
            "0xZZ",
            "-4",
            "4.0",
            "1_000",
            "0x40020011",
            "0x100000000",
        ):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                target.parse_address(bad)

    def test_mask_validation(self) -> None:
        self.assertEqual(target.parse_mask("0x20"), 0x20)
        self.assertEqual(target.parse_mask("32"), 0x20)
        for bad in ("0", "0x0", "0x100000000", "zzz", "-1"):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                target.parse_mask(bad)

    def test_count_and_read_range_validation(self) -> None:
        self.assertEqual(target.parse_count("1"), 1)
        self.assertEqual(target.parse_count("64"), 64)
        self.assertEqual(target.parse_count("0x40"), 64)
        for bad in ("0", "65", "-1", "abc"):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                target.parse_count(bad)
        target.validate_read_range(0xFFFFFFFC, 1)
        with self.assertRaises(ValueError):
            target.validate_read_range(0xFFFFFFFC, 2)
        with self.assertRaises(ValueError):
            target.validate_read_range(0x40020012, 1)
        with self.assertRaises(ValueError):
            target.validate_read_range(0x40020014, 65)

    def test_flash_file_validation(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            missing = root / "missing.hex"
            with self.assertRaises(ValueError) as caught:
                target.validate_firmware_file(missing)
            self.assertIn("not found", str(caught.exception))
            directory = root / "folder.hex"
            directory.mkdir()
            with self.assertRaises(ValueError) as caught:
                target.validate_firmware_file(directory)
            self.assertIn("directory", str(caught.exception))
            empty = make_firmware(root, "empty.hex", b"")
            with self.assertRaises(ValueError) as caught:
                target.validate_firmware_file(empty)
            self.assertIn("empty", str(caught.exception))
            for name in ("fw.txt", "fw.axf", "fw"):
                bad = make_firmware(root, name)
                with self.subTest(name=name), self.assertRaises(ValueError) as caught:
                    target.validate_firmware_file(bad)
                self.assertIn("unsupported firmware extension", str(caught.exception))
            self.assertEqual(
                target.validate_firmware_file(make_firmware(root, "OK.HEX")),
                root / "OK.HEX",
            )

    def test_flash_prepare_requires_address_for_bin_and_rejects_it_for_hex(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            binary = make_firmware(root, "fw.bin", b"\x01\x02\x03\x04")
            hexfile = make_firmware(root, "fw.hex", valid_ihex())
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(binary), None, "SWD")
            self.assertIn("--address is required", str(caught.exception))
            request = target.prepare_flash(str(binary), "0x08000000", "SWD")
            self.assertEqual(request.address, 0x08000000)
            self.assertEqual(request.size, 4)
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(binary), "0x08000001", "SWD")
            self.assertIn("aligned", str(caught.exception))
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(binary), "0xFFFFFFFF", "SWD")
            self.assertIn("aligned", str(caught.exception))
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(binary), "0x1FFFC000", "SWD")
            self.assertIn("outside the allowed STM32 main flash window", str(caught.exception))
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(binary), "0xFFFFFFFC", "SWD")
            self.assertIn("outside the allowed STM32 main flash window", str(caught.exception))
            big = make_firmware(root, "big.bin", b"\x00" * 8)
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(big), "0xFFFFFFFC", "SWD")
            self.assertIn("exceeds the 32-bit address space", str(caught.exception))
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(big), "0x081FFFFC", "SWD")
            self.assertIn("outside the allowed STM32 main flash window", str(caught.exception))
            request = target.prepare_flash(str(binary), "0x081FFFFC", "SWD")
            self.assertEqual(request.address, 0x081FFFFC)
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(hexfile), "0x08000000", "SWD")
            self.assertIn("only valid for .bin", str(caught.exception))
            with self.assertRaises(ValueError):
                target.prepare_flash(str(hexfile), None, "BDM")

    def test_flash_hex_and_elf_load_ranges_are_validated(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            good_hex = make_firmware(root, "good.hex", valid_ihex())
            target.prepare_flash(str(good_hex), None, "SWD")
            bad_hex = make_firmware(
                root, "bad.hex", valid_ihex(0x1FFFC000)
            )
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(bad_hex), None, "SWD")
            self.assertIn("outside the allowed STM32 main flash window", str(caught.exception))
            bad_checksum = make_firmware(
                root, "checksum.hex", b":0400000000010203F5\n:00000001FF\n"
            )
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(bad_checksum), None, "SWD")
            self.assertIn("checksum mismatch", str(caught.exception))
            no_data = make_firmware(root, "empty.hex", b":00000001FF\n")
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(no_data), None, "SWD")
            self.assertIn("no data records", str(caught.exception))
            no_eof = make_firmware(
                root,
                "noeof.hex",
                ihex_record(0x00, 0, b"\x00\x01\x02\x03").encode("ascii"),
            )
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(no_eof), None, "SWD")
            self.assertIn("no EOF record", str(caught.exception))

            good_elf = make_firmware(root, "good.elf", valid_elf32())
            target.prepare_flash(str(good_elf), None, "SWD")
            bad_elf = make_firmware(
                root, "bad.elf", valid_elf32(paddr=0x20000000)
            )
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(bad_elf), None, "SWD")
            self.assertIn("outside the allowed STM32 main flash window", str(caught.exception))
            not_elf = make_firmware(root, "not.elf", b"not an elf file")
            with self.assertRaises(ValueError) as caught:
                target.prepare_flash(str(not_elf), None, "SWD")
            self.assertIn("not an ELF file", str(caught.exception))

    def test_blink_options_validation(self) -> None:
        options = target.validate_blink_options(
            "0x40020014", "0x20", "2000", "500", "100"
        )
        self.assertEqual(options.address, 0x40020014)
        self.assertEqual(options.mask, 0x20)
        self.assertEqual(options.duration_ms, 2000)
        for values in (
            ("0x40020011", "0x20", "2000", "500", "100"),
            ("0x40020014", "0", "2000", "500", "100"),
            ("0x40020014", "0x20", "99", "500", "100"),
            ("0x40020014", "0x20", "60001", "500", "100"),
            ("0x40020014", "0x20", "2000", "500", "500"),
            ("0x40020014", "0x20", "2000", "100", "500"),
        ):
            with self.subTest(values=values), self.assertRaises(ValueError):
                target.validate_blink_options(*values)


class BlinkClassificationTests(unittest.TestCase):
    def test_pass_500ms_pattern_is_pass(self) -> None:
        samples = synth_blink(500, 2000, 120)
        result = target.classify_blink_samples(samples, 0x20)
        self.assertEqual(result.status, "PASS", result.reason)
        self.assertGreaterEqual(len(result.intervals_ms), 2)
        self.assertTrue(
            all(350.0 <= dt <= 650.0 for dt in result.intervals_ms),
            result.intervals_ms,
        )

    def test_fail_100ms_pattern_is_fail(self) -> None:
        samples = synth_blink(100, 2000, 120)
        result = target.classify_blink_samples(samples, 0x20)
        self.assertEqual(result.status, "FAIL", result.reason)
        self.assertGreaterEqual(len(result.intervals_ms), target.MIN_FAIL_INTERVALS)
        self.assertTrue(
            all(50.0 <= dt <= 300.0 for dt in result.intervals_ms),
            result.intervals_ms,
        )

    def test_constant_state_is_inconclusive(self) -> None:
        samples = [(index * 0.1, 0x20) for index in range(10)]
        result = target.classify_blink_samples(samples, 0x20)
        self.assertEqual(result.status, "INCONCLUSIVE")
        self.assertIn("transition", result.reason)

    def test_too_few_transitions_is_inconclusive(self) -> None:
        samples = [
            (0.0, 0x20),
            (0.2, 0x20),
            (0.4, 0x00),
            (0.6, 0x00),
            (0.8, 0x00),
        ]
        result = target.classify_blink_samples(samples, 0x20)
        self.assertEqual(result.status, "INCONCLUSIVE")
        self.assertEqual(result.transition_count, 1)
        self.assertIn("transition", result.reason)

    def test_too_short_observation_is_inconclusive(self) -> None:
        samples = synth_blink(100, 300, 50)
        result = target.classify_blink_samples(samples, 0x20)
        self.assertEqual(result.status, "INCONCLUSIVE")
        self.assertIn("shorter", result.reason)

    def test_fast_intervals_without_enough_fail_evidence_are_inconclusive(self) -> None:
        samples = [
            (0.0, 0x00),
            (0.1, 0x00),
            (0.2, 0x00),
            (0.3, 0x20),
            (0.4, 0x00),
            (0.6, 0x20),
            (0.8, 0x20),
        ]
        result = target.classify_blink_samples(samples, 0x20)
        self.assertEqual(result.status, "INCONCLUSIVE")
        self.assertEqual(len(result.intervals_ms), 2)
        self.assertIn("fast interval", result.reason)

    def test_mixed_pass_and_fail_intervals_are_inconclusive(self) -> None:
        samples = [
            (0.0, 0x00),
            (0.1, 0x00),
            (0.2, 0x20),
            (0.7, 0x00),
            (0.9, 0x20),
            (1.0, 0x00),
            (1.5, 0x20),
            (1.6, 0x20),
        ]
        result = target.classify_blink_samples(samples, 0x20)
        self.assertEqual(result.status, "INCONCLUSIVE")
        self.assertIn("do not consistently match", result.reason)

    def test_sample_validation(self) -> None:
        with self.assertRaises(ValueError):
            target.classify_blink_samples([(0.0, 0x20)], 0)
        with self.assertRaises(ValueError):
            target.classify_blink_samples([(0.1, 0), (0.0, 0x20)], 0x20)
        with self.assertRaises(ValueError):
            target.classify_blink_samples([(0.0, 0x20)], 0x20, pass_half_ms=100, fail_half_ms=100)
        self.assertEqual(
            target.classify_blink_samples([], 0x20).status, "INCONCLUSIVE"
        )

    def test_unmasked_bit_toggle_is_not_a_transition(self) -> None:
        samples = [
            (0.0, 0x00),
            (0.1, 0x01),
            (0.2, 0x00),
            (0.3, 0x01),
            (0.4, 0x00),
        ]
        result = target.classify_blink_samples(samples, 0x20)
        self.assertEqual(result.status, "INCONCLUSIVE")
        self.assertEqual(result.transition_count, 0)

    def test_capture_blink_samples_uses_clock_and_propagates_read_errors(self) -> None:
        ticks = iter(
            [0.0, 0.0, 0.05, 0.1, 0.15, 0.2, 0.25, 0.3, 0.35, 0.4, 0.45, 0.5, 0.55]
        )

        def clock() -> float:
            return next(ticks)

        calls: list[int] = []

        def reader(exe: Path, address: int) -> int:
            calls.append(address)
            return 0x20

        samples = target.capture_blink_samples(
            Path("STM32_Programmer_CLI"),
            0x40020014,
            400,
            clock=clock,
            read_word_fn=reader,
        )
        self.assertGreaterEqual(len(samples), 2)
        self.assertEqual(calls[0], 0x40020014)
        self.assertEqual(samples, sorted(samples))

        def failing_reader(exe: Path, address: int) -> int:
            raise target.TargetError("read32 failed: exited with code 1")

        with self.assertRaises(target.TargetError):
            target.capture_blink_samples(
                Path("STM32_Programmer_CLI"),
                0x40020014,
                400,
                clock=lambda: 0.0,
                read_word_fn=failing_reader,
            )


class DryRunTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        self.exe = touch_exe(
            self.root / "tools" / "STM32_Programmer_CLI.exe"
        )
        self.exe_arg = ("--programmer-cli", str(self.exe))

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_info_dry_run_prints_path_and_command_without_running(self) -> None:
        with mock.patch.object(target, "run_streaming") as stream, mock.patch.object(
            target, "run_capture"
        ) as capture:
            code, out, err = run_tool(*self.exe_arg, "info", "--dry-run")
        self.assertEqual(code, 0, err)
        stream.assert_not_called()
        capture.assert_not_called()
        self.assertIn(str(self.exe), out)
        self.assertIn("-c port=SWD mode=HOTPLUG", out)
        self.assertIn("Dry run", out)

    def test_read32_regs_and_blink_dry_run_without_running(self) -> None:
        with mock.patch.object(target, "run_streaming") as stream, mock.patch.object(
            target, "run_capture"
        ) as capture, mock.patch.object(
            target, "capture_blink_samples"
        ) as blink:
            code, out, err = run_tool(
                *self.exe_arg, "read32", "0x40020014", "--count", "2", "--dry-run"
            )
            self.assertEqual(code, 0, err)
            self.assertIn("-r32 0x40020014 8", out)
            self.assertIn("Dry run", out)
            code, out, err = run_tool(*self.exe_arg, "regs", "--dry-run")
            self.assertEqual(code, 0, err)
            self.assertIn("-coreReg", out)
            code, out, err = run_tool(*self.exe_arg, "blink", "--dry-run")
            self.assertEqual(code, 0, err)
            self.assertIn("-r32 0x40020014 4", out)
            self.assertIn("Dry run", out)
        stream.assert_not_called()
        capture.assert_not_called()
        blink.assert_not_called()

    def test_flash_dry_run_prints_exact_command_without_confirm_or_running(self) -> None:
        firmware = make_firmware(self.root, "app.hex", valid_ihex())
        with mock.patch.object(target, "run_streaming") as stream, mock.patch.object(
            sys, "stdin", io.StringIO("")
        ):
            code, out, err = run_tool(
                *self.exe_arg, "flash", str(firmware), "--dry-run"
            )
        self.assertEqual(code, 0, err)
        stream.assert_not_called()
        self.assertIn(str(self.exe), out)
        self.assertIn(
            f"Command: {self.exe} -c port=SWD -w {firmware.resolve()} -v -rst",
            out,
        )
        self.assertIn("Dry run", out)

    def test_flash_bin_dry_run_includes_validated_address(self) -> None:
        firmware = make_firmware(self.root, "app.bin", b"\x00\x01\x02\x03")
        with mock.patch.object(target, "run_streaming") as stream:
            code, out, err = run_tool(
                *self.exe_arg,
                "flash",
                str(firmware),
                "--address",
                "0x08000000",
                "--port",
                "JTAG",
                "--no-verify",
                "--no-reset",
                "--dry-run",
            )
        self.assertEqual(code, 0, err)
        stream.assert_not_called()
        self.assertIn(
            f"Command: {self.exe} -c port=JTAG -w {firmware.resolve()} 0x08000000",
            out,
        )
        self.assertNotIn("-v", out)
        self.assertNotIn("-rst", out)

    def test_programmer_cli_option_works_after_subcommand(self) -> None:
        code, out, err = run_tool(
            "read32",
            "0x40020014",
            "--programmer-cli",
            str(self.exe),
            "--dry-run",
        )
        self.assertEqual(code, 0, err)
        self.assertIn("-r32 0x40020014 4", out)


class FlashCliTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        self.exe = touch_exe(
            self.root / "tools" / "STM32_Programmer_CLI.exe"
        )
        self.hexfile = make_firmware(self.root, "app.hex", valid_ihex())
        self.base_args = [
            "--programmer-cli",
            str(self.exe),
            "flash",
            str(self.hexfile),
        ]

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_non_interactive_without_confirm_is_refused(self) -> None:
        with mock.patch.object(target, "run_streaming") as runner, mock.patch.object(
            sys, "stdin", io.StringIO("")
        ):
            code, out, err = run_tool(*self.base_args)
        self.assertEqual(code, target.EXIT_USAGE)
        self.assertIn("--confirm", err)
        self.assertIn("refusing to flash", err)
        runner.assert_not_called()
        self.assertNotIn("SUCCESS", out)

    def test_confirm_flag_runs_once_and_prints_command(self) -> None:
        expected = [
            str(self.exe),
            "-c",
            "port=SWD",
            "-w",
            str(self.hexfile.resolve()),
            "-v",
            "-rst",
        ]
        completed = target.RunResult(0, "Download verified successfully\n")
        with mock.patch.object(
            target, "run_streaming", return_value=completed
        ) as runner, mock.patch.object(sys, "stdin", io.StringIO("")):
            code, out, err = run_tool(*self.base_args, "--confirm")
        self.assertEqual(code, 0, err)
        runner.assert_called_once()
        self.assertEqual(list(runner.call_args[0][0]), expected)
        self.assertIn(str(self.exe), out)
        self.assertIn(f"Command: {' '.join(expected)}", out)
        self.assertIn("SUCCESS", out)

    def test_confirmed_flash_nonzero_exit_fails_without_retry(self) -> None:
        completed = target.RunResult(1, "Error: download failed\n")
        with mock.patch.object(
            target, "run_streaming", return_value=completed
        ) as runner, mock.patch.object(sys, "stdin", io.StringIO("")):
            code, out, err = run_tool(*self.base_args, "--confirm")
        self.assertEqual(code, target.EXIT_FAILURE)
        self.assertEqual(runner.call_count, 1)
        self.assertIn("exited with code 1", err)
        self.assertNotIn("SUCCESS", out)

    def test_flash_failure_marker_fails_even_with_zero_exit(self) -> None:
        completed = target.RunResult(0, "Error: Unable to get core ID\n")
        with mock.patch.object(
            target, "run_streaming", return_value=completed
        ) as runner, mock.patch.object(sys, "stdin", io.StringIO("")):
            code, out, err = run_tool(*self.base_args, "--confirm")
        self.assertEqual(code, target.EXIT_FAILURE)
        self.assertEqual(runner.call_count, 1)
        self.assertIn("probe/target not detected", err)
        self.assertNotIn("SUCCESS", out)

    def test_flash_timeout_fails(self) -> None:
        completed = target.RunResult(None, "", "timed out after 600 seconds")
        with mock.patch.object(
            target, "run_streaming", return_value=completed
        ) as runner, mock.patch.object(sys, "stdin", io.StringIO("")):
            code, out, err = run_tool(*self.base_args, "--confirm")
        self.assertEqual(code, target.EXIT_FAILURE)
        self.assertEqual(runner.call_count, 1)
        self.assertIn("timed out", err)
        self.assertNotIn("SUCCESS", out)

    def test_interactive_decline_does_not_run(self) -> None:
        class FakeStdin:
            def isatty(self) -> bool:
                return True

            def readline(self) -> str:
                return "no\n"

        with mock.patch.object(target, "run_streaming") as runner, mock.patch.object(
            sys, "stdin", FakeStdin()
        ):
            code, out, err = run_tool(*self.base_args)
        self.assertEqual(code, target.EXIT_USAGE)
        self.assertIn("cancelled", err)
        runner.assert_not_called()
        self.assertNotIn("SUCCESS", out)

    def test_interactive_yes_runs(self) -> None:
        class FakeStdin:
            def isatty(self) -> bool:
                return True

            def readline(self) -> str:
                return "yes\n"

        completed = target.RunResult(0, "ok\n")
        with mock.patch.object(
            target, "run_streaming", return_value=completed
        ) as runner, mock.patch.object(sys, "stdin", FakeStdin()):
            code, out, err = run_tool(*self.base_args)
        self.assertEqual(code, 0, err)
        runner.assert_called_once()
        self.assertIn("SUCCESS", out)

    def test_invalid_firmware_inputs_are_rejected_before_any_run(self) -> None:
        text_file = make_firmware(self.root, "notes.txt", b"hello")
        binary = make_firmware(self.root, "app.bin", b"\x00\x01\x02\x03")
        empty = make_firmware(self.root, "empty.hex", b"")
        cases = [
            (["flash", str(text_file)], "unsupported firmware extension"),
            (["flash", str(self.root / "missing.hex")], "not found"),
            (["flash", str(empty)], "empty"),
            (["flash", str(binary)], "--address is required"),
            (["flash", str(binary), "--address", "0x08000001"], "aligned"),
            (
                ["flash", str(binary), "--address", "0x1FFFC000"],
                "outside the allowed STM32 main flash window",
            ),
            (
                ["flash", str(self.hexfile), "--address", "0x08000000"],
                "only valid for .bin",
            ),
            (["flash", str(self.root)], "directory"),
        ]
        with mock.patch.object(target, "run_streaming") as runner, mock.patch.object(
            sys, "stdin", io.StringIO("")
        ):
            for args, expected in cases:
                with self.subTest(args=args):
                    code, _, err = run_tool(
                        "--programmer-cli", str(self.exe), *args, "--confirm"
                    )
                    self.assertEqual(code, target.EXIT_USAGE)
                    self.assertIn(expected, err)
        runner.assert_not_called()


class ReadCommandCliTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        self.exe = touch_exe(
            self.root / "tools" / "STM32_Programmer_CLI.exe"
        )
        self.exe_arg = ("--programmer-cli", str(self.exe))

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_parse_read32_output(self) -> None:
        text = (
            "STM32CubeProgrammer v2.23.0\n"
            "Reading 32-bit memory ...\n"
            "0x40020014 : 00000020\n"
            "0x40020018 : 0x1234ABCD\n"
            "0x40000C20 : 00000000 166919C1 00000053 FFFFFFFF\n"
        )
        self.assertEqual(
            target.parse_read32_output(text),
            [
                (0x40020014, 0x20),
                (0x40020018, 0x1234ABCD),
                (0x40000C20, 0x0),
                (0x40000C24, 0x166919C1),
                (0x40000C28, 0x53),
                (0x40000C2C, 0xFFFFFFFF),
            ],
        )
        self.assertEqual(target.parse_read32_output("no values here\n"), [])

    def test_read32_success_prints_value_and_uses_hotplug(self) -> None:
        output = "0x40020014 : 00000020\n"
        with mock.patch.object(
            target, "run_capture", return_value=target.RunResult(0, output)
        ) as capture:
            code, out, err = run_tool(*self.exe_arg, "read32", "0x40020014")
        self.assertEqual(code, 0, err)
        self.assertIn("0x40020014 = 0x00000020", out)
        command = list(capture.call_args[0][0])
        self.assertIn("mode=HOTPLUG", command)
        self.assertEqual(command[-2:], ["0x40020014", "4"])
        for token in ("-rst", "--erase-all", "-ob", "-w32"):
            self.assertNotIn(token, command)

    def test_read32_multiple_words_requests_count_times_four_bytes(self) -> None:
        output = "0x40020014 : 00000020 00000001\n"
        with mock.patch.object(
            target, "run_capture", return_value=target.RunResult(0, output)
        ) as capture:
            code, out, err = run_tool(
                *self.exe_arg, "read32", "0x40020014", "--count", "2"
            )
        self.assertEqual(code, 0, err)
        self.assertEqual(capture.call_args[0][0][-1], "8")
        self.assertIn("0x40020014 = 0x00000020", out)
        self.assertIn("0x40020018 = 0x00000001", out)

    def test_read32_failures_exit_nonzero(self) -> None:
        cases = [
            (target.RunResult(1, ""), "exited with code 1"),
            (target.RunResult(0, "no values here\n"), "expected 1 word(s)"),
            (
                target.RunResult(0, "0x40020000 : 00000020\n"),
                "expected address 0x40020014",
            ),
            (
                target.RunResult(0, "Error: Unable to get core ID\n"),
                "probe/target not detected",
            ),
        ]
        for result, expected in cases:
            with self.subTest(expected=expected), mock.patch.object(
                target, "run_capture", return_value=result
            ):
                code, out, err = run_tool(
                    *self.exe_arg, "read32", "0x40020014"
                )
                self.assertEqual(code, target.EXIT_FAILURE)
                self.assertIn(expected, err)
                self.assertNotIn("0x40020014 =", out)

    def test_read32_validation_errors_exit_usage(self) -> None:
        for args in (
            ["read32", "0x40020011"],
            ["read32", "0x100000000"],
            ["read32", "xyz"],
            ["read32", "0x40020014", "--count", "0"],
            ["read32", "0x40020014", "--count", "65"],
            ["read32", "0xFFFFFFFC", "--count", "2"],
        ):
            with self.subTest(args=args), mock.patch.object(
                target, "run_capture"
            ) as capture:
                code, _, err = run_tool(*self.exe_arg, *args)
                self.assertEqual(code, target.EXIT_USAGE)
                self.assertIn("ERROR:", err)
            capture.assert_not_called()

    def test_regs_success_and_failure(self) -> None:
        output = "R0 = 0x00000000\nPC = 0x08000100\n"
        with mock.patch.object(
            target, "run_capture", return_value=target.RunResult(0, output)
        ) as capture:
            code, out, err = run_tool(*self.exe_arg, "regs")
        self.assertEqual(code, 0, err)
        self.assertIn("PC = 0x08000100", out)
        command = list(capture.call_args[0][0])
        self.assertIn("mode=HOTPLUG", command)
        self.assertIn("-coreReg", command)
        for token in ("-rst", "--erase-all", "-ob"):
            self.assertNotIn(token, command)
        with mock.patch.object(
            target, "run_capture", return_value=target.RunResult(1, "")
        ):
            code, _, err = run_tool(*self.exe_arg, "regs")
        self.assertEqual(code, target.EXIT_FAILURE)
        self.assertIn("exited with code 1", err)

    def test_info_streams_output_and_fails_on_error(self) -> None:
        with mock.patch.object(
            target, "run_streaming", return_value=target.RunResult(0, "probe info\n")
        ) as stream:
            code, out, err = run_tool(*self.exe_arg, "info")
        self.assertEqual(code, 0, err)
        command = list(stream.call_args[0][0])
        self.assertIn("mode=HOTPLUG", command)
        for token in ("-rst", "--erase-all", "-ob"):
            self.assertNotIn(token, command)
        for result, expected in (
            (target.RunResult(1, ""), "exited with code 1"),
            (
                target.RunResult(0, "Error: Unable to get core ID\n"),
                "probe/target not detected",
            ),
            (target.RunResult(None, "", "timed out after 30 seconds"), "timed out"),
        ):
            with self.subTest(expected=expected), mock.patch.object(
                target, "run_streaming", return_value=result
            ):
                code, _, err = run_tool(*self.exe_arg, "info")
                self.assertEqual(code, target.EXIT_FAILURE)
                self.assertIn(expected, err)


class BlinkCliTests(unittest.TestCase):
    def setUp(self) -> None:
        self._tmp = tempfile.TemporaryDirectory()
        self.root = Path(self._tmp.name)
        self.exe = touch_exe(
            self.root / "tools" / "STM32_Programmer_CLI.exe"
        )
        self.exe_arg = ("--programmer-cli", str(self.exe))

    def tearDown(self) -> None:
        self._tmp.cleanup()

    def test_blink_pass_returns_zero_and_prints_samples_and_intervals(self) -> None:
        samples = synth_blink(500, 2000, 120)
        with mock.patch.object(
            target, "capture_blink_samples", return_value=samples
        ) as capture:
            code, out, err = run_tool(*self.exe_arg, "blink")
        self.assertEqual(code, 0, err)
        self.assertIn("Samples (", out)
        self.assertIn("Observed transitions:", out)
        self.assertIn("Observed half-period intervals (ms):", out)
        self.assertIn("Blink result: PASS", out)
        capture.assert_called_once()

    def test_blink_fail_returns_one(self) -> None:
        samples = synth_blink(100, 2000, 120)
        with mock.patch.object(
            target, "capture_blink_samples", return_value=samples
        ):
            code, out, err = run_tool(*self.exe_arg, "blink")
        self.assertEqual(code, target.EXIT_FAILURE)
        self.assertIn("Blink result: FAIL", out)

    def test_blink_inconclusive_returns_three(self) -> None:
        samples = synth_blink(100, 300, 50)
        with mock.patch.object(
            target, "capture_blink_samples", return_value=samples
        ):
            code, out, err = run_tool(*self.exe_arg, "blink")
        self.assertEqual(code, target.EXIT_INCONCLUSIVE)
        self.assertIn("Blink result: INCONCLUSIVE", out)

    def test_blink_read_error_returns_failure(self) -> None:
        with mock.patch.object(
            target,
            "capture_blink_samples",
            side_effect=target.TargetError("read32 failed: exited with code 1"),
        ):
            code, out, err = run_tool(*self.exe_arg, "blink")
        self.assertEqual(code, target.EXIT_FAILURE)
        self.assertIn("ERROR: read32 failed", err)
        self.assertNotIn("Blink result:", out)

    def test_blink_validation_errors_exit_usage(self) -> None:
        for args in (
            ["blink", "--address", "0x40020011"],
            ["blink", "--mask", "0"],
            ["blink", "--duration-ms", "99"],
            ["blink", "--pass-half-ms", "100", "--fail-half-ms", "500"],
        ):
            with self.subTest(args=args), mock.patch.object(
                target, "capture_blink_samples"
            ) as capture:
                code, _, err = run_tool(*self.exe_arg, *args)
                self.assertEqual(code, target.EXIT_USAGE)
                self.assertIn("ERROR:", err)
            capture.assert_not_called()


class ParserSafetyTests(unittest.TestCase):
    def test_write_erase_and_unlock_subcommands_do_not_exist(self) -> None:
        for name in (
            "erase",
            "write",
            "write32",
            "unlock",
            "optionbytes",
            "ob",
            "reset",
            "masserase",
        ):
            with self.subTest(name=name), contextlib.redirect_stderr(
                io.StringIO()
            ), self.assertRaises(SystemExit) as caught:
                target.main([name])
            self.assertEqual(caught.exception.code, 2)

    def test_flash_rejects_disallowed_dangerous_options(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            exe = touch_exe(root / "STM32_Programmer_CLI.exe")
            firmware = make_firmware(root, "app.hex", valid_ihex())
            for bad in (
                "--erase-all",
                "-ob",
                "--unlock",
                "-u",
                "--read-protect",
                "--rdp",
            ):
                with self.subTest(bad=bad), contextlib.redirect_stderr(
                    io.StringIO()
                ), self.assertRaises(SystemExit) as caught:
                    target.main(
                        [
                            "--programmer-cli",
                            str(exe),
                            "flash",
                            str(firmware),
                            "--dry-run",
                            bad,
                        ]
                    )
                self.assertEqual(caught.exception.code, 2)


if __name__ == "__main__":
    unittest.main()
