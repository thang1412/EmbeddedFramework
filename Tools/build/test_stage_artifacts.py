"""Unit tests for Tools/build/stage_artifacts.py."""

from __future__ import annotations

import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import stage_artifacts as staging  # noqa: E402


def write_model_header(path: Path, fields: dict[str, str] | None = None) -> None:
    values = {
        "YEAR": "0x26U",
        "MONTH": "0x12U",
        "DAY": "0x17U",
        "BUILD": "0x00U",
    }
    values.update(fields or {})
    lines = ["#ifndef MODEL_DEFINES_H", "#define MODEL_DEFINES_H", ""]
    for name, value in values.items():
        lines.append(f"#define MODEL_VERSION_{name}\t{value}")
    lines.extend(["", "#endif"])
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


class ModelVersionTests(unittest.TestCase):
    def test_packed_bcd_version(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            header = Path(tmp) / "model_defines.h"
            write_model_header(header)
            self.assertEqual(staging.model_version_suffix(header), "26121700")

    def test_missing_header_fails(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError):
                staging.model_version_suffix(Path(tmp) / "missing.h")

    def test_missing_field_fails(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            header = Path(tmp) / "model_defines.h"
            write_model_header(header)
            header.write_text(
                header.read_text(encoding="utf-8").replace("MODEL_VERSION_DAY", "REMOVED"),
                encoding="utf-8",
            )
            with self.assertRaises(ValueError):
                staging.model_version_suffix(header)

    def test_non_bcd_field_fails(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            header = Path(tmp) / "model_defines.h"
            write_model_header(header, {"MONTH": "0x1AU"})
            with self.assertRaises(ValueError):
                staging.model_version_suffix(header)

    def test_cli_stages_versioned_names_and_metadata(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            header = root / "model_defines.h"
            write_model_header(header)
            source = root / "Debug"
            output = root / "Output"
            source.mkdir()
            (source / "NUCLEO_F446RE.hex").write_bytes(b"AB")
            (source / "NUCLEO_F446RE.elf").write_bytes(b"CD")
            (source / "NUCLEO_F446RE.map").write_text("map\n", encoding="utf-8")
            result = subprocess.run(
                [
                    sys.executable,
                    str(HERE / "stage_artifacts.py"),
                    "--toolchain", "cubeide",
                    "--role", "app",
                    "--mcu", "STM32F446RE",
                    "--board", "NUCLEO-F446RE",
                    "--artifact-base", "NUCLEO_F446RE",
                    "--model-header", str(header),
                    "--source", str(source),
                    "--output", str(output),
                ],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            info = json.loads((output / "build-info.json").read_text(encoding="utf-8"))
            self.assertNotIn("config", info)
            self.assertEqual(info["model_version"], "26121700")
            self.assertEqual(info["modelversion_checksum"], "26121700_4241")
            self.assertEqual(
                sorted(item["name"] for item in info["artifacts"]),
                [
                    "NUCLEO_F446RE_26121700_4241.hex",
                    "NUCLEO_F446RE_26121700_4241.map",
                    "NUCLEO_F446RE_26121700_4443.elf",
                ],
            )

    def test_cli_missing_model_header_fails(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = root / "Debug"
            source.mkdir()
            (source / "NUCLEO_F446RE.hex").write_bytes(b"AB")
            (source / "NUCLEO_F446RE.elf").write_bytes(b"CD")
            result = subprocess.run(
                [
                    sys.executable,
                    str(HERE / "stage_artifacts.py"),
                    "--toolchain", "cubeide",
                    "--mcu", "STM32F446RE",
                    "--board", "NUCLEO-F446RE",
                    "--artifact-base", "NUCLEO_F446RE",
                    "--model-header", str(root / "missing.h"),
                    "--source", str(source),
                    "--output", str(root / "Output"),
                ],
                capture_output=True,
                text=True,
                check=False,
            )
            self.assertEqual(result.returncode, 1)
            self.assertIn("model header not found", result.stderr)


if __name__ == "__main__":
    unittest.main()
