# 06 — Development Workflow

- **Status:** Accepted baseline
- **Scope:** How a module is imported, refactored, tested, reviewed, and merged
- **Related:** [../rules/team-loop.md](../rules/team-loop.md),
  [../standards/git-workflow.md](../standards/git-workflow.md),
  [../rules/README.md](../rules/README.md)

## 1. Principles

1. **Move first, refactor second.** Imported driver code is moved with minimal
   edits, proven on hardware, then refactored. A move commit must not mix in
   behavior changes.
2. **One module at a time.** Finish a module through target verification before
   starting the next. A half-refactored RCC plus a new GPIO backend is not
   progress.
3. **Keep the board runnable.** Every milestone must leave a build that can be
   flashed and observed. No long-lived broken main.
4. **Small, reviewable commits.** One logical change per commit. Separate
   mechanical moves, API refactors, HAL additions, and test additions.
5. **Document decisions when they are made.** Architecture-changing choices go
   into
   [Architecture/05-architectural-decisions.md](Architecture/05-architectural-decisions.md)
   in the same change set.
6. **No silent behavior changes.** If a refactor changes timing, defaults, or
   error behavior, that is a functional change and must be called out and
   tested.
7. **Verify the baseline before editing.** Before modifying code or build
   configuration under `Platform/`, `Framework/`, or `Projects/`, build the
   affected maintained project(s) in each maintained toolchain on the unchanged
   tree, confirm the baseline result and checksums, and record them (BR-19). A
   failing baseline is a blocker, not a state to edit over.

### 1.1 Team loop (mandatory)

Every non-trivial task passes research → planning → implement → review →
audit. The stage requirements and evidence are defined in
[../rules/team-loop.md](../rules/team-loop.md). A plan may add phase-specific
gates in its own documents; those gates may be stricter, never looser.
Documentation-only changes may use the fast path. Architecture, HAL,
bootloader, and CI changes may not. Task start and pre-merge plan cleanup are
always mandatory; see [../rules/plan-rules.md](../rules/plan-rules.md).

## 2. Branch and commit flow

- Start from the trunk. The bootstrap branch `Initial` is merged into `master`;
  `master` is the stable trunk (D-014).
- At task start, create the task branch (or record a documented no-branch
  exception) and a detailed task plan under `plans/` using the plan template in
  that directory. Include phases with
  entry/exit criteria, work breakdown, evidence, risks, and stage gates. Commit
  the plan first; implementation commits follow. The plan belongs to this task;
  do not edit or delete another task's plan.
- Use a short-lived branch:
  - `feature/<topic>` — new capability.
  - `fix/<topic>` — defect fix.
  - `refactor/<topic>` — behavior-preserving restructuring.
  - `docs/<topic>` — documentation only.
  - `test/<topic>` — test infrastructure or test-only changes.
- Commit format and examples:
  [../standards/git-workflow.md](../standards/git-workflow.md).
- The branch must build and pass local tests before merge. Target builds are
  verified on hardware when the change touches platform code.
- Before merging into `master`, the exact task-branch HEAD to be merged
  (including the plan-cleanup commit) must also pass remote GitHub Actions CI
  when remote CI is configured and branch push is authorized. Push the task
  branch and wait for every required workflow job on that HEAD to succeed; do
  not merge into `master` first and use the master push as the first remote CI
  run. A local-only/offline merge without a remote run requires an explicit
  maintainer waiver recorded in the task plan. See BR-20 and TL-08 in
  [../rules/build-rules.md](../rules/build-rules.md) and
  [../rules/team-loop.md](../rules/team-loop.md).
- After audit PASS and before merging the task branch (or when formally closed
  without a merge), delete only that task's plan in a separate cleanup commit
  on the task branch; the plan must not enter the trunk. If commits are not
  authorized, record the pending cleanup commit. Do not delete branches; branch
  deletion is the user's decision.

## 3. Driver intake (M1)

The first workflow is special: importing the existing STM32F446RE code.

### 3.1 Collect

1. Receive the source project: driver and device-header sources, startup files,
   linker scripts, runtime files, project files, and examples.
2. Copy it into a scratch location. Do not work directly in the source folder.
3. Record the compiler/IDE version, board revision, and exact commit/archive
   name of the input code.

### 3.2 Inventory

For each module, record:

- Files and public functions.
- Dependencies on CMSIS, other drivers, and generated CubeMX code.
- Custom modifications compared with stock STM32Cube code.
- Whether it is polling, interrupt-driven, DMA-driven, or mixed.
- Known bugs, workarounds, and board-specific assumptions.
- Existing examples that exercise it.

Store the inventory in the active plan's driver inventory record until the
module is refactored. Do not start rewriting before the inventory is complete.

### 3.3 Import

1. Move register-level drivers into
   `Platform/STM32/STM32F4/STM32F446RE/Driver/{Inc,Src}`.
2. Move startup/linker files into the compiler/toolchain subdirectories of the
   MCU, and runtime into the matching runtime directory. Import CMSIS into
   `Platform/CMSIS/` only when it is actually required and recorded in
   `Platform/THIRD_PARTY.md`.
3. Keep file contents and behavior unchanged in the move commit. Fix only
   include paths that are required because of the new location.
4. Make the CubeIDE project reference the shared tree rather than a copy.
5. Build, flash, and run the baseline examples.
6. Prove the move is behavior-preserving with file diffs, content comparison,
   and a successful build. `git log --follow` is a history aid, not sufficient
   evidence by itself.

### 3.4 Freeze the baseline

- After maintainer authorization and a passed audit, tag the commit
  `driver-baseline`. If commits or tags are not authorized, record the commit
  grouping and tag plan in the active task plan.
- Record the build commands and baseline evidence in the active plan's
  baseline record.
- Only now start the module workflow below.

## 4. Module workflow

Every peripheral module follows the same eight steps. A step is complete only
when its output exists.

### Inspect the existing driver code

- Map public API, call sites, and state.
- Identify hidden dependencies on generated code or board pins.
- Decide what is reusable and what should be replaced.

Output: a short inventory entry and a list of behavior that must be preserved.

### Check the reference manual and datasheet

- Confirm register semantics, clock requirements, errata, and reset values.
- Do not trust old comments blindly; verify against the current silicon
  revision.
- Record any errata workaround that must survive the refactor.

Output: notes in the module README or the corresponding design document.

### Refactor the driver API

- Keep register-level code in `Platform/`.
- Remove framework types from the driver and vendor types from the framework.
- Normalize error returns, blocking behavior, and naming at the boundary.
- Do not change observable behavior in a pure refactor; split functional fixes
  into their own commits.

Output: a driver that compiles under the platform build, with its public header
free of framework dependencies.

### Design the HAL interface

- Add `Framework/Inc/hal/hal_<periph>.h` only if the peripheral is portable.
- Define ops, handle, status behavior, ownership, and ISR/blocking contract.
- Model multiple instances from the start.
- Review the interface before writing the backend. (See
  [Architecture/02-hardware-abstraction.md](Architecture/02-hardware-abstraction.md)
  and [../standards/hal-api-standard.md](../standards/hal-api-standard.md).)

Output: a reviewed interface and, if applicable, a fake ops table for tests.

### Implement the backend

- Add `Platform/**/HAL/<mcu>_hal_<periph>.c`.
- Translate portable requests into driver calls.
- For operations the backend cannot implement, leave the ops entry NULL
  (dispatch returns `FW_STATUS_NOT_SUPPORTED`) or provide a stub that returns
  `FW_STATUS_NOT_SUPPORTED`. Never return success.
- Validate context and parameters; never assume the caller checked them.
- Do not add device or application logic to the backend.

Output: an ops table exported for the composition root and a backend that
compiles with warnings enabled.

### Target verification

- Build with the maintained target build (CubeIDE now; Keil during the target
  transition; CMake STM32 build at M4-C or later).
- Flash the NUCLEO-F446RE.
- Verify observable behavior with the example or a temporary test application.
- Exercise error paths where safe (invalid pin, unsupported mode, bus error).
- Record what was measured and with which tool (LED observation, logic
  analyzer, oscilloscope, serial log).

Output: a hardware verification note in the commit message or module README.

### Host unit tests and fakes

- Add a fake ops table for the HAL.
- Test device logic and protocol logic without hardware.
- Cover invalid parameters and status propagation.
- Tests must be deterministic: no sleeps, no wall-clock time, no target-only
  headers.
- If logic is inherently hardware-dependent, state why and rely on target
  integration tests instead.

Output: tests under `Tests/Unit/` (and host-only driver tests under
`Tests/Platform/`), runnable with CTest via `ctest --preset host
--output-on-failure` after `cmake --preset host` and `cmake --build --preset
host`.

### Document, commit, review

- Update the module documentation, HAL design notes, and the active plan's phase
  document.
- Add a decision-log entry if the interface or a rule changed.
- Group changes into logical slices (move, refactor, HAL, backend, BSP, device,
  tests, docs). Create commits only when the maintainer authorizes them;
  otherwise record the planned commit grouping.
- Tag only with explicit authorization and after audit passes.
- Open a review/pull request using the checklist in section 7.

Output: a merged module with a green build and a clear history.

## 5. Hardware verification checklist

- [ ] Clean build succeeds with the maintained toolchain and no new warnings.
- [ ] Firmware flashes and boots from reset.
- [ ] The expected LED/button/UART/scope behavior is observable.
- [ ] Timing-sensitive behavior is measured, not guessed.
- [ ] Error paths return the documented status; no hang or silent success.
- [ ] Debugger detach and power cycle leave the board in a sane state.
- [ ] No test-only or debug-only code remains in production sources.
- [ ] The change is tested on the actual board revision named in the commit.

## 6. Host test checklist

- [ ] Framework code builds on the host without target headers.
- [ ] Fake HAL tables are used instead of conditional compilation.
- [ ] Tests cover normal flow, boundary values, and invalid parameters.
- [ ] Status propagation is asserted; errors are not ignored.
- [ ] No sleeps, delays, or hardware access.
- [ ] The suite runs from a clean build directory.

## 7. Review checklist

Every change is reviewed against:

- [ ] Dependency direction: no forbidden include or type leak.
- [ ] HAL contract completeness: every ops entry implemented or explicitly
      unsupported.
- [ ] Status handling: every fallible call checked; no silent failure.
- [ ] ISR/task context documented and correct.
- [ ] No dynamic allocation, hidden global state, or blocking call in ISR.
- [ ] Naming, formatting (`clang-format`), and header guards.
- [ ] Public headers self-contained.
- [ ] Tests added or updated; they fail before the fix and pass after.
- [ ] Build files updated in every maintained environment.
- [ ] Docs and decision log updated.
- [ ] Task branch and task plan exist and are scoped to this task.
- [ ] Team-loop review evidence recorded; audit evidence exists for the task.
- [ ] Local verification passed and remote CI on the exact task-branch HEAD
      to be merged succeeded before merge (run ID/URL recorded), or explicit
      maintainer-waived local-only exception is recorded.
- [ ] Pre-merge/formal-close plan deletion is recorded or explicitly deferred
      by the user.
- [ ] Commit history is logical and the subject lines are accurate.

## 8. Definition of done

A module is not done because it compiles; it is done when it compiles, runs on
the target, has the agreed tests, respects the rules, and is documented. The
active plan may add phase-specific acceptance items and evidence requirements.

## 9. Porting a new MCU

1. Create `Platform/<FAMILY>/<MCU>/` with the standard layout.
2. Integrate CMSIS/vendor SDK and startup code.
3. Import or implement the register-level drivers.
4. Implement each supported HAL backend.
5. Create `BSP/<BOARD>/` for the physical board.
6. Create `Projects/<PRODUCT>/` with a `Src/` composition root and build files.
7. Reuse Application, Manager, Device, and HAL interfaces unchanged.
8. Record every framework change the port required; those changes are
   architecture feedback, not routine porting work.

## 10. Debt and exceptions

- Temporary debt is allowed only when it is explicit: record what, why, and
  when it will be removed.
- A style exception for third-party code ends when that module is
  refactored.
- Architecture exceptions require a decision-log entry and an end milestone.
- Never let an exception become invisible by leaving it only in a chat or a
  code comment.
