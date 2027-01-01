"""Unit tests for Tools/build/build_project.py."""

from __future__ import annotations

import argparse
import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import build_project as builder  # noqa: E402

PRODUCT = "NUCLEO_F446RE"


def create_product(root: Path, product: str = PRODUCT) -> Path:
    product_dir = root / "Projects" / product
    cube = product_dir / "CubeIDE"
    keil = product_dir / "Keil"
    cube.mkdir(parents=True)
    keil.mkdir(parents=True)
    source = ROOT / "Projects" / PRODUCT
    shutil.copy2(source / "CubeIDE" / ".project", cube / ".project")
    shutil.copy2(source / "CubeIDE" / ".cproject", cube / ".cproject")
    shutil.copy2(
        source / "Keil" / f"{PRODUCT}.uvprojx", keil / f"{PRODUCT}.uvprojx"
    )
    return product_dir


def run_tool(*args: str) -> tuple[int, str, str]:
    out = io.StringIO()
    err = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
        code = builder.main(list(args))
    return code, out.getvalue(), err.getvalue()


@contextlib.contextmanager
def clean_env(**updates: str):
    env = {key: value for key, value in os.environ.items() if not key.startswith("EF_")}
    env.update(updates)
    with mock.patch.dict(os.environ, env, clear=True):
        yield


class ParseTests(unittest.TestCase):
    def test_parse_cubeide_reads_project_name_config_and_artifact(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            product_dir = create_product(Path(tmp))
            project = builder.parse_cubeide(product_dir / "CubeIDE")
            self.assertEqual(project.name, "NUCLEO_F446RE")
            self.assertEqual(project.config, "Debug")
            self.assertEqual(project.artifact_name, "NUCLEO_F446RE")
            self.assertEqual(project.artifact_extension, "elf")
            self.assertEqual(project.image_file.name, "NUCLEO_F446RE.elf")
            self.assertEqual(project.output_dir.name, "Output")
            self.assertEqual(project.log_file.name, "build.log")

    def test_parse_cubeide_rejects_missing_wrapper(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            with self.assertRaises(ValueError) as caught:
                builder.parse_cubeide(Path(tmp) / "CubeIDE")
            self.assertIn(".project/.cproject", str(caught.exception))

    def test_parse_keil_reads_target_output_and_image(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            product_dir = create_product(Path(tmp))
            project = builder.parse_keil(product_dir / "Keil", None)
            self.assertEqual(project.target, "NUCLEO_F446RE")
            self.assertEqual(project.output_name, "NUCLEO_F446RE")
            self.assertEqual(project.output_directory, "./Debug/")
            self.assertEqual(project.image_file.name, "NUCLEO_F446RE.axf")
            self.assertEqual(project.image_file.parent.name, "Debug")
            self.assertEqual(project.log_file.name, "build.log")

    def test_parse_keil_rejects_unknown_target_override(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            product_dir = create_product(Path(tmp))
            with self.assertRaises(ValueError) as caught:
                builder.parse_keil(product_dir / "Keil", "MISSING")
            self.assertIn("EF_KEIL_TARGET=MISSING", str(caught.exception))


class MaintainedProjectConfigTests(unittest.TestCase):
    def test_nucleo_both_wrappers_compile_platform_system_source(self) -> None:
        cproject = (
            ROOT / "Projects" / PRODUCT / "CubeIDE" / ".cproject"
        ).read_text(encoding="utf-8")
        self.assertIn(
            'name="Platform/STM32/STM32F4/STM32F446RE/System"',
            cproject,
            "CubeIDE must compile the platform System source (SystemInit/CPACR)",
        )
        uvprojx = (
            ROOT / "Projects" / PRODUCT / "Keil" / f"{PRODUCT}.uvprojx"
        ).read_text(encoding="utf-8")
        self.assertIn(
            "Platform\\STM32\\STM32F4\\STM32F446RE\\System\\system_stm32f446re.c",
            uvprojx,
            "Keil must compile the platform System source (SystemInit/CPACR)",
        )


class DiscoveryTests(unittest.TestCase):
    def test_single_product_is_auto_selected(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            create_product(root)
            self.assertEqual(
                builder.discover_products(root, ["cubeide", "keil"]), [PRODUCT]
            )
            self.assertEqual(
                builder.resolve_product(root, None, ["cubeide", "keil"]), PRODUCT
            )

    def test_multiple_products_require_product_argument(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            create_product(root)
            create_product(root, "SECOND_BOARD")
            with self.assertRaises(ValueError) as caught:
                builder.resolve_product(root, None, ["cubeide", "keil"])
            message = str(caught.exception)
            self.assertIn("--product", message)
            self.assertIn("NUCLEO_F446RE", message)
            self.assertIn("SECOND_BOARD", message)
            self.assertEqual(
                builder.resolve_product(root, "SECOND_BOARD", ["keil"]),
                "SECOND_BOARD",
            )

    def test_product_missing_requested_wrapper_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            product_dir = create_product(root)
            shutil.rmtree(product_dir / "Keil")
            self.assertEqual(
                builder.discover_products(root, ["cubeide", "keil"]), []
            )
            self.assertEqual(builder.discover_products(root, ["cubeide"]), [PRODUCT])
            with self.assertRaises(ValueError) as caught:
                builder.resolve_product(root, PRODUCT, ["cubeide", "keil"])
            self.assertIn("no keil project", str(caught.exception))

    def test_unknown_product_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            create_product(root)
            with self.assertRaises(ValueError) as caught:
                builder.resolve_product(root, "MISSING", ["cubeide"])
            self.assertIn("Projects/MISSING", str(caught.exception))


class ToolDiscoveryTests(unittest.TestCase):
    def _exe(self, root: Path, relative: str) -> Path:
        path = root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("", encoding="utf-8")
        return path

    def test_cubeide_exe_override_is_used_and_validated(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            exe = self._exe(root, "tools/stm32cubeidec.exe")
            self.assertEqual(
                builder.find_cubeide_exe(
                    {"EF_CUBEIDE_EXE": str(exe)},
                    which=lambda name: None,
                    roots=[],
                ),
                exe,
            )
            with self.assertRaises(ValueError) as caught:
                builder.find_cubeide_exe(
                    {"EF_CUBEIDE_EXE": str(root / "missing.exe")},
                    which=lambda name: None,
                    roots=[],
                )
            self.assertIn("EF_CUBEIDE_EXE", str(caught.exception))

    def test_cubeide_home_override_is_used_and_validated(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            install = root / "install"
            exe = self._exe(
                install, "STM32CubeIDE/stm32cubeidec.exe"
            )
            self.assertEqual(
                builder.find_cubeide_exe(
                    {"EF_CUBEIDE_HOME": str(install)},
                    which=lambda name: None,
                    roots=[],
                ),
                exe,
            )
            with self.assertRaises(ValueError) as caught:
                builder.find_cubeide_exe(
                    {"EF_CUBEIDE_HOME": str(root / "missing")},
                    which=lambda name: None,
                    roots=[],
                )
            self.assertIn("EF_CUBEIDE_HOME", str(caught.exception))
            empty = root / "empty"
            empty.mkdir()
            with self.assertRaises(ValueError) as caught:
                builder.find_cubeide_exe(
                    {"EF_CUBEIDE_HOME": str(empty)},
                    which=lambda name: None,
                    roots=[],
                )
            message = str(caught.exception)
            self.assertIn("EF_CUBEIDE_HOME", message)
            self.assertIn("stm32cubeidec", message)

    def test_cubeide_path_lookup_uses_which(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            exe = self._exe(Path(tmp), "bin/stm32cubeidec.exe")
            self.assertEqual(
                builder.find_cubeide_exe(
                    {},
                    which=lambda name: (
                        str(exe) if name == "stm32cubeidec" else None
                    ),
                    roots=[],
                ),
                exe,
            )

    def test_cubeide_auto_discovers_newest_windows_layout(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            base = root / "ST"
            self._exe(
                base,
                "STM32CubeIDE_2.9.0/STM32CubeIDE/stm32cubeidec.exe",
            )
            newest = self._exe(
                base,
                "STM32CubeIDE_2.10.0/STM32CubeIDE/stm32cubeidec.exe",
            )
            self.assertEqual(
                builder.find_cubeide_exe(
                    {},
                    platform_name="win32",
                    home=root / "home",
                    which=lambda name: None,
                    roots=[base],
                ),
                newest,
            )

    def test_cubeide_auto_discovers_newest_posix_layout(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            base = root / "st"
            self._exe(base, "stm32cubeide_1.9.0/stm32cubeide")
            newest = self._exe(base, "stm32cubeide_1.16.0/stm32cubeide")
            self.assertEqual(
                builder.find_cubeide_exe(
                    {},
                    platform_name="linux",
                    home=root / "home",
                    which=lambda name: None,
                    roots=[base],
                ),
                newest,
            )

    def test_cubeide_missing_error_mentions_overrides(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            empty = root / "empty"
            empty.mkdir()
            with self.assertRaises(ValueError) as caught:
                builder.find_cubeide_exe(
                    {},
                    platform_name="win32",
                    home=root / "home",
                    which=lambda name: None,
                    roots=[empty],
                )
            message = str(caught.exception)
            for token in ("EF_CUBEIDE_EXE", "EF_CUBEIDE_HOME", "PATH"):
                self.assertIn(token, message)

    def test_cubeide_standard_patterns_cover_platform_roots(self) -> None:
        windows = [
            pattern.replace("\\", "/")
            for pattern in builder.cubeide_candidate_patterns(
                env={
                    "ProgramFiles": "D:/PF",
                    "ProgramFiles(x86)": "D:/PF86",
                },
                platform_name="win32",
                home=Path("D:/home"),
            )
        ]
        self.assertIn(
            "C:/ST/STM32CubeIDE_*/STM32CubeIDE/stm32cubeidec.exe",
            windows,
        )
        self.assertIn(
            "D:/PF/STMicroelectronics/STM32Cube/STM32CubeIDE_*/"
            "STM32CubeIDE/stm32cubeidec.exe",
            windows,
        )
        self.assertIn(
            "D:/home/ST/STM32CubeIDE_*/STM32CubeIDE/stm32cubeidec.exe",
            windows,
        )
        linux = [
            pattern.replace("\\", "/")
            for pattern in builder.cubeide_candidate_patterns(
                env={"ProgramFiles": "D:/PF"},
                platform_name="linux",
                home=Path("/home/u"),
            )
        ]
        self.assertIn("/opt/st/stm32cubeide_*/stm32cubeide", linux)
        self.assertIn("/opt/ST/stm32cubeide_*/stm32cubeide", linux)
        self.assertIn("/home/u/ST/stm32cubeide_*/stm32cubeide", linux)
        macos = [
            pattern.replace("\\", "/")
            for pattern in builder.cubeide_candidate_patterns(
                env={}, platform_name="darwin", home=Path("/Users/u")
            )
        ]
        self.assertIn(
            "/Applications/STM32CubeIDE.app/Contents/MacOS/stm32cubeidec",
            macos,
        )
        self.assertIn(
            "/Users/u/Applications/STM32CubeIDE.app/Contents/MacOS/stm32cubeidec",
            macos,
        )

    def test_uv4_env_override_and_home_are_used_and_validated(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            exe = self._exe(root, "Keil_v5/UV4/UV4.exe")
            self.assertEqual(
                builder.find_uv4_exe(
                    {"EF_UV4_EXE": str(exe)},
                    which=lambda name: None,
                    roots=[],
                ),
                exe,
            )
            with self.assertRaises(ValueError) as caught:
                builder.find_uv4_exe(
                    {"EF_UV4_EXE": str(root / "missing.exe")},
                    which=lambda name: None,
                    roots=[],
                )
            self.assertIn("EF_UV4_EXE", str(caught.exception))
            install = root / "Keil_v5"
            self.assertEqual(
                builder.find_uv4_exe(
                    {"EF_KEIL_HOME": str(install)},
                    which=lambda name: None,
                    roots=[],
                ),
                exe,
            )
            with self.assertRaises(ValueError) as caught:
                builder.find_uv4_exe(
                    {"EF_KEIL_HOME": str(root / "missing")},
                    which=lambda name: None,
                    roots=[],
                )
            self.assertIn("EF_KEIL_HOME", str(caught.exception))
            empty = root / "empty"
            empty.mkdir()
            with self.assertRaises(ValueError) as caught:
                builder.find_uv4_exe(
                    {"EF_KEIL_HOME": str(empty)},
                    which=lambda name: None,
                    roots=[],
                )
            self.assertIn("EF_KEIL_HOME", str(caught.exception))

    def test_uv4_path_lookup_uses_which(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            exe = self._exe(Path(tmp), "bin/UV4.exe")
            self.assertEqual(
                builder.find_uv4_exe(
                    {},
                    which=lambda name: str(exe) if name == "UV4" else None,
                    roots=[],
                ),
                exe,
            )

    def test_uv4_auto_discovers_newest_keil_version(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            base = root / "drives"
            self._exe(base, "Keil_v5/UV4/UV4.exe")
            newest = self._exe(base, "Keil_v10/UV4/UV4.exe")
            self.assertEqual(
                builder.find_uv4_exe(
                    {},
                    platform_name="win32",
                    home=root / "home",
                    which=lambda name: None,
                    roots=[base],
                ),
                newest,
            )

    def test_uv4_missing_error_mentions_overrides(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            empty = root / "empty"
            empty.mkdir()
            with self.assertRaises(ValueError) as caught:
                builder.find_uv4_exe(
                    {},
                    platform_name="win32",
                    home=root / "home",
                    which=lambda name: None,
                    roots=[empty],
                )
            message = str(caught.exception)
            for token in ("EF_UV4_EXE", "EF_KEIL_HOME", "PATH"):
                self.assertIn(token, message)

    def test_uv4_standard_patterns_cover_platform_roots(self) -> None:
        windows = [
            pattern.replace("\\", "/")
            for pattern in builder.keil_candidate_patterns(
                env={"ProgramFiles": "D:/PF"},
                platform_name="win32",
                home=Path("D:/home"),
            )
        ]
        self.assertIn("C:/Keil_v*/UV4/UV4.exe", windows)
        self.assertIn("D:/PF/Keil_v*/UV4/UV4.exe", windows)
        self.assertIn("D:/home/Keil_v*/UV4/UV4.exe", windows)
        posix = [
            pattern.replace("\\", "/")
            for pattern in builder.keil_candidate_patterns(
                env={"ProgramFiles": "D:/PF"},
                platform_name="linux",
                home=Path("/home/u"),
            )
        ]
        self.assertIn("/home/u/Keil_v*/UV4/UV4.exe", posix)


class CommandTests(unittest.TestCase):
    def test_cubeide_command_imports_only_when_workspace_lacks_project(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            product_dir = create_product(root)
            project = builder.parse_cubeide(product_dir / "CubeIDE")
            exe = root / "stm32cubeidec.exe"
            workspace = root / "ws"
            self.assertTrue(builder.workspace_needs_import(workspace, project.name))
            command = builder.cubeide_command(exe, workspace, project, True)
            self.assertEqual(command[0], str(exe))
            self.assertIn("-import", command)
            self.assertEqual(
                command[command.index("-import") + 1], str(project.directory)
            )
            self.assertEqual(command[-2], "-cleanBuild")
            self.assertEqual(command[-1], f"{project.name}/{project.config}")
            self.assertEqual(
                command[command.index("-application") + 1], builder.HEADLESS_APP
            )
            self.assertEqual(command[command.index("-data") + 1], str(workspace))

            marker = (
                workspace
                / ".metadata"
                / ".plugins"
                / "org.eclipse.core.resources"
                / ".projects"
                / project.name
            )
            marker.mkdir(parents=True)
            self.assertFalse(builder.workspace_needs_import(workspace, project.name))
            command = builder.cubeide_command(exe, workspace, project, False)
            self.assertNotIn("-import", command)

    def test_keil_command_targets_single_project_file(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            product_dir = create_product(Path(tmp))
            project = builder.parse_keil(product_dir / "Keil", None)
            exe = Path(tmp) / "UV4.exe"
            command = builder.keil_command(exe, project)
            self.assertEqual(
                command,
                [
                    str(exe),
                    "-r",
                    "NUCLEO_F446RE.uvprojx",
                    "-t",
                    "NUCLEO_F446RE",
                    "-j0",
                    "-o",
                    "build.log",
                ],
            )

    def test_workspace_override_is_used(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            product_dir = create_product(root)
            project = builder.parse_cubeide(product_dir / "CubeIDE")
            workspace = root / "custom_ws"
            with clean_env(EF_CUBEIDE_WORKSPACE=str(workspace)):
                self.assertEqual(
                    builder.resolve_workspace(project), workspace.resolve()
                )


class SummaryTests(unittest.TestCase):
    def test_keil_summary_uses_last_matching_line(self) -> None:
        text = (
            '".\\Debug\\NUCLEO_F446RE.axf" - 2 Error(s), 3 Warning(s).\n'
            '".\\Debug\\NUCLEO_F446RE.axf" - 0 Error(s), 0 Warning(s).\n'
        )
        self.assertEqual(builder.keil_summary(text), (0, 0))
        self.assertEqual(
            builder.keil_summary('"x.axf" - 1 Error(s), 4 Warning(s).\n'),
            (1, 4),
        )
        self.assertIsNone(builder.keil_summary("compiling main.c...\n"))

    def test_cubeide_summary_prefers_build_finished_line(self) -> None:
        self.assertEqual(
            builder.cubeide_summary(
                "Build Finished. 0 errors, 0 warnings. (took 2s)\n"
            ),
            (0, 0),
        )

    def test_cubeide_summary_falls_back_to_diagnostic_lines(self) -> None:
        text = (
            "../Framework/Src/dev/dev_led.c:42:5: error: implicit declaration\n"
            "../Framework/Src/dev/dev_led.c:50:9: warning: unused variable\n"
            "make: *** [makefile:12: all] Error 1\n"
        )
        self.assertEqual(builder.cubeide_summary(text), (1, 1))

    def test_cubeide_summary_without_summary_or_diagnostics_is_none(self) -> None:
        self.assertIsNone(builder.cubeide_summary("Saving workspace.\n"))


class ExecuteBuildTests(unittest.TestCase):
    def _prepare(self, root: Path):
        product_dir = create_product(root)
        project = builder.parse_cubeide(product_dir / "CubeIDE")
        return project

    def test_pass_requires_fresh_image_and_manifest(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            project = self._prepare(root)
            project.image_file.parent.mkdir(parents=True)
            project.output_dir.mkdir(parents=True)

            def fake_run(*args, **kwargs):
                project.image_file.write_text("elf", encoding="utf-8")
                (project.output_dir / "checksums.xor16").write_text(
                    "0000 *app.hex", encoding="utf-8"
                )
                return subprocess.CompletedProcess(
                    args[0], 0, stdout="Build Finished. 0 errors, 0 warnings.\n"
                )

            with mock.patch(
                "build_project.subprocess.run", side_effect=fake_run
            ) as run_mock, contextlib.redirect_stdout(io.StringIO()) as out:
                ok = builder.execute_build(
                    "cubeide",
                    ["stm32cubeidec.exe"],
                    root,
                    project.log_file,
                    project.output_dir,
                    project.image_file,
                    5.0,
                    builder.cubeide_summary,
                    (0,),
                    False,
                )
            self.assertTrue(ok, out.getvalue())
            run_mock.assert_called_once()
            self.assertIn(
                "Build Finished.", project.log_file.read_text(encoding="utf-8")
            )
            self.assertIn("PASS", out.getvalue())

    def test_stale_image_fails(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            project = self._prepare(root)
            project.output_dir.mkdir(parents=True)
            (project.output_dir / "checksums.xor16").write_text(
                "0000 *app.hex", encoding="utf-8"
            )

            def fake_run(*args, **kwargs):
                return subprocess.CompletedProcess(
                    args[0], 0, stdout="Build Finished. 0 errors, 0 warnings.\n"
                )

            with mock.patch("build_project.subprocess.run", side_effect=fake_run):
                with contextlib.redirect_stdout(io.StringIO()) as out:
                    ok = builder.execute_build(
                        "cubeide",
                        ["stm32cubeidec.exe"],
                        root,
                        project.log_file,
                        project.output_dir,
                        project.image_file,
                        5.0,
                        builder.cubeide_summary,
                        (0,),
                        False,
                    )
            self.assertFalse(ok)
            self.assertIn("debug image was not rebuilt", out.getvalue())

    def test_keil_warning_summary_fails_even_with_exit_code_one(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            product_dir = create_product(root)
            project = builder.parse_keil(product_dir / "Keil", None)
            project.image_file.parent.mkdir(parents=True)
            project.image_file.write_text("axf", encoding="utf-8")
            project.output_dir.mkdir(parents=True)
            (project.output_dir / "checksums.xor16").write_text(
                "0000 *app.hex", encoding="utf-8"
            )
            log_content = (
                '".\\Debug\\NUCLEO_F446RE.axf" - 0 Error(s), 2 Warning(s).\n'
            )

            def fake_run(*args, **kwargs):
                project.log_file.write_text(log_content, encoding="utf-8")
                return subprocess.CompletedProcess(args[0], 1, stdout="")

            with mock.patch("build_project.subprocess.run", side_effect=fake_run):
                with contextlib.redirect_stdout(io.StringIO()) as out:
                    ok = builder.execute_build(
                        "keil",
                        ["UV4.exe"],
                        project.directory,
                        project.log_file,
                        project.output_dir,
                        project.image_file,
                        5.0,
                        builder.keil_summary,
                        (0, 1),
                        True,
                    )
            self.assertFalse(ok)
            self.assertIn("2 warning(s)", out.getvalue())

    def test_keil_stale_log_fails(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            product_dir = create_product(root)
            project = builder.parse_keil(product_dir / "Keil", None)
            project.image_file.parent.mkdir(parents=True)
            project.output_dir.mkdir(parents=True)
            project.log_file.write_text(
                '".\\Debug\\NUCLEO_F446RE.axf" - 0 Error(s), 0 Warning(s).\n',
                encoding="utf-8",
            )

            def fake_run(*args, **kwargs):
                project.image_file.write_text("axf", encoding="utf-8")
                (project.output_dir / "checksums.xor16").write_text(
                    "0000 *app.hex", encoding="utf-8"
                )
                return subprocess.CompletedProcess(args[0], 0, stdout="")

            with mock.patch("build_project.subprocess.run", side_effect=fake_run):
                with contextlib.redirect_stdout(io.StringIO()) as out:
                    ok = builder.execute_build(
                        "keil",
                        ["UV4.exe"],
                        project.directory,
                        project.log_file,
                        project.output_dir,
                        project.image_file,
                        5.0,
                        builder.keil_summary,
                        (0, 1),
                        True,
                    )
            self.assertFalse(ok)
            self.assertIn("build log was not refreshed", out.getvalue())

    def test_second_run_requires_checksum_match(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            project = self._prepare(root)
            project.image_file.parent.mkdir(parents=True)
            project.output_dir.mkdir(parents=True)

            def fake_run(*args, **kwargs):
                project.image_file.write_text("elf", encoding="utf-8")
                (project.output_dir / "checksums.xor16").write_text(
                    "7f41 *app.hex", encoding="utf-8"
                )
                (project.output_dir / "checksum-compare.txt").write_text(
                    "CHECKSUM MISMATCH (content)\n"
                    "  only in checksums.xor16: 7f41\n",
                    encoding="utf-8",
                )
                return subprocess.CompletedProcess(
                    args[0], 0, stdout="Build Finished. 0 errors, 0 warnings.\n"
                )

            with mock.patch("build_project.subprocess.run", side_effect=fake_run):
                with contextlib.redirect_stdout(io.StringIO()) as out:
                    ok = builder.execute_build(
                        "cubeide",
                        ["stm32cubeidec.exe"],
                        root,
                        project.log_file,
                        project.output_dir,
                        project.image_file,
                        5.0,
                        builder.cubeide_summary,
                        (0,),
                        False,
                        require_checksum_match=True,
                    )
            self.assertFalse(ok)
            self.assertIn("checksum comparison did not match", out.getvalue())

    def test_timeout_returns_false(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            project = self._prepare(root)
            with mock.patch(
                "build_project.subprocess.run",
                side_effect=subprocess.TimeoutExpired(
                    ["stm32cubeidec.exe"], 1.0, output="partial"
                ),
            ):
                with contextlib.redirect_stdout(io.StringIO()) as out:
                    ok = builder.execute_build(
                        "cubeide",
                        ["stm32cubeidec.exe"],
                        root,
                        project.log_file,
                        project.output_dir,
                        project.image_file,
                        1.0,
                        builder.cubeide_summary,
                        (0,),
                        False,
                    )
            self.assertFalse(ok)
            self.assertIn("timed out", out.getvalue())


class MainTests(unittest.TestCase):
    def _dummy_exes(self, root: Path) -> tuple[Path, Path]:
        exe_dir = root / "tools"
        exe_dir.mkdir(exist_ok=True)
        cube_exe = exe_dir / "stm32cubeidec.exe"
        uv4_exe = exe_dir / "UV4.exe"
        cube_exe.write_text("", encoding="utf-8")
        uv4_exe.write_text("", encoding="utf-8")
        return cube_exe, uv4_exe

    def test_dry_run_prints_commands_without_creating_workspace(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            create_product(root)
            cube_exe, uv4_exe = self._dummy_exes(root)
            workspace = root / "ws"
            with clean_env(
                EF_CUBEIDE_EXE=str(cube_exe),
                EF_UV4_EXE=str(uv4_exe),
                EF_CUBEIDE_WORKSPACE=str(workspace),
            ):
                code, out, err = run_tool("--root", str(root), "--dry-run")
            self.assertEqual(code, 0, err)
            self.assertIn("Product: NUCLEO_F446RE", out)
            self.assertIn("-cleanBuild NUCLEO_F446RE/Debug", out)
            self.assertIn("-import", out)
            self.assertIn("-t NUCLEO_F446RE", out)
            self.assertFalse(workspace.exists())

    def test_runs_repeat_clean_builds_for_selected_toolchain(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            create_product(root)
            _, uv4_exe = self._dummy_exes(root)
            with clean_env(EF_UV4_EXE=str(uv4_exe)), mock.patch.object(
                builder, "execute_build", return_value=True
            ) as execute_mock, mock.patch.object(
                builder, "print_checksum_trailers"
            ) as trailer_mock:
                code, out, err = run_tool(
                    "--root", str(root), "--toolchain", "keil", "--runs", "2"
                )
            self.assertEqual(code, 0, err)
            self.assertEqual(execute_mock.call_count, 2)
            self.assertIn("run 2/2", out)
            self.assertNotIn("[cubeide]", out)
            trailer_mock.assert_called_once()

    def test_failure_stops_before_next_toolchain(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            create_product(root)
            cube_exe, uv4_exe = self._dummy_exes(root)
            with clean_env(
                EF_CUBEIDE_EXE=str(cube_exe),
                EF_UV4_EXE=str(uv4_exe),
                EF_CUBEIDE_WORKSPACE=str(root / "ws"),
            ), mock.patch.object(builder, "execute_build", return_value=False):
                code, out, err = run_tool("--root", str(root))
            self.assertEqual(code, 1)
            self.assertIn("[cubeide] run", out)
            self.assertNotIn("[keil] run", out)
            self.assertNotIn("PASS", out)

    def test_multiple_products_without_selection_returns_error(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            create_product(root)
            create_product(root, "SECOND_BOARD")
            with clean_env():
                code, out, err = run_tool("--root", str(root), "--dry-run")
            self.assertEqual(code, 2)
            self.assertIn("--product", err)

    def test_workspace_project_path_mismatch_is_rejected(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            product_dir = create_product(root)
            project = builder.parse_cubeide(product_dir / "CubeIDE")
            workspace = root / "ws"
            marker = (
                workspace
                / ".metadata"
                / ".plugins"
                / "org.eclipse.core.resources"
                / ".projects"
                / project.name
            )
            marker.mkdir(parents=True)
            location = marker / ".location"
            location.write_bytes(b"URI//file:/C:/Other/Place")
            with self.assertRaises(ValueError) as caught:
                builder.workspace_needs_import(workspace, project.name, project.directory)
            self.assertIn("different path", str(caught.exception))
            recorded = str(project.directory).replace("\\", "/")
            location.write_bytes(("URI//file:" + recorded + "-old").encode("utf-8"))
            with self.assertRaises(ValueError):
                builder.workspace_needs_import(workspace, project.name, project.directory)
            location.write_bytes(
                ("\x00OURI//file:/" + recorded.replace(" ", "%20")).encode("utf-8")
            )
            self.assertFalse(
                builder.workspace_needs_import(workspace, project.name, project.directory)
            )
            location.unlink()
            with self.assertRaises(ValueError) as caught:
                builder.workspace_needs_import(workspace, project.name, project.directory)
            self.assertIn(".location", str(caught.exception))

    def test_git_missing_becomes_value_error(self) -> None:
        with mock.patch.object(
            builder.subprocess, "run", side_effect=FileNotFoundError("git")
        ):
            with self.assertRaises(ValueError) as caught:
                builder.git_worktree_dirty(Path("."))
        self.assertIn("cannot run git", str(caught.exception))

    def test_require_clean_rejects_dirty_tree(self) -> None:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            create_product(root)
            with mock.patch.object(builder, "git_worktree_dirty", return_value=True):
                code, _, err = run_tool("--root", str(root), "--dry-run", "--require-clean")
            self.assertEqual(code, 2)
            self.assertIn("working tree is dirty", err)

    def test_argument_validation(self) -> None:
        with self.assertRaises(argparse.ArgumentTypeError):
            builder.positive_int("0")
        with self.assertRaises(argparse.ArgumentTypeError):
            builder.positive_int("two")
        self.assertEqual(builder.positive_int("2"), 2)
        self.assertEqual(builder.non_negative_float("0"), 0.0)
        with self.assertRaises(argparse.ArgumentTypeError):
            builder.non_negative_float("-1")


if __name__ == "__main__":
    unittest.main()
