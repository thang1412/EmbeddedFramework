# Platform Third-Party Manifest

Record the provenance of low-level platform components: CMSIS, startup, linker,
and similar files that the project does not modify deeply. Update this file in
the same change as an import.

Migration sources, dates, commits, and pending import decisions belong to the
active task plan, not this manifest. The manifest describes components present
in, or explicitly planned for, the repository.

## Components

| Component | Source | Version | License | Modification |
| --------- | ------ | ------- | ------- | ------------ |
| CMSIS Core | ARM | Specify at import | Specify at import | None |
| CMSIS Device F4 | ST | Specify at import | Specify at import | None, or state explicitly |
| Startup GCC | ST/CMSIS (STM32CubeIDE-generated) | No explicit version in file | ST header terms; LICENSE file not present | None; LF content unchanged |
| Startup ARMClang | Keil STM32F4xx DFP | 2.14.0 | BSD-3-Clause (file header) | None |
| Linker script GCC | ST/CubeIDE (auto-generated) | No explicit version in file | ST header terms; LICENSE file not present | None; LF content unchanged |
| Linker script ARMClang | Project (derived from the GCC memory map) | M1 baseline | Project | None |
| Runtime GCC/Newlib | ST/CubeIDE (auto-generated) | No explicit version in file | ST header terms; LICENSE file not present | None; CRLF normalized to LF by repository policy |
| Runtime ARMClang/Retarget | Project (ARM microlib) | M1 baseline | Project | None |
| SystemInit source | Project | M1 baseline | Project | None |

"Specify at import" means the exact version and license must be recorded in the
same change that adds the file. Do not leave a placeholder once the component is
present.

## Rules

- Record the exact source, version, and any modification for every imported
  low-level component. Add a row for any other vendor or runtime component when
  it appears.
- An entry here records provenance; it does not by itself authorize an import.
  Import timing is controlled by the active task plan and maintainer approval.
- Do not edit vendor files without recording the change and its reason.
- Keep license files with the imported component where required.
- Update this manifest when a component is replaced or upgraded.
- Vendor ST HAL, CMSIS, startup, linker, and runtime files keep their own
  identity. They are not framework-owned `HAL/` backend code.
