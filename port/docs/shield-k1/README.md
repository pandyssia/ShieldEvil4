# Shield Tablet (Tegra K1) performance effort: index

**Audience:** AI agents (and humans) working on this fork. Read this file first, then only the files your task needs.
**Fork:** `pandyssia/ShieldEvil4`, forked from `Andiweli/CubeEvil4-Android` at commit `dd6efc3a` (version 1.3.0).
**Goal:** make CubeEvil4 run well on the NVIDIA Shield Tablet (Tegra K1, 32-bit ARM, Android 7.0). Today it runs 10-60 fps in the first area depending on view direction and cannot hold 100% game speed (user observation, one tablet).
**Status (2026-12-22):** `master` is the working state: everything of 2026-12-16 (sections 18, 20, 21), the tuning and float shaders (22-26), and the film grain option, mipmaps at first use, draws beside the picture left out and scenery kept in graphics memory (27-29). The owner played the build of `d7fce35c` ("works great", no timings taken). Sections tagged `code-read` or `estimate` that predate the measurements are superseded where a `measured-K1` section disagrees.

## Files

| File | Read it when |
|---|---|
| [findings.md](findings.md) | You need to know why the port is slow on the K1, with evidence levels and code locations |
| [plan.md](plan.md) | You are about to implement something; what is done, what is next, the ground rules |
| [gp-thread-design.md](gp-thread-design.md) | You touch `gx_decode.cpp` or `gx_fifo.cpp`: how the layer thread works and what can go wrong |
| [k1-hardware.md](k1-hardware.md) | You need K1 facts (CPU, GPU, GL extensions, measured costs) condensed for this project |
| [decisions.md](decisions.md) | You wonder why something is out of scope (Vulkan, extras, exactness) or what the user decided |
| [agent-review.md](agent-review.md) | You want to use many small agents for code review: what worked, what did not |
| [profiling.md](profiling.md) | You want to capture a profile on the tablet or check a hypothesis |
| [nightjar-notes.md](nightjar-notes.md) | You want ideas from the other port (`st4rwhx/Resident-Evil-4-Native-Port`) |
| [reference/k1-reference.md](reference/k1-reference.md) | Full K1 measurement reference supplied by the user (K1Bench app, 36 KB; open one section at a time) |
| [reference/k1-agent-rules.md](reference/k1-agent-rules.md) | Review rules and evidence levels from the user's K1 guideline set |
| [reference/k1_lint.py](reference/k1_lint.py) | Static linter for K1 pitfalls: `python3 port/docs/shield-k1/reference/k1_lint.py --root . --format text` |

## Rules that still apply (from the root `CLAUDE.md`, which is authoritative)

- Do not modify `src/` or `include/`. Port changes go through `port/tools/whole_prepare.py`, replacement headers in `port/whole/include/`, or small checked patches in `port/whole/patches/` (each patch is listed in `port/docs/whole-program-status.md`).
- No game files or disc images in the repo.
- Commit messages in English. In-app text, error reports and file names in English.
- The project owner of upstream does not program and answers in German; the fork owner writes English. Reply in the language the person writes in.
- Device tests use the existing scripts (`port/scripts/test-core-app.ps1`, `port/tools/android_profile.py`) and the ADB lock in `port/docs/adb-coordination.md`. Those scripts were written for a Windows PC plus a Retroid, not a Shield; expect to adapt them.
- A milestone counts as done only when its test actually ran. Say plainly what was not tested.

## Evidence levels used in these notes

| Tag | Meaning |
|---|---|
| `measured-K1` | Measured on a Shield Tablet (user's K1Bench data in `reference/`) |
| `measured-game` | Used in `reference/` only: this port's own tablet measurements (findings.md), as general lessons for other projects |
| `measured-other` | Measured on another device by upstream (numbers in `port/docs/whole-program-status.md`, `leistungsprofil-plan.md`) |
| `code-read` | Read in the source; behavior inferred, not run |
| `nightjar` | Reported by the Nightjar port's own docs, on a Galaxy S5+ |
| `estimate` | Reasoned arithmetic or heuristic |
| `unverified` | Needs a measurement on the K1 before anyone relies on it |

## Open items (as of 2026-12-22)

1. Kept scenery and left-out draws (sections 28, 29): no numbers yet from a fight, through doors, with the 60 FPS in-between pictures, or at a fixed processor clock.
2. Profile on the tablet with matching symbols. The NEON work of section 21 is untimed, and most of `libre4_platform.so`'s time is still unnamed.
3. The village fight and r104 are limited by the render thread, r106 by the GPU (sections 19, 20).
4. Grain the owner sees: the game has its own film grain, now a menu option (section 27); whether that is what they see is open.
5. Before the layer thread is used on any other device: core placement and the performance hint do not know about it, and `coreCpuUs` times it instead of the game thread.
6. Releases: the name is "ShieldEvil4" (decisions.md D18). Notes go in `port/android-decomp/docs/releases/shieldevil4-<version>.md`; bump `versionName` and `versionCode` in `port/android-decomp/app/build.gradle`.

7. Play-test the float shaders (section 25): fog, water, fire, menus, movies. A colour that looks wrong: compare with `RE4_GX_TEV_FLOAT=0`.
8. Next ideas: fewer draw commands, smaller vertices. Done: unchanging scenery kept in GPU memory (29). Ruled out by measurement: compressed textures (24), draw order and discard (25), a hand-tuned copy loop (23).

## Branches

| Branch | What it holds |
|---|---|
| `master` | the working state |
| `shield-grain-mips` | merged into `master` (2026-12-22): sections 27, 28 and 29 |
| `shield-tuning`, `shield-float-shaders` | merged into `master` (2026-12-22): sections 22, 23 and 25, 26 |
| `shield-dxt-test`, `shield-shader-test` | test switches behind sections 24 and 25, not to be merged |
| `shield-loops` | merged into `master` (2026-12-16) |
| `shield-slow-log`, `shield-mip-test`, `shield-filter-menu`, `shield-mip-thread` | steps of the work of 2026-12-16, all contained in `master` |
| `shield-gp-thread` | the layer thread's test build (switches every 30 s, logs each half) |
| `shield-gx-putpath` | the overlap measurement (`RE4_GX_MEASURE`) |
| `shield-gx-null-test` | the layer switched off on a timer (`RE4_GX_NULL`) |
| `shield-k1-docs` | early notes, all merged |

The three test branches are records of how the numbers were taken and are not to be merged.
