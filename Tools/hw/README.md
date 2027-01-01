# Target Hardware Tool (`Tools/hw`)

Reusable host-side tooling for probing, flashing, reading, and observing an
STM32 target through STM32CubeProgrammer CLI. It replaces ad-hoc
`STM32_Programmer_CLI` command lines with validated subcommands, flexible tool
path discovery, and conservative safety behavior. Python 3.11+ stdlib only.

`target.py` is the cross-platform entry point; `target.bat` forwards every
argument on Windows (using `uv` when installed, otherwise `python` on PATH).

## Quick start

```sh
# Probe/device info (read-only SWD HOTPLUG; no halt/reset command issued)
python Tools/hw/target.py --programmer-cli "<PATH_TO_STM32_Programmer_CLI>" info

# Preview a flash command without touching the target
python Tools/hw/target.py flash "<PATH_TO_FIRMWARE>.hex" --dry-run

# Flash a firmware image (destructive overwrite of target flash; requires confirmation)
python Tools/hw/target.py --programmer-cli "<PATH_TO_STM32_Programmer_CLI>" \
  flash "<PATH_TO_FIRMWARE>.hex" --confirm

# Read 32-bit words and core registers (SWD HOTPLUG, read-only)
python Tools/hw/target.py read32 0x40020014
python Tools/hw/target.py read32 0x40020014 --count 4
python Tools/hw/target.py regs

# Observe the NUCLEO-F446RE LD2 blink pattern (PA5, GPIOA ODR 0x40020014, mask 0x20)
python Tools/hw/target.py blink
python Tools/hw/target.py blink --address 0x40020014 --mask 0x20 --duration-ms 3000
```

Windows wrapper examples:

```bat
Tools\hw\target.bat info
Tools\hw\target.bat flash "<PATH_TO_FIRMWARE>.hex" --dry-run
Tools\hw\target.bat read32 0x40020014
Tools\hw\target.bat blink
```

Global options (`--programmer-cli PATH`, `--verbose`, `--dry-run`) may be given
before or after the subcommand.

## Programmer executable discovery

The tool never hardcodes a workstation-specific CubeIDE version or user path.
`STM32_Programmer_CLI` is resolved with this precedence (first match wins):

| Order | Source | Meaning |
| ----- | ------ | ------- |
| 1 | `--programmer-cli PATH` | Explicit full path to `STM32_Programmer_CLI(.exe)` |
| 2 | `EF_STM32_PROGRAMMER_CLI` | Full path to `STM32_Programmer_CLI(.exe)` |
| 3 | `EF_STM32_PROGRAMMER_PATH` | STM32CubeProgrammer install directory, its `bin/` directory, or the executable itself |
| 4 | `PATH` | `STM32_Programmer_CLI` (`shutil.which`) |
| 5 | `EF_CUBEIDE_EXE` | CubeIDE executable; the bundled programmer is derived from its sibling `plugins/` directory |
| 6 | Auto-discovery | Newest matching standard install in natural version order |

Auto-discovery searches standard locations for:

- standalone STM32CubeProgrammer, for example Windows
  `Program Files`/`Program Files (x86)` `STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin`,
  Linux `/opt/st/stm32cubeprogrammer/bin`, `/opt/ST/STM32CubeProgrammer/bin`,
  `~/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin`, and the macOS
  application bundle;
- the programmer bundled with STM32CubeIDE under
  `.../STM32CubeIDE/plugins/com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer*/tools/bin/`,
  covering Windows `C:\ST\STM32CubeIDE_*\STM32CubeIDE\plugins`,
  `Program Files` STM32Cube roots, `~/ST`, Linux `/opt/st/stm32cubeide_*`,
  `/opt/ST`, `~/ST`, and macOS `/Applications/STM32CubeIDE.app`.

When several installations match, the candidate with the newest natural version
order of its full path is selected deterministically (for example
`STM32CubeIDE_2.10.0` beats `STM32CubeIDE_2.9.0`, and plugin `2.2.500` beats
`2.2.400`). `--verbose` and every command print the resolved executable and
which source won. If nothing is found, the tool exits with code 2 and an error
that lists every override above.

Explicit `--programmer-cli` / `EF_STM32_PROGRAMMER_CLI` paths and
`EF_STM32_PROGRAMMER_PATH` must be valid; a bad override fails with a clear
message instead of silently falling back. `EF_CUBEIDE_EXE` is only used for
derivation when the file exists; otherwise discovery continues.

## Subcommands

| Command | Target access | What it does |
| ------- | ------------- | ------------ |
| `info` | SWD `HOTPLUG` read-only | Connect and print programmer/probe/device information |
| `flash <file>` | Writes target flash | Explicit firmware download; see safety rules below |
| `read32 <addr> [--count N]` | SWD `HOTPLUG` read-only | Read `N` 32-bit words (1-64, default 1); the CLI receives `N*4` bytes |
| `regs` | SWD `HOTPLUG` read-only | Read core registers with `-coreReg` |
| `blink` | SWD `HOTPLUG` read-only | Repeatedly sample a GPIO data register and classify a blink pattern |

All read subcommands build `STM32_Programmer_CLI -c port=SWD mode=HOTPLUG ...`
and issue no halt, reset, or write command. STM32CubeProgrammer/CoreSight may
still perform brief debug access for `info` or `regs`, so do not treat those
commands as guaranteed halt-free on timing-sensitive targets. `--dry-run`
prints the resolved command and exits without starting the programmer or
opening USB/SWD.

### `flash`

```sh
python Tools/hw/target.py flash "<PATH_TO_FIRMWARE>.hex" --dry-run
python Tools/hw/target.py flash "<PATH_TO_FIRMWARE>.hex" --confirm
python Tools/hw/target.py flash "<PATH_TO_FIRMWARE>.bin" --address 0x08000000 --confirm
python Tools/hw/target.py flash "<PATH_TO_FIRMWARE>.elf" --port JTAG --no-verify --no-reset --confirm
```

- Command shape: `-c port=SWD|JTAG -w <file> [address] [-v] [-rst]`; `-v`
  (verify) and `-rst` (reset after flash) are on by default and can be disabled
  with `--no-verify` / `--no-reset`.
- Allowed firmware extensions: `.hex`, `.bin`, `.elf` (case-insensitive).
  `.axf`, `.txt`, and other extensions are rejected; use the staged `.hex`
  artifact (for example `Projects/<PRODUCT>/<TOOLCHAIN>/Output/<ARTIFACT>.hex`)
  or the debug `.hex`. Directories, missing files, and empty files are
  rejected.
- `.bin` requires a 4-byte aligned `--address`. `--address` is rejected for
  `.hex` and `.elf`; image size plus address must fit the 32-bit address space.
- **Load-address safety check:** every firmware load address must stay inside
  the STM32 main flash window `0x08000000..0x081FFFFF` (2 MiB) before the
  programmer is started: `.bin` uses `--address` + size, `.hex` validates every
  Intel HEX data record (including extended-address records), and `.elf`
  validates every `PT_LOAD` segment with non-zero file size. Malformed files,
  addresses outside main flash (option bytes, SYSTEM memory, OTP, RAM), and
  unsupported HEX record types are rejected with exit code 2.
- The resolved programmer path, firmware, options, and exact command are printed
  before confirmation or execution.
- **Confirmation:** in a non-interactive environment `flash` refuses to run
  without `--confirm` and exits with code 2 without executing anything. On an
  interactive terminal without `--confirm` it prompts and only proceeds if the
  user types `yes`; anything else aborts. `--dry-run` never executes the flash
  command and needs no confirmation.
- A non-zero programmer exit code, timeout, or a detected failure message
  (for example `Error:`, `No STM32 target found`, `verification failed`) stops
  the command and reports failure with exit code 1. There is no automatic
  retry, and success is never reported on a failure.

### `blink`

Samples one register bit repeatedly using `read32` (hotplug) and classifies
the observed pattern:

```sh
python Tools/hw/target.py blink
python Tools/hw/target.py blink --address <REGISTER_ADDR> --mask <MASK> \
  --duration-ms 2000 --pass-half-ms 500 --fail-half-ms 100
```

- Defaults target NUCLEO-F446RE LD2: GPIOA ODR `0x40020014`, mask `0x20`
  (PA5). Override `--address`/`--mask` for another board or LED.
- Prints every sample (relative time, raw value, masked bit), the transition
  count, observed half-period intervals, the PASS/FAIL windows, and the final
  result with its reason.
- Classifier rules (`classify_blink_samples` is a pure function):
  - transitions are samples where the masked bit changes from the previous
    sample; at least 3 transitions (2 intervals) and an observation span of at
    least `max(pass_half_ms, 2 * fail_half_ms)` are required;
  - PASS window: `pass_half_ms` +/- 30% (default 350-650 ms); FAIL window:
    `0.5` to `3.0` x `fail_half_ms` (default 50-300 ms);
  - all observed intervals must consistently match one window; PASS needs at
    least 2 intervals, FAIL needs at least 3; otherwise the result is
    `INCONCLUSIVE` with a reason;
  - overlapping windows or mixed intervals are `INCONCLUSIVE`, never guessed.
- Exit codes: `0` = PASS, `1` = FAIL (or a read failure), `3` = INCONCLUSIVE.

## Environment variables

| Variable | Purpose |
| -------- | ------- |
| `EF_STM32_PROGRAMMER_CLI` | Full path to `STM32_Programmer_CLI(.exe)` |
| `EF_STM32_PROGRAMMER_PATH` | Standalone/bundled programmer install directory (or `bin/`) |
| `EF_CUBEIDE_EXE` | CubeIDE executable used to derive the bundled programmer plugin |

Build-tool overrides (`EF_CUBEIDE_HOME`, `EF_UV4_EXE`, `EF_KEIL_HOME`,
`EF_CUBEIDE_WORKSPACE`, `EF_KEIL_TARGET`) are documented in
[Tools/build/README.md](../build/README.md). Do not commit machine-specific
paths; set these variables per workstation or pass `--programmer-cli`
explicitly.

## Safety rules

This tool talks to real hardware. It is deliberately conservative:

- **No destructive or protected-memory operations are implemented.** The tool
  never issues an option-byte write, RDP/read-protection change, `-ob`,
  unlock, mass erase, `--erase-all`, register/memory write subcommand, or
  arbitrary programmer pass-through. Unknown or dangerous options and
  subcommands (for example `erase`, `write32`, `unlock`, `--erase-all`, `-ob`,
  `--rdp`) are rejected by argument parsing. Firmware load addresses are also
  checked against the STM32 main flash window (`0x08000000..0x081FFFFF`)
  before flashing, so option-byte/SYSTEM memory/OTP targets are refused
  locally.
- **Reads are read-only.** `info`, `read32`, `regs`, and `blink` always use
  `port=SWD mode=HOTPLUG` and issue no halt, reset, or write command. The
  programmer/CoreSight may still perform brief debug access for `info` or
  `regs`; avoid those on timing-sensitive targets.
- **Flashing is explicit and overwrites target flash.** `flash` only accepts an
  existing, non-empty `.hex`, `.bin`, or `.elf` file whose load addresses are
  inside the STM32 main flash window; `.bin` requires an aligned `--address`
  inside that window; addresses/counts/masks and HEX/ELF load ranges are
  checked; malformed or out-of-window inputs are rejected with exit code 2
  before any programmer call.
- **Confirmation is mandatory for non-dry-run flashes.** Non-interactive runs
  need `--confirm`; interactive runs require typing `yes`. Nothing auto-flashes
  in tests or scripts.
- **Failures stop immediately.** Probe/target not detected, non-zero exit code,
  timeout, or a programmer error message stops the command with a non-zero exit
  and no retry. Success is only reported when the programmer exits 0 and no
  failure marker is seen.
- Hardware availability (board connected, probe firmware, target voltage,
  serial number) and firmware/board correctness remain the operator's
  responsibility.

## Limitations

- SWD sampling latency: each `STM32_Programmer_CLI` invocation typically takes
  about 0.1-0.15 s, so `blink` sample cadence is roughly 100-150 ms. A 100 ms
  half-period FAIL blink is close to the sampling limit and can alias; irregular
  or ambiguous intervals are reported as `INCONCLUSIVE` rather than guessed.
  A 500 ms PASS blink is well resolved with the default 2000 ms duration
  (increase `--duration-ms` if you need more intervals or slower patterns).
- `blink` classifies the sampled masked bit only; it is not a logic analyzer
  waveform capture and does not measure duty cycle beyond observed half-period
  intervals.
- Auto-discovery covers common install layouts for Windows, Linux, and macOS;
  non-standard locations require an explicit override (`--programmer-cli`,
  `EF_STM32_PROGRAMMER_CLI`, or `EF_STM32_PROGRAMMER_PATH`). Standard locations
  are best-effort and must be verified on each machine if a tool is not found.
- Unit tests mock the programmer and never start `STM32_Programmer_CLI` or
  touch hardware. Hardware behavior must be verified on the bench; the test
  suite is not evidence of a probe, flash, or blink run.

## Exit codes

| Code | Meaning |
| ---- | ------- |
| `0` | Success; `blink` observed PASS |
| `1` | Programmer/tool failure, target not detected, or `blink` observed FAIL |
| `2` | Usage/validation error, programmer not found, or refused/declined flash |
| `3` | `blink` result INCONCLUSIVE |

## Tests

```sh
python -m unittest discover -s Tools/hw -p "test_*.py"
```

The suite covers discovery precedence, newest-version natural selection with
temporary directories, missing-tool errors, command construction, address and
count validation, flash refusal/confirmation and disallowed options, and blink
sample classification. It never executes a real programmer process.
