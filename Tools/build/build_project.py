#!/usr/bin/env python3
"""Run headless clean builds for any STM32 IDE project under Projects/.

The product is discovered from its IDE wrapper files, never from a hardcoded
board name:

- CubeIDE: ``Projects/<PRODUCT>/CubeIDE/.project`` supplies the Eclipse
  project name; ``.cproject`` supplies the single build configuration, artifact
  name, and extension. The build runs ``stm32cubeidec.exe`` with
  ``-cleanBuild``; a workspace under the temp directory is created and the
  project is imported once on first use.
- Keil: the single ``Projects/<PRODUCT>/Keil/*.uvprojx`` supplies the target,
  output name, and output directory. The build runs
  ``UV4.exe -r <project> -t <target> -j0 -o build.log`` from the Keil project
  directory.

Both toolchains run their post-build ``Build_<MCU>.bat`` staging step. After
every clean build the tool requires a 0-error/0-warning summary in the
toolchain log, a refreshed debug image, and a refreshed ``Output`` manifest.

Usage:
    python Tools/build/build_project.py
    python Tools/build/build_project.py --product NUCLEO_F446RE --toolchain cubeide
    python Tools/build/build_project.py --toolchain keil --runs 2
    python Tools/build/build_project.py --dry-run

Environment overrides:
    EF_CUBEIDE_EXE        full path to stm32cubeidec(.exe); fails if set but missing
    EF_CUBEIDE_HOME       CubeIDE installation directory (contains
                          STM32CubeIDE/stm32cubeidec(.exe) or platform equivalent)
    EF_CUBEIDE_WORKSPACE  Eclipse workspace directory for the headless build
    EF_UV4_EXE            full path to UV4(.exe); fails if set but missing
    EF_KEIL_HOME          Keil installation directory (contains UV4/UV4.exe)
    EF_KEIL_TARGET        Keil target name when the project has several

Tool discovery order per toolchain: explicit *_EXE override, *_HOME override,
the executable on PATH, then the newest auto-discovered standard installation
(natural version order). Standard locations include Windows ``C:\\ST``,
``Program Files``/``Program Files (x86)`` STMicroelectronics STM32Cube roots,
home ``ST``/``Keil_v*`` roots, Linux/macOS ``/opt/st``, ``/opt/ST``,
``~/ST``, and macOS application bundles. Machine-specific paths are never
required; use the overrides for non-standard installs.
"""

from __future__ import annotations

import argparse
import glob
import os
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET
from dataclasses import dataclass
from pathlib import Path
from urllib.parse import unquote
from typing import Callable, Mapping, Sequence

HERE = Path(__file__).resolve().parent
TOOLCHAINS = ("cubeide", "keil")
HEADLESS_APP = "org.eclipse.cdt.managedbuilder.core.headlessbuild"
KEIL_SUMMARY_RE = re.compile(r"-\s*(\d+)\s+Error\(s\),\s*(\d+)\s+Warning\(s\)\.")
CUBE_SUMMARY_RE = re.compile(
    r"Build Finished\.\s*(\d+)\s+errors?,\s*(\d+)\s+warnings?"
)
DIAG_ERROR_RE = re.compile(r"(?im):\s*error:")
DIAG_WARNING_RE = re.compile(r"(?im):\s*warning:")


@dataclass(frozen=True)
class CubeIdeProject:
    directory: Path
    project_file: Path
    cproject: Path
    name: str
    config: str
    artifact_name: str
    artifact_extension: str

    @property
    def log_file(self) -> Path:
        return self.directory / "build.log"

    @property
    def image_file(self) -> Path:
        return (
            self.directory / "Debug" / f"{self.artifact_name}.{self.artifact_extension}"
        )

    @property
    def output_dir(self) -> Path:
        return self.directory / "Output"


@dataclass(frozen=True)
class KeilProject:
    directory: Path
    uvprojx: Path
    target: str
    output_name: str
    output_directory: str

    @property
    def log_file(self) -> Path:
        return self.directory / "build.log"

    @property
    def image_file(self) -> Path:
        relative = (self.output_directory or "Debug").replace("\\", "/")
        return self.directory / relative / f"{self.output_name}.axf"

    @property
    def output_dir(self) -> Path:
        return self.directory / "Output"


def read_xml(path: Path) -> ET.Element:
    try:
        return ET.parse(path).getroot()
    except (OSError, ET.ParseError) as exc:
        raise ValueError(f"cannot parse XML file {path}: {exc}") from exc


def parse_cubeide(cubeide_dir: Path) -> CubeIdeProject:
    project_file = cubeide_dir / ".project"
    cproject = cubeide_dir / ".cproject"
    if not project_file.is_file() or not cproject.is_file():
        raise ValueError(f"missing CubeIDE .project/.cproject pair under {cubeide_dir}")
    name = (read_xml(project_file).findtext("name") or "").strip()
    if not name:
        raise ValueError(f"project name missing in {project_file}")
    configurations = [
        element
        for element in read_xml(cproject).iter("configuration")
        if element.get("artifactExtension")
    ]
    if len(configurations) != 1:
        raise ValueError(
            "expected one CubeIDE build configuration in "
            f"{cproject}, found {len(configurations)}"
        )
    configuration = configurations[0]
    config = (configuration.get("name") or "").strip()
    if not config:
        raise ValueError(f"build configuration name missing in {cproject}")
    artifact_name = (configuration.get("artifactName") or "${ProjName}").replace(
        "${ProjName}", name
    )
    return CubeIdeProject(
        directory=cubeide_dir.resolve(),
        project_file=project_file.resolve(),
        cproject=cproject.resolve(),
        name=name,
        config=config,
        artifact_name=artifact_name,
        artifact_extension=configuration.get("artifactExtension") or "elf",
    )


def parse_keil(keil_dir: Path, target_override: str | None) -> KeilProject:
    if not keil_dir.is_dir():
        raise ValueError(f"Keil project directory not found: {keil_dir}")
    projects = sorted(keil_dir.glob("*.uvprojx"))
    if len(projects) != 1:
        raise ValueError(
            f"expected one Keil .uvprojx under {keil_dir}, found {len(projects)}"
        )
    uvprojx = projects[0].resolve()
    targets = [
        element
        for element in read_xml(uvprojx).iter("Target")
        if (element.findtext(".//TargetName") or "").strip()
    ]
    names = [(element.findtext(".//TargetName") or "").strip() for element in targets]
    if target_override:
        if target_override not in names:
            raise ValueError(
                f"EF_KEIL_TARGET={target_override} is not a target in {uvprojx}; "
                f"found: {', '.join(names) or 'none'}"
            )
        target_name = target_override
    elif len(names) == 1:
        target_name = names[0]
    elif not names:
        raise ValueError(f"no Keil target found in {uvprojx}")
    else:
        raise ValueError(
            f"multiple Keil targets in {uvprojx}; set EF_KEIL_TARGET: "
            f"{', '.join(names)}"
        )
    target = targets[names.index(target_name)]
    return KeilProject(
        directory=keil_dir.resolve(),
        uvprojx=uvprojx,
        target=target_name,
        output_name=(target.findtext(".//OutputName") or target_name).strip(),
        output_directory=(target.findtext(".//OutputDirectory") or "Debug")
        .strip()
        .replace("\\", "/"),
    )


def has_cubeide_project(product_dir: Path) -> bool:
    cubeide = product_dir / "CubeIDE"
    return (cubeide / ".project").is_file() and (cubeide / ".cproject").is_file()


def has_keil_project(product_dir: Path) -> bool:
    keil = product_dir / "Keil"
    return keil.is_dir() and any(keil.glob("*.uvprojx"))


def project_available(product_dir: Path, toolchain: str) -> bool:
    if toolchain == "cubeide":
        return has_cubeide_project(product_dir)
    if toolchain == "keil":
        return has_keil_project(product_dir)
    raise ValueError(f"unknown toolchain: {toolchain}")


def discover_products(root: Path, toolchains: list[str]) -> list[str]:
    projects_dir = root / "Projects"
    if not projects_dir.is_dir():
        return []
    return [
        candidate.name
        for candidate in sorted(projects_dir.iterdir())
        if candidate.is_dir()
        and all(project_available(candidate, toolchain) for toolchain in toolchains)
    ]


def resolve_product(root: Path, product: str | None, toolchains: list[str]) -> str:
    if product:
        product_dir = root / "Projects" / product
        if not product_dir.is_dir():
            raise ValueError(f"product directory not found: Projects/{product}")
        for toolchain in toolchains:
            if not project_available(product_dir, toolchain):
                raise ValueError(
                    f"product {product} has no {toolchain} project under "
                    f"Projects/{product}/{toolchain_dir_name(toolchain)}"
                )
        return product
    products = discover_products(root, toolchains)
    if len(products) == 1:
        return products[0]
    if not products:
        raise ValueError(
            "no product with the requested IDE wrappers was found under Projects/"
        )
    raise ValueError(
        "multiple products match; pass --product <PRODUCT>: " + ", ".join(products)
    )


def toolchain_dir_name(toolchain: str) -> str:
    return {"cubeide": "CubeIDE", "keil": "Keil"}[toolchain]


def natural_key(value: str) -> list[tuple[int, object]]:
    return [
        (0, int(part)) if part.isdigit() else (1, part.lower())
        for part in re.split(r"(\d+)", value)
    ]


def newest_existing(candidates: list[Path]) -> Path | None:
    existing = [path for path in candidates if path.is_file()]
    if not existing:
        return None
    return max(
        existing, key=lambda path: (natural_key(str(path)), str(path))
    )


def collect_glob_files(patterns: Sequence[str | Path]) -> list[Path]:
    found: dict[str, Path] = {}
    for pattern in patterns:
        expanded = os.path.expandvars(os.path.expanduser(str(pattern)))
        for match in glob.glob(expanded):
            path = Path(match)
            if not path.is_file():
                continue
            found.setdefault(os.path.normcase(str(path.resolve())), path)
    return list(found.values())


def windows_program_files(env: Mapping[str, str]) -> list[Path]:
    roots: list[Path] = []
    for key in ("ProgramFiles", "ProgramFiles(x86)"):
        value = env.get(key)
        if value:
            candidate = Path(value)
            if candidate not in roots:
                roots.append(candidate)
    if not roots:
        roots = [Path("C:/Program Files"), Path("C:/Program Files (x86)")]
    return roots


def cubeide_layout_patterns(root: Path, platform_name: str) -> list[str]:
    patterns: list[str] = []
    if platform_name.startswith("win"):
        layouts = ("STM32CubeIDE_*/STM32CubeIDE", "STM32CubeIDE_*")
        names = ("stm32cubeidec.exe",)
    else:
        layouts = (
            "stm32cubeide_*",
            "stm32cubeide_*/Eclipse",
            "stm32cubeide_*/STM32CubeIDE",
            "STM32CubeIDE_*",
            "STM32CubeIDE_*/Eclipse",
            "STM32CubeIDE_*/STM32CubeIDE",
        )
        names = ("stm32cubeidec", "stm32cubeide")
    for layout in layouts:
        for name in names:
            patterns.append(str(root.joinpath(*layout.split("/"), name)))
    return patterns


def cubeide_candidate_patterns(
    env: Mapping[str, str] | None = None,
    platform_name: str | None = None,
    home: Path | None = None,
) -> list[str]:
    env = os.environ if env is None else env
    platform_name = sys.platform if platform_name is None else platform_name
    home = Path.home() if home is None else home
    patterns: list[str] = []
    if platform_name.startswith("win"):
        roots = [Path("C:/ST")]
        roots += [
            base / "STMicroelectronics" / "STM32Cube"
            for base in windows_program_files(env)
        ]
        for root in [*roots, home / "ST", home]:
            patterns.extend(cubeide_layout_patterns(root, "win32"))
    elif platform_name == "darwin":
        for app_root in (Path("/Applications"), home / "Applications"):
            for name in ("stm32cubeidec", "stm32cubeide"):
                patterns.append(
                    str(
                        app_root
                        / "STM32CubeIDE.app"
                        / "Contents"
                        / "MacOS"
                        / name
                    )
                )
        for root in (Path("/opt/st"), Path("/opt/ST"), home / "ST", home):
            patterns.extend(cubeide_layout_patterns(root, "darwin"))
    else:
        for root in (Path("/opt/st"), Path("/opt/ST"), home / "ST", home):
            patterns.extend(cubeide_layout_patterns(root, platform_name))
    return list(dict.fromkeys(patterns))


def resolve_cubeide_home(home_dir: Path) -> Path | None:
    candidates = (
        home_dir / "STM32CubeIDE" / "stm32cubeidec.exe",
        home_dir / "STM32CubeIDE" / "stm32cubeidec",
        home_dir / "stm32cubeidec.exe",
        home_dir / "stm32cubeidec",
        home_dir / "stm32cubeide",
        home_dir / "Eclipse" / "stm32cubeidec",
        home_dir / "STM32CubeIDE.app" / "Contents" / "MacOS" / "stm32cubeidec",
        home_dir / "STM32CubeIDE.app" / "Contents" / "MacOS" / "stm32cubeide",
    )
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    return None


def find_cubeide_exe(
    env: Mapping[str, str] | None = None,
    *,
    platform_name: str | None = None,
    home: Path | None = None,
    which: Callable[[str], str | None] | None = None,
    roots: Sequence[Path] | None = None,
) -> Path:
    env = os.environ if env is None else env
    platform_name = sys.platform if platform_name is None else platform_name
    home = Path.home() if home is None else home
    which_fn = shutil.which if which is None else which
    override = env.get("EF_CUBEIDE_EXE")
    if override:
        path = Path(override)
        if not path.is_file():
            raise ValueError(f"EF_CUBEIDE_EXE is not a file: {override}")
        return path
    home_override = env.get("EF_CUBEIDE_HOME")
    if home_override:
        home_path = Path(home_override)
        if not home_path.is_dir():
            raise ValueError(f"EF_CUBEIDE_HOME is not a directory: {home_override}")
        found = resolve_cubeide_home(home_path)
        if found is None:
            raise ValueError(
                "EF_CUBEIDE_HOME does not contain a CubeIDE executable "
                "(expected <home>/STM32CubeIDE/stm32cubeidec[.exe]): "
                f"{home_override}"
            )
        return found
    for name in ("stm32cubeidec", "stm32cubeidec.exe"):
        on_path = which_fn(name)
        if on_path:
            return Path(on_path)
    if roots is not None:
        patterns: list[str] = []
        for root in roots:
            patterns.extend(cubeide_layout_patterns(Path(root), platform_name))
            if platform_name == "darwin":
                for name in ("stm32cubeidec", "stm32cubeide"):
                    patterns.append(
                        str(
                            Path(root)
                            / "STM32CubeIDE.app"
                            / "Contents"
                            / "MacOS"
                            / name
                        )
                    )
    else:
        patterns = cubeide_candidate_patterns(env, platform_name, home)
    found = newest_existing(collect_glob_files(patterns))
    if found is None:
        raise ValueError(
            "stm32cubeidec executable not found; install STM32CubeIDE, add it "
            "to PATH, or set EF_CUBEIDE_EXE (full executable path) or "
            "EF_CUBEIDE_HOME (installation directory)"
        )
    return found


def keil_layout_patterns(root: Path) -> list[str]:
    patterns: list[str] = []
    for name in ("UV4.exe", "UV4"):
        patterns.append(str(root / "Keil_v*" / "UV4" / name))
        patterns.append(str(root / "Keil" / "UV4" / name))
        patterns.append(str(root / "UV4" / name))
    return patterns


def keil_candidate_patterns(
    env: Mapping[str, str] | None = None,
    platform_name: str | None = None,
    home: Path | None = None,
) -> list[str]:
    env = os.environ if env is None else env
    platform_name = sys.platform if platform_name is None else platform_name
    home = Path.home() if home is None else home
    roots = [home]
    if platform_name.startswith("win"):
        roots = [Path("C:/"), *windows_program_files(env), home]
    patterns: list[str] = []
    for root in roots:
        patterns.extend(keil_layout_patterns(root))
    return list(dict.fromkeys(patterns))


def resolve_keil_home(home_dir: Path) -> Path | None:
    candidates = (
        home_dir / "UV4" / "UV4.exe",
        home_dir / "UV4" / "UV4",
        home_dir / "UV4.exe",
        home_dir / "UV4",
    )
    for candidate in candidates:
        if candidate.is_file():
            return candidate
    return None


def find_uv4_exe(
    env: Mapping[str, str] | None = None,
    *,
    platform_name: str | None = None,
    home: Path | None = None,
    which: Callable[[str], str | None] | None = None,
    roots: Sequence[Path] | None = None,
) -> Path:
    env = os.environ if env is None else env
    platform_name = sys.platform if platform_name is None else platform_name
    home = Path.home() if home is None else home
    which_fn = shutil.which if which is None else which
    override = env.get("EF_UV4_EXE")
    if override:
        path = Path(override)
        if not path.is_file():
            raise ValueError(f"EF_UV4_EXE is not a file: {override}")
        return path
    home_override = env.get("EF_KEIL_HOME")
    if home_override:
        home_path = Path(home_override)
        if not home_path.is_dir():
            raise ValueError(f"EF_KEIL_HOME is not a directory: {home_override}")
        found = resolve_keil_home(home_path)
        if found is None:
            raise ValueError(
                f"EF_KEIL_HOME does not contain UV4/UV4.exe: {home_override}"
            )
        return found
    for name in ("UV4", "UV4.exe"):
        on_path = which_fn(name)
        if on_path:
            return Path(on_path)
    if roots is not None:
        patterns = []
        for root in roots:
            patterns.extend(keil_layout_patterns(Path(root)))
    else:
        patterns = keil_candidate_patterns(env, platform_name, home)
    found = newest_existing(collect_glob_files(patterns))
    if found is None:
        raise ValueError(
            "UV4.exe not found; install Keil MDK, add it to PATH, or set "
            "EF_UV4_EXE (full executable path) or EF_KEIL_HOME (installation "
            "directory)"
        )
    return found


def resolve_workspace(project: CubeIdeProject) -> Path:
    override = os.environ.get("EF_CUBEIDE_WORKSPACE")
    if override:
        return Path(override).resolve()
    return Path(tempfile.gettempdir()).resolve() / f"ef_cubeide_ws_{project.name}"


def normalize_workspace_path(path: str) -> str:
    value = unquote(path).strip().strip('"').replace("\\", "/")
    if value.startswith("file:"):
        value = value[5:]
    while value.startswith("//"):
        value = value[1:]
    if re.match(r"^/[A-Za-z]:/", value):
        value = value[1:]
    return value.rstrip("/").casefold()


def workspace_project_location(location: Path) -> str | None:
    text = location.read_bytes().decode("utf-8", errors="ignore")
    match = re.search(r"URI//file:([^\x00\r\n]+)", text)
    if match is None:
        match = re.search(r"file:([^\x00\r\n]+)", text)
    return match.group(1) if match is not None else None


def workspace_needs_import(
    workspace: Path, project_name: str, project_dir: Path | None = None
) -> bool:
    marker = (
        workspace
        / ".metadata"
        / ".plugins"
        / "org.eclipse.core.resources"
        / ".projects"
        / project_name
    )
    if not marker.exists():
        return True
    if project_dir is not None:
        location = marker / ".location"
        if not location.is_file():
            raise ValueError(
                f"workspace {workspace} project {project_name} has no readable "
                ".location; use a fresh workspace or set EF_CUBEIDE_WORKSPACE"
            )
        recorded = workspace_project_location(location)
        if recorded is None:
            raise ValueError(
                f"workspace {workspace} project {project_name} has an incomplete "
                ".location; use a fresh workspace or set EF_CUBEIDE_WORKSPACE"
            )
        expected = normalize_workspace_path(str(project_dir.resolve()))
        if normalize_workspace_path(recorded) != expected:
            raise ValueError(
                f"workspace {workspace} contains project {project_name} from "
                "a different path; use a fresh workspace or set EF_CUBEIDE_WORKSPACE"
            )
    return False


def git_worktree_dirty(root: Path) -> bool:
    try:
        completed = subprocess.run(
            ["git", "-C", str(root), "status", "--porcelain"],
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            errors="replace",
        )
    except OSError as exc:
        raise ValueError(f"cannot run git under {root}: {exc}") from exc
    if completed.returncode != 0:
        detail = completed.stderr.strip() or f"exit code {completed.returncode}"
        raise ValueError(f"cannot check git working tree under {root}: {detail}")
    return bool(completed.stdout.strip())


def cubeide_command(
    exe: Path, workspace: Path, project: CubeIdeProject, import_project: bool
) -> list[str]:
    command = [
        str(exe),
        "-nosplash",
        "-application",
        HEADLESS_APP,
        "-data",
        str(workspace),
    ]
    if import_project:
        command += ["-import", str(project.directory)]
    command += ["-cleanBuild", f"{project.name}/{project.config}"]
    return command


def keil_command(exe: Path, project: KeilProject) -> list[str]:
    return [
        str(exe),
        "-r",
        project.uvprojx.name,
        "-t",
        project.target,
        "-j0",
        "-o",
        project.log_file.name,
    ]


def keil_summary(log_text: str) -> tuple[int, int] | None:
    matches = KEIL_SUMMARY_RE.findall(log_text)
    if not matches:
        return None
    errors, warnings = matches[-1]
    return int(errors), int(warnings)


def cubeide_summary(log_text: str) -> tuple[int, int] | None:
    matches = CUBE_SUMMARY_RE.findall(log_text)
    if matches:
        errors, warnings = matches[-1]
        return int(errors), int(warnings)
    diagnostics = count_diagnostics(log_text)
    if diagnostics == (0, 0):
        return None
    return diagnostics


def count_diagnostics(log_text: str) -> tuple[int, int]:
    return (
        len(DIAG_ERROR_RE.findall(log_text)),
        len(DIAG_WARNING_RE.findall(log_text)),
    )


def file_state(path: Path) -> tuple[int, int] | None:
    try:
        stat = path.stat()
    except OSError:
        return None
    return (stat.st_mtime_ns, stat.st_size)


def is_fresh(path: Path, previous_state: tuple[int, int] | None) -> bool:
    current_state = file_state(path)
    return current_state is not None and current_state != previous_state


def format_command(command: list[str]) -> str:
    return " ".join(
        f'"{argument}"' if " " in argument else argument for argument in command
    )


def to_text(value: object) -> str:
    if value is None:
        return ""
    if isinstance(value, bytes):
        return value.decode("utf-8", errors="replace")
    return str(value)


def execute_build(
    toolchain: str,
    command: list[str],
    working_dir: Path,
    log_file: Path,
    output_dir: Path,
    image_file: Path,
    timeout: float,
    summary_parser: Callable[[str], tuple[int, int] | None],
    allowed_returncodes: tuple[int, ...],
    log_from_tool: bool,
    require_checksum_match: bool = False,
) -> bool:
    manifest = output_dir / "checksums.xor16"
    compare_file = output_dir / "checksum-compare.txt"
    log_state = file_state(log_file)
    image_state = file_state(image_file)
    manifest_state = file_state(manifest)
    compare_state = file_state(compare_file)
    print(f"[{toolchain}] working directory: {working_dir}")
    captured = ""
    returncode: int | None = None
    timed_out = False
    try:
        completed = subprocess.run(
            command,
            cwd=str(working_dir),
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            errors="replace",
            timeout=timeout if timeout > 0 else None,
        )
        captured = completed.stdout or ""
        returncode = completed.returncode
    except subprocess.TimeoutExpired as exc:
        timed_out = True
        captured = to_text(exc.stdout)
    except OSError as exc:
        print(f"[{toolchain}] FAIL: cannot start {command[0]}: {exc}")
        return False

    if not log_from_tool:
        log_file.write_text(captured, encoding="utf-8", errors="replace")
    log_text = captured
    if log_from_tool and log_file.is_file():
        log_text = log_file.read_text(encoding="utf-8", errors="replace")
    if log_text.strip():
        print(log_text.rstrip())
    if timed_out:
        print(
            f"[{toolchain}] FAIL: build timed out after {timeout:g} seconds; "
            f"stop the toolchain process if it is still running and inspect {log_file}"
        )
        return False
    if returncode not in allowed_returncodes:
        print(f"[{toolchain}] FAIL: exit code {returncode}; see {log_file}")
        return False
    if log_from_tool and not is_fresh(log_file, log_state):
        print(f"[{toolchain}] FAIL: build log was not refreshed: {log_file}")
        return False
    summary = summary_parser(log_text)
    if summary is None:
        print(f"[{toolchain}] FAIL: no build summary found in {log_file}")
        return False
    errors, warnings = summary
    if errors or warnings:
        print(
            f"[{toolchain}] FAIL: {errors} error(s), {warnings} warning(s); "
            f"see {log_file}"
        )
        return False
    if returncode != 0:
        print(
            f"[{toolchain}] note: exit code {returncode} with 0 errors and 0 warnings"
        )
    if not is_fresh(image_file, image_state):
        print(f"[{toolchain}] FAIL: debug image was not rebuilt: {image_file}")
        return False
    if not is_fresh(manifest, manifest_state):
        print(f"[{toolchain}] FAIL: post-build staging did not refresh {manifest}")
        return False
    if require_checksum_match:
        if not is_fresh(compare_file, compare_state):
            print(f"[{toolchain}] FAIL: checksum comparison was not refreshed: {compare_file}")
            return False
        compare_text = compare_file.read_text(encoding="utf-8", errors="replace")
        if "CHECKSUM MATCH (content)" not in compare_text:
            first_line = compare_text.splitlines()[0] if compare_text.strip() else "empty"
            print(
                f"[{toolchain}] FAIL: checksum comparison did not match "
                f"({first_line}): {compare_file}"
            )
            return False
    print(
        f"[{toolchain}] PASS: 0 errors, 0 warnings; image: {image_file}; "
        f"manifest: {manifest}"
    )
    return True


def build_cubeide(
    project: CubeIdeProject, runs: int, timeout: float, dry_run: bool
) -> bool:
    exe = find_cubeide_exe()
    workspace = resolve_workspace(project)
    print(f"CubeIDE project: {project.name} ({project.project_file})")
    print(f"CubeIDE configuration: {project.config}")
    print(f"CubeIDE workspace: {workspace}")
    for run in range(1, runs + 1):
        needs_import = workspace_needs_import(workspace, project.name, project.directory)
        if dry_run:
            needs_import = needs_import and run == 1
        command = cubeide_command(exe, workspace, project, needs_import)
        print(f"[cubeide] run {run}/{runs}: {format_command(command)}")
        if dry_run:
            if needs_import:
                print(
                    f"[cubeide] dry run: {project.directory} would be imported "
                    f"into {workspace}"
                )
            continue
        workspace.mkdir(parents=True, exist_ok=True)
        ok = execute_build(
            "cubeide",
            command,
            project.directory,
            project.log_file,
            project.output_dir,
            project.image_file,
            timeout,
            cubeide_summary,
            (0,),
            False,
            require_checksum_match=run > 1,
        )
        if not ok:
            return False
    return True


def build_keil(
    project: KeilProject, runs: int, timeout: float, dry_run: bool
) -> bool:
    exe = find_uv4_exe()
    command = keil_command(exe, project)
    print(f"Keil project: {project.uvprojx}")
    print(f"Keil target: {project.target}")
    for run in range(1, runs + 1):
        print(f"[keil] run {run}/{runs}: {format_command(command)}")
        if dry_run:
            continue
        ok = execute_build(
            "keil",
            command,
            project.directory,
            project.log_file,
            project.output_dir,
            project.image_file,
            timeout,
            keil_summary,
            (0, 1),
            True,
            require_checksum_match=run > 1,
        )
        if not ok:
            return False
    return True


def print_checksum_trailers(output_dirs: list[Path]) -> None:
    script = HERE / "checksum_trailer.py"
    completed = subprocess.run(
        [sys.executable, str(script), *[str(path) for path in output_dirs]],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        errors="replace",
    )
    if completed.returncode == 0 and completed.stdout.strip():
        print("Checksum trailers:")
        print(completed.stdout.rstrip())
    else:
        detail = completed.stderr.strip() or f"exit code {completed.returncode}"
        print(f"Note: checksum trailers unavailable: {detail}")


def positive_int(value: str) -> int:
    try:
        number = int(value)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(
            f"expected a positive integer: {value}"
        ) from exc
    if number < 1:
        raise argparse.ArgumentTypeError(f"expected a positive integer: {value}")
    return number


def non_negative_float(value: str) -> float:
    try:
        number = float(value)
    except ValueError as exc:
        raise argparse.ArgumentTypeError(
            f"expected a number of seconds: {value}"
        ) from exc
    if number < 0:
        raise argparse.ArgumentTypeError(f"expected a non-negative number: {value}")
    return number


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "--product",
        default=None,
        help="product under Projects/ (auto-selected when only one product matches)",
    )
    parser.add_argument(
        "--toolchain",
        choices=("cubeide", "keil", "all"),
        default="all",
        help="toolchain to build (default: all)",
    )
    parser.add_argument(
        "--runs",
        type=positive_int,
        default=1,
        help=(
            "consecutive clean builds per toolchain (default: 1; use 2 for "
            "the checksum reproducibility gate)"
        ),
    )
    parser.add_argument(
        "--timeout",
        type=non_negative_float,
        default=900.0,
        help="per-build timeout in seconds, 0 disables (default: 900)",
    )
    parser.add_argument(
        "--dry-run",
        action="store_true",
        help="print resolved commands without running a build",
    )
    parser.add_argument(
        "--require-clean",
        action="store_true",
        help="fail when the git working tree has uncommitted changes",
    )
    parser.add_argument("--root", default=None, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)

    root = Path(args.root).resolve() if args.root else HERE.parents[1]
    toolchains = list(TOOLCHAINS) if args.toolchain == "all" else [args.toolchain]
    try:
        if args.require_clean and git_worktree_dirty(root):
            raise ValueError("git working tree is dirty; commit changes or omit --require-clean")
        product = resolve_product(root, args.product, toolchains)
        print(f"Product: {product}")
        product_dir = root / "Projects" / product
        output_dirs: list[Path] = []
        if "cubeide" in toolchains:
            cubeide = parse_cubeide(product_dir / "CubeIDE")
            if not build_cubeide(cubeide, args.runs, args.timeout, args.dry_run):
                return 1
            output_dirs.append(cubeide.output_dir)
        if "keil" in toolchains:
            keil = parse_keil(product_dir / "Keil", os.environ.get("EF_KEIL_TARGET"))
            if not build_keil(keil, args.runs, args.timeout, args.dry_run):
                return 1
            output_dirs.append(keil.output_dir)
        if not args.dry_run:
            print_checksum_trailers(output_dirs)
        return 0
    except ValueError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
