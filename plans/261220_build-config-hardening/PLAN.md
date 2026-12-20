# STM32F446RE Build-Config Hardening Task Plan

- **Plan ID:** `261220_build-config-hardening`
- **Task:** Standardize the maintained STM32F446RE CubeIDE and Keil compiler/linker configuration for embedded C11 and remove the FPU/ABI inconsistency.
- **Status:** Active — P0 complete; P1–P5 planned
- **Owner:** maintainer
- **Task branch:** `fix/build-config-hardening`
- **Stable trunk:** `master`
- **Started:** 2026-12-20
- **Stable roadmap:** [../../Documents/08-roadmap.md](../../Documents/08-roadmap.md)
- **Stage gates:** [STAGES.md](STAGES.md)
- **Team loop:** [../../rules/team-loop.md](../../rules/team-loop.md)
- **Plan template:** [../PLAN-TEMPLATE.md](../PLAN-TEMPLATE.md)

## 1. Goal and success definition

Make both maintained STM32F446RE build environments use the same embedded-C
policy: ISO C11 with warning-as-error coverage, hardware single-precision FPU
with runtime CPACR enablement, a debuggable optimization level, aligned
`wchar_t` width, and dead-section removal. Both toolchains must build cleanly
with matching second-build checksums, and the resulting behavior must be
revalidated on the board before merge.

Success is observable when:
- CubeIDE and Keil compile the main target and integration tests with C11 and
  the agreed warning flags at 0 errors/0 warnings.
- Both produce objects declaring VFPv4-D16/VFP-register ABI and 4-byte
  `wchar_t`, and both enable CP10/CP11 before any floating-point instruction can
  run.
- `python Tools/build/build_project.py --runs 2` passes with
  `CHECKSUM MATCH (content)` in both toolchains.
- The updated build configuration and rationale are recorded in official docs,
  the plan is removed in its cleanup commit, and maintainer hardware checks
  pass before merge.

## 2. Scope and non-goals

In scope:
- `Projects/NUCLEO_F446RE/CubeIDE/.cproject` compiler/linker options and GCC
  startup FPU directive.
- `Projects/NUCLEO_F446RE/Keil/NUCLEO_F446RE.uvprojx` target compiler/ABI
  options.
- Platform startup/common-driver support for enabling the Cortex-M4 FPU CPACR.
- Example cleanup required by the shared warning-as-error policy.
- Official build documentation and decision log entries for the chosen policy.

Out of scope:
- New framework/HAL architecture, new drivers, bootloader, or new features.
- Separate release build profiles, CMake/Keil transition work (M4-B/M4-C), or
  CMake host-build migration.
- Changing linker scripts, stack/heap sizes, pinout, or peripheral behavior.
- Enabling LTO or `-Ofast` in this task.

Explicitly deferred:
- Separate release/debug profiles and LTO evaluation.
- `-Wconversion`, `-Wstrict-prototypes`, and `-Wmissing-prototypes` until the
  GCC Newlib runtime wrappers are cleaned separately.
- Additional compiler warning tuning beyond the agreed shared set.

## 3. Inputs and prerequisites

- Task branch created from `master` after merging `fix/driver-hardening`
  (`7066cd4`, tags `driver-hardening-baseline` and
  `NUCLEO_F446RE_26121700_4A77`).
- D-032 and `Documents/04-build-system.md` section 7.1 record the deferred
  build-setting research.
- Tools: STM32CubeIDE 2.1.1 (GCC 14.3.1, Newlib-nano multilib including
  `thumb/v7e-m+fp/hard`), Keil MDK 5.31 (ARMClang 6.14), Python build runner.

### 3.1 Baseline record (BR-19, unchanged branch tree, 2026-12-20)

- Host: `python Tools/run_host_tests.py` -> 8/8 PASS.
- CubeIDE clean build x2: 0 errors, 0 warnings; text 5836, data 0, bss 1568;
  `NUCLEO_F446RE_26121700_7F41.hex` (`7F41`) and
  `NUCLEO_F446RE_26121700_F9B3.elf` (`F9B3`); `CHECKSUM MATCH (content)`.
- Keil clean rebuild x2: 0 errors, 0 warnings; Code 7690, RO-data 598,
  RW-data 0, ZI-data 1032; `NUCLEO_F446RE_26121700_4A77.hex` (`4A77`) and
  `NUCLEO_F446RE_26121700_3A37.axf` (`3A37`); `CHECKSUM MATCH (content)`.
- Current settings: CubeIDE GNU11, `-O0`, `-Wall`, FPU none/soft; Keil GNU11
  (`v6Lang=6`), `Optim=1` (-O0), warning level 2, FPv4-SP-D16 hard-float,
  `vShortWch=1` (2-byte wchar). No CPACR enable exists in the repository.

### 3.2 Research decision inputs

- Strict C11 plus `-Wall -Wextra -Werror` and the shared extra warning set
  passed syntax checks for target sources on both toolchains; example cleanup
  is required first.
- Measured main sizes: CubeIDE current ~5836 B; `-Og` 4252 B, `-O2` 3900 B,
  `-Os` 3668 B. Keil Code: `-O0` 7690 B, `-O1` 4052 B, `-O2` 5072 B,
  `-Os` 3720 B, `-Oz` 3104 B.
- ST PM0214 requires CPACR CP10/CP11 full access before FP instructions;
  Cortex-M4 FPU is disabled at reset.
- Chosen policy for this task: ISO C11, shared warning-as-error set,
  CubeIDE `-Og` / Keil `-O1`, hardware single-precision FPU in both with
  CPACR enabled in `SystemInit`, Keil `wchar_t` aligned to 4 bytes, LTO off.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, research, and BR-19 baseline | Branch/plan ready; baseline and policy recorded | Done |
| P1 | FPU/ABI alignment and CPACR enablement | Both toolchains use hardware FPU and CPACR is enabled before FP use; attribute checks pass | Planned |
| P2 | ISO C11 and warning-as-error policy | Both toolchains compile all maintained sources/tests/examples with the agreed flags | Planned |
| P3 | Debuggable optimization level and LTO policy | CubeIDE `-Og`, Keil `-O1`; builds clean and sizes recorded | Planned |
| P4 | ABI details and documentation promotion | `wchar_t` aligned, enum/section behavior verified, docs/D-033 updated | Planned |
| P5 | Verification, review, audit, and closeout | Checks, review/audit, hardware confirmation, cleanup/merge evidence | Planned |

### Phase P0 — Task setup, research, and baseline

- **Objective:** establish branch, baseline, and concrete configuration policy.
- **Entry criteria:** `fix/driver-hardening` merged and tagged.
- **Work breakdown:**
  - [x] Branch and plan created; commit the plan first.
  - [x] Read plan rules, build rules, build-system docs, and research inputs.
  - [x] Run BR-19 baseline builds/checksums on unchanged tree in both toolchains.
  - [x] Record chosen policy and candidate option mapping.
- **Deliverables:** this plan, STAGES.md, baseline evidence, policy decision.
- **Evidence/verification:** section 3.1 build logs/checksums and host test output.
- **Exit criteria:** baseline recorded before any source/config edit.
- **Status:** Done — baseline recorded; plan commit follows.

### Phase P1 — FPU/ABI alignment and CPACR enablement

- **Objective:** remove the latent Keil hard-float-without-CPACR hazard and use
  hardware single-precision FPU consistently in both toolchains.
- **Entry criteria:** P0 exit criteria met.
- **Work breakdown:**
  - [ ] Record decision in decision log for hardware FPU policy and CPACR.
  - [ ] Add CPACR register definition/helper in platform driver layer and call
    FPU enable from `SystemInit()` before C runtime/main (DSB + ISB).
  - [ ] Switch CubeIDE `.cproject` FPU to `fpv4-sp-d16`, float ABI `hard`, and
    update GCC startup `.fpu` directive.
  - [ ] Keep Keil Use Single Precision/hard ABI; verify both object
    attributes.
  - [ ] Add host/target verification where practical; build both toolchains.
- **Deliverables:** platform CPACR support, updated CubeIDE FPU configuration,
  startup directive, decision record.
- **Evidence/verification:** `readelf -A`/`fromelf -s` attributes for both
  toolchains, zero-warning builds, host tests.
- **Exit criteria:** both toolchains produce VFPv4-D16/VFP-register objects and
  no FPU instruction can execute before CPACR is set.
- **Rollback:** revert FPU/CPACR changes and `.cproject`; restore prior
  software-float behavior.
- **Status:** Planned.

### Phase P2 — ISO C11 and warning-as-error policy

- **Objective:** make maintained builds follow the repository C11 standard and
  host warning policy.
- **Entry criteria:** P1 changes compile.
- **Work breakdown:**
  - [ ] Set CubeIDE language standard ISO C11 and warning flags
    (`-Wall -Wextra -Werror` plus agreed shared extra warnings).
  - [ ] Set Keil `v6Lang=5`, `MiscControls`/warning options equivalent; keep
    C++ compiler options unused.
  - [ ] Clean example warnings blocking `-Werror` on either toolchain.
  - [ ] Verify target, tests, and every example compile clean with the flags;
    document any intentional warning exclusions.
- **Deliverables:** `.cproject` and `.uvprojx` language/warning settings,
  example warning fixes, verification evidence.
- **Evidence/verification:** build logs from both toolchains for main and
  selected integration tests/examples; syntax sweep results.
- **Exit criteria:** zero warnings/errors under the shared policy for all
  maintained sources.
- **Rollback:** restore GNU11/warning options and revert example changes.
- **Status:** Planned.

### Phase P3 — Debuggable optimization and LTO policy

- **Objective:** choose and apply the agreed single-config optimization level
  without enabling unsafe fast-math or premature LTO.
- **Entry criteria:** P2 verification passes.
- **Work breakdown:**
  - [ ] Set CubeIDE optimization to `-Og`; set Keil `Optim=2` (`-O1`).
  - [ ] Keep LTO disabled and `-Ofast`/`-ffast-math` unused.
  - [ ] Record artifact sizes/checksums and update baseline comparison.
  - [ ] Confirm timing-sensitive integration test expectations and flag the
    board rerun requirement.
- **Deliverables:** optimization settings, size/checksum evidence, test impact
  note.
- **Evidence/verification:** two clean builds per toolchain with
  `CHECKSUM MATCH (content)`, size reports, host tests.
- **Exit criteria:** clean reproducible builds at `-Og`/`-O1` with no LTO.
- **Rollback:** restore `-O0`/`Optim=1` and rebuild checksums.
- **Status:** Planned.

### Phase P4 — ABI details and documentation promotion

- **Objective:** align remaining ABI details and promote durable outcomes.
- **Entry criteria:** P3 build settings verified.
- **Work breakdown:**
  - [ ] Set Keil `vShortWch=0` to align `wchar_t` to 4 bytes with CubeIDE;
    keep enum size consistent; verify attributes.
  - [ ] Confirm function/data sections + linker dead-section removal remain.
  - [ ] Update `Documents/04-build-system.md` section 7.1 and decision log
    for the implemented policy and remaining deferred items.
  - [ ] Update relevant build/README guidance.
- **Deliverables:** Keil wchar setting, updated official docs and decision
  log.
- **Evidence/verification:** object attributes, map/dead-section evidence,
  docs/link checks.
- **Exit criteria:** ABI attributes aligned and official docs match config.
- **Rollback:** restore `vShortWch=1` and previous documentation.
- **Status:** Planned.

### Phase P5 — Verification, review, audit, and closeout

- **Objective:** prove the build-config hardening and close the task cleanly.
- **Entry criteria:** P1–P4 implementation complete.
- **Work breakdown:**
  - [ ] Run host tests, Tools/build tests, logic_sr tests, style, docs, and
    whitespace checks.
  - [ ] Run `build_project.py --runs 2` for both toolchains; retain artifacts,
    sizes, and checksum match evidence.
  - [ ] Run maintainer hardware verification of `test_baseline` and
    `test_gpio` on the new artifacts; record observations.
  - [ ] Complete review/audit record; update phase statuses.
  - [ ] Commit implementation/docs with D-015 trailers; cleanup plan in a
    separate commit before merge; merge `--no-ff` after maintainer
    authorization and create authorized tags; leave branch untouched.
- **Deliverables:** verification evidence, audit record, commits, cleanup,
  merge/tag evidence.
- **Evidence/verification:** test/build logs, checksums, hardware report,
  review notes.
- **Exit criteria:** audit PASS, hardware PASS, plan removed before merge,
  branch left to user.
- **Rollback:** abort config changes on failed verification; restore prior
  configuration and rebuild baseline artifacts.
- **Status:** Planned.

## 5. Stage gates

Every phase follows: Research -> Planning -> Implement -> Review -> Audit.
Review/audit evidence is recorded in the phase and section 10; no phase is
marked Done without audit evidence.

## 6. Deliverables and acceptance criteria

Deliverables:
- Built configuration changes for CubeIDE and Keil plus CPACR support.
- Clean example warning fixes.
- Updated official build/decision documentation.
- Verification evidence and completed audit record.

Acceptance criteria:
1. Both toolchains use ISO C11 and the shared warning-as-error policy with zero
   warnings on maintained sources, tests, and examples.
2. Hardware single-precision FPU is enabled consistently and CPACR CP10/CP11
   is set before any FP instruction; no latent hard-float fault remains.
3. CubeIDE uses `-Og`, Keil uses `-O1`; LTO and `-Ofast` remain off.
4. Keil `wchar_t` is 4 bytes like CubeIDE; enum/section behavior is verified.
5. Two clean builds per toolchain pass with `CHECKSUM MATCH (content)`.
6. Host/tool/style/docs/whitespace checks pass.
7. Maintainer hardware verification passes on the new artifacts.
8. D-015 checksum trailers, separate plan cleanup commit, authorized merge and
   tags follow rules; branch is left to the user.

What must not happen:
- Adding new compiler extensions outside platform compiler abstraction.
- Changing architecture, driver behavior, or adding release profiles/LTO
  scope in this task.
- Enabling `-Ofast` or silently weakening warning policy.
- Merging the plan into `master` or deleting another task's plan/branch.

## 7. Evidence plan

- Baseline: section 3.1 (already recorded).
- Host/tool checks: `python Tools/run_host_tests.py`,
  `python -m unittest discover -s Tools/build -p 'test_*.py'`,
  `python Tools/logic_sr/test_logic_sr.py`,
  `python Tools/standards/check_c_style.py`, `python Tools/check_docs.py`,
  `git diff --check`.
- Target builds: `python Tools/build/build_project.py --runs 2`; record sizes,
  `Output/checksums.xor16`, `checksum-compare.txt`, and object attributes via
  `arm-none-eabi-readelf -A`.
- Hardware: maintainer runs `test_baseline` and `test_gpio` on the new
  artifacts; record observed results before merge.
- Closeout: D-015 checksum trailers, cleanup commit, merge `--no-ff`, tags.

## 8. Risks, rollback, and dependencies

Risks:
- Changing FPU/optimization changes ABI/artifacts/checksums and may alter
  timing-sensitive hardware test results.
- Enabling `-Werror` can break example builds until warnings are cleaned.
- Hard-float CubeIDE requires matching Newlib multilib; verified present in
  toolchain but must be confirmed by clean link.
- Byte ordering/register behavior must remain unchanged; no behavioral driver
  changes intended.

Rollback:
- Revert the build-config commits and restore prior baseline (GNU11, `-O0`,
  soft-float CubeIDE, no CPACR call) if hardware or build verification fails.

Dependencies:
- Completed driver-hardening task on master and its artifacts.
- Maintainer hardware access for final verification.
- Decision-log D-033 for the chosen build policy.

Decisions required before implementation:
- Confirm hardware FPU policy (recommended single-precision hardware FPU with
  CPACR for both toolchains) and single-config optimization policy (`-Og`/
  `-O1`).

## 9. Plan maintenance and lifecycle

- Plan is created first on branch `fix/build-config-hardening`.
- Update phase statuses at boundaries; audit record starts PENDING.
- Promote durable decisions to official docs/decision log before cleanup.
- Delete only this plan in a separate cleanup commit after audit PASS and
  maintainer approval of merge/formal close; never delete branch.
- Official files must not link to this plan.

## 10. Audit record

- Date: 2026-12-20
- Auditor: pending
- Review type: pending
- Decisions: D-032 is input; D-033 to be recorded for this policy.
- P1 FPU/CPACR evidence: pending
- P2 C11/warnings evidence: pending
- P3 optimization evidence: pending
- P4 ABI/docs evidence: pending
- Host/tool/style/docs checks: pending
- CubeIDE/Keil build evidence: pending
- Target hardware evidence: pending
- Commit/tag state: plan committed; implementation/cleanup/merge/tags pending
- Result: **PENDING**
