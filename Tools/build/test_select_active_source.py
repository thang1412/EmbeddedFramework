"""Unit tests for Tools/build/select_active_source.py."""

from __future__ import annotations

import contextlib
import io
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import select_active_source as selector  # noqa: E402

MAIN_SOURCE = "int main(void)\n{\n\treturn 0;\n}\n"
HELPER_SOURCE = "int helper(void)\n{\n\treturn 1;\n}\n"


def create_fixture(root: Path) -> tuple[Path, Path, Path]:
    product = root / "Projects" / "NUCLEO_F446RE"
    cube = product / "CubeIDE"
    keil = product / "Keil"
    cube.mkdir(parents=True)
    keil.mkdir(parents=True)
    shutil.copy2(ROOT / "Projects" / "NUCLEO_F446RE" / "CubeIDE" / ".project", cube / ".project")
    shutil.copy2(ROOT / "Projects" / "NUCLEO_F446RE" / "CubeIDE" / ".cproject", cube / ".cproject")
    shutil.copy2(ROOT / "Projects" / "NUCLEO_F446RE" / "Keil" / "NUCLEO_F446RE.uvprojx", keil / "NUCLEO_F446RE.uvprojx")

    # Only the application sources needed by these tests are materialized;
    # the fixture does not enumerate the product's examples or future tests.
    sources = {
        product / "Src" / "main.c": MAIN_SOURCE,
        root / "Tests" / "Integration" / "NUCLEO_F446RE" / "test_baseline.c": MAIN_SOURCE,
        root / "Tests" / "Integration" / "NUCLEO_F446RE" / "test_gpio.c": MAIN_SOURCE,
    }
    for path, content in sorted(sources.items()):
        path.parent.mkdir(parents=True, exist_ok=True)
        if not path.exists():
            path.write_text(content, encoding="utf-8")
    # Normalize the copied wrappers to the default main selection so the
    # tests do not depend on which source the developer last built.
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
        code = selector.main(["--root", str(root), "--main"])
    if code != 0:
        raise RuntimeError("could not normalize fixture wrappers to Src/main.c")
    return root, cube / ".cproject", keil / "NUCLEO_F446RE.uvprojx"


def run_tool(*args: str) -> tuple[int, str, str]:
    out = io.StringIO()
    err = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = selector.main(list(args))
    return code, out.getvalue(), err.getvalue()


def cube_entry_excluding(cproject_text: str, entry_name: str) -> str | None:
    for line in cproject_text.splitlines():
        if f'name="{entry_name}"' in line and "<entry " in line:
            match = re.search(r'excluding="([^"]*)"', line)
            return match.group(1) if match else ""
    raise AssertionError(f"source entry not found: {entry_name}")


def keil_file_names(uvprojx_text: str, group_name: str) -> list[str]:
    match = re.search(
        rf"<Group>\s*<GroupName>{re.escape(group_name)}</GroupName>.*?</Group>",
        uvprojx_text,
        re.S,
    )
    if match is None:
        return []
    return re.findall(r"<FilePath>(.*?)</FilePath>", match.group(0), re.S)


def keil_file_block(uvprojx_text: str, file_name: str) -> str:
    for block in re.findall(r"<File>.*?</File>", uvprojx_text, re.S):
        if f"<FileName>{file_name}</FileName>" in block:
            return block
    raise AssertionError(f"file block not found: {file_name}")


class SelectActiveSourceTests(unittest.TestCase):
    def test_show_set_and_restore_roundtrip(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, cproject, uvprojx = create_fixture(Path(tmp))
            original_cproject = cproject.read_bytes()
            original_uvprojx = uvprojx.read_bytes()

            code, out, _ = run_tool("--root", str(root), "--show")
            self.assertEqual(code, 0, out)
            self.assertIn("Active target: Projects/NUCLEO_F446RE/Src/main.c", out)
            self.assertNotIn("CubeIDE active:", out)
            self.assertNotIn("Keil active:", out)

            code, out, _ = run_tool("--root", str(root), "test_gpio")
            self.assertEqual(code, 0, out)
            self.assertIn(
                "Active target set to: Tests/Integration/NUCLEO_F446RE/test_gpio.c",
                out,
            )
            cproject_text = cproject.read_text(encoding="utf-8")
            self.assertEqual(
                cube_entry_excluding(cproject_text, "Tests/Integration/NUCLEO_F446RE"),
                "test_baseline.c",
            )
            uvprojx_text = uvprojx.read_text(encoding="utf-8")
            self.assertEqual(
                keil_file_names(uvprojx_text, "IntegrationTest"),
                [r"..\..\..\Tests\Integration\NUCLEO_F446RE\test_gpio.c"],
            )
            self.assertIn("<IncludeInBuild>0</IncludeInBuild>", keil_file_block(uvprojx_text, "main.c"))

            code, out, _ = run_tool("--root", str(root), "--show")
            self.assertEqual(code, 0, out)
            self.assertIn(
                "Active target: Tests/Integration/NUCLEO_F446RE/test_gpio.c",
                out,
            )
            code, out, _ = run_tool("--root", str(root), "--list")
            self.assertEqual(code, 0, out)
            self.assertIn("  Tests/Integration/NUCLEO_F446RE/test_gpio.c (active)", out)

            code, out, _ = run_tool("--root", str(root), "test_baseline")
            self.assertEqual(code, 0, out)
            self.assertIn(
                "Active target set to: Tests/Integration/NUCLEO_F446RE/test_baseline.c",
                out,
            )
            cproject_text = cproject.read_text(encoding="utf-8")
            self.assertEqual(
                cube_entry_excluding(cproject_text, "Tests/Integration/NUCLEO_F446RE"),
                "test_gpio.c",
            )
            self.assertEqual(
                keil_file_names(uvprojx.read_text(encoding="utf-8"), "IntegrationTest"),
                [r"..\..\..\Tests\Integration\NUCLEO_F446RE\test_baseline.c"],
            )

            code, out, _ = run_tool("--root", str(root), "--main")
            self.assertEqual(code, 0, out)
            self.assertEqual(cproject.read_bytes(), original_cproject)
            self.assertEqual(uvprojx.read_bytes(), original_uvprojx)

    def test_list_selectable_targets(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, cproject, uvprojx = create_fixture(Path(tmp))
            original_cproject = cproject.read_bytes()
            original_uvprojx = uvprojx.read_bytes()
            code, out, _ = run_tool("--root", str(root), "--list")
            self.assertEqual(code, 0, out)
            self.assertEqual(
                out.splitlines(),
                [
                    "Product: NUCLEO_F446RE",
                    "Selectable targets:",
                    "  Projects/NUCLEO_F446RE/Src/main.c (active)",
                    "  Tests/Integration/NUCLEO_F446RE/test_baseline.c",
                    "  Tests/Integration/NUCLEO_F446RE/test_gpio.c",
                ],
            )
            self.assertEqual(cproject.read_bytes(), original_cproject)
            self.assertEqual(uvprojx.read_bytes(), original_uvprojx)

    def test_helper_file_included_with_active_test(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, cproject, uvprojx = create_fixture(Path(tmp))
            helper = root / "Tests" / "Integration" / "NUCLEO_F446RE" / "helper.c"
            helper.write_text(HELPER_SOURCE, encoding="utf-8")

            code, out, _ = run_tool("--root", str(root), "--list")
            self.assertEqual(code, 0, out)
            self.assertNotIn("helper.c", out)

            code, out, _ = run_tool("--root", str(root), "test_gpio")
            self.assertEqual(code, 0, out)
            self.assertEqual(
                cube_entry_excluding(
                    cproject.read_text(encoding="utf-8"),
                    "Tests/Integration/NUCLEO_F446RE",
                ),
                "test_baseline.c",
            )
            self.assertEqual(
                keil_file_names(uvprojx.read_text(encoding="utf-8"), "IntegrationTest"),
                [
                    r"..\..\..\Tests\Integration\NUCLEO_F446RE\helper.c",
                    r"..\..\..\Tests\Integration\NUCLEO_F446RE\test_gpio.c",
                ],
            )

            code, out, _ = run_tool("--root", str(root), "--main")
            self.assertEqual(code, 0, out)
            self.assertEqual(
                cube_entry_excluding(
                    cproject.read_text(encoding="utf-8"),
                    "Tests/Integration/NUCLEO_F446RE",
                ),
                "helper.c|test_baseline.c|test_gpio.c",
            )
            self.assertEqual(keil_file_names(uvprojx.read_text(encoding="utf-8"), "IntegrationTest"), [])
            code, out, _ = run_tool("--root", str(root), "--show")
            self.assertEqual(code, 0, out)
            self.assertIn("Active target: Projects/NUCLEO_F446RE/Src/main.c", out)

    def test_restore_main_strips_ide_generated_default_file_option(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, _, uvprojx = create_fixture(Path(tmp))
            original = uvprojx.read_bytes()
            text = original.decode("utf-8")
            example_block = keil_file_block(text, "01_led_toggle.c")
            option_match = re.search(r"\r?\n[ \t]*<FileOption>.*?</FileOption>", example_block, re.S)
            self.assertIsNotNone(option_match)
            option = option_match.group(0).replace("\r\n", "\n").replace("\r", "\n")
            block = keil_file_block(text, "main.c")
            eol = "\r\n" if "\r\n" in block else "\n"
            modified_block = block.replace(
                "</FilePath>",
                "</FilePath>" + option.replace("\n", eol),
                1,
            )
            self.assertNotEqual(modified_block, block)
            text = text.replace(block, modified_block, 1)
            uvprojx.write_bytes(text.encode("utf-8"))
            code, out, _ = run_tool("--root", str(root), "--main")
            self.assertEqual(code, 0, out)
            self.assertEqual(uvprojx.read_bytes(), original)

    def test_extra_c_file_with_main_is_selectable(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, _, _ = create_fixture(Path(tmp))
            extra = root / "Tests" / "Integration" / "NUCLEO_F446RE" / "test_extra.c"
            extra.write_text(MAIN_SOURCE, encoding="utf-8")
            code, out, _ = run_tool("--root", str(root), "--list")
            self.assertEqual(code, 0, out)
            self.assertIn("  Tests/Integration/NUCLEO_F446RE/test_extra.c", out)
            code, out, _ = run_tool("--root", str(root), "test_extra")
            self.assertEqual(code, 0, out)
            self.assertIn(
                "Active target set to: Tests/Integration/NUCLEO_F446RE/test_extra.c",
                out,
            )

    def test_interactive_decline_leaves_files_unchanged(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, cproject, uvprojx = create_fixture(Path(tmp))
            original_cproject = cproject.read_bytes()
            original_uvprojx = uvprojx.read_bytes()
            with mock.patch("builtins.input", side_effect=["n"]):
                code, out, _ = run_tool("--root", str(root))
            self.assertEqual(code, 0, out)
            self.assertIn("Active target unchanged.", out)
            self.assertEqual(cproject.read_bytes(), original_cproject)
            self.assertEqual(uvprojx.read_bytes(), original_uvprojx)

    def test_interactive_select_by_number(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, cproject, _ = create_fixture(Path(tmp))
            with mock.patch("builtins.input", side_effect=["y", "3"]):
                code, out, _ = run_tool("--root", str(root))
            self.assertEqual(code, 0, out)
            self.assertIn("Selectable targets:", out)
            self.assertIn(
                "  1. Projects/NUCLEO_F446RE/Src/main.c (active)",
                out,
            )
            self.assertIn(
                "  3. Tests/Integration/NUCLEO_F446RE/test_gpio.c",
                out,
            )
            self.assertIn(
                "Active target set to: Tests/Integration/NUCLEO_F446RE/test_gpio.c",
                out,
            )
            self.assertEqual(
                cube_entry_excluding(
                    cproject.read_text(encoding="utf-8"),
                    "Tests/Integration/NUCLEO_F446RE",
                ),
                "test_baseline.c",
            )

    def test_interactive_select_by_name_after_invalid_choices(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, _, _ = create_fixture(Path(tmp))
            with mock.patch(
                "builtins.input",
                side_effect=["yes", "99", "missing_target", "test_baseline"],
            ):
                code, out, _ = run_tool("--root", str(root))
            self.assertEqual(code, 0, out)
            self.assertIn("Enter a number between 1 and 3.", out)
            self.assertIn("Invalid selection:", out)
            self.assertIn(
                "Active target set to: Tests/Integration/NUCLEO_F446RE/test_baseline.c",
                out,
            )

    def test_interactive_selecting_current_target_does_not_write(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, cproject, uvprojx = create_fixture(Path(tmp))
            original_cproject = cproject.read_bytes()
            original_uvprojx = uvprojx.read_bytes()
            with mock.patch("builtins.input", side_effect=["y", "1"]):
                code, out, _ = run_tool("--root", str(root))
            self.assertEqual(code, 0, out)
            self.assertIn(
                "Active target already set to: Projects/NUCLEO_F446RE/Src/main.c",
                out,
            )
            self.assertEqual(cproject.read_bytes(), original_cproject)
            self.assertEqual(uvprojx.read_bytes(), original_uvprojx)

    def test_interactive_eof_fails_cleanly(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, cproject, uvprojx = create_fixture(Path(tmp))
            original_cproject = cproject.read_bytes()
            original_uvprojx = uvprojx.read_bytes()
            with mock.patch("builtins.input", side_effect=EOFError):
                code, _, err = run_tool("--root", str(root))
            self.assertEqual(code, 2)
            self.assertIn("interactive selection cancelled or input closed", err)
            self.assertEqual(cproject.read_bytes(), original_cproject)
            self.assertEqual(uvprojx.read_bytes(), original_uvprojx)

    def test_list_and_show_are_mutually_exclusive(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, _, _ = create_fixture(Path(tmp))
            code, _, err = run_tool("--root", str(root), "--list", "--show")
            self.assertEqual(code, 2)
            self.assertIn("mutually exclusive", err)

    def test_select_test_by_source_file(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, _, uvprojx = create_fixture(Path(tmp))
            code, out, _ = run_tool("--root", str(root), "test_gpio.c")
            self.assertEqual(code, 0, out)
            self.assertIn(
                "Active target set to: Tests/Integration/NUCLEO_F446RE/test_gpio.c",
                out,
            )
            self.assertIn(
                r"Tests\Integration\NUCLEO_F446RE\test_gpio.c",
                uvprojx.read_text(encoding="utf-8"),
            )

    def test_unknown_target_fails(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, _, _ = create_fixture(Path(tmp))
            code, _, err = run_tool("--root", str(root), "does_not_exist")
            self.assertEqual(code, 2)
            self.assertIn("no application target matches", err)

    def test_dry_run_leaves_files_unchanged(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root, cproject, uvprojx = create_fixture(Path(tmp))
            original_cproject = cproject.read_bytes()
            original_uvprojx = uvprojx.read_bytes()
            code, out, _ = run_tool("--root", str(root), "test_baseline", "--dry-run")
            self.assertEqual(code, 0, out)
            self.assertIn(
                "Dry run: would set active target to: Tests/Integration/NUCLEO_F446RE/test_baseline.c",
                out,
            )
            self.assertEqual(cproject.read_bytes(), original_cproject)
            self.assertEqual(uvprojx.read_bytes(), original_uvprojx)


if __name__ == "__main__":
    unittest.main()
