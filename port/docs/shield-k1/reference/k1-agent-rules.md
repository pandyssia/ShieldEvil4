# Optimization Guidelines: Shield Tablet (Tegra K1) on Android 7.0

**Audience:** AI agents reviewing or changing game code in GitHub Actions workflows.
**Target:** NVIDIA Shield Tablet / Shield Tablet K1 (Cortex-A15 Tegra K1, 32-bit `armeabi-v7a`) running NVIDIA's Android 7.0 (API 24). Denver-based K1 devices are out of scope.
**Note (fork):** this file was copied from the owner's K1 guideline set. Its paths `docs/k1-reference.md` and `tools/k1_lint.py` now live at `port/docs/shield-k1/reference/`.

Read section 1 before acting on anything else. Sections 2 to 4 are the working rules, section 5 is how to measure. Detailed data lives in `docs/k1-reference.md` ("ref"); open only the part a diff touches.

---

## 1. How to use this document

### Workflow for a review

1. Run `python3 tools/k1_lint.py --root . --format github` (add `--changed-files <list>` on a PR). It applies the static rules in section 3 and prints GitHub annotations. Do not re-implement those patterns by hand.
2. Judge each hit: is it real, or test, tool, editor-only or commented-out code? Say so when it is.
3. For the rest of the diff, apply the checklist in section 4 that matches what changed. Report checklist items as **questions**, not defects.
4. Quote the number and its evidence level when you cite a measurement. Name the test (for example "phase 3, compression").

### Evidence levels

Every statement carries one of these levels. Your behavior depends on the level.

| Level | Meaning | What you may do |
|---|---|---|
| `verified-log` | Confirmed by an on-device dump: the OpenGL ES log or the Vulkan `vkjson` dump | Enforce. May fail a check. |
| `measured` | Measured on the tablet by the K1Bench app, on the Android 7.0 build `nvidia/sb_na_wf/shieldtablet:7.0/NRD90M/1928188_904.2811` | Treat as fact for this device and build. Enforce as a warning; never an `error` on its own. Quote the number with its test name. |
| `measured-game` | Measured on the same tablet and build in one shipping game: a GameCube port, OpenGL ES 3.2, 30 fps target, 265 to 1070 draws per frame (ref 2d) | Treat as evidence that an effect exists and of its rough size. Suggest or warn, never `error`. The numbers belong to that game's scenes: ask for a measurement before promising the same gain elsewhere. |
| `source-cited` | Supported by a source listed in ref section 5 | Enforce as a warning. May fail a check only if the rule says `error`. |
| `knowledge` | Author knowledge, not source-checked | Suggest only. Never fail a check or block a merge. |
| `estimate` | Arithmetic or heuristic | Mention as a hint. Never state it as fact. |
| `unverified` | Must be measured on the device | Do not assume either way. Ask for device data. |

### Caveats that apply to every measured number

- Cycle counts quoted below assume 2218.5 MHz (`estimate`).
- **K1Bench numbers isolate one cost; a game mixes them.** They tell you what *can* be expensive, not what *is*. In the measured game, texture format (1.6 to 3.4x in K1Bench) was worth 0.5 ms of 32, and draw order (15x) nothing, while a cost K1Bench never tested (integer shader math) was worth 5 ms. Find the bottleneck with section 5 before you recommend work.
- When a K1Bench number and a game number disagree, quote both and say which case the diff resembles.

### Where to look in the reference (open only what the diff needs)

| Diff touches | Open |
|---|---|
| GL extensions, texture formats, GPU limits | ref 2 (facts table), 2c phase 2 |
| Vulkan device, memory, queues, formats, swapchain | ref 2a, 2c phase 5 and 6 |
| CPU caches, TLB, PMU events, NEON/VFP, clusters | ref 2b, 2c phase 1 |
| Fill rate, blending, MSAA, compression, filtering | ref 2c phase 2 and 3, ref 3 (cost model) |
| Integer math in shaders, `discard`, draw order, real MSAA cost, buffer streaming, what did not pay off | ref 2d |
| Anything marked `unverified` | ref 4 (open items) |
| A performance claim, benchmark or profile | section 5 below, ref 2d |
| Where a claim comes from | ref 5 (sources) |

---

## 2. Platform facts you need most

Everything here is `verified-log` unless marked. Full tables: ref section 2.

**OpenGL ES**
- Driver reports **OpenGL ES 3.2**, "NVIDIA 361.00". `GL_ANDROID_extension_pack_es31a` is present. Use the log, not the datasheet (which says ES 3.1).
- Texture compression: DXT1/S3TC, ETC1, LATC, ASTC **LDR** only. No ASTC HDR. No BPTC in GL. ETC2 is core in ES 3.x with no extension string; confirm with a test texture (`knowledge`).
- Present: `GL_EXT_disjoint_timer_query`, `GL_NV_timer_query`, `GL_KHR_debug`, `GL_EXT_discard_framebuffer`, `GL_EXT_multi_draw_indirect`, `GL_EXT_base_instance`, `GL_NV_draw_instanced`, `GL_EXT_buffer_storage`, `GL_EXT_copy_image`, `GL_KHR_no_error`, `GL_OES_get_program_binary`, `GL_EXT_color_buffer_float`, `GL_EXT_color_buffer_half_float`.
- **Absent:** `QCOM_tiled_rendering`, `EXT_multisampled_render_to_texture` (1 and 2), `EXT_shader_framebuffer_fetch`.
- GPU is immediate-mode, not tile-based (`knowledge`). One SMX, 192 CUDA cores, four ROPs, 128 KB GPU L2 (`source-cited`). Busy clock about 852 MHz (`estimate`).

**Vulkan**
- **Vulkan 1.0.24 only.** Device extensions are exactly four: `VK_KHR_swapchain`, `VK_KHR_sampler_mirror_clamp_to_edge`, `VK_NV_dedicated_allocation`, `VK_NV_glsl_shader`. Instance extensions (`measured`): `VK_KHR_surface`, `VK_KHR_android_surface`, `VK_EXT_debug_report`. No layers. No `VK_EXT_debug_utils`.
- One queue family with 16 queues. One memory heap of about 1.28 GiB, four memory types. Select by property flags, never by index.
- Swapchain (`measured`): MAILBOX and FIFO only; `currentTransform` is ROTATE_90.
- `S8_UINT` is not supported as a format.

**CPU and system**
- Four Cortex-A15 r3p3 cores, 32 KB 2-way L1D with 64-byte lines, 2 MB shared L2. Only one CPU cluster is active at a time (four main cores, or the single companion core) per the datasheet (`source-cited`). All four cores stayed online in every phase 1 test (`measured`).
- `/proc/cpuinfo` and `AT_HWCAP` report `neon vfpv4 idiva idivt vfpd32` (`measured`). VFP vector mode is not supported.
- 2 GB RAM shared by CPU and GPU; 1920x1200 display (about 2.3 million pixels); 16.7 ms frame budget at 60 Hz. Android reports the panel at 59.9 to 60.0 Hz, one mode only (`measured-game`).
- `EGL_ANDROID_presentation_time` is available, `EGL_ANDROID_get_frame_timestamps` is not (`measured-game`).
- CPU clock range 51 to 2218.5 MHz in 21 steps, `interactive` governor (`measured`). A real game ran at 1.3 to 1.7 GHz while the GPU was the limit and at 2.2 GHz while the CPU was (`measured-game`).

---

## 3. Static rules (run by `tools/k1_lint.py`)

The script holds the patterns, file globs, evidence levels and messages. It prints one annotation per hit:
`::warning file=<path>,line=<n>,title=<ID> [<evidence>]::<message>`

| ID | Looks for | Evidence | Severity |
|---|---|---|---|
| K1-ABI-001 | `-mfloat-abi=hard` in build files | `knowledge` | warning |
| K1-CUDA-001 | `__ldg(` in CUDA sources | `source-cited` | warning |
| K1-GL-001 | `texture_compression_astc_hdr` | `verified-log` | **error** |
| K1-GL-002 | Absent GL extensions (tiled rendering, framebuffer fetch, MSAA render-to-texture) | `verified-log` | warning |
| K1-GL-003 | `glReadPixels(` | `knowledge` | warning |
| K1-GL-004 | `glFinish(` | `knowledge` | warning |
| K1-GL-005 | `glProgramBinary(` | `knowledge` | notice |
| K1-GL-006 | `ivec` / `uvec` in shader files | `measured-game` | notice |
| K1-PACE-001 | `eglSwapInterval(..., 0)` | `source-cited` | warning |
| K1-RT-001 | `GL_RGBA16F` | `measured` | notice |
| K1-VK-001 | `VK_FORMAT_R5G6B5_UNORM_PACK16` | `measured` | notice |
| K1-VK-002 | `VK_FORMAT_S8_UINT` | `verified-log` | warning |
| K1-VK-003 | `VK_GOOGLE_display_timing` | `verified-log` | warning |
| K1-VK-004 | Extensions not in the device list (maintenance, debug_marker, dedicated_allocation, push_descriptor, incremental_present) | `verified-log` | warning |
| K1-VK-005 | Vulkan 1.1+ API version | `verified-log` | warning |
| K1-VK-006 | `vkCreatePipelineCache(` | `knowledge` | notice |
| K1-VK-007 | `timestampPeriod` | `measured` | warning |
| K1-VK-008 | `vkAllocateMemory(` | `measured` | notice |
| K1-VK-009 | `VK_COMMAND_BUFFER_LEVEL_SECONDARY` | `measured` | notice |
| K1-VK-010 | FP64 (`shaderFloat64`, `double`, `dvec`) | `measured` | notice |
| K1-CPU-001 | `-mfpu=neon` without `-vfpv4` | `measured` | notice |
| K1-CPU-002 | `sched_setaffinity` / `pthread_setaffinity_np` | `source-cited` | notice |
| K1-CPU-003 | `__builtin_prefetch(` | `source-cited` | notice |
| K1-CPU-004 | `__attribute__((packed))` / `#pragma pack` | `source-cited` | notice |
| K1-AUD-001 | `AudioTrack` creation in Java or Kotlin | `measured-game` | notice |

**Rule discipline:** only `verified-log` and `source-cited` rules may use severity `error`, and only K1-GL-001 currently does. A hit is a prompt for review, not proof of a defect. The script reads files line by line, so it does not see shader rules in GLSL that C++ code builds from strings; check those by hand. When you change a rule, change it in `tools/k1_lint.py` and in this table together.

---

## 4. Review checklist for code changes

Apply the sections that match the diff. Each item needs human or device judgment, so ask it as a question. All numbers are `measured` unless tagged otherwise; where, see ref section 2c.

### Rendering
- **Does shader code do arithmetic in `int`, `ivec` or `uint`?** This was the largest free gain found in a real game: writing its color math in floats instead of GLSL integers saved about 5 of 32 ms per frame, with a mean picture difference of 0.1 of 255 in the scene compared (`measured-game`). Integer multiply, shift and int/float conversion run at about a sixth of the float rate on Kepler (`knowledge`). Typical sources: emulated fixed-function hardware, fixed-point ports, bit packing, hashes and noise. Simplifying the integer code gave nothing; changing the type did. 8-bit textures and targets are fine, because fixed hardware converts them. See ref 2d for keeping results exact.
- Is the frame loop free of `glReadPixels`, `glFinish` and per-frame shader compiles or program links? (`knowledge`)
- Do unread FBOs (depth, MSAA) call `glInvalidateFramebuffer`? It saved nothing measurable on this GPU. Keep it for tile-based GPUs; do not count it as a K1 optimization.
- Is MSAA a multisampled renderbuffer plus resolve blit (render-to-texture MSAA is absent)? At 1920x1200, 4x MSAA added about 2.9 ms per frame, of which the resolve was 2.2 ms. Time it against post-process AA or a lower render resolution. In a real game 4x MSAA cost 7 to 13 ms at about 1.1 million pixels (`measured-game`), several times the K1Bench figure, so never budget it from the synthetic number. Turning it off or lowering the render scale were the two biggest quality-for-speed trades there.
- Are full-screen blended passes counted? An opaque RGBA8 layer costs 0.68 ms. A blended layer of real (incompressible) content costs 1.39 ms, so about 12 fit in a 60 Hz frame with nothing else. Flat colors blend almost free because of frame-buffer compression, so test with representative content.
- Are opaque draws ordered front to back (or depth pre-passed for costly shaders)? Front to back was 15x faster than back to front with a costly shader. Check first that there is overdraw left to remove: in a real game a perfect order gained nothing, because early Z already skipped 5.5 ms of hidden pixels with the game's own order (`measured-game`; ceiling test in section 5).
- Is `discard` (alpha test) limited to materials that need it? Do not expect much from removing it: all of it together cost at most 1.5 to 2 of 30 ms, and forcing early depth tests where safe gained nothing (`measured-game`).
- Are draws batched? CPU cost is about 0.45 µs per draw, 0.83 µs with a uniform update. Instancing (`GL_NV_draw_instanced`) or `glMultiDrawArraysIndirectEXT` removes nearly all of it. Changing program every draw cost about 7.7 µs of CPU per switch (phase 6), so sort by program. These are driver costs only. A real renderer spent about 30 µs of CPU per draw all-in (`estimate` from 33 ms for 900 to 1070 draws, `measured-game`), so look for the time in its own state tracking, key building, uniform and vertex copies before blaming GL.
- Are texture formats chosen for quality and APK size, and checked against the extension string or a test load? Compressed formats sampled 1.6 to 3.4x faster than RGBA8. ASTC 4x4 was about 50% slower than ETC2 at 1:1 (random content), so at 8 bpp prefer ETC2 RGBA8 + EAC and use ASTC for larger blocks. Converting existing RGBA8 content is a different question: it gained 0.5 of 32 ms in a real game, and compressing at load took about 5 ms per texture (`measured-game`). Compress offline, for memory and load time first.
- Does shader code rely on `mediump` or `lowp` for speed? Both compute as FP32 at the same speed here. Keep the qualifiers for other GPUs, but expect no gain, and do not rely on reduced-precision overflow, rounding or clamping.
- Does every frame, and every reused render target, start with `glClear` (a scissored clear is fine)? Over old content, compression stays off: a flat layer cost 1.10 ms instead of 0.70, and `glInvalidateFramebuffer` alone did not help.
- Is content in blended or re-sampled targets smooth across 4x4-pixel blocks, in every channel including alpha? Flat areas, gradients and noise up to 8 levels blend almost free. Detail at 1 to 2 pixel scale, or noise in any single channel, costs 2x. Keep dithering and grain to about ±4 codes, or apply them in the last pass. Dither against banding belongs at the one place where the shader rounds to 8 bits; it cost 0.7 to 0.8 ms per frame in a real game (`measured-game`). Banding on a dark surface may come from light rounded to 8 bits before it multiplies the texture, not from the texture.
- Do minified textures have mipmaps, and is anisotropy capped at 2x to 4x? Minifying 4x without mips was 12x slower. On a steep floor each anisotropy doubling added about 0.8 to 1.2 ms per full-screen pass (16x cost 4.2x trilinear). Avoid RGBA16F for heavily sampled textures (about 2x RGBA8).
- Does the CPU stream large buffers (memcpy, decompression, skinning) while the GPU runs a bandwidth-heavy pass? That slowed such a pass by 30 to 37%. Schedule streaming away from fill-heavy passes.
- Is `GL_KHR_no_error` used only in release builds, on a context created through EGL, after validating with errors enabled? (Needs `EGL_KHR_create_context_no_error`, `unverified`.)
- Are linked programs cached with `glGetProgramBinary`? Cold compile and link took 7.5 to 13.6 ms per program; loading the binary took 0.2 to 0.35 ms (phase 6). Include `GL_VERSION`, `GL_RENDERER` and the build fingerprint in the cache key.
- Does the change alter generated shader text? That invalidates every cached program. With about 11,000 prepared variants the rebuild was not finished after 7.5 minutes on a low-priority thread (`measured-game`). Batch shader-text changes into one release, keep finished programs across restarts, and store a "list complete" mark: without it, merely re-checking the list took 35 s at every start.
- Is per-frame vertex and uniform data streamed through a persistently mapped buffer (`GL_EXT_buffer_storage`) instead of `glBufferData` per batch? Upload time fell from 15 to 21 ms to 6 to 7 ms per frame (`measured-game`). Coherent and explicitly flushed mappings were equally fast.
- Are textures or mip chains replaced while in use? Build a new texture with all its storage and swap it in: 2.8 ms instead of 5 ms per texture, where moving only the mip computation to a thread changed little. Cap uploads per frame (`measured-game`).
- Is a spatial upscaler run once per *game* frame, not once per vsync? At a 1280x720 output FSR took 2.3 to 3.7 ms and SGSR 1.4 ms (`measured-game`).
- Does shader code depend on denormals or on `log` precision near 1.0? Denormals flush to zero, and `log` error exceeds the ES bound there (both APIs).

### Vulkan (apply when the code uses Vulkan)
- Is Vulkan the right API here? Identical shaders ran about 35% slower in Vulkan when ALU-bound (GL 238 GFLOPS vs 144 to 157), and pixel work was no faster (phase 6). Choose Vulkan when draw-call CPU cost is the measured bottleneck (2.6 to 11x cheaper per draw) and shaders are light. Time the real shaders in both APIs first.
- Does the app request Vulkan 1.0 and enable only extensions that enumeration reports? Everything beyond the four device extensions needs a runtime check and a fallback.
- Are memory types chosen by property flags and by use? GPU-only data: device-local. Per-frame CPU uploads: host-coherent, written sequentially, **never read by the CPU** (0.14 GB/s). CPU readback or large CPU-built data: host-cached with flush and invalidate in multiples of `nonCoherentAtomSize` (64); without them 80 to 92% of values were wrong. The cached type is 30% slower for the GPU.
- Is GPU memory suballocated from large blocks and kept well under about 400 MB in total? Each small allocation used about 74 KB of RAM, and Android killed the app at a 384 MB allocation with about 645 MB free. Do not rely on `maxMemoryAllocationCount`.
- Are staging buffers persistent? A fresh 32 MB staging buffer per transfer made readback 6x slower than GL's mapped read.
- Are render-target formats checked with `vkGetPhysicalDeviceFormatProperties`? R5G6B5, RGBA16F and B10G11R11 UFLOAT report attachment support at runtime. Depth-stencil choices must avoid `S8_UINT`.
- Load and store ops: DONT_CARE saved nothing over LOAD here; CLEAR costs about 0.22 ms for color + D24S8 at 1920x1200. Keep DONT_CARE for portability, not as a K1 gain. Clear compressed targets at frame start.
- Is MSAA limited to 1/2/4/8 samples and its resolve timed? 4x cost about 2.2 to 2.3 ms over no MSAA with incompressible content. A resolve attachment and `vkCmdResolveImage` cost the same.
- Is GPU time measured with a calibrated timestamp period? The driver reports 3 ns; the real value is about 2.606 ns (a 384 MHz counter), so raw x 3 overstates by 15%.
- Is the pipeline cache validated against `pipelineCacheUUID` and driver version, and discarded on mismatch? A cached pipeline took 0.3 to 0.5 ms against 6 to 16 ms cold.
- Are draws sorted by pipeline? Each pipeline change costs about 0.7 µs of GPU front-end time, and frequent changes moved about 3 ms into `vkQueueSubmit` per 10,000 draws.
- Is per-draw data passed with dynamic UBO offsets rather than push constants? Push constants cost 0.31 µs of GPU per draw, dynamic offsets 0.14.
- Is recording done inline on one thread unless profiling shows a gain? Secondary command buffers on 4 threads were no faster than inline and cost 45% more GPU time per draw (K1-VK-009).
- Does shader code avoid 16-bit integers, storage-image reads without a declared format, and sparse residency (all unsupported)? Is FP64 and int64 kept out of hot paths (about 12 GFLOPS and 11 Gops/s)?
- Does the code assume the 16 queues run in parallel? They serialize. Put independent compute in one command buffer and omit unnecessary barriers: dispatches without a barrier did overlap.
- Does the swapchain use FIFO (or MAILBOX deliberately) and handle `currentTransform` = ROTATE_90? FIFO paced 60 Hz cleanly (59.9 fps). The cost of IDENTITY is `unverified`.
- Do shaders rely on bit-identical results between GL and Vulkan? Compute math matched exactly; vertex math did not.
- Do not rely on debug labels appearing in captures: `VK_EXT_debug_marker` and `VK_EXT_debug_utils` are absent; only `VK_EXT_debug_report` exists.

### CPU and data layout (Cortex-A15)
- Does a change cache results by hashing the inputs? Count the cost of the check. Replaying 91 to 92% of converted vertices saved nothing, because hashing 2.6 MB per frame cost as much as converting (`measured-game`). Prefer explicit dirty flags, or skip the later copy and upload as well.
- Does a hot copy loop get hand-written NEON or prefetch? It gained nothing over `memcpy` into a mapped buffer (0.56 vs 0.55 GB/s, `measured-game`). Shrink the data or remove a copy instead. Sharing the copy with one helper thread gave 8 to 25%.
- Is the hot working set sized for a 32 KB, 2-way L1D (`source-cited`)? Loop tiling and interchange are ARM's first-line advice. Require L1D and L2 refill counts before and after.
- Are fields a hot loop touches grouped into the same 64-byte lines, with rarely used fields split out? (`source-cited`)
- Do many hot buffers or rows share the same offset within a 4 KB page (page-aligned buffers, 4 KB-multiple strides) and get accessed in lockstep? They compete for 4 L1 sets (8 lines). Offsetting each buffer by 64 bytes removed the slowdown. A 16 KB stride is not specially bad.
- Are per-thread counters, queues and locks padded and aligned to 64 bytes? Atomics on one shared line were 8.9x slower with 4 threads (133 vs 15 ns per op). STREX failures (PMU event 0x6E) point at contention.
- Does a loop touch many distinct 4 KB pages per iteration? L1 data TLBs cover 128 KB each, the L2 TLB 2 MB (arithmetic). Locality is the main lever. Do not assume huge-page support (`unverified`).
- Do speed-oriented changes inflate hot code (aggressive inlining, unrolling)? Compare `-O2`, `-O3` and `-Os` for the CPU-bound module (`source-cited`). Use `__builtin_expect` only with branch-mispredict data.
- Does CPU work compete for memory bandwidth with the GPU? Test with and without it.
- Is memory-bound CPU work split across more than two threads? DRAM reads reached about 4.5 GB/s with 2 threads and no more with 4; memcpy got slightly slower. Extra threads help compute-bound work, not streaming.
- Do not rewrite loops globally for count-down termination or 32-bit counters (`estimate`). Apply only inside a profiled hot loop.
- Do not add VFP vector-mode code or inline assembly that relies on it (not supported on the A15).
- PMU: measure no more than six events per run. Whether non-root `simpleperf` or `perf` can read the PMU on this build is `unverified`. Event list and derived metrics: ref 2b.

### Frame pacing and threading
- Is the frame rate capped deliberately (30 or 60), with the budget stated (16.7 ms or 33.3 ms)? Confirm the real refresh rate with a runtime probe.
- Does the code assume more than four cores, or a usable companion core? Size worker pools for at most four, counting the game, render and audio threads. In a real game two vertex helpers beat one (3.5 ms less on the game thread), and giving a pipeline stage its own thread freed 8 to 9 ms per frame (`measured-game`). Check how long idle workers spin before they sleep: that was a third of the helpers' CPU time. Compute scaled 3.99x on 4 threads and nothing past 4. Treat a cluster switch mid-session as a possible cause of frame-time spikes.
- Does the render or audio thread use `Process.setThreadPriority` rather than hard CPU affinity?
- Is an `AudioTrack` used in write mode from a 32-bit app? On Android 7.0 its callback thread can spin and burn 95 to 100% of a core, because an infinite wait overflows a 32-bit `time_t`. Calling `setPositionNotificationPeriod` with any finite period (no listener needed) cut it to 0.1% (`measured-game`, cause read in AOSP). Look for a busy thread named `AudioTrack` in every profile.
- Are Android views drawn over the game surface (touch controls, overlays)? They kept the UI `RenderThread` at 10 to 40% of a core (`measured-game`).
- Does the frame loop allocate managed objects per frame? Keep it native and pooled.
- Prefer vsync enabled.

### Build
- Target `armeabi-v7a` with `-mcpu=cortex-a15 -mfloat-abi=softfp` (`knowledge`). For a K1-only build add `-mfpu=neon-vfpv4`. The two flags do different jobs: `-mfpu=neon-vfpv4` gives `vfma` (14 to 29% faster on float kernels) and `-mcpu=cortex-a15` gives `sdiv` (7.7x on integer divide). Either alone leaves the other benefit out. That code faults on devices without VFPv4 or IDIV, so keep it in a K1 variant or select the library at runtime. Check the disassembly for `vfma` and `sdiv` before claiming a benefit.
- Does the code call `fmaf` or `fma`? Without VFPv4 enabled each call goes to a slow software routine: 7% of a game thread (`measured-game`). `-mfpu=neon-vfpv4` turns explicit calls into one instruction with the same result, even with `-ffp-contract=off`.
- Do not propose Thumb-2 as an optimization before checking: the NDK already builds `armeabi-v7a` as Thumb-2 by default (99% of functions in the measured game).
- NEON is optional on the A15 and confirmed on the K1 series. Detect it at runtime (NDK `cpufeatures` or `/proc/cpuinfo`) and keep a scalar fallback. NEON was 3 to 5x faster than scalar VFP on float loops.
- To help auto-vectorization, use `__restrict` and trip counts that are multiples of four or eight; read the compiler's vectorization report.

### Memory
- Are texture and buffer budgets tied to `ActivityManager.getMemoryClass()` and, on Vulkan, to the reported heap size (about 1.28 GiB)? Does the app implement `onTrimMemory`? GPU memory is system RAM: the low-memory killer ended the app at a 384 MB allocation. GL `glBufferData` defers the commit to first use, so the cost shows up later.
- Is asset loading kept off the render and UI threads?

### CUDA (only if present)
- Do not assume `__ldg` (documented for compute capability 3.5 only). Check generated SASS before using `-Xptxas -dlcm=cg`.
- One SMX makes occupancy and register pressure matter. Read limits from the device. Bank-conflict padding needs profiler evidence.
- Confirm a CUDA runtime exists on the target image before adding a dependency (`unverified`).

---

## 5. How to measure on this tablet

Use this when you profile, or when you judge someone's performance claim. Everything here was learned on the device (`measured-game`) unless tagged.

**Find the limit first**
1. Read the GPU time per frame and the CPU time of the busiest thread. The larger one sets the frame rate. Improving the other changes nothing visible.
2. Lower the render scale and turn MSAA off. If the frame time falls, the GPU is the limit. The part that stays is not pixel work.
3. Measure the heaviest real scene. A quiet scene at full speed hides everything.

**Test the ceiling before building anything.** A crude switch shows the most an idea could ever save:

| Idea | Ceiling test |
|---|---|
| Cheaper shaders | Replace all of them with texture times vertex color |
| Compressed or smaller textures | Force the smallest mip levels |
| Better draw order, depth pre-pass | Hold the camera still and do not clear depth, so the final depth is there from the start |
| Value of the current draw order | Make the depth test always pass |
| Removing `discard` | Drop the alpha test everywhere |
| Threading a CPU stage | Switch the stage off and compare cycles |

If the ceiling is small, stop there and record it.

**Compare fairly**
- Switch options inside **one run**, about 15 s per step, and repeat the first step at the end. Heat alone moved the same scene from 22.5 to 25 ms between runs.
- Hold the view still. A turning camera varied by about 2 ms, more than most gains.
- For CPU work compare **cycles (ms x MHz)**, not milliseconds. The governor lowers the clock when the load falls, which hides gains: one test showed 3.6 ms where the real saving was 9 to 11 ms.
- Stop background work such as shader preparation first.
- Before you believe a gain, check that the draw count is unchanged and that there are no shader errors. A shader that fails to compile draws nothing, and that once looked like a 50% speedup.
- Prove that each switch acted (a counter in the log), or say that you could not.
- Compare the picture as well as the time: same still scene, pixel difference, and the mean difference to catch a small brightness shift.

**Tools that work on Android 7.0 here**
- `simpleperf`: the 32-bit ARM build, copied into the app's folder and run with `run-as`, after `adb shell setprop security.perf_harden 0` (until reboot; set it back to 1). Use `-e cpu-clock`. DWARF call chains did not work. Keep the unstripped libraries of the same build. It needs a debuggable app: use an optimized but debuggable build.
- `run-as` fails if the app's data was moved to the SD card.
- Thread load without a profiler: read `/proc/<pid>/task/*/stat` twice.
- GPU time: `GL_EXT_disjoint_timer_query`. Turn queries and periodic logging off in release builds.
- A PC's USB port did not keep the battery charged while the game ran. Use a wall charger for long sessions and watch the level.
