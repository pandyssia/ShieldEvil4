# Findings: why CubeEvil4 runs poorly on the Tegra K1

Evidence tags are defined in [README.md](README.md). Paths are relative to the repo root.
**Measured since (2026-12-14):** section 16 puts the GX layer above command reading at 9-11 ms of the game thread's 25-27 ms,
and section 18 moves the layer to its own thread. Sections 1-6 are the analysis from before; sections 7 on are measurements in order.

**Bottom line (`estimate`):** the K1 is mainly **CPU-bound**, not GPU-bound. The port emulates the GameCube's graphics processor (GP) in software on the CPU every frame. The K1's four Cortex-A15 cores are fast enough for the game logic but not for logic plus that emulation plus the GL driver calls. The Kepler GPU is probably not the limit at low resolution.

## 1. How a frame is produced (architecture, `code-read`)

1. The whole game (`src/` minus `src/lib` platform parts) is compiled natively (ARM32 on the K1). The platform layer (GX, VI, OS, DVD, PAD, AX, CARD, ARAM, CRI) is re-implemented in `port/whole/runtime/`.
2. The SDK GX library from `src/lib/` still writes a **GX FIFO** (the GameCube's command stream).
3. `port/whole/runtime/gx_decode.cpp` is a software GP: it parses the FIFO, decodes display lists, converts vertices (`convertVertices`) and produces `Re4GxChunk` batches.
4. A render thread (`port/android-decomp/app/src/main/cpp/gx_gl.cpp`, `gx_core.cpp`, `gx_gl_shader.cpp`) turns chunks into GLES3 calls. A Vulkan path (`gx_vk.cpp`) also exists but is out of scope for the K1 (decisions.md).
5. The ARM32 core needs MEM1 at fixed address `0x80000000`. If ART's heap occupies that range, `core_mode.cpp` falls back to a separate core process with IPC (`port/docs/32bit-kernprozess.md`). Which path the Shield takes is `unverified`.
6. Game logic is locked at 30 Hz. A late frame therefore means game speed below 100%, which is what the user saw. 60 fps mode (`port/docs/60fps-plan.md`) only interpolates draw positions; logic stays at 30 Hz.

## 2. Ranked causes (all `code-read`/`estimate` unless stated)

Written before any tablet measurement. Since then: cause 1 was tried and gave no gain (sections 10, 11); cause 4 is changed to 2 helpers (section 9); the `fmaf` part of cause 6 is done (section 15); cause 10 did not happen (section 7). Found by measuring and not listed here: the AudioTrack busy loop (section 8) and the ring upload (section 7).

| # | Cause | Evidence and location |
|---|---|---|
| 1 | **Every frame is re-decoded from scratch.** About 135,000 vertices per frame in busy scenes, mostly identical to the previous frame. No cross-frame cache. | `measured-other`: r10f game thread 28-30 ms with 19-21 ms drawing and 135k vertices on 3 helpers (`docs/whole-program-status.md`). `code-read`: no cache in `gx_decode.cpp`. Nightjar built one (nightjar-notes.md). |
| 2 | **Per-draw bookkeeping dominates.** Port cost per draw is 14-35 us versus the K1 driver's raw 0.45-0.83 us per draw. | `measured-other`: 29.8 ms render-thread CPU for 862 draws on Mali-G52 vs 12 ms for 873 on Adreno 642L. `measured-K1`: GL draw 0.45 us (0.83 us with uniform update). Gap means state, uniforms, texture binds, shader-variant lookup in the port. |
| 3 | **Shader program switches.** One `#version 300 es` shader per TEV/state key, so many draws switch programs. | `code-read`: `gx_gl_shader.cpp`. `measured-K1`: program switch 7.7-8.7 us; program-binary load 0.2-0.35 ms vs 7.5-13.6 ms cold compile. |
| 4 | **Too few vertex helper threads for the K1.** `defaultWorkers()` is `hardware_concurrency() - 3`, capped at 3, so 4 cores yield **1** helper. `RE4_GX_THREADS=N` overrides it. | `code-read`: `port/whole/runtime/gx_decode.cpp:1560`. Best value for the K1 is `unverified` (try 0, 1, 2). Four threads compete for four cores: game, vertex helper, render, audio. |
| 5 | **Math not using hardware.** Scalar-C replacements for SDK vector assembly (paired singles) and fdlibm software `sqrtf`/`sin`/`cos`. | `code-read`. Cortex-A15 has hardware `vsqrt`; NEON helps float loops 3-5x (`measured-K1`, but that benchmark used `-ffast-math`, which this project must not use blindly). |
| 6 | **Compiler flags leave K1 speed unused.** `-O2`, no `-mcpu`/`-mfpu`, `-ffp-contract=off`. Hardware `sdiv` needs `-mcpu=cortex-a15` (7.7x for integer division, `measured-K1`). `-mfpu=neon-vfpv4` gained 14-29% on float kernels (`measured-K1`), but fused multiply-add (`vfma`) is blocked while `-ffp-contract=off` is set. | `port/whole/CMakeLists.txt:61,168`. `port/tools/whole_build_android.sh` (`ANDROID_PLATFORM=android-21`). |
| 7 | **CPU clocks sag under a periodic load.** At 60 Hz periodic load the K1 ran ~1.2-1.5 GHz; 14 ms of work took 23.8 ms. | `measured-K1`. |
| 8 | **Android 7 has no performance hint.** `APerformanceHint` is Android 13+, looked up with `dlsym` in `port/whole/runtime/re4_cpu_info.h:1015`, so on the Shield the "hold higher clocks" and performance-core options silently do nothing. | `code-read`. |
| 9 | **No occlusion or distance culling.** The game already frustum-culls (`src/game/geometry.cpp`, `trans_ot.cpp` `ExecOt`). It draws everything inside the frustum, including things hidden behind rock or walls. | `measured-other`: in the worst r10f direction view distance "Short" cut draws 16% and "None" cut 65%, with identical frames (hidden behind a rock). r10f worst direction: 747 draws, 88k triangles, versus 234-418 draws in other directions. |
| 10 | **K1 gets the wrong profile.** In `PerfProfile.java` "NVIDIA Tegra K1" matches neither `WEAK_GPU` nor `STRONG_GPU`, so `benchTop` is 8 (auto-scaling starts at 4x) and the guess is `Bench(4,2)`. `cpuWeak` is false because 2218 MHz exceeds the 2100 MHz limit. `lowMemory` (<2800 MB) selects the Low profile on a 2 GB Shield. Net result: the K1 probably starts with settings meant for a stronger GPU. | `code-read`: `port/android-decomp/app/src/main/java/com/ast/re4decomp/PerfProfile.java:108-120`. |

## 3. Hypotheses I held and then dropped (do not re-investigate without new evidence)

- *Slow "map per block" uniform upload:* wrong. `GL_EXT_buffer_storage` exists on the K1, so persistent mapping is used (`gx_gl.cpp`).
- *Core hot-unplug gives zero workers:* wrong. All four cores stayed online in the user's tests.
- *ETC2 decode slow on Kepler:* wrong. ETC2 sampled faster than RGBA8 (`measured-K1`).
- *Core pinning harms:* moot. With identical cores `KeepOffSlowCores` leaves placement to Android (`re4_cpu_info.h`).
- *Vulkan would help:* wrong. Vulkan on the K1 is 1.0.24 with four device extensions and shader ALU about 35% slower than GL (`measured-K1`).
- *The game does no culling:* wrong, see cause 9.
- *Nightjar has a working ubershader:* wrong. `runtime/assets/tev_uber.fs` is a stub; its real path generates per-config shaders.

## 4. Other repo observations

- `gx_gl.cpp` uses a per-chunk `glBufferData` upload in `UploadChunk` because `vertexRing` is off by default (`code-read`). A persistent-mapped ring is possible on the K1 and is a candidate small win (`unverified`).
- An async PBO depth readback already exists (`SnapshotDepth`/`DeliverDepth`, `kDepthWidth` x `kDepthHeight`). It is a possible source for occlusion culling (plan.md, "Remaining ideas").
- `glFinish` appears only in env-gated debug timing (`RE4_GX_COPY_TIME`). `GxCore::Split` timers are sampled since 1.2.2, so clock reads are not per draw.
- Own-buffer MSAA is used on the K1 because `EXT_multisampled_render_to_texture` is absent (`measured-K1`: 4x MSAA costs about +2.9 ms at native resolution).
- `gx_vk.cpp` lines 983 and 5150 use `timestampPeriod`. The K1 reports 3 ns but the real value is about 2.606 ns, so Vulkan GPU times are overstated by about 15%. Irrelevant while Vulkan is out of scope.
- A previous Shield crash (version 1.1.3, Android 7 API issue) is already fixed (`Android7Test.java`, `CoreActivity.java:4764`).
- K1 lint on this repo (`reference/k1_lint.py`): 0 errors, 164 warnings, 2,226 notices. 2,203 notices are K1-VK-010 (`double` in decompiled game code and fdlibm), which is noise. Warning counts by rule: K1-GL-003 102, K1-GL-004 30, K1-VK-003 15, K1-GL-002 11, K1-CPU-002 11, K1-VK-005 4, K1-VK-008 4, K1-CPU-003 3, K1-VK-007 2, K1-VK-006 2, K1-CPU-004 2, K1-GL-005 1. The hits I inspected in the render path were test-only, one-shot, async-PBO, runtime-checked or Vulkan-only. **Not inspected:** the `glReadPixels` and `glFinish` hits in `core_mode.cpp` and `android_bridge.cpp`.

## 5. Estimated gain (`estimate`, not measured)

About 1.5-2.5x on the worst views, best case about 3x, if causes 1-6 are all addressed. Locked 30 fps is plausible in most places. 60 fps is realistic only in light scenes. Sanity check: Nightjar, on a comparable CPU class (Galaxy S5+, Krait 450), still sits at 12-17 fps in the first village area after extensive work (nightjar-notes.md). Treat any promise beyond 30 fps as unproven until a K1 profile exists.

## 6. Why a GameCube-class budget is not met (`nightjar`, `estimate`)

Nightjar measured about 49 Mcycles (game thread) + 74 Mcycles (render thread) per frame, against a GameCube-equivalent budget of about 16 Mcycles. The GameCube's graphics chip did geometry transform, lighting, texture environment and rasterization in fixed-function hardware; the port must reproduce all of that on CPU plus GL. The K1's GPU is more capable than the GameCube's, but the work between "game wrote a command" and "GL draw issued" has no hardware help.

## 7. First tablet measurements (`measured-K1`, 2026-12-12, app 1.3.2, built by GitHub Actions)

The app's own benchmark (r11b, lake dock, rotating view, GLES), one run each. Game pictures a second:

| Scale | Ring off, first run (~1.7 GHz) | Ring on (~2.2 GHz) | Ring off, control (~2.2 GHz) |
|---|---|---|---|
| 4x | 9.9 | 9.9 | 9.9 |
| 3x | 16.5 | 16.4 | 16.8 |
| 2.5x | 17.4 | 23.4 | 21.8 |
| 2x | 20.2 | 29.4 (stable) | 24.6 |
| 1.5x | 23.2 | not run | 29.2 (stable) |
| 1x | 19.8 | not run | not run |

- About 750 draws a frame. Render thread CPU: 26-28 ms ring on, 30-42 ms ring off. Vertex upload: 6-7 ms on, 15-21 ms off at 2x-3x. This was the largest single render-thread cost, so section 4's "candidate small win" understated it.
- At 3x and above the GPU is the limit (54-96 ms a frame).
- At 2x with the ring on: GPU 27 ms, game thread 29 ms of CPU (budget 33.4 ms).
- CPU clock: the first run sat at 1734 MHz for most of it, the later runs at 2091-2218 MHz. Cause unknown (charging state and temperature were not recorded). Compare runs only at matching clocks.
- The benchmark's result for the K1 came out as the Low profile, so cause 10 in section 2 (profile too strong) did not happen.
- Core mode: in the app's process. One vertex helper thread.
- **Not covered:** the benchmark averages a rotating view. The owner reports that some view directions run much slower in play. Those have not been measured; measure them before judging 30 fps reached.
- Visual correctness with the ring on has not been confirmed by the owner.

## 8. Android 7 AudioTrack thread burns a core (`measured-K1` + `code-read`, 2026-12-12)

- Measured: the framework thread named `AudioTrack` used 95-100% of a core in play (utime, almost no stime). A larger AudioTrack buffer (2744 instead of 1368 frames) did not change it. Its stack: `AudioTrackThread::threadLoop` > `pthread_cond_timedwait_relative_np` > `clock_gettime`.
- Cause (AOSP `android-7.0.0_r1`): for a write-mode track `processAudioBuffer()` returns `NS_WHENEVER`, `threadLoop` turns it into `INT64_MAX` ns, `Condition::waitRelative` truncates the seconds to a 32-bit `time_t` (633437444), and bionic's `now + 633437444` overflows, so the wait times out at once, every time.
- Workaround: `setPositionNotificationPeriod` in `CoreAudio.track()` (API < 26), which makes `processAudioBuffer()` return a finite time. **Verified on the tablet (2026-12-12):** the thread went from about 95% to 0.1% of a core in the same r100 view (about 142-145k vertices). Game thread CPU (about 28 ms) and vertex conversion (about 20 ms) did not change, so this did not by itself fix the slowdown. Generic to 32-bit Android 7; a candidate for upstream.

## 9. One against two vertex helper threads (`measured-K1`, 2026-12-12)

Same r100 view (about 145k vertices), 2x, vertex ring on, one 40 s sample each, `RE4_GX_THREADS=2` against the default of 1.

| | 1 helper | 2 helpers |
|---|---|---|
| Game thread CPU per chunk | 28.3 ms | 24.7 ms |
| Game thread idle per chunk | 3.1 ms | 6.8 ms |
| Vertex batches per chunk | 20.4 ms | 19.6-19.8 ms |
| Thread load (game, render, helpers) | 85, 58, 52 % | 74, 56, 40 + 40 % |
| Render thread CPU / GPU | 17.6 / 18 ms | 17.2 / 18 ms |

About 3.5 ms more headroom on the game thread. Not tested: long play, heat, other rooms. The tablet was at 2.1-2.2 GHz; battery 36-38 C in both.

Two helpers are now the default on the Shield Tablet (`CoreActivity`, `Build.DEVICE` "shieldtablet").

## 10. Reuse of converted vertices, first measurement (`measured-K1`, 2026-12-12, `54c9779b`)

Slow r100 view, 2 helpers. `RE4_GX_REUSE=2` (check) over a walk in the first area: 0 lists differed. `RE4_GX_REUSE=1`, user saw no glitches.

| | Reuse off (section 9) | Reuse on |
|---|---|---|
| List vertices replayed | - | 132k of 145k (91 %) |
| Vertex batches per chunk (all threads) | 19.6-19.8 ms | 7.8 ms |
| Game thread CPU per chunk | 24.7 ms | **28.8 ms (worse)** |
| Game thread idle per chunk | 6.8 ms | 2.6 ms |

The check costs the game thread more than it saves there: it hashes about 2.6 MB per picture (list bytes and array parts) on that thread. Stays off by default. Next idea: do the check on the helper threads, or a much faster (NEON) hash. Single samples; views match only roughly.

## 11. Reuse with the check on the helper threads (`measured-K1`, 2026-12-12, `57e77a51`)

Slow r100 view (slightly heavier: 153k vertices), 2 helpers, `RE4_GX_REUSE=1`; the check mode before it found 0 differing lists.

- 92 % of list vertices replayed, but the vertex batches took 18.5 ms (7.8 ms in section 10, when the core thread did the check). The check costs about what the conversion saved; waiting for another thread's check counts into that time too.
- Game thread CPU 27.2 ms per chunk, idle 4.2 ms: no better than without reuse (24.7 ms at 145k vertices, so about 26 ms at this view).

Conclusion: reuse as built gives no gain on the K1. It stays off (`RE4_GX_REUSE` unset). A version that pays would have to skip the copy and the upload too (kept in GPU buffers), or check far more cheaply. The game thread's time is not yet broken down by function; profile it before further work.

## 12. First function-level profile of the game thread (`measured-K1`, 2026-12-12, `57e77a51`)

`simpleperf record -e cpu-clock -f 2000`, 30 s, slow r100 view, reuse off, 2 helpers. The NDK/AOSP 32-bit `simpleperf` runs under `run-as` after `setprop security.perf_harden 0` (no DWARF call chains on this device).

Game thread, about 26 ms per picture (1 % is about 0.26 ms): `libre4_platform.so` 65 %, `libre4_main.so` (the game's own code) 19 %, `libm.so` 8 %, `libc.so` 6 %, kernel 2 %.

- `fmaf` alone is 7.0 %: the core is built for VFPv3, so the explicit `fmaf` calls of patches 0020/0021 (paired singles) go to bionic's software version. The K1 has VFPv4: `-mfpu=neon-vfpv4` would give the same results in one instruction (`-ffp-contract=off` is already set).
- Named command feed and decode: `re4gx::drain` 6.0 %, `re4gx::feed` 2.7 %, the FIFO vector's insert 2.5 %, `re4_gx_put_*` 3 %.
- Several hot addresses of `libre4_platform.so` have no name in the installed (stripped) libraries; the build's symbols artifact is needed to name them.

## 13. The same profile, other threads (`measured-K1`, 2026-12-12)

- Render thread (about 20 ms of CPU per picture): `memcpy` 28 %, Tegra GL driver 33 %, kernel 12 %, the app's renderer 13 %. The vertex ring copies each chunk's vertices once more (`gx_gl.cpp`, `memcpy(vring.map + vtxBase, chunk.vertices, ...)`); vertices are all floats (position and normal 12 bytes each, 8 per texture coordinate).
- Vertex helper threads: 94 % in `libre4_platform.so`; two addresses 8 bytes apart take 27 %. Unnamed without symbols; probably the workers' 300 us spin wait (`unverified`).

## 14. Vertex copy and format (`code-read`, 2026-12-12)

- The float vertex layout is read by offset in several places of `gx_core.cpp` (merging, figure shadows, uv lookups) and by both backends' attribute setup. Positions and texture coordinates need floats or a per-draw scale, so packing only the normals would save about a fifth, at the price of touching all of those.
- First tried instead: `RE4_GX_RING_FLUSH=1` maps the vertex and index rings without the coherent bit and flushes each write. A log line every 600 chunks gives the size and time of the copy. Result in section 15: no gain.

## 15. VFPv4 and the ring mapping (`measured-K1`, 2026-12-12, `f260d502`)

Slow r100 view (lighter this time: 129-137k vertices), 2 helpers, reuse off.

- VFPv4: the game's "models" time fell from 3.0-3.1 to 1.4 ms per picture. Game thread 22.1 ms CPU with 9.3 ms idle (it was 28-30 ms with under 1 ms idle at the start of the day, at about 150k vertices, so not all of that is comparable). Longest picture 35 ms.
- Ring copy: about 5 MB a picture at 1.1 GB/s, 4.4-4.6 ms of the render thread. `RE4_GX_RING_FLUSH=1` (no coherent bit, flushed by hand) gave the same rate; the switch was removed again. About 35 bytes a vertex on average.

## 16. What the GX layer costs the game thread (`measured-K1`, 2026-12-14, branch `shield-gx-null-test`, `db950a36`)

`RE4_GX_NULL`: after a lead-in, 30 s with the layer's work above reading the command stream switched off (no draw
converted, no texture or state sent; commands still read, registers kept), 30 s on, six times. Slow r100 view,
150k vertices, not moving.

| Half | Game thread a picture | Clock | Cycles (ms x MHz) |
|---|---|---|---|
| layer on (6 halves) | 26.3-26.9 ms | 2218 MHz | 58.3-59.7 M |
| layer off (6 halves) | 15.9-25.2 ms | 1349-2120 MHz | 33.6-34.8 M |
| after the test, layer on, steady | 24.6 ms | 2218 MHz | 54.6 M |

- With the layer off the CPU clock falls, so the milliseconds mislead (the app's own "3.6 ms difference" line is
  wrong); compare cycles. The layer above byte reading is 20-25 M cycles, **9-11 ms a picture at 2.2 GHz**, about 40 %
  of the game thread. It includes any slowing from the render and helper threads being busy at the same time.
- Byte reading and register tracking stay in the "off" figure, so the whole layer is more than that.
- Pictures over 40 ms: 30-43 of 809 in each "on" half, 0-2 when off. But the steady run after the test had none
  (longest 35-39 ms over 600 pictures), so those came with the switching and are not the owner's hesitation.
- The "on" halves ran about 2 ms slower than the steady run after the test; cause unknown.
- Result: above the 6 ms that was the condition for moving the layer to its own thread (go).

## 17. Overlap a GP thread could use, and the slow pictures in play (`measured-K1`, 2026-12-14, `shield-gx-putpath` `37633df3`)

Faster put path in; a 1 ms sampler on the game thread (`RE4_GX_MEASURE`). Standing still in a heavy r100 view
(186k vertices), then about two minutes of play.

| A picture, game thread | Standing | Playing |
|---|---|---|
| While drawing: in the GX layer | 13.2-13.6 ms | 12.3-15.5 ms |
| While drawing: in the game's own code | 10.7-11.4 ms | 10.7-11.8 ms |
| Before drawing (logic) | 2.3-2.5 ms | 2.5-2.9 ms |
| Processor time | 24.7-25.6 ms | 22.1-26.0 ms |
| Upper bound of side-by-side work | 10.7-11.4 ms | 10.7-11.8 ms |
| Pictures over 40 ms, of 600 | 1-7 | 36-67 (longest 81 ms) |

- The slowdown the owner noticed is now captured: in play 6-11 % of pictures are late, with the game thread the
  limit (0.1-0.3 ms waiting for the renderer).
- The bound is well above the 4 ms condition for building the GP thread. It is a bound: hand-over costs, waits and
  contention for four cores come off it. "Running" samples include ready-to-run.
- 2 draw-done and 2 token signals a picture; 14-22 KB of host-order lists hashed a picture (small; left as it is).
- Put path: no lost-stream or unknown-command lines. Its saving is **not** established: no run at the same view.
  Indication only: 186k vertices cost 24.7-25.6 ms, against 24.6 ms for 151k vertices before (section 16).

## 18. The GX layer on its own thread (`measured-K1`, 2026-12-14, `shield-gp-thread` `6020df0e`)

Built as in `gp-thread-design.md` (strict: the game thread waits at GXDrawDone, patch 0281), switched off and on
every 30 s (`RE4_GX_GPTHREAD=2`). A five-minute run, no crash, no lost-stream line, no shader error.

The "pictures" of the `GX thread:` log lines are screen refreshes (VIFlush), two to a game frame; times below are
doubled to a game frame.

| Standing view, 174k vertices, per 33.4 ms game frame | One thread | Layer thread on |
|---|---|---|
| Game thread, processor time | 23.0-24.8 ms | 11.0 ms |
| Game thread waiting for the layer | 0 | 4.0-4.8 ms |
| Layer thread, processor time | - | 11.8-12.4 ms |

- **About 8-9 ms of every game frame freed** on the thread that limits the game.
- In play (scenes not identical between halves): 20 s windows with the thread on ran at 33.4-33.5 ms a frame, without
  it 34.6-34.7 ms; gaps over 40 ms between refreshes per half: 2 with, 23 and 27 without.
- First build (`59d0da85`) died at the first switch: `drain()` rewound and compacted `gFifo.w`, by then the game
  thread's write position in a queue piece. Fixed in `6020df0e`.
- Not reviewed by a second reader (the owner skipped it).
- On `master` since `c3bdd469` with the test code removed and the thread always on; `hintChunk()`, skipped in this
  test build, runs again there. Core placement still does not include the layer thread (no effect on the K1's four
  equal cores). That build has not been run on the tablet yet.

## 19. First play session on the layer-thread build: village fight (`measured-K1`, 2026-12-15)

Source: the owner's error report `cubeevil4-report-20261215-165544.zip` (app 1.3.2-core), session 16:32-16:56,
log lines only (no profile). The report names no commit; `c3bdd469` is assumed. `GX thread: the layer on its own
thread` is in the log. Dynamic resolution at 1.5x, 1 sample, 16:9; view distance set to Normal (100 %) from 16:37.

- No crash in the session. Startup, menus and the change from r100 to the village (r101) went through with the
  thread on. Audio: no blocks lost.
- **Village arrival, about 16:46:50-16:47:30, below full speed.** 10 s windows had 227-260 new pictures (full: 300),
  up to 43 % of intervals more than 2 ms off 33.3 ms.
- In that stretch: about 900-1070 draws a picture; game thread `frame:` line 16:47:24 logic 8.1 + drawing 18.0 +
  frame end 12.6 ms, waiting 2.7 ms. `GX core:` 41.3 ms a chunk, 19.4 ms processor time, 4.5 ms waiting for the
  renderer. **Render thread: 33 ms of processor time a chunk** (16:47:04, 16:47:16), GPU about 20-23 ms. All four
  cores at 2218 MHz (16:47:22).
- So the render thread is at the 33.4 ms budget there and is the likely limit, not the GPU (inference from these
  lines; no profile). Its largest parts: vertex buffers 11.6-12.3 ms, draw calls 7.6-7.9, uniform blocks and binds
  3.5-4.5 each.
- Rest of the village (16:47:30-16:55:30): median 300 new pictures per 10 s, one window under 285 (269).
- Hitches: longest frame 739-742 ms at the start of the village (not explained); 155 ms at 16:47:04, of which 110 ms
  loading (one program made, not from the cache).
- Longest frames of 7-47 s in the `frame:` lines are pauses in the app's menu (`core: paused`), not freezes.
- Not covered: heat over 30 minutes or more (23 minutes, plugged in, Android 7 reports no thermal status); no
  comparison with the thread off, so its effect in the village is unknown.
- The same report's `logs/last-crash` (2026-12-14 12:13) is the `59d0da85` stream corruption fixed in `6020df0e`
  (section 18), going by its time and symptoms.

## 20. Play reports: mipmaps and touch controls (`measured-K1`, 2026-12-16)

Reports from the owner's tablet. Settings in the later one: 720p output, FSR, render scale 2x, 4x MSAA, 4x anisotropic.

- Without anisotropic filtering all distant textures shimmered. With full mip chains for game textures the owner saw no shimmering (blurrier, as expected). A mip bias of 0 with 4x anisotropic was judged best.
- Making the mipmaps cost about 5 ms a texture. Moving their generation to a thread (`mip_worker.h`, build `88bc19e7`) barely changed that: the cost was the GPU upload. Fixed by building a new texture with all its storage and swapping it in (`1201ef58`).
- With that fix (37 minutes, no crash): about 2.8 ms a texture on average (2000 in 4.7 s), spikes up to 56 ms. Handover is now capped at about 3 ms a picture (`695b7063`); the cap has no report yet.
- r106 was GPU-bound, 27-37 ms a picture. r104: GL thread 80-89 % busy at 24-28 fps.
- With the touch controls shown, Android's `RenderThread` used 10-40 % of a core, about 0 with them hidden. A frame-rate difference was not proven.
- The owner sees grain or dithering. No grain or dither pass was found in the app's shaders, the GX layer or the game (`code-read`; `GL_DITHER` is off, only the retro filter dithers and it was off). **Unresolved:** an original PNG screenshot is needed.

## 21. NEON and loop work (`code-read` + CI, 2026-12-16, branch `shield-loops`)

None of this has been timed on the tablet. The owner played the build of `679108de` and reported no problem.

| Code | Change | Check in the GitHub build |
|---|---|---|
| `gx_texture.cpp` `GxDecodeTexture` | a word a texel; 4- and 8-bit palettes converted once | byte for byte against the old decoder, 4400 cases |
| `skin_loop.h` (patch 0021, `CalcSk1`) | the three rows of a vertex in one NEON register, `vfma` | against the old loop, 400,000 cases, on emulated 32-bit ARM |
| `dsp_mix.h` (`dsp.cpp`) | envelope and bus mixing, eight samples a step | against plain loops, 200,000 runs, same place |
| `gx_hash.h` (content hash of textures, palettes, lists) | eight lanes, 32 bytes a step, xxHash32's round | every single-bit flip of 0-200 bytes gives a new value |

Times of the decoder on the GitHub runner (x86, **not** the K1): 4- and 8-bit palettes about 12x faster, CMPR and I4 about 2x, the others 1.0-1.7x.

Lessons:

- A hash step of multiply, xor, rotate, `*5 +` lets a one-bit change in one block be undone by a one-bit change in a later block. The first eight-lane version repeated about 480 of 161,001 values. The old two-lane hash used the same kind of step (`code-read`; no visible fault was seen from it).
- 32-bit ARM has no `vfmaq_lane_f32`; use `vfmaq_f32` with `vdupq_lane_f32`.
- `s32` of the game's types is `long` there, not `int32_t`.
- NEON flushes denormals to zero. The skinned vertex is stored as an integer, so the result is the same.

Left alone: vertex conversion (already one routine per format, on helper threads), `sqrt` (the system library), matrix math (denormals could change results).

Open: profile on the tablet; try profile-guided optimisation (`RE4_PGO` in `port/whole/CMakeLists.txt`, not used by the GitHub build) and Cortex-A15 tuning.

## 22. Tuning session: upscaler, dither, prepared shaders (`measured-K1`, 2026-12-22, branch `shield-tuning`)

Save in r102 (265 draws), 720p output, 4x anisotropic, tablet cool (32-34 °C battery), profile build, `RE4_GX_WARM=0`.
`RE4_GPU_BENCH` steps of one run, 10 s each. All held 30 pictures a second.

| Step | Scale, MSAA | Upscaler | Smooth gradients | GPU per picture | Present, each |
|---|---|---|---|---|---|
| 1, 3 | 2x, 4x | FSR | off | 22.5, 22.6 ms | 2.3-2.4 ms |
| 2, 4 | 2x, 4x | FSR | on | 23.3, 23.3 ms | 2.4 ms |
| 5 | 2x, 4x | off | off | 21.6 ms | 0.4 ms |
| 6 | 2x, 4x | SGSR | off | 21.7 ms | 1.4 ms |
| 7 | 2x, 2x | FSR | off | 20.5 ms | 3.3 ms |
| 8 | 2x, off | FSR | off | 15.4 ms | 3.5 ms |
| 9 | 1.5x, 4x | FSR | off | 14.3 ms | 3.7 ms |

- Steps 1-4 ran while the steady 30 rested (a loading hitch sets it aside for 60 s): 45-47 presents a second. Steps 5-9:
  30. Compare within each group only. Present times also move with the GPU clock.
- **Prepared shaders** (`re4-gx-warm`): went through 11,287 entries at every start, 35 s with nothing to link; after an
  install 81 % of a core for longer. Now a mark (`ahead-N.done` in the shader cache) ends it when list, driver and shaders
  are the ones of an earlier complete run.
- **Processor** (simpleperf, 12 s, preparation off): 1.3 of 4 cores. Render thread 0.50 core (a quarter of it `memcpy`),
  two vertex helpers 0.29 (a third of it the intended 0.3 ms wait before sleeping), game 0.24, GX layer 0.23 (a third
  `contentHash`). No obvious waste left in this quiet scene; the village fight (section 19) was not measured again.
- **Heat:** the same scene took 25 ms of GPU time warm. Separate runs are not comparable; use bench steps.
- **Banding on Leon's black shirt:** rounding of the light to 256 steps before the texture multiplies it, not the texture.
  "Smooth gradients" removes it (screenshots compared). Colour patches from texture compression (brown jacket) stay.
- **Upscaler:** drawn once per game picture, repeats show the kept one (300 made, 62 shown again).
- **Combinations seen on the tablet, 0 shader errors:** CRT + FSR (upscaler off, as intended), PSone look + SGSR, and
  sharpen + colour + FSR + smooth gradients across scale changes 2x/1.5x/2x. Not tried: FXAA, Dynamic resolution itself.

## 23. Processor profile, all threads (`measured-K1`, 2026-12-22, branch `shield-tuning`)

Benchmark place r11b (660-720 draws, view turning, game running), 2x, 4x MSAA, FSR, preparation off; simpleperf 12 s.
Started with `RE4_TEST_BENCH=title+60:20`; do not press Start there, it opens OPTIONS and pauses the game.

| Thread | Share of one core | Largest parts of the thread |
|---|---|---|
| Render (GL) | 62-63 % | Tegra driver 36-39 %, `memcpy` 10-14 %, kernel 12 % (shares from the paused view) |
| Vertex helpers (2) | 34-37 % | waiting awake before sleeping 34-40 %, converting vertices the rest |
| Game | 37 % | writing GX commands about 24 %, `captureModel` 5 %, skinning 5 % |
| GX layer | 29-30 % | reading commands 19 %, content hash 14-17 % |

- **The GPU limits this view:** 31-34 ms a picture and 3.5 ms for FSR, against 33.3. Cores ran at 1.3-1.7 GHz although
  the governor's minimum read 1.836 GHz; the cap's cause (power, heat) is not known.
- Bench steps in this view (it turns, so draws differ a little):

| Scale, MSAA | GPU | Pictures a second |
|---|---|---|
| 2x, 4x | 33.9 ms | 24.5 |
| 1.5x, 4x | 20.7 ms | 29.0 |
| 2x, off | 21.2 ms | 30.0 |
| 1x, off | 10.4 ms | 30.0 |

- **Changed:** `KeyHash` a word a step instead of 64-bit FNV a byte, and an XF register written with the value it had no
  longer asks for the shader again: "shader keys and programs" 3.5 to 2.2 ms a picture. The vertex ring's copy shared
  with a helper thread (`ring_copy.h`, `RE4_GX_RING_COPY`): 8-25 % faster, chunks taking turns in one run.
- **Together:** render thread 4-9 % less processor time a picture (two separate runs, same view order). Pictures a second
  did not change measurably, because the GPU limits.
- Tried without gain: a NEON copy loop with prefetch (0.56 against 0.55 GB/s).
- Left: `captureModel` fills the old model bridge (about 0.5 ms a picture on the game thread, which has time to spare).
- **Thumb-2:** the 32-bit build already is (99 % of the functions of the three main libraries). An ARM-mode build and
  `-mcpu=cortex-a15` were not tried.

## 24. Compressed game textures: tried, not worth it (`measured-K1`, 2026-12-22, branch `shield-dxt-test`, not merged)

The game's CMPR textures (opaque ones, two thirds of the texels counted) as DXT1 instead of unpacked RGBA8. View of r11b
standing still behind the OPTIONS screen (689 draws), 2x, 4x MSAA, FSR; steps of one run, repeats within 0.1 ms.

| Textures | GPU per picture | Pictures a second |
|---|---|---|
| RGBA8 as now | 31.9, 31.9 ms | 28.4 |
| CMPR as DXT1 | 31.4, 31.4 ms | 28.7-28.8 |
| Every texture from its smallest mip levels (the most any texture format could save) | 30.1 ms | 29.9 |

- 0.5 ms (1.6 %) gained; reading textures costs at most about 1.8 ms. Anisotropy 4x against off showed no difference
  beyond the turning view's own 2 ms.
- Making the DXT1 levels took about 5 ms a texture on the render thread (it would have to go to the mip thread).
- Not judged: the look. The test compressed level 0 anew instead of repacking the game's own blocks.
- The GPU's time is mostly in writing pixels and in shader work: from section 23, 4x MSAA about 13 ms, and about 7 ms
  that do not grow with the pixels (estimated from 1x against 2x; clocks may differ).

## 25. Kepler details: float shaders, draw order, discard (`measured-K1`, 2026-12-22, `shield-shader-test`, `shield-float-shaders`)

**Result: the TEV in floats instead of whole numbers saves about 5 ms a picture in a heavy view.** It is in `master`, on
for the Shield Tablet only.

Why: the shaders copied the GameCube's colour stages (TEV) in GLSL `int`. Kepler has true 32-bit integer
instructions, and multiply, shift and int/float conversion run at about a sixth of the rate of a float multiply-add (32
instead of 192 a clock; `reference`, not measured here). Each TEV stage has an estimated 15-20 of them, each texture read
a conversion. Low-precision or 8-bit data is not the problem: textures and render targets are converted by fixed hardware.

All figures 2x, 4x MSAA unless stated, FSR on, steps of one run.

| View | Whole numbers | Floats |
|---|---|---|
| r11b lake, OPTIONS open (678 draws) | 32.4, 32.0 ms; 27.5-28.2 pictures/s | 27.7, 27.0 ms; 29.7-30.0 |
| same, no MSAA | 22.0 ms | 16.9 ms |
| save room, 266 draws | 23.4, 23.4 ms | 20.5 ms (3D draws only: 21.5-22.4) |
| lake again, final version (also draws with indirect textures) | 31.8, 32.1 ms; 28.0-28.3 | 27.0 ms; 29.9 |

**What bounds the GPU in the lake view** (each a switch in the test branch):

| Test | GPU | Reading |
|---|---|---|
| Normal | 30.1-30.8 ms | |
| First texture times vertex colour, nothing else | 19.8 ms | all shader work together: about 10 ms |
| `RE4_GX_TEV_TEST=1` (simpler, still `int`) | 31.2 ms (own run) | no gain: the number type matters, not the rounding |
| No alpha test (no `discard`) | 28.6 ms | at most 1.5-2 ms, and foliage and hair would break |
| Depth test before the shader where a discarding draw writes no depth | 30.0-30.7 ms | no gain, although many draws took it (counted) |
| Depth never cleared (still view: the final depth is there from the start) | 30.2-31.0 ms | no gain from a better draw order |
| Depth test always passes | 37.6 ms | hidden pixels already skipped are worth 5.5 ms: the game's order is good |

Caveat: the log proves the "never cleared" switch acted at least once, not in every picture. Treat the draw order as
strongly unlikely to pay, not as excluded.

**How it is made** (`FloatStages`, `gx_gl_shader.cpp`):
- Values stay 0..255 as floats and are not rounded between stages, only at the end. With fog the colour rounds down, as the
  hardware's does; the first version rounded to nearest and was 0.5-0.8 of 255 brighter.
- Inputs a, b, c still wrap to 8 bits where a register may be outside 0..255; compares and the alpha test use whole numbers.
- "Smooth gradients" dithers once, at that last rounding.
- Indirect textures (water and heat distortion): the coordinates stay whole numbers, because their masks, shifts and wraps
  must be exact; the colour stages are floats. PSone mode and Vulkan keep whole numbers altogether.
- `RE4_GX_TEV_FLOAT=1` turns it on; `CoreActivity` sets it for `shieldtablet`. Other devices keep the exact numbers
  (plan.md ground rules 2 and 3). Prepared programs are found by their text, so the first start after the update makes
  them anew once.
- `RE4_GPU_BENCH` has an 11th field for it (0 whole numbers, 1 floats).

**Checked** on the tablet: lake in the open (fog, rain, fire), save room (mean difference to whole numbers 0.1 of 255),
inventory, movie colour check (32 of 32; it runs before the switch, so it covers the whole-number shaders), 0 shader errors.
**Not checked:** other rooms (this disc allows no room jumps, `RE4_START_ROOM` is ignored), movies by eye, heat haze. The
indirect-texture version gave the lake nothing extra, and it is not known whether any of its draws use one.

**Traps met:**
- A failed shader draws nothing, and a scene with 3/4 of its draws missing looks like a large gain (15.6 ms). Check
  "shader errors" and the draws per picture before believing a step.
- The renderer starts anew at every bench step, so counters in it must be logged while the step runs.
- The OPTIONS screen makes the view stand still, but it is too dark to compare colours. Use the save room for that.

## 26. Performance log and timing off in play (2026-12-22)

The lines every few seconds (`GX: n chunks`, `GX work`, `GX present`, `GX menu settings`, `GX render thread`, `GX long run`, `GX vertex ring: n KB`, `GX core: 600 chunks`,
`frame:`, `audio: n blocks`) and the timing only they need (GPU timer queries, the render thread's split) are off by default.
`RE4_GX_STATS=1` or a `RE4_GPU_BENCH` turns on the app's lines; the core's `frame:` and `audio:` lines need
`RE4_GX_STATS=1`. `test-core-app.ps1` sets it. The GPU timer still runs for Dynamic resolution and the in-game benchmark, which steer by it. Errors, warnings and one-time lines
stay. A play report therefore has no performance figures unless the switch was set.

After a change to the shaders' text the preparation (`re4-gx-warm`, 11,287 entries) makes all programs anew: not finished after
7.5 minutes in the title's demo movies. It keeps what it has made and goes on at the next start; it is done when the log says
`GX programs made ahead on a thread of its own`. Plan for it before a play test, on a charger.

## 27. Film grain, mipmaps at first use, small draws (`measured-K1`, 2026-12-22, branch `shield-grain-mips`)

**Film grain.** The game's own noise is effect type 04 (`src/game/esp04.cpp`), a sheet of tiles over the whole picture that
jumps to a random place every frame. Section 20's "no grain pass in the game" was wrong. The lead came from the RE4 VR
project, which hides all of type 04; here only sheets with a random jump count, as type 04 can also be rain or dust.
- Menu: Display > Effects > "Film grain", on by default. Bit 7 of the Potato mask (`runtime/potato.cpp`), no new patch.
  Only the drawing is skipped, so the game's random numbers stay the same.
- A log line names each kind of sheet once (`screen sheet: ...`). Seen: r11b (jump 110 x 110) and r108 (100 x 110), both
  grain. The rain in r11b is not type 04. No sheet without a jump has been seen yet.
- r108, standing still, off / on / off, four pictures each: the ground's brightness 22.27 / 22.47 / 22.27 of 255. So the
  switch works, but the grain is very faint there. Whether it is the grain the owner sees is **open**.
- Not measured: its GPU time.

**Mipmaps at first use** (`RE4_GX_MIPS_NOW=1`, set for `shieldtablet`; `GxCore::MipsAtOnce`). The GPU makes the levels
(`glGenerateMipmap`) before a texture is first drawn; cut-outs (foliage, hair) are made on the render thread, their coverage
kept as before. Nothing is swapped in later. Lake benchmark, one run each way (1080p output, 3x, no MSAA, no upscaler):

| Picture | Swapped in later: mipmap time, whole picture | At first use |
|---|---|---|
| first of the room (112 textures) | 0 ms, 115 ms | 50.5 ms, 129 ms |
| third (10 textures) | 15.9 ms, 75 ms | 1.9 ms, 62 ms |
| the next ones with new textures | 3.7-11.3 ms | 0.5-2.4 ms |

Pictures a second the same within the runs' spread (26.7-27.9). One run each; the village and foliage by eye not checked.

**Small and distant draws** (`RE4_GX_DRAW_SIZE=1`; the box a draw's vertices fill, pixels of the game's 640 x 448). The
lake's view turns; averages of two halves of the turn, 3D draws only:

| | Heavier half | Lighter half |
|---|---|---|
| Draws, vertices a picture | 731, 117,000 | 704, 94,000 |
| Beside the picture (seen by nobody) | 114 (16 %) | 128 (18 %) |
| On it, up to 64 px (8 x 8) | 58 (8 %) | 67 (9 %) |
| On it, 65 to 256 px (16 x 16) | 73 (10 %) | 84 (12 %) |

- Skipping what is beside the picture changes nothing on it and saves about as many draws as every one up to 256 px.
- "Beside" is a lower bound: a draw that reaches behind the camera counts as large, even if all of it is behind.
- These draws hold few vertices (beside: about 4 % and 2 %), so the gain is in draw calls on the render thread, not in the
  GPU's time, which limits this view. No time was measured; the village fight, limited by the render thread, was not counted.

**Tablet traps:** in Console Mode without HDMI a system dialog comes up again and again, and a blind `input tap` can hit
"Exit Console Mode". Look for the button with `uiautomator dump` before every tap. With the menu's error log off, the lines
are only in `logcat`.

## 28. Draws beside the picture left out; unchanging scenery told by the cache flushes (`measured-K1`, 2026-12-22, `c8eedeb5`)

**Draws beside the picture** (`RE4_GX_CULL=1`, set for `shieldtablet`; `gx_outside.h`, `GxCore::Outside`). A 3D draw goes when
all its vertices lie beyond the same edge of the scissor (2 px margin) or behind the camera, tested before the division by w.
It mostly stops at the first vertex. Not with real-time shadows or in-between pictures (60 FPS).
- Lake (r11b): 270-380 of about 740 draws a picture, 8-10 thousand vertices. Section 27's 16-18 % did not count those behind
  the camera.
- `RE4_GX_CULL=2` (drawn all the same, the GPU asked for each whether a pixel passed): 0 of 420,226 draws in the lake, 0 of
  143,309 in r108. The check works: with the border 200 px too far in (`=3`) 33-45 % showed a pixel.
- Lake, two runs each way, in turn, processor time of the render thread a picture: 26.6 and 26.8 ms drawn, **24.0 and 24.4 ms
  left out**. Pictures a second the same: the GPU (33-34 ms) limits this view.

**Unchanging scenery** (`RE4_GX_REUSE=3`, a measurement; nothing is kept yet). The game flushes the data cache for what it
writes for the GP (`DCStoreRange`, `DCFlushRange`, ...), which the port ignored. `re4gx::noteWritten` now notes those calls,
files read and ARAM copies, by KB. Every display list is compared by hash with its last use, and with what was noted.

| Per picture | Lake, view turning | r108, standing | r108, walking |
|---|---|---|---|
| List vertices unchanged, nothing noted | about 50-83 % | 88 % | 83-90 % |
| The same converted | 1.0-5.3 MB | 3.8 MB | 3.7-8.3 MB |
| Unchanged but noted (converted for nothing) | about 1-3 % | 0 | 0 |
| Changed, nothing noted | 17 times in 100 s, one list | 0 | 0 |
| Time of the check by notes | 0.2-0.3 ms | 0.1-0.2 ms | 0.2-0.3 ms |

- The 17 were one list (10,512 vertices, positions at 0x8139a480). With the decoder on the game's thread
  (`RE4_GX_GPTHREAD=0`, 90 s) there were 0. So most likely the decoder read it between the write and its flush. The flush is
  then noted after the read, so a kept copy would be renewed at the next use.
- Comparing by hash (sections 10, 11) cost as much as it saved, about 11 ms of the helpers' time.
- Expected from keeping these vertices in GPU buffers (`estimate`): the copy runs at about 1.1 GB/s (section 15), so 1-5 ms of
  the render thread in the lake, 3-7 ms in r108, and most of the helpers' conversion. No gain where the GPU limits.
- **Not checked:** a room change through a door, fights, events, other rooms, loading a save in play. Kept vertices must also
  go when a room's memory is used again; files read are noted, a CPU decompression into place is not unless it is flushed.

## 29. Scenery kept in graphics memory (`RE4_GX_REUSE=4`, `measured-K1`, 2026-12-22, build `d7fce35c`)

Idea and rules: the comment above `struct Kept` in `port/whole/runtime/gx_decode.cpp`. The core keeps converted lists in
one 24 MB memory, the renderer mirrors it in a mapped buffer. Default on the Shield; off: `RE4_GX_REUSE=0`; check: `=5`.

One run each, lake benchmark 85 s; r108 from the instant save: 22 s still, a 10 s walk, the save loaded again.

| Per picture | Lake, off | Lake, on | r108, off | r108, on |
|---|---|---|---|---|
| List vertices kept from before | 0 | 70-74 % | 0 | 88 % |
| Vertex copy on the render thread | 5.2 ms | 1.4 ms | 3.6-7.9 ms | 0.4-1.1 ms |
| Render thread, processor time | 23.2 ms | 23.5 ms | 11.7-15.1 ms | 11.3-14.7 ms |
| Processor clock (logged) | 2006 MHz | 1445 MHz | 2218 MHz | 1734-2218 MHz |

- **The render thread's total hardly falls in ms.** At the lake the clock was 28 % lower at the same time, so fewer cycles were
  used; that the governor lowered it because of the saving is `likely`, not proven. A test at a fixed clock is missing.
- Lake: time per chunk 35.0 ms both ways, GPU 30.9 against 31.5 ms: no frame rate gain, the GPU limits.
- Check mode (lake, 2100 pictures, twice): 0 differences. In `=4`: 0 changes nobody told of. At most 7.1 of 24 MB used.
- Pictures with it on and off look the same (r108 at the save, by eye). No fault seen after the walk and the second load.
- The check mode compares a list once a picture, further uses count as "waiting": its 105 of 700 lists are the different
  ones, not a sign of refused lists.
- **The first build (`6463a772`) crashes at the start with `=4`: do not install it.** `WriteKept` (`re4_gx_frame_io.h`) used
  `std::vector` in `core_api.cpp`, which is in `libre4_main.so`. There `new` is the game's heap, and the exported
  `vector<unsigned char>` insert was taken by `libre4_platform.so` too. **Rule: no STL in what the game's library compiles.**
- The owner played this build afterwards: "works great" (what was played is not recorded).
- **Not measured or checked one by one:** fights, doors to another room, events, the 60 FPS in-between pictures, the helpers' time.
