"""Unit tests for Tools/build/checksum_trailer.py."""

from __future__ import annotations

import contextlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import checksum_trailer as trailer  # noqa: E402


class ChecksumTrailerTests(unittest.TestCase):
    def test_trailers_have_no_configuration_fields(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            cube = root / "cubeide.json"
            keil = root / "keil.json"
            cube.write_text(
                json.dumps(
                    {
                        "toolchain": "cubeide",
                        "artifacts": [
                            {"name": "NUCLEO_F446RE_26121700_3748.hex", "xor16": "3748"},
                            {"name": "NUCLEO_F446RE_26121700_5503.elf", "xor16": "5503"},
                            {"name": "NUCLEO_F446RE_26121700_3748.map", "xor16": ""},
                        ],
                    }
                ),
                encoding="utf-8",
            )
            keil.write_text(
                json.dumps(
                    {
                        "toolchain": "keil",
                        "artifacts": [
                            {"name": "NUCLEO_F446RE_26121700_4D78.hex", "xor16": "4D78"},
                            {"name": "NUCLEO_F446RE_26121700_211F.axf", "xor16": "211F"},
                        ],
                    }
                ),
                encoding="utf-8",
            )
            out = io.StringIO()
            old_argv = sys.argv
            try:
                sys.argv = ["checksum_trailer.py", str(cube), str(keil)]
                with contextlib.redirect_stdout(out):
                    rc = trailer.main()
            finally:
                sys.argv = old_argv
            self.assertEqual(rc, 0)
            lines = out.getvalue().splitlines()
            self.assertEqual(
                sorted(lines),
                [
                    "Checksum: cubeide NUCLEO_F446RE_26121700_3748.hex xor16=3748",
                    "Checksum: cubeide NUCLEO_F446RE_26121700_5503.elf xor16=5503",
                    "Checksum: keil NUCLEO_F446RE_26121700_211F.axf xor16=211F",
                    "Checksum: keil NUCLEO_F446RE_26121700_4D78.hex xor16=4D78",
                ],
            )


if __name__ == "__main__":
    unittest.main()
