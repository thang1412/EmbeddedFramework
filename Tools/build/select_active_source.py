#!/usr/bin/env python3
"""Select the single application target compiled by CubeIDE and Keil.

Application targets are:

- the product composition root ``Projects/<PRODUCT>/Src/main.c``;
- single-file examples under ``Projects/<PRODUCT>/Examples/``;
- integration tests under ``Tests/Integration/<BOARD>/``: any flat ``.c``
  file that defines ``main()``.

Any other ``.c`` file in the board integration directory (one without
``main()``) is a helper: it is compiled with whichever test is active and
excluded while ``Src/main.c`` or an example is active.

The tool is scoped to one product and reads only that product's application
entries (``Src``, ``Examples`` and the integration-test entry). It updates the
CubeIDE ``.cproject`` source-entry exclusions and the Keil ``.uvprojx`` files
together, so building one test and returning to ``main.c`` are one command
each:

    python Tools/build/select_active_source.py --product NUCLEO_F446RE --show
    python Tools/build/select_active_source.py --product NUCLEO_F446RE --list
    python Tools/build/select_active_source.py --product NUCLEO_F446RE test_gpio
    python Tools/build/select_active_source.py --product NUCLEO_F446RE --main

With no action argument, the tool shows the active target, asks whether to
change it, lists every selectable target that defines ``main()``, and prompts
for a selection by number, name, or path. ``--product`` is optional while only
one product has maintained IDE projects and becomes required when more products
exist. The tool never edits source code and never runs a build.
"""

from __future__ import annotations

import argparse
import fnmatch
import os
import re
import sys
import xml.etree.ElementTree as ET
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable

MAIN_RE = re.compile(r"(?m)^[ \t]*(?:int|void)[ \t]+main[ \t]*\(")
LINK_RE = re.compile(
    r"<link>\s*<name>(.*?)</name>.*?<locationURI>(.*?)</locationURI>.*?</link>",
    re.S,
)
ENTRY_RE = re.compile(r"<entry\b[^>]*/>")
ATTR_RE = re.compile(r'(\w+)="([^"]*)"')
FILE_RE = re.compile(r"<File>.*?</File>", re.S)
FILE_PATH_RE = re.compile(r"<FilePath>(.*?)</FilePath>", re.S)
INCLUDE_RE = re.compile(r"<IncludeInBuild>([^<]*)</IncludeInBuild>")
INTEGRATION_GROUP_NAME = "IntegrationTest"


@dataclass
class SourceEntry:
    line_index: int
    name: str
    directory: Path
    attributes: dict[str, str]


@dataclass
class TestLayout:
    entry: SourceEntry
    directory: Path
    tests: list[Path]
    helpers: list[Path]


@dataclass
class Target:
    kind: str  # "source" or "test"
    path: Path

    def key(self) -> tuple[str, str]:
        return (self.kind, os.path.normcase(str(self.path.resolve())))


@dataclass
class Project:
    root: Path
    product: str
    product_dir: Path
    cubeide_dir: Path
    cproject: Path
    project_file: Path
    keil_dir: Path
    uvprojx: Path


def discover_products(root: Path) -> list[str]:
    projects_dir = root / "Projects"
    if not projects_dir.is_dir():
        return []
    found: list[str] = []
    for candidate in sorted(projects_dir.iterdir()):
        if not candidate.is_dir():
            continue
        has_cube = (candidate / "CubeIDE" / ".cproject").is_file()
        keil_dir = candidate / "Keil"
        has_keil = keil_dir.is_dir() and any(keil_dir.glob("*.uvprojx"))
        if has_cube and has_keil:
            found.append(candidate.name)
    return found


def resolve_product(root: Path, product: str | None, target: str | None) -> str:
    if product:
        return product
    if target:
        normalized = target.replace("\\", "/")
        parts = normalized.split("/")
        if len(parts) >= 2 and parts[0] == "Projects":
            return parts[1]
    products = discover_products(root)
    if len(products) == 1:
        return products[0]
    if not products:
        raise ValueError("no product with both CubeIDE and Keil projects was found")
    raise ValueError("multiple products have IDE projects; pass --product <PRODUCT>")


def find_project(root: Path, product: str) -> Project:
    product_dir = root / "Projects" / product
    if not product_dir.is_dir():
        raise ValueError(f"product directory not found: {product_dir}")

    cubeide_dir = product_dir / "CubeIDE"
    cproject = cubeide_dir / ".cproject"
    project_file = cubeide_dir / ".project"
    if not cproject.is_file() or not project_file.is_file():
        raise ValueError(f"missing CubeIDE .project/.cproject pair under {cubeide_dir}")

    keil_dir = product_dir / "Keil"
    keil_files = sorted(keil_dir.glob("*.uvprojx")) if keil_dir.is_dir() else []
    if len(keil_files) != 1:
        raise ValueError(f"expected one Keil .uvprojx under {keil_dir}, found {len(keil_files)}")
    uvprojx = keil_files[0].resolve()

    return Project(
        root=root,
        product=product,
        product_dir=product_dir.resolve(),
        cubeide_dir=cubeide_dir.resolve(),
        cproject=cproject.resolve(),
        project_file=project_file.resolve(),
        keil_dir=keil_dir.resolve(),
        uvprojx=uvprojx,
    )


def has_main_definition(path: Path) -> bool:
    try:
        text = path.read_text(encoding="utf-8", errors="ignore")
    except OSError:
        return False
    return MAIN_RE.search(text) is not None


def resolve_location_uri(project_dir: Path, uri: str) -> Path:
    match = re.match(r"PARENT-(\d+)-PROJECT_LOC(?:/(.*))?$", uri)
    if match:
        base = project_dir
        for _ in range(int(match.group(1))):
            base = base.parent
        return base / (match.group(2) or "")
    if uri.startswith("PROJECT_LOC/"):
        return project_dir / uri.split("/", 1)[1]
    return project_dir / uri


def linked_directories(project_dir: Path, project_text: str) -> dict[str, Path]:
    links: dict[str, Path] = {}
    for match in LINK_RE.finditer(project_text):
        name = match.group(1).strip()
        uri = match.group(2).strip()
        links[name] = resolve_location_uri(project_dir, uri).resolve()
    return links


def resolve_entry_directory(
    project_dir: Path, links: dict[str, Path], entry_name: str
) -> Path:
    parts = entry_name.split("/")
    for count in range(len(parts), 0, -1):
        prefix = "/".join(parts[:count])
        if prefix in links:
            return links[prefix].joinpath(*parts[count:])
    return (project_dir / entry_name).resolve()


def is_source_entry(entry_name: str) -> bool:
    return entry_name in ("Src", "Examples")


def is_integration_entry(entry_name: str) -> bool:
    parts = entry_name.split("/")
    return "Tests" in parts and "Integration" in parts


def parse_application_entries(project: Project, cproject_text: str) -> list[SourceEntry]:
    project_text = project.project_file.read_text(encoding="utf-8")
    links = linked_directories(project.cubeide_dir, project_text)
    lines = cproject_text.splitlines(keepends=True)
    in_entries = False
    entries: list[SourceEntry] = []
    for index, line in enumerate(lines):
        if "<sourceEntries>" in line:
            in_entries = True
            continue
        if "</sourceEntries>" in line:
            in_entries = False
            continue
        if not in_entries or "<entry " not in line:
            continue
        match = ENTRY_RE.search(line)
        if match is None:
            continue
        attrs = dict(ATTR_RE.findall(match.group(0)))
        name = attrs.get("name")
        if not name or not (is_source_entry(name) or is_integration_entry(name)):
            continue
        directory = resolve_entry_directory(project.cubeide_dir, links, name)
        entries.append(SourceEntry(index, name, directory, attrs))
    return entries


def scan_entry_candidates(entry: SourceEntry) -> list[tuple[str, Path]]:
    candidates: list[tuple[str, Path]] = []
    if entry.directory.is_dir():
        for source in sorted(entry.directory.rglob("*.c")):
            if has_main_definition(source):
                candidates.append((source.relative_to(entry.directory).as_posix(), source.resolve()))
    return candidates


def application_sources(entries: Iterable[SourceEntry]) -> list[tuple[SourceEntry, list[tuple[str, Path]]]]:
    result: list[tuple[SourceEntry, list[tuple[str, Path]]]] = []
    for entry in entries:
        if is_source_entry(entry.name):
            result.append((entry, scan_entry_candidates(entry)))
    return result


def discover_tests(layout_entry: SourceEntry) -> tuple[list[Path], list[Path]]:
    tests: list[Path] = []
    helpers: list[Path] = []
    if layout_entry.directory.is_dir():
        for source in sorted(layout_entry.directory.glob("*.c")):
            resolved = source.resolve()
            if has_main_definition(resolved):
                tests.append(resolved)
            else:
                helpers.append(resolved)
    return tests, helpers


def find_test_layout(entries: list[SourceEntry]) -> TestLayout | None:
    integration_entries = [entry for entry in entries if is_integration_entry(entry.name)]
    if not integration_entries:
        return None
    if len(integration_entries) != 1:
        raise ValueError(
            "expected one integration-test source entry; "
            f"found {len(integration_entries)}"
        )
    entry = integration_entries[0]
    tests, helpers = discover_tests(entry)
    return TestLayout(entry, entry.directory, tests, helpers)


def patterns_exclude(relative: str, excluding_value: str) -> bool:
    if not excluding_value:
        return False
    patterns = [pattern for pattern in excluding_value.split("|") if pattern]
    return any(
        fnmatch.fnmatch(relative, pattern) or fnmatch.fnmatch(relative + "/x", pattern)
        for pattern in patterns
    )


def all_application_targets(
    entries: list[SourceEntry], layout: TestLayout | None
) -> list[Target]:
    targets: list[Target] = []
    for _, candidates in application_sources(entries):
        for _, resolved in candidates:
            targets.append(Target(kind="source", path=resolved))
    if layout is not None:
        targets.extend(Target(kind="test", path=test) for test in layout.tests)
    return targets


def cube_active(entries: list[SourceEntry], layout: TestLayout | None) -> Target:
    active_sources: list[Path] = []
    for entry, candidates in application_sources(entries):
        excluding = entry.attributes.get("excluding", "")
        for relative, resolved in candidates:
            if not patterns_exclude(relative, excluding):
                active_sources.append(resolved)

    active_tests: list[Path] = []
    included_helpers: list[Path] = []
    if layout is not None:
        excluding = layout.entry.attributes.get("excluding", "")
        active_tests = [
            test for test in layout.tests if not patterns_exclude(test.name, excluding)
        ]
        included_helpers = [
            helper for helper in layout.helpers if not patterns_exclude(helper.name, excluding)
        ]

    if active_tests and active_sources:
        raise ValueError("CubeIDE includes both an application source and a test")
    if len(active_tests) > 1:
        names = ", ".join(test.name for test in active_tests)
        raise ValueError(f"CubeIDE includes multiple tests: {names}")
    if active_tests:
        if layout is not None and len(included_helpers) != len(layout.helpers):
            raise ValueError("CubeIDE excludes a test helper while a test is active")
        return Target(kind="test", path=active_tests[0])
    if layout is not None and included_helpers:
        raise ValueError("CubeIDE includes test helpers without an active test")
    if len(active_sources) != 1:
        raise ValueError(
            f"CubeIDE must include exactly one application source; found {len(active_sources)}"
        )
    return Target(kind="source", path=active_sources[0])


def keil_resolve_path(project: Project, file_path_text: str) -> Path:
    return (project.keil_dir / file_path_text.replace("\\", "/")).resolve()


def keil_file_blocks(uvprojx_text: str):
    for match in FILE_RE.finditer(uvprojx_text):
        block = match.group(0)
        path_match = FILE_PATH_RE.search(block)
        if path_match is None:
            continue
        yield match, block, path_match.group(1).strip()


def xml_escape(value: str) -> str:
    return (
        value.replace("&", "&amp;")
        .replace('"', "&quot;")
        .replace("<", "&lt;")
        .replace(">", "&gt;")
    )


def remove_keil_integration_group(text: str) -> str:
    pattern = re.compile(
        r"(?m)^[ \t]*<Group>[ \t]*\r?\n[ \t]*<GroupName>"
        + re.escape(INTEGRATION_GROUP_NAME)
        + r"</GroupName>.*?^[ \t]*</Group>[ \t]*\r?\n",
        re.S | re.M,
    )
    return pattern.sub("", text)


def keil_integration_group_files(project: Project, text: str) -> list[Path]:
    pattern = re.compile(
        r"<Group>\s*<GroupName>"
        + re.escape(INTEGRATION_GROUP_NAME)
        + r"</GroupName>.*?</Group>",
        re.S,
    )
    match = pattern.search(text)
    if match is None:
        return []
    files: list[Path] = []
    for _, block, file_text in keil_file_blocks(match.group(0)):
        files.append(keil_resolve_path(project, file_text))
    return files


def keil_source_active(
    project: Project, uvprojx_text: str, source_candidates: set[Path]
) -> list[Path]:
    active: list[Path] = []
    for _, block, file_text in keil_file_blocks(uvprojx_text):
        resolved = keil_resolve_path(project, file_text)
        if resolved not in source_candidates:
            continue
        include_match = INCLUDE_RE.search(block)
        if include_match is None or include_match.group(1).strip() == "1":
            active.append(resolved)
    return active


def keil_active(
    project: Project,
    uvprojx_text: str,
    entries: list[SourceEntry],
    layout: TestLayout | None,
) -> Target:
    source_candidates: set[Path] = set()
    for _, candidates in application_sources(entries):
        source_candidates.update(resolved for _, resolved in candidates)

    group_files = keil_integration_group_files(project, uvprojx_text)
    if group_files:
        if layout is None:
            raise ValueError("Keil IntegrationTest group exists without a test layout")
        test_set = set(layout.tests)
        helper_set = set(layout.helpers)
        unknown = [path for path in group_files if path not in test_set and path not in helper_set]
        if unknown:
            raise ValueError(
                "Keil IntegrationTest group contains files that are not tests or helpers: "
                + ", ".join(path.name for path in unknown)
            )
        selected: list[Path] = []
        for path in group_files:
            if path in test_set and path not in selected:
                selected.append(path)
        if len(selected) != 1:
            raise ValueError("Keil IntegrationTest group must contain exactly one test")
        selected_test = selected[0]
        expected = {selected_test} | helper_set
        actual = set(group_files)
        missing = sorted(expected - actual)
        extra = sorted(actual - expected)
        if missing or extra:
            raise ValueError("Keil IntegrationTest group does not match the active test and helpers")
        return Target(kind="test", path=selected_test)

    active_sources = keil_source_active(project, uvprojx_text, source_candidates)
    if len(active_sources) != 1:
        raise ValueError(
            f"Keil must include exactly one application source; found {len(active_sources)}"
        )
    return Target(kind="source", path=active_sources[0])


def resolve_target(
    project: Project,
    target: str,
    entries: list[SourceEntry],
    layout: TestLayout | None,
) -> Target:
    target_stripped = target.strip().rstrip("/\\")
    if target_stripped.lower() in ("main", "restore"):
        main_path = (project.product_dir / "Src" / "main.c").resolve()
        if not main_path.is_file():
            raise ValueError(f"missing product main source: {main_path}")
        return Target(kind="source", path=main_path)

    if not target_stripped:
        raise ValueError("empty application target")

    all_targets = all_application_targets(entries, layout)
    normalized = target_stripped.replace("\\", "/")
    target_path = Path(normalized)

    path_matches: list[Target] = []
    for base in (project.root, project.product_dir, project.cubeide_dir, project.keil_dir):
        candidate_path = (base / target_path).resolve()
        for candidate in all_targets:
            if candidate.path == candidate_path:
                path_matches.append(candidate)
    unique_path_matches = {match.key(): match for match in path_matches}
    if len(unique_path_matches) == 1:
        return next(iter(unique_path_matches.values()))
    if len(unique_path_matches) > 1:
        labels = ", ".join(
            format_target(project, match) for match in unique_path_matches.values()
        )
        raise ValueError(f"{target!r} is ambiguous; matches: {labels}")

    name = target_path.name
    matches = [
        candidate
        for candidate in all_targets
        if candidate.path.name == name or candidate.path.stem == name
    ]
    unique = {match.key(): match for match in matches}
    if len(unique) == 1:
        return next(iter(unique.values()))
    if not unique:
        raise ValueError(f"no application target matches {target!r}")
    labels = ", ".join(format_target(project, match) for match in unique.values())
    raise ValueError(f"{target!r} is ambiguous; matches: {labels}")


def format_target(project: Project, target: Target) -> str:
    return display_path(project.root, target.path)


def display_path(root: Path, path: Path) -> str:
    try:
        return path.relative_to(root).as_posix()
    except ValueError:
        return path.as_posix()


def read_text(path: Path) -> str:
    return path.read_bytes().decode("utf-8")


def write_text(path: Path, text: str) -> None:
    path.write_bytes(text.encode("utf-8"))


def set_excluding_attribute(line: str, value: str | None) -> str:
    content = line.rstrip("\r\n")
    eol = line[len(content):]
    if value:
        escaped = xml_escape(value)
        if 'excluding="' in content:
            content = re.sub(r'excluding="[^"]*"', f'excluding="{escaped}"', content, count=1)
        else:
            content = content.replace("flags=", f'excluding="{escaped}" flags=', 1)
    else:
        content = re.sub(r'excluding="[^"]*"\s*', "", content, count=1)
    return content + eol


def update_cube_target(
    project: Project,
    cproject_text: str,
    entries: list[SourceEntry],
    layout: TestLayout | None,
    target: Target,
) -> str:
    lines = cproject_text.splitlines(keepends=True)
    for entry in entries:
        if is_source_entry(entry.name):
            candidates = scan_entry_candidates(entry)
            if not candidates:
                continue
            excluding = sorted(
                relative
                for relative, resolved in candidates
                if not (target.kind == "source" and resolved == target.path)
            )
            lines[entry.line_index] = set_excluding_attribute(
                lines[entry.line_index], "|".join(excluding) if excluding else None
            )
        elif is_integration_entry(entry.name) and layout is not None:
            if target.kind == "source":
                excluded = list(layout.tests) + list(layout.helpers)
            else:
                excluded = [test for test in layout.tests if test != target.path]
            excluding = sorted(
                source.relative_to(layout.directory).as_posix() for source in excluded
            )
            lines[entry.line_index] = set_excluding_attribute(
                lines[entry.line_index], "|".join(excluding) if excluding else None
            )
    return "".join(lines)


def keil_make_group(project: Project, uvprojx_text: str, files: list[Path]) -> str:
    eol = "\r\n" if "\r\n" in uvprojx_text else "\n"
    close_match = re.search(r"(?m)^[ \t]*</Groups>[ \t]*\r?$", uvprojx_text)
    if close_match is None:
        raise ValueError("could not find </Groups> in Keil project")
    close_line = close_match.group(0)
    close_indent = re.match(r"[ \t]*", close_line).group(0)
    group_indent = close_indent + "  "
    field_indent = group_indent + "  "
    file_indent = group_indent + "    "
    leaf_indent = group_indent + "      "
    lines = [
        f"{group_indent}<Group>",
        f"{field_indent}<GroupName>{INTEGRATION_GROUP_NAME}</GroupName>",
        f"{field_indent}<Files>",
    ]
    for source in sorted(set(files)):
        relative = os.path.relpath(source, project.keil_dir).replace("/", "\\")
        lines.extend(
            [
                f"{file_indent}<File>",
                f"{leaf_indent}<FileName>{xml_escape(source.name)}</FileName>",
                f"{leaf_indent}<FileType>1</FileType>",
                f"{leaf_indent}<FilePath>{xml_escape(relative)}</FilePath>",
                f"{file_indent}</File>",
            ]
        )
    lines.extend([f"{field_indent}</Files>", f"{group_indent}</Group>"])
    return eol.join(lines) + eol


FILE_OPTION_RE = re.compile(
    r"(\r?\n)([ \t]*)<FileOption>(.*?)</FileOption>", re.S
)
FILE_PROPERTY_NAMES = [
    "UseCPPCompiler", "RVCTCodeConst", "RVCTZI", "RVCTOtherData", "ModuleSelection",
    "IncludeInBuild", "AlwaysBuild", "GenerateAssemblyFile", "AssembleAssemblyFile",
    "PublicsOnly", "StopOnExitCode", "CustomArgument", "IncludeLibraryModules", "ComprImg",
]
FILE_PROPERTY_VALUES = {
    "UseCPPCompiler": "2", "RVCTCodeConst": "0", "RVCTZI": "0", "RVCTOtherData": "0",
    "ModuleSelection": "0", "IncludeInBuild": "0", "AlwaysBuild": "2",
    "GenerateAssemblyFile": "2", "AssembleAssemblyFile": "2", "PublicsOnly": "2",
    "StopOnExitCode": "11", "CustomArgument": "", "IncludeLibraryModules": "", "ComprImg": "1",
}
DEFAULT_FILE_ARM_ADS = """<FileArmAds>
  <Cads>
    <interw>2</interw>
    <Optim>0</Optim>
    <oTime>2</oTime>
    <SplitLS>2</SplitLS>
    <OneElfS>2</OneElfS>
    <Strict>2</Strict>
    <EnumInt>2</EnumInt>
    <PlainCh>2</PlainCh>
    <Ropi>2</Ropi>
    <Rwpi>2</Rwpi>
    <wLevel>0</wLevel>
    <uThumb>2</uThumb>
    <uSurpInc>2</uSurpInc>
    <uC99>2</uC99>
    <uGnu>2</uGnu>
    <useXO>2</useXO>
    <v6Lang>0</v6Lang>
    <v6LangP>0</v6LangP>
    <vShortEn>2</vShortEn>
    <vShortWch>2</vShortWch>
    <v6Lto>2</v6Lto>
    <v6WtE>2</v6WtE>
    <v6Rtti>2</v6Rtti>
    <VariousControls>
      <MiscControls></MiscControls>
      <Define></Define>
      <Undefine></Undefine>
      <IncludePath></IncludePath>
    </VariousControls>
  </Cads>
</FileArmAds>"""


def standard_common_property(include: bool) -> str:
    values = dict(FILE_PROPERTY_VALUES)
    values["IncludeInBuild"] = "1" if include else "0"
    return "<CommonProperty>" + "".join(
        f"<{name}>{values[name]}</{name}>" for name in FILE_PROPERTY_NAMES
    ) + "</CommonProperty>"


def standard_file_option_blocks(include: bool) -> tuple[str, str]:
    common = standard_common_property(include)
    full = re.sub(r"\s+", "", common + DEFAULT_FILE_ARM_ADS)
    return common, full


def default_file_option_line(include: bool, indent: str, eol: str) -> str:
    values = dict(FILE_PROPERTY_VALUES)
    values["IncludeInBuild"] = "1" if include else "0"
    lines = [f"{indent}<FileOption>", f"{indent}  <CommonProperty>"]
    for name in FILE_PROPERTY_NAMES:
        lines.append(f"{indent}    <{name}>{values[name]}</{name}>")
    lines.append(f"{indent}  </CommonProperty>")
    for raw in DEFAULT_FILE_ARM_ADS.splitlines():
        if raw.strip():
            lines.append(f"{indent}  {raw}")
    lines.append(f"{indent}</FileOption>")
    return eol.join(lines)


def set_keil_block_include(block: str, include: bool) -> str:
    value = "1" if include else "0"
    if INCLUDE_RE.search(block):
        updated = INCLUDE_RE.sub(f"<IncludeInBuild>{value}</IncludeInBuild>", block, count=1)
        if not include:
            return updated
        match = FILE_OPTION_RE.search(updated)
        if match is not None:
            normalized = re.sub(r"\s+", "", match.group(3))
            standard_blocks = standard_file_option_blocks(True)
            if normalized in standard_blocks:
                return updated[:match.start()] + updated[match.end():]
        return updated
    if include:
        return block
    eol = "\r\n" if "\r\n" in block else "\n"
    name_match = re.search(r"\r?\n([ \t]*)<FileName>", block)
    indent = name_match.group(1) if name_match else "              "
    close_match = re.search(r"\r?\n[ \t]*</File>\s*$", block)
    if close_match is None:
        return block
    option = eol + default_file_option_line(False, indent, eol)
    return block[:close_match.start()] + option + block[close_match.start():]


def update_keil_target(
    project: Project,
    uvprojx_text: str,
    entries: list[SourceEntry],
    layout: TestLayout | None,
    target: Target,
) -> str:
    source_candidates: set[Path] = set()
    for _, candidates in application_sources(entries):
        source_candidates.update(resolved for _, resolved in candidates)

    pieces: list[str] = []
    last = 0
    for match, block, file_text in keil_file_blocks(uvprojx_text):
        pieces.append(uvprojx_text[last:match.start()])
        resolved = keil_resolve_path(project, file_text)
        if resolved in source_candidates:
            include = target.kind == "source" and resolved == target.path
            pieces.append(set_keil_block_include(block, include))
        else:
            pieces.append(block)
        last = match.end()
    pieces.append(uvprojx_text[last:])
    updated = "".join(pieces)
    updated = remove_keil_integration_group(updated)

    if target.kind == "test" and layout is not None:
        files = [target.path] + list(layout.helpers)
        group = keil_make_group(project, updated, files)
        close_match = re.search(r"(?m)^[ \t]*</Groups>[ \t]*\r?$", updated)
        if close_match is None:
            raise ValueError("could not find </Groups> in Keil project")
        updated = updated[:close_match.start()] + group + updated[close_match.start():]
    return updated


def validate_xml(label: str, text: str) -> None:
    try:
        ET.fromstring(text)
    except ET.ParseError as exc:
        raise ValueError(f"{label} would not be valid XML: {exc}") from exc


def selectable_targets(entries: list[SourceEntry], layout: TestLayout | None) -> list[Target]:
    source_items: list[tuple[int, str, Path]] = []
    for entry, candidates in application_sources(entries):
        priority = 0 if entry.name == "Src" else 1
        for _, resolved in candidates:
            source_items.append((priority, resolved.as_posix().lower(), resolved))
    source_items.sort(key=lambda item: (item[0], item[1]))
    targets = [Target(kind="source", path=resolved) for _, _, resolved in source_items]
    if layout is not None:
        targets.extend(
            Target(kind="test", path=test)
            for test in sorted(layout.tests, key=lambda item: item.as_posix().lower())
        )
    return targets


def print_target_list(
    project: Project,
    entries: list[SourceEntry],
    layout: TestLayout | None,
    active_target: Target | None = None,
) -> None:
    print(f"Product: {project.product}")
    print("Selectable targets:")
    for target in selectable_targets(entries, layout):
        marker = ""
        if active_target is not None and target.key() == active_target.key():
            marker = " (active)"
        print(f"  {display_path(project.root, target.path)}{marker}")


def read_prompt(prompt: str) -> str:
    try:
        return input(prompt)
    except (EOFError, KeyboardInterrupt) as exc:
        print()
        raise ValueError("interactive selection cancelled or input closed") from exc


def choose_interactive_target(
    project: Project,
    uvprojx_text: str,
    entries: list[SourceEntry],
    layout: TestLayout | None,
) -> Target | None:
    cube_target = cube_active(entries, layout)
    keil_target = keil_active(project, uvprojx_text, entries, layout)
    print_status(project, cube_target, keil_target)

    while True:
        answer = read_prompt("Change active target? [y/N]: ").strip().lower()
        if answer in ("y", "yes"):
            break
        if answer in ("", "n", "no"):
            print("Active target unchanged.")
            return None
        print("Please answer y or n.")

    targets = selectable_targets(entries, layout)
    current_is_consistent = cube_target.key() == keil_target.key()
    print("Selectable targets:")
    for index, target in enumerate(targets, 1):
        marker = ""
        if current_is_consistent and target.key() == cube_target.key():
            marker = " (active)"
        print(f"  {index}. {display_path(project.root, target.path)}{marker}")

    while True:
        selection = read_prompt(
            "Select target (number, name, path, or q to quit): "
        ).strip()
        if selection.lower() in ("q", "quit", ""):
            print("No change made.")
            return None
        if selection.isdigit():
            index = int(selection)
            if 1 <= index <= len(targets):
                chosen = targets[index - 1]
                if current_is_consistent and chosen.key() == cube_target.key():
                    print(f"Active target already set to: {format_target(project, chosen)}")
                    return None
                return chosen
            print(f"Enter a number between 1 and {len(targets)}.")
            continue
        try:
            chosen = resolve_target(project, selection, entries, layout)
        except ValueError as exc:
            print(f"Invalid selection: {exc}")
            continue
        if current_is_consistent and chosen.key() == cube_target.key():
            print(f"Active target already set to: {format_target(project, chosen)}")
            return None
        return chosen


def print_status(project: Project, cube_target: Target, keil_target: Target) -> bool:
    print(f"Product: {project.product}")
    consistent = cube_target.key() == keil_target.key()
    if consistent:
        print(f"Active target: {format_target(project, cube_target)}")
    else:
        print("Active target: MISMATCH")
        print(f"  CubeIDE: {format_target(project, cube_target)}")
        print(f"  Keil: {format_target(project, keil_target)}")
    return consistent


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("target", nargs="?", help="application/test name or path, 'main'/'restore', 'show', or 'list'")
    parser.add_argument("--show", action="store_true", help="show the active target once for both wrappers")
    parser.add_argument("--list", dest="list_targets", action="store_true", help="list selectable application targets that define main()")
    parser.add_argument("--main", "--restore", dest="main_source", action="store_true", help="switch back to the product Src/main.c")
    parser.add_argument("--product", default=None, help="product under Projects/ (required when more than one product has IDE projects)")
    parser.add_argument("--root", default=None, help=argparse.SUPPRESS)
    parser.add_argument("--dry-run", action="store_true", help="print the result without writing project files")
    args = parser.parse_args(argv)

    root = Path(args.root).resolve() if args.root else Path(__file__).resolve().parents[2]
    try:
        product = resolve_product(root, args.product, args.target)
        project = find_project(root, product)
        cproject_text = read_text(project.cproject)
        uvprojx_text = read_text(project.uvprojx)
        entries = parse_application_entries(project, cproject_text)
        layout = find_test_layout(entries)

        chosen = [
            name
            for name, flag in (
                ("show", args.show),
                ("main", args.main_source),
                ("list", args.list_targets),
            )
            if flag
        ]
        if args.target and chosen:
            raise ValueError("pass either a target or one of --show/--main/--list, not both")
        if len(chosen) > 1:
            raise ValueError("--show, --main, and --list are mutually exclusive")

        action = args.target.strip() if args.target else (chosen[0] if chosen else None)
        if action is None:
            target = choose_interactive_target(project, uvprojx_text, entries, layout)
            if target is None:
                return 0
        elif action.lower() == "list":
            active_target: Target | None = None
            try:
                cube_target = cube_active(entries, layout)
                keil_target = keil_active(project, uvprojx_text, entries, layout)
                if cube_target.key() == keil_target.key():
                    active_target = cube_target
            except ValueError:
                active_target = None
            print_target_list(project, entries, layout, active_target)
            return 0
        elif action.lower() == "show":
            cube_target = cube_active(entries, layout)
            keil_target = keil_active(project, uvprojx_text, entries, layout)
            return 0 if print_status(project, cube_target, keil_target) else 1
        else:
            target = resolve_target(project, action, entries, layout)

        new_cproject = update_cube_target(project, cproject_text, entries, layout, target)
        new_uvprojx = update_keil_target(project, uvprojx_text, entries, layout, target)
        validate_xml(str(project.cproject), new_cproject)
        validate_xml(str(project.uvprojx), new_uvprojx)

        new_entries = parse_application_entries(project, new_cproject)
        new_layout = find_test_layout(new_entries)
        cube_after = cube_active(new_entries, new_layout)
        keil_after = keil_active(project, new_uvprojx, new_entries, new_layout)
        if cube_after.key() != target.key() or keil_after.key() != target.key():
            raise ValueError(
                "update did not leave both wrappers on the selected target "
                f"(CubeIDE={format_target(project, cube_after)}, "
                f"Keil={format_target(project, keil_after)})"
            )

        if args.dry_run:
            print(f"Dry run: would set active target to: {format_target(project, target)}")
            return 0

        write_text(project.cproject, new_cproject)
        write_text(project.uvprojx, new_uvprojx)
        print(f"Active target set to: {format_target(project, target)}")
        print(f"Updated: {display_path(project.root, project.cproject)}")
        print(f"Updated: {display_path(project.root, project.uvprojx)}")
        return 0
    except ValueError as exc:
        print(f"ERROR: {exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
