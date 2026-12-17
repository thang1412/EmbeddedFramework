# Build Artifact and Checksum Tools

Host-side scripts that stage final firmware artifacts after a build and record
their XOR-16 checksums. They do not run on target hardware.

`Tools/build/` is source and is intentionally not ignored. Generated
`Debug/` and `Output/` directories are ignored instead.

## Entry point

Each MCU/platform has one main post-build batch, named `Build_<MCU>.bat`. The
current target uses:

```text
Projects/NUCLEO_F446RE/Build_STM32F446RE.bat
```

The main batch owns device-specific decisions: MCU/board identity, artifact
naming, bootloader/merge policy, and future image rules. It calls common child
tools:

| Child | Responsibility |
| ----- | -------------- |
| `stage_artifacts.py` | Copy/rename artifacts, compute XOR-16, write manifest and JSON metadata |
| `compare_checksums.bat` | Compare two manifests by artifact content checksum, ignoring filenames |

The main batch is the only file the IDE should call. Do not attach the child
scripts directly to CubeIDE or Keil.

## Layout

```text
Projects/NUCLEO_F446RE/
├── Build_STM32F446RE.bat        # one main post-build entry per MCU
├── CubeIDE/
│   ├── Debug/                   # compiler/linker intermediates
│   └── Output/                  # canonical HEX/ELF/MAP + checksums
└── Keil/
    ├── Debug/                   # compiler/linker intermediates
    └── Output/                  # canonical HEX/AXF/MAP + checksums
```

`Debug/` and `Output/` are generated and ignored. A clean build regenerates
them.

## Run

The IDE passes four arguments: toolchain, configuration, artifact directory,
and output directory.

```bat
Projects\NUCLEO_F446RE\Build_STM32F446RE.bat cubeide debug CubeIDE\Debug CubeIDE\Output
Projects\NUCLEO_F446RE\Build_STM32F446RE.bat keil debug Keil\Debug Keil\Output
```

CubeIDE runs the main batch as a post-build step. Keil runs it from
After Build/Rebuild, so both environments produce the same `Output/` contract.

## Checksum definition

The local artifact checksum is:

- **algorithm:** XOR-16 over raw file bytes;
- **word order:** little-endian 16-bit words;
- **padding:** a final partial word is zero-padded;
- **format:** four uppercase hexadecimal digits;
- **scope:** the file content, never its filename.

The checksum is a simple bootloader-oriented integrity value, not a
cryptographic digest. SHA-256 remains the working candidate for the later M10
reproducibility gate; it is not used for the current artifact filename.

## Artifact naming

The checksum is part of the filename:

```text
<ARTIFACT_BASE>_<CONFIG>_<XOR32>.<ext>
```

Example:

```text
NUCLEO_F446RE_debug_A24F.hex
NUCLEO_F446RE_debug_B7C1.elf
NUCLEO_F446RE_debug_A24F.map
```

The HEX and executable checksum their own content; the MAP uses the HEX
checksum as a build identifier. Do not put the git commit or a timestamp in the
filename. The full commit, dirty flag, toolchain, configuration, role, sizes,
and checksums are recorded in `build-info.json`.

When a bootloader exists, use distinct roles such as `boot`, `app`, and
`merged`. The per-MCU batch is the place to add the merge step; it must not be
hidden in a generic script.

## Output contract

Each `Output/` contains:

- canonical HEX, executable (`.elf`/`.axf`), and a map file when the toolchain
  produces one;
- artifact filenames carrying the XOR-16 content checksum;
- `checksums.xor16` in `<checksum> *<filename>` form;
- `build-info.json` with provenance and artifact records;
- `checksums.previous.xor16` after the second build;
- `checksum-compare.txt` with `MATCH`, `DIFF`, or `BASELINE_CREATED`.

The comparison uses the checksum values of the file contents, not the artifact
names. A `DIFF` after a source change is normal. A `DIFF` between two clean
builds of the same commit and configuration is a reproducibility failure and
must be investigated. Because XOR-16 is weak, a match is evidence of identical
local output, not a cryptographic guarantee.

## Commit and tag evidence

After building the maintained toolchains, print the trailers for a code-change
commit or merge tag:

```bat
Tools\build\checksum_trailer.bat Projects\NUCLEO_F446RE\CubeIDE\Output Projects\NUCLEO_F446RE\Keil\Output
```

Example output:

```text
Checksum: cubeide debug NUCLEO_F446RE_debug_3748.hex xor16=3748
Checksum: cubeide debug NUCLEO_F446RE_debug_344F.elf xor16=344F
Checksum: keil debug NUCLEO_F446RE_debug_4D78.hex xor16=4D78
Checksum: keil debug NUCLEO_F446RE_debug_8D97.axf xor16=8D97
```

Add these lines to the commit footer. The merge tag uses the same evidence for
the merged source. A code-change commit without a build checksum is incomplete;
do not copy values from another build.

## CI/CD direction

This is local build evidence and a CI building block, not the M10
reproducibility gate. M10 still requires two independent clean builds with the
same canonical artifact checksum, plus recorded manifests and bootloader
pre/post-merge images when a bootloader is used. SHA-256 remains the working
candidate for M10; OD-11 defines the final canonical form.

Research references used for the structure:

- Arm Keil µVision User guide, After Build/Rebuild external tools:
  https://support.arm.com/documentation/101407/0543/Dialogs/Project/Options/User
- LinuxBoot/heads artifact naming with `git describe` and dirty markers:
  https://github.com/linuxboot/heads/blob/master/doc/build-artifacts.md
- ESP-Vision release manifests and `SHA256SUMS`:
  https://docs.espressif.com/projects/esp-vision/en/latest/esp32s3/how-to/publish-firmware.html
- Reproducible-builds guidance on timestamps and normalized comparison:
  https://reproducible-builds.org/docs/
- Nordic DevZone note that merged HEX images can differ because of timestamps
  or generated signatures:
  https://devzone.nordicsemi.com/f/nordic-q-a/106103/merged-hex-file-built-from-the-same-code-base-is-different
