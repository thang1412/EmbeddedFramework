# Build Rules

Mandatory. See [../Documents/04-build-system.md](../Documents/04-build-system.md)
and [../standards/cmake-conventions.md](../standards/cmake-conventions.md).

**Maintained build environment:** an environment explicitly listed as supported
in the project configuration and verified by the maintained build/CI procedure.
Rules that mention a "maintained build" apply only to that defined set. An IDE
that is merely planned or used informally is not a parity requirement.

## BR-01 — Source is independent of the build environment

Firmware sources MUST build from a clean checkout without IDE-specific
metadata, workspace files, or generated project settings. STM32CubeIDE, Keil,
CMake, and ESP-IDF are environments, not source dependencies.

## BR-02 — C11 in every build

Every maintained build MUST compile the framework as C11 with no implicit
language downgrade. Compiler-specific modes (GNU extensions, AC6 extensions)
must be explicit and reviewed.

## BR-03 — No absolute paths in build files

Build files, toolchain files, linker scripts, and IDE project files MUST use
paths relative to the repository root, the project directory, or a documented
external SDK location. Machine-specific absolute paths MUST NOT be committed.

## BR-04 — Sources are explicit per maintained target

Every source file applicable to a maintained target MUST be explicitly listed
in that target's source list. A target MUST NOT rely on a stale file list, and
a required source file MUST NOT be silently omitted.

Targets may legitimately have different source sets: host tests are not
firmware sources, and STM32 register-level drivers do not belong in the host
build unless an abstraction makes them applicable. The rule requires explicit,
correct source lists per target, not identical lists across targets.

## BR-05 — Framework code does not depend on build-system macros

Framework behavior MUST NOT be selected by incidental macros such as `DEBUG`,
`USE_HAL_DRIVER`, or IDE-defined symbols. Configuration is explicit in a named
configuration header or a documented target option that reaches the code
through a controlled interface. Project model configuration is the named
`Projects/<PRODUCT>/Src/model_defines.h`/`model_features.h` contract (D-016);
`EF_EXPECTED_PROJECT_ID` is the documented target option that validates the
selected project identity.

## BR-06 — Platform settings belong to platform/project targets

CPU flags, FPU selection, startup code, linker scripts, memory layout, clock
initialization, and optimization level MUST be defined by the platform or
project target, not by the top-level build or a toolchain file.

## BR-07 — Warnings are visible and enforced

The project warning profile MUST be applied to all framework code. CI treats
warnings in framework code as errors after M4. A build that hides warnings is
not acceptable, even if it produces an image.

## BR-08 — Build artifacts are not committed

`.elf`, `.hex`, `.bin`, `.o`, `.a`, `.map`, listings, coverage files, and IDE
output directories MUST be ignored. Release binaries belong in a release or
artifact store, not in the source tree.

## BR-09 — Generated code is reproducible and documented

Generated sources MUST have a documented generation command and tool version.
Generated files may be committed only when the generator is unavailable in CI
or the generated output is vendor-provided and vetted. Hand-editing generated
files REQUIRES documenting why.

## BR-10 — Divergence between maintained environments is a defect

If two maintained build environments produce different defined behavior for the
same commit, the difference MUST be recorded and resolved. A known divergence
may exist temporarily with an owner and an end milestone.

An environment is not maintained merely because it can open the project. The
maintained set is explicit. M4 requires the CMake host-test path and the
CubeIDE STM32 build; it does not require Keil parity or a three-way firmware
parity check.

## BR-11 — ESP-IDF is not replaced

ESP32-S3 firmware MUST be built with ESP-IDF. The top-level CMake project MUST
NOT attempt to replace or wrap ESP-IDF's build. Framework sources compile as an
ESP-IDF component without source changes.

## BR-12 — CMake targets mirror the architecture

CMake MUST use target-based dependencies. Global `include_directories`,
`link_directories`, and global `CMAKE_C_FLAGS` changes are forbidden. Target
include visibility MUST reflect the layer boundaries; framework targets MUST
NOT receive platform include directories.

The selected project model configuration include directory
(`Projects/<PROJECT>/Src/`) is given only to targets that compile or consume
framework model configuration; platform and BSP targets MUST NOT receive it
(D-016).

## BR-13 — CI runs the same commands as local builds

CI MUST NOT introduce source changes, test-only flags that alter production
behavior, or a different code path. If a CI-only step is required, it is
documented and reviewed.

## BR-14 — Toolchain parity is verified, not assumed

GCC Arm and ARMClang are separate toolchains. A successful build in one does
not prove the other. Each maintained toolchain has its own build verification;
known differences in warnings, code size, and linking are recorded.

## BR-15 — Firmware checksums and reproducible rebuilds

The fixed principle is: two independent clean builds MUST produce the same
canonical artifact checksum. The checksum algorithm, canonical HEX
representation, and any normalization rules are fixed by OD-11; SHA-256 is the
working candidate.

Activation is staged:

- From M4, CI MUST build and run the host test path; firmware artifact archiving
  begins when a maintained firmware CI build exists (M4-C or later).
- From M10, CI MUST record a checksum manifest and perform the independent clean
  rebuild comparison once a maintained firmware build exists. A mismatch MUST
  fail the pipeline.
- A documented normalization is allowed only for a proven toolchain limitation
  and must never hide a difference silently.

## BR-16 — Bootloader images are built and verified in stages

When a bootloader is used, the bootloader image, the application image **before**
merge, and the merged image **after** merge MUST each be built, checksummed, and
archived. The merge MUST verify flash offsets, overlap, vector-table placement,
and size limits; the merged image MUST be boot-verified. Publishing only the
merged image is forbidden.

## BR-17 — IDE, build system, and toolchain are separate concepts

Do not conflate:

| Concept                  | Examples                                             |
| ------------------------ | ---------------------------------------------------- |
| IDE / project frontend   | STM32CubeIDE, Keil µVision                           |
| Build system             | CMake (+ Ninja/CTest)                                |
| MCU SDK / toolchain      | CMSIS, STM32 device headers, ARM Compiler 6, GCC Arm |

- Keil does not replace CMake. CMake may generate/integrate an IDE project, or
  Keil project files may remain a frontend where needed.
- The target STM32 development environment is Keil; CubeIDE is transitional;
  CMake remains the long-term IDE-independent build system (D-013).
- M4 builds the host test path with CMake while STM32 continues with CubeIDE.
  It does not require CubeIDE/Keil/CMake parity.
- The CMake STM32 target is completed later (M4-C), when the build-flow
  transition starts.

## BR-18 — Code commits and merge tags carry checksum evidence

A commit that changes code or maintained build configuration MUST record the
checksum of each maintained artifact built from that commit. A
documentation-only or comment-only commit is exempt.

- Build the maintained target(s) at the commit state.
- Artifact names follow D-017:
  `<ARTIFACT_BASE>_<MODEL_VERSION>_<XOR16>.<ext>`, where `MODEL_VERSION` is
  the packed-BCD `YYMMDDBB` from `Projects/<PRODUCT>/Src/model_defines.h`.
  There is one build configuration; `Debug/` holds the intermediate/flash-load
  image and `Output/` holds versioned distribution artifacts. `build-info.json`
  has no configuration-profile field; `modelversion_checksum` is
  `<MODEL_VERSION>_<HEX_XOR16>`.
- Record one `Checksum:` trailer per maintained toolchain in the commit message.
  Example:

  ```text
  Checksum: cubeide NUCLEO_F446RE_26121700_340B.hex xor16=340B
  Checksum: keil NUCLEO_F446RE_26121700_064B.hex xor16=064B
  ```

- Identify the toolchain, artifact, algorithm, and value. Do not record a
  configuration-profile label in artifact names, build-info, or checksum
  trailers. The current local algorithm is XOR-16 over raw file content; M10
  still decides the canonical reproducibility checksum.
- If a maintained build cannot be run, do not fabricate a checksum. Record the
  blocker in the active plan and do not present the commit as a verified
  baseline.
- Every merge into `master` MUST create an annotated tag on the merge commit
  after the merge. The tag message MUST contain the checksum evidence that was
  built from the merged source. For every maintained project whose Keil
  `modelversion_checksum` changed since its previous project tag, the merge
  commit MUST also carry one annotated project tag named
  `<ARTIFACT_BASE>_<MODEL_VERSION>_<KEIL_HEX_XOR16>` (current example
  `NUCLEO_F446RE_26121700_064B`). Keil is the canonical tag authority for the
  future Keil + Makefile workflow; CubeIDE remains a transitional verification
  build and does not create a separate project tag. Tag creation still
  requires maintainer authorization.
- Do not commit firmware binaries to carry checksums. The evidence is text in
  the commit or tag, backed by the generated `Output/` manifest and
  `build-info.json`.

**Check:** commit trailers, tag annotations, `Output/checksums.xor16`,
`Output/build-info.json`, and the maintainer's review.

## BR-19 — Verify the baseline build before modifying code

Before changing code or maintained build configuration under `Platform/`,
`Framework/`, or `Projects/`, the affected maintained project(s) MUST be built
from the unchanged working tree in every maintained toolchain for that project.
Confirm the baseline result (zero errors and the accepted warning baseline),
capture the artifact checksums, and record the result before editing.

- If the baseline fails, stop and record the blocker. Do not edit code on top
  of an unverified or failing baseline.
- The baseline verification is part of the task evidence; a code change is not
  ready for review without it.
- For the current NUCLEO_F446RE target, both CubeIDE and Keil are maintained
  verification environments.

**Check:** baseline build logs and checksums recorded in the task evidence
before the first source edit.

## BR-20 — Local and remote verification before merge

A task branch MUST NOT be merged into `master` until the exact task-branch HEAD
commit to be merged has passed both local verification and, when remote CI is
configured and pushing the task branch is authorized, remote GitHub Actions
verification.

- **Local verification on the task branch:** run all required static/Python
  checks, host CMake/CTest, maintained target builds and the two-run checksum
  gate, and hardware verification when target behavior changed. Record the
  real command output and checksums in the task plan.
- **Remote verification on the task branch:** push the task branch and wait
  until every required GitHub Actions job on the exact task-branch HEAD commit
  to be merged completes with success. Record the run ID/URL and job results.
  When the plan-cleanup commit or a review-fix commit is part of the branch
  being merged, remote CI MUST run again on that new HEAD; a green run on an
  earlier commit does not cover a later commit.
- **Never merge first and use a `master` push as the first remote CI run.** A
  failed remote run MUST be fixed on the task branch, re-verified locally,
  pushed, and re-run remotely before merge. `master` CI after merge is
  post-merge confirmation, not a substitute for pre-merge verification.
- **Local-only/offline exception:** when remote CI is unavailable or pushing
  the task branch is not authorized, record the remote status as not
  run/blocked in the task plan and obtain explicit maintainer waiver before
  merging. Never claim remote CI passed without an actual successful workflow
  run.

**Check:** task plan evidence records local verification results and the
remote run ID/URL with all required jobs successful on the exact task-branch
HEAD that is merged; the merge commit is a descendant of that verified HEAD.

## Enforcement

Review plus the M4 build pipeline and the M10 artifact/checksum pipeline. The
build must fail visibly when a rule is violated; a warning in a log that nobody
reads is not enforcement.
