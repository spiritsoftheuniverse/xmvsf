# XMVSF recomp development workflow

The merged stun-bar baseline is committed native C++ source under `recomp/`.
It is not a temporary product of the old source installers. Ordinary work should
edit the existing implementation, not replay hundreds of historical migrations.

| Command | Purpose |
| --- | --- |
| `RECOMP_BUILD.bat` | Normal incremental Ninja build; uses the existing translated ROM/cache. Only falls back to initial translation if those inputs are missing. |
| `RECOMP_RUN.bat` | Launch the existing executable. No source integration or compilation. |
| `RECOMP_BUILD.bat check` | Explicit full regression checkpoint: all 23 former preflight scripts, then a normal incremental build if they pass. |
| `RECOMP_BUILD.bat repair` | Explicitly rerun the six historical integration installers, then build. Use only for an intentionally repaired/upgraded source tree; inspect git diff afterward. |
| `RECOMP_BUILD.bat refresh` | Explicit ROM translation/configuration rebuild when translation inputs or the build configuration change. |

The normal build retains dependency and ROM checks, the existing incremental
character-select FDB packer, Ninja error reporting, expected executable check,
and the existing F9 executable marker verification. It does not rerun the full
regression suite or historical source installers every time. The build cache,
local ROMs, replays and FBNeo Stable are not deleted or reset.

## Working rules

- Make targeted changes in the actual checked-in runtime implementation.
- Where an existing header has both a `recomp_port/` and `recomp/port/`
  copy, keep them synchronized in the same change; do not rely on a build
  installer to silently overwrite a newer runtime implementation.
- Run the relevant existing regression test for a modified subsystem. Use
  `check` at branch stabilization or before merging substantial changes.
  The check mode reports all failing suites and their durations rather than
  stopping at the first unrelated stale assertion.
- No new build gates, no GitHub Actions, no per-milestone wrappers or version
  pins, no deleting the warm cache. Keep build and gameplay verification separate.
- Art-only changes generally require no C++ build; if packaged source frames
  change, use the existing asset packer before launching.
- Actual Windows gameplay validation is still required for custom stages,
  HUD, training/versus ownership, palettes, audio, F9/F10 and combat mechanics.
  A successful compile is not a runtime validation.

The regression suite and repair installers are retained, not deleted. This
workflow consolidation changes no game mechanics, renderer, assets or ROM code.
