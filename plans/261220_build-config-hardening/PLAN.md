# STM32F446RE Build-Config Hardening Task Plan

- **Plan ID:** `261220_build-config-hardening`
- **Task:** Standardize the maintained STM32F446RE CubeIDE and Keil compiler/linker configuration for embedded C11 and remove the FPU/ABI inconsistency.
- **Status:** Audit PASS — P1–P4 complete; board verification recorded; examples hardware deferred; commits, plan cleanup, merge, and tags pending maintainer authorization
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
- Stability experiments applied: `-fno-strict-aliasing` in both toolchains
  (sizes unchanged, clean builds), mandatory T7 float smoke check in
  `test_baseline` (VFP instructions verified in emitted object), CubeIDE
  workspace `.location` validation and `--require-clean` build-runner checks
  with unit tests.
- Hardware/T7 root-cause finding: CubeIDE `.cproject` source entries omitted
  `Platform/STM32/STM32F4/STM32F446RE/System`. The GCC startup's weak
  `SystemInit` reference therefore linked as a no-op (`nop.w`), CPACR stayed
  disabled, and the first T7 FP instruction faulted to `Default_Handler` after
  T5 completed. The System source entry was added, and a regression test now
  checks both wrappers compile the platform System source.

## 4. Phase plan

| Phase | Objective | Exit gate | Status |
| ----- | --------- | --------- | ------ |
| P0 | Task setup, research, and BR-19 baseline | Branch/plan ready; baseline and policy recorded | Done |
| P1 | FPU/ABI alignment and CPACR enablement | Both toolchains use hardware FPU and CPACR is enabled before FP use; attribute checks pass | Done (audit PASS) |
| P2 | ISO C11 and warning-as-error policy | Both toolchains compile all maintained sources/tests/examples with the agreed flags | Done (audit PASS) |
| P3 | Debuggable optimization level and LTO policy | CubeIDE `-Og`, Keil `-O1`; builds clean and sizes recorded | Done (audit PASS) |
| P4 | ABI details and documentation promotion | `wchar_t` aligned, enum/section behavior verified, docs/D-033 updated | Done (audit PASS) |
| P5 | Verification, review, audit, and closeout | Checks, review/audit, hardware confirmation, cleanup/merge evidence | In progress (audit PASS; commits/cleanup/merge/tags pending) |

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
  - [x] Record decision in decision log for hardware FPU policy and CPACR
    (D-033).
  - [x] Add CPACR register definition/helper in platform driver layer and call
    FPU enable from `SystemInit()` before C runtime/main (DSB + ISB); host
    builds guard the ARM-only write.
  - [x] Switch CubeIDE `.cproject` FPU to `fpv4-sp-d16`, float ABI `hard`, and
    update GCC startup `.fpu` directive.
  - [x] Keep Keil Use Single Precision/hard ABI; verify both object
    attributes: VFPv4-D16, VFP registers, wchar 4, enum small.
  - [x] Add mandatory T7 FPU smoke check to `test_baseline.c` and docs; build
    both toolchains with 0 errors/0 warnings.
- **Deliverables:** platform CPACR support, updated CubeIDE FPU configuration,
  startup directive, decision record.
- **Evidence/verification:** `readelf -A`/`fromelf -s` attributes for both
  toolchains, zero-warning builds, host tests.
- **Exit criteria:** both toolchains produce VFPv4-D16/VFP-register objects and
  no FPU instruction can execute before CPACR is set.
- **Rollback:** revert FPU/CPACR changes and `.cproject`; restore prior
  software-float behavior.
- **Status:** Done — audit PASS; T7 FPU check passed on board (CubeIDE capture `test_baseline_passed.sr`).

### Phase P2 — ISO C11 and warning-as-error policy

- **Objective:** make maintained builds follow the repository C11 standard and
  host warning policy.
- **Entry criteria:** P1 changes compile.
- **Work breakdown:**
  - [x] Set CubeIDE language standard ISO C11 and warning flags
    (`-Wall -Wextra -Werror` plus agreed shared extra warnings).
  - [x] Set Keil `v6Lang=5`, `MiscControls`/warning options equivalent; keep
    C++ compiler options unused.
  - [x] Clean example warnings blocking `-Werror` on either toolchain
    (`static` internal helpers, remove unreachable returns, portable printf
    cast, const-safe casts).
  - [x] Verify target, integration tests, and every example compile clean with
    the flags; document intentional deferred warnings.
- **Deliverables:** `.cproject` and `.uvprojx` language/warning settings,
  example warning fixes, verification evidence.
- **Evidence/verification:** build logs from both toolchains for main and
  selected integration tests/examples; syntax sweep results.
- **Exit criteria:** zero warnings/errors under the shared policy for all
  maintained sources.
- **Rollback:** restore GNU11/warning options and revert example changes.
- **Status:** Done — audit PASS; all 9 examples compile to objects under final flags in both toolchains; target/tests build 0 errors/0 warnings.

### Phase P3 — Debuggable optimization and LTO policy

- **Objective:** choose and apply the agreed single-config optimization level
  without enabling unsafe fast-math or premature LTO.
- **Entry criteria:** P2 verification passes.
- **Work breakdown:**
  - [x] Set CubeIDE optimization to `-Og`; set Keil `Optim=2` (`-O1`).
  - [x] Keep LTO disabled and `-Ofast`/`-ffast-math` unused.
  - [x] Record artifact sizes/checksums and update baseline comparison.
  - [x] Confirm timing-sensitive integration test expectations and flag the
    board rerun requirement.
- **Deliverables:** optimization settings, size/checksum evidence, test impact
  note.
- **Evidence/verification:** two clean builds per toolchain with
  `CHECKSUM MATCH (content)`, size reports, host tests.
- **Exit criteria:** clean reproducible builds at `-Og`/`-O1` with no LTO.
- **Rollback:** restore `-O0`/`Optim=1` and rebuild checksums.
- **Status:** Done — audit PASS; CubeIDE text 4280 B (includes SystemInit/CPACR), Keil Code 4084 B; checksum match; board tests passed.

### Phase P4 — ABI details and documentation promotion

- **Objective:** align remaining ABI details and promote durable outcomes.
- **Entry criteria:** P3 build settings verified.
- **Work breakdown:**
  - [x] Set Keil `vShortWch=0` to align `wchar_t` to 4 bytes with CubeIDE;
    keep enum size consistent; verify attributes.
  - [x] Confirm section behavior and document toolchain difference (CubeIDE
    per-function/data sections + `--gc-sections`; Keil `OneElfS=0`, no
    per-function sections, armlink removes unused whole sections/objects).
  - [x] Add conservative `-fno-strict-aliasing` to both toolchains; final
    sizes recorded above.
  - [x] Update `Documents/04-build-system.md` section 7.1 and D-033 for the
    implemented policy and remaining deferred items.
  - [x] Update build README guidance for workspace path validation and
    `--require-clean`.
- **Deliverables:** Keil wchar setting, updated official docs and decision
  log.
- **Evidence/verification:** object attributes, map/dead-section evidence,
  docs/link checks.
- **Exit criteria:** ABI attributes aligned and official docs match config.
- **Rollback:** restore `vShortWch=1` and previous documentation.
- **Status:** Done — audit PASS; ABI attributes aligned; Keil section behavior documented accurately; docs/D-033 updated.

### Phase P5 — Verification, review, audit, and closeout

- **Objective:** prove the build-config hardening and close the task cleanly.
- **Entry criteria:** P1–P4 implementation complete.
- **Work breakdown:**
  - [x] Run host tests, Tools/build tests, logic_sr tests, style, docs, and
    whitespace checks (8/8 host, 50 Tools/build, 19 logic_sr, 71 style files
    0 violations, 62 docs/277 links, whitespace clean).
  - [x] Run `build_project.py --runs 2` for both toolchains; final main build
    0 errors/0 warnings, `CHECKSUM MATCH (content)`:
    CubeIDE `3A40`/`41BD` (text 4280, data 0, bss 1568); Keil `414E`/`E334`
    (Code 4084, RO 508, RW 0, ZI 1032). `test_baseline` builds `4975`/`1DC7`
    (CubeIDE) and `7A08`/`AC68` (Keil), with VFP instructions emitted for T7;
    after the System-source fix its ELF contains `SystemInit`/`SCB_FPUEnable`
    and `Reset_Handler` branches to `SystemInit`.
    `test_gpio` builds cleanly under the final flags too: CubeIDE
    `4338`/`4248` and Keil `4130`/`2ABB` (single run each; main artifacts
    restored and rebuilt x2 above).
  - [x] Maintainer hardware verification of `test_baseline` (including T7 FPU
    smoke) passed on the fixed CubeIDE artifact; capture
    `Projects/NUCLEO_F446RE/CubeIDE/Debug/LogicAnalyze/test_baseline_passed.sr`
    (2026-12-20).
  - [x] Maintainer hardware verification of `test_gpio` passed on the new
    build-configuration artifacts (maintainer report, 2026-12-20).
  - [ ] Hardware execution of the remaining examples is deferred by the
    maintainer until after ESP32-S3 development because the I2C slave hardware
    is unavailable. Compile/syntax verification in both toolchains is the
    current evidence for those examples; this is an accepted deferral, not a
    hardware PASS.
  - [x] Complete review/audit record; update phase statuses (separate
    review-agent pass reported no blockers; minor/nit findings resolved and
    recorded in the audit record).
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
- **Status:** In progress — audit PASS; board checks and examples deferral recorded; authorized commits, plan cleanup, merge, and tags pending.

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
7. Maintainer hardware verification of the CubeIDE `test_baseline` artifact
   (including T7) and `test_gpio` passed; Keil hardware execution is not
   separately recorded (Keil build and ELF CPACR path are verified), and
   hardware execution of the remaining examples is explicitly deferred until
   after ESP32-S3 development (compile-to-object verification remains their
   evidence).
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
  artifacts; both passed (2026-12-20; baseline capture saved). Hardware testing
  of the remaining examples is deferred by the maintainer until after ESP32-S3
  development; compile/syntax checks remain their current evidence.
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
- Auditor: solo self-review (developer) plus separate review-agent pass;
  human independent review not performed
- Review type: independent review-agent pass (separate context) + solo
  self-review; no blocker findings. Minor/nit findings resolved: Keil warning
  docs now record `wLevel=2` (`-Weverything` with Keil default suppressions)
  plus explicit `-Wextra -Werror` extras; Keil section docs now record
  `OneElfS=0` and whole-section/object removal instead of per-function parity;
  stale-workspace validation now compares the decoded `.location` path exactly
  and rejects missing/incomplete `.location`; missing `git` becomes a clean
  `ValueError`; bench report template includes T7; hardware evidence and
  toolchain coverage are stated precisely below.
- Decisions: D-032 is input; D-033 recorded for this policy (including
  `-fno-strict-aliasing`, T7 FPU smoke check, and build-runner stability
  checks).
- P1 FPU/CPACR evidence: SCB CPACR definitions/helper + `SystemInit()` call
  with DSB/ISB; ARM-only guard keeps host build clean; CubeIDE FPU/float-ABI
  and GCC startup `.fpu fpv4-sp-d16` set. Hardware T7 run initially faulted in
  CubeIDE to `Default_Handler`; root cause was the missing platform System
  source entry in `.cproject` (weak `SystemInit` linked as `nop.w`). Added
  `Platform/STM32/STM32F4/STM32F446RE/System` to CubeIDE source entries and a
  regression test; rebuilt ELF now shows `Reset_Handler` calling `SystemInit`
  -> `SCB_FPUEnable` -> CPACR `0xE000ED88 |= 0xF00000` + DSB/ISB in both
  toolchains. Attributes VFPv4-D16 / VFP registers. Hardware FPU execution
  passed on the maintainer retest of the fixed CubeIDE artifact (T7 PASS;
  capture saved). Residual coverage note: no separate Keil board capture was
  recorded; Keil build and ELF CPACR sequence are verified.
- P2 C11/warnings evidence: CubeIDE `isoC11`, warnings all/extra/error plus
  shared extra flags; Keil `v6Lang=5`, warning level 2 (`-Weverything` with
  Keil default suppressions) plus explicit `-Wextra -Werror` and shared extra
  flags; examples cleaned and all 9 compile to objects with final flags in
  both GCC and ARMClang (0 warnings/errors), plus temporary Keil project builds
  0/0; target and integration tests build 0/0.
- P3 optimization evidence: CubeIDE `-Og`, Keil `Optim=2` (-O1); LTO/`-Ofast`
  disabled; final sizes CubeIDE text 4280 B (includes SystemInit/CPACR),
  Keil Code 4084 B; two-run `CHECKSUM MATCH (content)` in both toolchains.
- P4 ABI/docs evidence: Keil `vShortWch=0`; attributes both wchar 4 / enum
  small; section behavior verified and accurately documented (CubeIDE
  per-function/data sections + `--gc-sections`; Keil `OneElfS=0`, armlink
  whole-section/object removal); `Documents/04` §7.1 and D-033 updated; build
  README updated for workspace/clean checks.
- Host/tool/style/docs checks: 8/8 host tests; 51 Tools/build tests; 19
  logic_sr tests; 71 C files 0 style violations; 62 docs/277 links 0 broken;
  `git diff --check` clean.
- CubeIDE/Keil build evidence: final main CubeIDE `3A40`/`41BD`, Keil
  `414E`/`E334`, both second-run `CHECKSUM MATCH (content)`; `test_baseline`
  `4975`/`1DC7` and `7A08`/`AC68` (VFP instructions present; CubeIDE ELF now
  links SystemInit/SCB_FPUEnable); `test_gpio` `4338`/`4248` and
  `4130`/`2ABB`. Active source restored to
  `Projects/NUCLEO_F446RE/Src/main.c`.
- Target hardware evidence: maintainer run found CubeIDE T7/FPU fault after
  T5 button press (`Default_Handler`); root cause fixed as above. Maintainer
  retest of the fixed `test_baseline` CubeIDE artifact passed; capture saved at
  `Projects/NUCLEO_F446RE/CubeIDE/Debug/LogicAnalyze/test_baseline_passed.sr`.
  `test_gpio` also passed on the new build-configuration artifacts (maintainer
  report, 2026-12-20; toolchain not recorded). No separate Keil board capture
  is recorded; examples hardware execution is deferred by the maintainer until
  after ESP32-S3 development (missing I2C slave hardware).
- Commit/tag state: plan committed (`38bf5b7`); implementation/docs
  uncommitted; cleanup/merge/tags pending maintainer authorization.
- Result: **PASS** — technical work and review/audit complete; residual Keil
  board-capture coverage gap and deferred example hardware are recorded, and
  authorized commits/cleanup/merge/tags remain.
