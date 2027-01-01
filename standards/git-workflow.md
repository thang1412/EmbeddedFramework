# Git Workflow

- **Applies to:** Every change in the repository
- **Related:** [../Documents/06-development-workflow.md](../Documents/06-development-workflow.md),
  [../rules/team-loop.md](../rules/team-loop.md),
  [../rules/build-rules.md](../rules/build-rules.md)

## 1. Branch model

- **Trunk:** `master` is the stable branch and must always build.
  - The repository is currently on the bootstrap branch `Initial`; it is merged
    into `master`, which remains the trunk (D-014).
- **Work branches** are short-lived and branch from the trunk:
  - `feature/<topic>` — new capability.
  - `fix/<topic>` — defect fix.
  - `refactor/<topic>` — behavior-preserving restructuring.
  - `docs/<topic>` — documentation only.
  - `test/<topic>` — test-only change.
- At task start, create the task branch (or record a documented no-branch
  exception) and a detailed task plan under `plans/`. Record the branch name in
  the plan. The plan is scoped to that task; do not edit or delete another
  task's plan.
- Commit the plan first. Implementation commits follow it. A flat checklist or
  roadmap is not a valid task plan; use the plan template under `plans/`.
- Use lowercase, hyphenated topics: `feature/gpio-hal`, `fix/uart-timeout`.
- After audit PASS and before merging the task branch into the trunk (or when
  formally closed without a merge), delete only that task's plan in a separate
  cleanup commit on the task branch. The plan must not enter the trunk. Branch
  deletion is the user's decision; automation must not delete branches.
- Long-running divergence from the trunk is a defect; rebase or merge the trunk
  regularly.

### Merge commits

- Integrate a task branch into `master` with `--no-ff`; do not fast-forward a
  task branch into the trunk.
- Merge subject: `chore(repo): merge <source> into <target>`.
- Merge body states the task, audit/close status, and any conflict resolution.
- The merge commit is the integration record; the task plan is closed and
  removed in a separate cleanup commit on the task branch before the merge.
- Merge only after the pre-merge verification gate in section 5 passes on the
  exact task-branch HEAD to be merged.

## 2. Commit messages

Use Conventional Commits:

```text
<type>(<scope>): <summary>

<body>

<footer>
```

### 2.1 Types

| Type       | Use for                                                        |
| ---------- | -------------------------------------------------------------- |
| `feat`     | New capability visible to another layer or product             |
| `fix`      | Bug fix                                                        |
| `refactor` | Behavior-preserving restructuring                              |
| `docs`     | Documentation only                                             |
| `test`     | Tests or test infrastructure                                   |
| `build`    | Build system, toolchain, CMake, IDE project files              |
| `ci`       | CI/CD configuration                                            |
| `perf`     | Performance improvement with no behavior change                |
| `chore`    | Repository maintenance (imports, moves, ignores)               |
| `revert`   | Revert of a previous commit                                    |

### 2.2 Scopes

Use the layer or area touched:

`common`, `hal`, `dev`, `mng`, `app`, `platform-stm32f4`, `platform-stm32g4`,
`platform-esp32s3`, `bsp-nucleo-f446re`, `project-nucleo-f446re`, `tests`,
`tools`, `docs`, `build`, `ci`, `repo`.

One scope per commit when possible. If a commit genuinely spans scopes, split
it.

### 2.3 Summary

- Imperative mood: "add", not "added" or "adds".
- Lowercase after the colon.
- No trailing period.
- Maximum 72 characters.
- Describe the result, not the struggle: `feat(hal): add GPIO interface`, not
  `feat(hal): spent hours fighting headers`.

### 2.4 Body and footer

Use a body when the reason is not obvious:

- What changed and why.
- Behavior that must be preserved.
- Hardware tested and how.
- Known limitations or follow-up work.

Wrap the body at 72 columns. Reference issues in the footer
(`Refs: #12`, `Closes: #12`). A breaking change uses `!` in the type/scope and a
`BREAKING CHANGE:` footer:

```text
refactor(hal)!: change GPIO pin identity type

BREAKING CHANGE: HAL_GPIO_Pin_t now contains port/pin fields and all
backends and fakes must be updated in the same change.
```

### 2.5 Checksum trailers

A commit that changes code or maintained build configuration adds one checksum
trailer per maintained toolchain:

```text
Checksum: cubeide NUCLEO_F446RE_26121700_340B.hex xor16=340B
Checksum: keil NUCLEO_F446RE_26121700_064B.hex xor16=064B
```

Generate the values from the `Output/checksums.xor16` and `build-info.json`
produced by the per-MCU `Build_<MCU>.bat` after a clean build. Documentation-only
and comment-only commits do not need a checksum trailer. Never copy a checksum
from another build or invent one; if the build cannot run, record the blocker.

## 3. Atomic commits

A commit contains one logical change. Keep these separate:

1. Mechanical moves/renames (no behavior change).
2. Behavior-preserving refactor.
3. Functional change.
4. Tests for the functional change.
5. Documentation updates that are not required to compile.
6. Build-file updates.

For a module, the expected sequence is:

```text
chore(platform-stm32f4): import GPIO driver baseline
refactor(platform-stm32f4): normalize GPIO driver API
feat(hal): add GPIO interface
feat(platform-stm32f4): implement GPIO HAL backend
feat(bsp-nucleo-f446re): add LED and button pin map
feat(dev): add LED and button devices
test(dev-led): cover init and write behavior with fake GPIO
docs(hal): record GPIO configuration decision
```

Rules:

- Do not mix a move with a behavior change; `git log --follow` and review
  become unreliable.
- Do not commit generated build output, binaries, logs, or IDE-local files.
- Do not commit secrets, credentials, or machine-specific paths.
- Every commit should build on its own when feasible. At minimum, every merge
  to the trunk must build and pass tests.

## 4. Tags

| Tag                | Meaning                                                     |
| ------------------ | ----------------------------------------------------------- |
| `driver-baseline`  | Last behavior-preserving STM32F446RE driver import          |
| `v0.x.y`           | Framework milestone/release tag after M4 and later          |
| `<ARTIFACT_BASE>_<MODEL_VERSION>_<KEIL_HEX_XOR16>` | Per-project modelversion checksum tag on a merge commit (D-017) |
| `hw/<board>-<date>`| Optional hardware verification snapshot (avoid if possible) |

Tags are annotated (`git tag -a`) and include a one-line reason. Do not move or
reuse a published tag.

Every merge into `master` creates its tag on the merge commit after the merge
completes. The tag message contains the same content-checksum evidence required
for code commits, generated from the merged source. For each maintained project
whose Keil `modelversion_checksum` (`<MODEL_VERSION>_<KEIL_HEX_XOR16>`)
changed since its previous project tag, that merge also creates one annotated
project tag `<ARTIFACT_BASE>_<MODEL_VERSION>_<KEIL_HEX_XOR16>` (current
example `NUCLEO_F446RE_26121700_064B`) on the merge commit (D-017). Keil is the
canonical tag authority; CubeIDE is verification evidence only and does not
create a separate project tag:

```text
Baseline: <merge-commit-sha>
Checksum: cubeide NUCLEO_F446RE_26121700_340B.hex xor16=340B
Checksum: keil NUCLEO_F446RE_26121700_064B.hex xor16=064B
```

Tag creation still requires maintainer authorization. A merge without a
maintainer-approved tag is not a completed milestone.

## 5. Merge and review

- Preserve atomic commits: use a merge commit or rebase-merge for multi-commit
  branches.
- Squash only when the branch is one logical change and the individual commits
  add no review value.
- Do not force-push a shared branch. Rebase your own unpushed work freely.
- Do not rewrite history on the trunk.
- A review approves the change, not the author. Reviewers check the checklist
  in [../Documents/06-development-workflow.md](../Documents/06-development-workflow.md#7-review-checklist).

### Pre-merge verification gate

Merging a task branch into `master` requires both local and remote verification
on the exact task-branch HEAD commit to be merged (BR-20, TL-08):

1. **Local verification:** run all required static/Python checks, host
   CMake/CTest, maintained target builds with the two-run checksum gate, and
   hardware verification when target behavior changed. Record real outputs and
   checksums in the task plan.
2. **Remote CI on the task branch:** when remote CI is configured and branch
   push is authorized, push the task branch and wait until every required
   GitHub Actions job on the exact task-branch HEAD commit completes with
   success. Record the run ID/URL and job results. If the plan-cleanup commit or
   a review-fix commit changes the branch HEAD, push again and wait for remote
   success on that new exact HEAD.
3. **Then merge:** only after local and remote verification pass, merge the task
   branch with `--no-ff` and push `master`. Never merge into `master` first and
   use the master push as the first remote CI run; master CI is post-merge
   confirmation, not a substitute.
4. **Failure:** fix on the task branch, repeat local verification, push, and
   wait for remote success again. Do not bypass, disable, or weaken checks.
5. **Local-only/offline exception:** if remote CI is unavailable or branch push
   is not authorized, record remote status as not run/blocked in the plan and
   obtain explicit maintainer waiver before merging; never claim remote CI
   passed without an actual successful workflow run.

### Pre-merge / formal close cleanup

Before merging the task branch (or after maintainer-approved formal close is
recorded when no merge is used):

1. Promote durable decisions and requirements to official docs or the decision
   log.
2. Delete only the plan directory created for this task in a separate cleanup
   commit on the task branch; the plan must not enter the trunk. If commits are
   not authorized, record the pending cleanup commit.
3. Do not delete another task's plan.
4. Do not delete the branch. The user decides whether and when to remove it.

A task is not fully closed until its plan is cleaned up, unless the user
explicitly says to keep it. See [../rules/plan-rules.md](../rules/plan-rules.md)
and [../rules/team-loop.md](../rules/team-loop.md).

### Pull request checklist

- [ ] Summary states what changed and why.
- [ ] Layer boundaries respected; no forbidden include or type leak.
- [ ] Builds in every maintained environment.
- [ ] Baseline build was verified before any edit under `Platform/`,
      `Framework/`, or `Projects/` (BR-19).
- [ ] Host tests pass; target behavior verified on hardware when relevant.
- [ ] Tests added or updated.
- [ ] Rules and standards followed; no unexplained exception.
- [ ] Task branch and task plan exist and are scoped to this task.
- [ ] Team-loop research, planning, review, and audit evidence recorded.
- [ ] Docs and decision log updated.
- [ ] Checksum/manifest evidence recorded when firmware artifacts change.
- [ ] Local verification passed on the exact task-branch HEAD to be merged
      (static/Python checks, host CTest, maintained builds/checksum gate,
      hardware when relevant).
- [ ] Remote CI passed on the exact task-branch HEAD to be merged (including
      plan-cleanup commit) **before** merge; run ID/URL recorded, or explicit
      maintainer local-only waiver recorded.
- [ ] Pre-merge/formal-close plan deletion is recorded or explicitly deferred
      by the user.
- [ ] No secrets, binaries, or local paths.
- [ ] Commit messages accurate and atomic.

## 6. Working with existing driver code

- Add driver files in a `chore` commit with file moves and minimal include-path edits.
- Tag the baseline before refactoring.
- Refactor in separate commits, module by module.
- Use `git log --follow` when reviewing moved files.
- Do not reformat an entire existing file in the same commit as a behavior change.
  Reformat as its own mechanical commit if needed.

## 7. Repository hygiene

- `.gitignore`, `.gitattributes`, and `.editorconfig` are shared project files;
  changes to them affect everyone and require review.
- Do not change global Git configuration as part of a project change.
- Keep line endings as defined in `.gitattributes`.
- Do not commit `.vscode/`, `.idea/`, `.claude/settings.local.json`, or other
  local environment files.
- Large binaries belong in a release/artifact store, not in Git history.
