# Tools

Host-side utilities for EmbeddedFramework. Python tools use the repository-level
`pyproject.toml` and `uv.lock`; they run on the development machine. The
`hw/` target tool talks to an STM32 probe over SWD to probe, flash, read, and
observe a board; the other scripts are pure host tooling.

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

## Host unit tests and local CI checks

The authoritative host build is CMake + Ninja + CTest with the `host` preset.
It requires standalone CMake/CTest >=3.22, Ninja, and a host C compiler on
PATH; STM32CubeIDE and Keil are not required. The preset selects
`EF_PROJECT=HOST_TEST` and builds framework code, fake HAL, the unit tests,
and the STM32F446RE driver host tests.

```sh
cmake --preset host
cmake --build --preset host
ctest --preset host --output-on-failure
```

`Tools/run_host_tests.py` is a compatibility wrapper that runs the same three
commands and returns the CTest exit status. Remove `build/host` before
changing the `CC` compiler because CMake caches the compiler choice.

The local equivalents of the GitHub Actions static checks are:

```sh
python Tools/standards/check_c_style.py
python Tools/standards/check_c_naming.py
python Tools/check_docs.py
```

See [Documents/04-build-system.md](../Documents/04-build-system.md) section 11
for the remote GitHub Actions and local-only CI procedure for users and
agents, and [standards/cmake-conventions.md](../standards/cmake-conventions.md)
for the target and preset contract.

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
`Debug/` intermediate + versioned `Output/` layout, and the local CubeIDE/Keil
build commands for agents. `Tools/build/build_project.py` discovers project
configuration and tool paths flexibly (overrides `EF_CUBEIDE_EXE`,
`EF_CUBEIDE_HOME`, `EF_CUBEIDE_WORKSPACE`, `EF_UV4_EXE`, `EF_KEIL_HOME`,
`EF_KEIL_TARGET`, `PATH`, and standard install locations). These scripts are
local build tooling; the formal reproducibility gate remains an M10 decision.

## Target hardware tool (probe, flash, observe)

[target.py](hw/target.py) (Windows wrapper `Tools/hw/target.bat`) wraps
STM32CubeProgrammer CLI for reusable target operations: `info`, `flash`,
`read32`, `regs`, and `blink`. It discovers the programmer executable through
`--programmer-cli`, `EF_STM32_PROGRAMMER_CLI`, `EF_STM32_PROGRAMMER_PATH`,
`PATH`, `EF_CUBEIDE_EXE` plugins, and standard install locations, so no
machine-specific path is required.

Typical workflow: build with `Tools/build/build_project.bat`, preview a flash
with `target.py flash <image> --dry-run`, then flash with `--confirm` (or
interactive `yes`), verify with read-only `info`/`read32`/`regs` over SWD
HOTPLUG (no halt/reset/write command; `info`/`regs` may still cause brief
debug access inside the programmer), and observe a blink pattern with `blink`.
Reads issue no halt, reset, or write command; option-byte writes, RDP/unlock,
mass erase, `--erase-all`, and register/memory writes are intentionally not
implemented. `flash` validates `.bin --address`, Intel HEX data records, and
ELF `PT_LOAD` segments against the STM32 main flash window
`0x08000000..0x081FFFFF` before starting the programmer. See
[hw/README.md](hw/README.md) for discovery precedence, safety rules, exit
codes, examples, and limitations.

Tests (no hardware access):

```sh
python -m unittest discover -s Tools/hw -p "test_*.py"
```
