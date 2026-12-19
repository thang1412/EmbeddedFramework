# Tools

Host-side utilities for EmbeddedFramework. Python tools use the repository-level
`pyproject.toml` and `uv.lock`; they do not run on target hardware.

## Documentation check

`check_docs.py` validates:

- every relative Markdown link resolves;
- official files (`README.md`, `AGENTS.md`, `Documents/`, `rules/`,
  `standards/`) do not link to a specific path under `plans/`;
- official files do not hardcode a dated plan directory name.

The `plans/` directory itself may be linked; a specific task plan may not.

Run with the system interpreter:

```sh
python Tools/check_docs.py
```

Or with the uv-managed environment:

```sh
uv run python Tools/check_docs.py
```

Exit code is non-zero when a broken link or plan-policy violation is found.

## C style check

`Tools/standards/fmt_c_style.py` applies the TAB layout rules, and
`Tools/standards/check_c_style.py` checks project-owned C sources against
the repository C coding standard (layout, file headers/guards, include rules,
numeric literals, comments). Their self-tests live beside them:

```sh
python Tools/standards/fmt_c_style.py --write
python Tools/standards/check_c_style.py --fix
python -m unittest discover -s Tools/standards -p "test_*.py"
```

See [standards/README.md](standards/README.md) for the rule list and scope.

## Host unit tests

`Tools/run_host_tests.py` compiles and runs the standalone host C tests under
`Tests/Unit/` with the host compiler. It uses `-std=c11 -Wall -Wextra -Werror
-pedantic` and `Framework/Inc`; set `CC` to select another compiler. CMake and
CTest take over the host test build in M4.

```sh
python Tools/run_host_tests.py
```

## Logic analyzer capture parser

`parse_logic_sr.py` decodes `.sr` capture segments into text, CSV, or JSON. It
detects sigrok srzip v2 captures (raw `unitsize`-byte samples) and Saleae Logic
captures (RLE segments) from the archive metadata, and decodes UART 8N1 with
adaptive auto-baud.

```sh
python Tools/parse_logic_sr.py <capture.sr> --protocol uart --probe 0
python Tools/parse_logic_sr.py <capture.sr> --protocol uart --probe 0 --baud 115200 --output csv
```

SPI, I2C, and CAN decoders are skeletons for future implementation.

## Build artifact and checksum tools

See [build/README.md](build/README.md) for the per-MCU `Build_<MCU>.bat`
entry point, `Tools/build` child scripts, model-versioned artifact naming, the
`Debug/` intermediate + versioned `Output/` layout, and the verified local CubeIDE/Keil build commands
for agents. These scripts are local build tooling; the formal reproducibility
gate remains an M10 decision.
