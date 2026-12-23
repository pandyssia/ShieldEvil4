# Plan: K1 performance work

Findings and evidence: [findings.md](findings.md). Scope decisions: [decisions.md](decisions.md). Target: a steady 30 fps (full game speed; the game logic runs at 30 Hz).

## Where it stands (2026-12-22)

The GX layer is on a second core (findings.md section 18, [gp-thread-design.md](gp-thread-design.md)). Since then: a `slow:` log line, mipmaps for game textures, menu changes and NEON loops (sections 20, 21), float shaders (25, 26), mipmaps at first use (27), draws beside the picture left out (28) and scenery kept in graphics memory (29), all in `master`.

## Next

1. Play-test further (list in [README.md](README.md), "Open items").
2. Profile with matching symbols; read the `slow:` lines of play reports.
3. Only then choose among PGO, Cortex-A15 tuning and the ideas below.

## Remaining ideas

Savings are estimates for the game thread, not measurements.

| Idea | Expected | Risk or condition |
|---|---|---|
| Defer the two frame-end `GXDrawDone` waits into the next picture's logic | up to the 4-5 ms the game thread now waits | the layer then reads memory the game is already rewriting (water grids are not double-buffered) |
| Distance and occlusion culling per display list, before decoding; draws beside the picture are left out already, in the renderer (section 28) (depth readback exists: `SnapshotDepth`) | scene dependent | pop-in; the owner asked for culling (decisions.md D5) |
| Name the hot spots with a matching-symbols profile, then NEON or hardware math on those | unknown | none |
| Classify the Tegra K1 in `PerfProfile.java` as a weak GPU | settings only | low |
| GPU-driven submission with compute culling | unknown; the largest rewrite | only if submission still dominates a profile |

Counted on the lake (findings.md section 27): 16-18 % of the draws lie beside the picture and can go without any visible change;
those of up to 16 x 16 pixels are another 18-21 %. The first kind is left out now (section 28): 2.5 ms less for the render thread.

Unchanging scenery is kept in graphics memory (section 29, default on the Shield). Open: a test in a fight, through doors,
with the 60 FPS in-between pictures, and at a fixed processor clock.

Tried without gain: reuse of converted vertices checked by hash (`RE4_GX_REUSE=1`, sections 10, 11) and a ring mapping without the coherent bit (section 15). Dropped: replacing the SDK's GX functions, packing the vertex format.

60 fps is not a goal. It means interpolated pictures with the render path inside 16.7 ms, which needs much more than the above (`estimate`).

## Ground rules

1. **Measure first.** Do not claim a gain without before and after numbers from the tablet.
2. **Gate on the device** (`Build.DEVICE` `shieldtablet` today), so other devices behave as upstream.
3. **Exactness may be relaxed on the K1 only** (decisions.md D1), by targeted changes, never a blanket `-ffast-math`.
4. **Do not touch `src/` or `include/`.** Use `port/tools/whole_prepare.py`, `port/whole/include/`, `port/whole/patches/`; record each patch in `port/docs/whole-program-status.md`.
5. Small, separately revertible commits; push after each step (root `CLAUDE.md`).

## Results

| Stage | Change | Scene | Before | After | Date | Commit |
|---|---|---|---|---|---|---|
| 1 | Vertex ring on by default (`CoreMenu.vertexRing`, gated on `Build.DEVICE` = `shieldtablet`) | r11b benchmark, 2x | 24.6 fps (ring off) | 29.4 fps (ring on) | 2026-12-12 | `fcd0df86` |
| 0 | Sound thread busy loop on 32-bit Android 7 fixed (`CoreAudio.track`) | r100 | `AudioTrack` thread about 95 % of a core | 0.1 % | 2026-12-12 | `54bdbb24` |
| 1 | Two vertex helpers by default (`CoreActivity`) | r100, 145k vertices, 2x | game thread 28.3 ms | 24.7 ms | 2026-12-12 | `e2586769` |
| 4 | Reuse of converted vertices (`RE4_GX_REUSE=1`) | r100, 153k vertices | about 26 ms (scaled from 24.7 ms) | 27.2 ms, no gain, left off | 2026-12-12 | `57e77a51` |
| 1 | 32-bit core built for VFPv4, so `fmaf` is in hardware | r100, lighter view | game "models" 3.0-3.1 ms | 1.4 ms | 2026-12-12 | `24c9d505` |
| 2 | Ring mapped without the coherent bit | r100 | copy 4.4 ms for 5.0 MB | 4.6 ms for 5.3 MB, no gain, removed | 2026-12-12 | `08004d82` |
| 0 | Cost of the GX layer above command reading (`RE4_GX_NULL`, test branch) | r100, 150k vertices | game thread 58-60 M cycles a picture | 34-35 M with it off: 9-11 ms at 2.2 GHz | 2026-12-14 | `db950a36` |
| - | Faster command put path (`gx_fifo.cpp`) | heavy r100 views | not comparable | saving not established (section 17) | 2026-12-14 | `cec1b92e` |
| - | GX layer on its own thread | r100, 174k vertices | game thread 23.0-24.8 ms a frame | 11.0 ms, plus 4.0-4.8 ms waiting | 2026-12-14 | `c3bdd469` |
| - | Shader preparation remembered (section 22) | start | 35 s of one core | 0.1 s | 2026-12-22 | `shield-tuning` |
| - | Vertex copy shared with a helper, shader lookup (section 23) | r11b | not comparable (two runs) | render thread 4-9 % less | 2026-12-22 | `shield-tuning` |
| - | CMPR textures as DXT1 (section 24) | r11b | GPU 31.9 ms | 31.4 ms, not worth it | 2026-12-22 | `shield-dxt-test` |
| - | TEV in floats (section 25) | r11b | GPU 32.0 ms | 27.0 ms | 2026-12-22 | `shield-float-shaders` |

The "Stage" numbers refer to the plan of 2026-12-12 (0 baseline, 1 configuration, 2 CPU hotspots, 3 culling, 4 decode cache, 5 GPU-driven).
