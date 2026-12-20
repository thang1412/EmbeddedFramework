# Stage Gates — STM32F446RE Build-Config Hardening

This task follows [../../rules/team-loop.md](../../rules/team-loop.md) and
[../../rules/build-rules.md](../../rules/build-rules.md).

## 1. Lifecycle

```text
Task start -> Research -> Baseline -> Plan -> Implement -> Review -> Audit
                                                    -> Plan cleanup -> Merge (no-ff)
```

Branch: `fix/build-config-hardening`. Plan cleanup is a separate commit before
merge; branch deletion is left to the user.

## 2. Stage requirements

| Stage       | Required output | Evidence |
| ----------- | --------------- | -------- |
| Task start  | Plan committed first; branch created | Plan commit |
| Research    | Current config, option mapping, empirical size/warning data, FPU/CPACR findings | Research notes in plan/official docs |
| Baseline    | Unchanged tree builds in both toolchains | BR-19 baseline build logs/checksums |
| Planning    | Phases, policy, risks, verification/rollback defined | This plan |
| Implement   | CPACR/FPU, C11/warnings, optimization, wchar, docs | Source/config diffs, example warning fixes |
| Review      | Findings resolved/deferred; layer/status/ABI checks | Review evidence, object attribute checks |
| Audit       | Acceptance criteria verified with evidence | Audit record |
| Plan cleanup | Only this plan deleted on task branch before merge | Cleanup commit |
| Merge       | `--no-ff` merge after maintainer authorization | Merge commit and authorized tags |

## 3. Audit criteria

1. Both maintained toolchains use ISO C11 and the shared warning-as-error
   policy with zero warnings on maintained sources, tests, and examples.
2. Hardware single-precision FPU is enabled consistently; CPACR CP10/CP11 is
   enabled before any FP instruction can execute.
3. CubeIDE uses `-Og`, Keil uses `-O1`; LTO and `-Ofast` remain off.
4. Keil `wchar_t` matches CubeIDE's 4-byte width; enum/section behavior is
   verified.
5. Host/tool/style/docs/whitespace checks pass.
6. Two clean builds per toolchain pass with `CHECKSUM MATCH (content)` and
   artifacts/sizes are recorded.
7. Maintainer hardware verification of `test_baseline` (CubeIDE capture) and
   `test_gpio` passes on the new artifacts; Keil board capture and example
   hardware execution remain recorded coverage notes/deferrals.
8. D-015 checksum trailers, plan cleanup, merge, and authorized tags follow
   rules; branch is left to the user.
