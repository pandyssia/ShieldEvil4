# K1 reference data: Shield Tablet (Tegra K1), Android 7.0

Full platform facts, benchmark tables, cost model, open items and sources behind `AGENTS.md`.
Evidence levels are defined in `AGENTS.md` section 1. Cross-references like "section 2c" in the text below point inside this file.

**Agents:** do not read this whole file. Open only the section a diff touches (routing table in `AGENTS.md` section 1).

| Section | Contents |
|---|---|
| 2 | Verified platform facts: GL/Vulkan dumps (2a), Cortex-A15 CPU and PMU (2b), K1Bench measurements by phase (2c), measurements in a real game (2d) |
| 3 | Cost model |
| 4 | Open items: do not assume |
| 5 | Sources |

---

## 2. Verified platform facts

| Fact | Evidence |
|---|---|
| Driver reports **OpenGL ES 3.2**, "NVIDIA 361.00"; `GL_ANDROID_extension_pack_es31a` is present | `verified-log` |
| Texture compression listed: DXT1/S3TC (EXT and NV), ETC1, LATC, ASTC **LDR** (plus sliced 3D). No ASTC HDR extension | `verified-log` |
| ETC2 has no extension string because it is core in ES 3.x. Confirm by loading a test texture | `knowledge` |
| Present: `GL_EXT_disjoint_timer_query`, `GL_NV_timer_query` | `verified-log` |
| Present: `GL_EXT_discard_framebuffer`, `GL_KHR_debug`, `GL_EXT_debug_marker`, `GL_EXT_debug_label` | `verified-log` |
| Present: `GL_EXT_multi_draw_indirect`, `GL_EXT_base_instance`, `GL_EXT_draw_elements_base_vertex`, `GL_NV_draw_instanced`, `GL_EXT_buffer_storage`, `GL_EXT_copy_image`, `GL_NV_copy_image` | `verified-log` |
| Present: `GL_KHR_no_error`, `GL_OES_get_program_binary` | `verified-log` |
| Present: `GL_EXT_color_buffer_float`, `GL_EXT_color_buffer_half_float`, `GL_EXT_float_blend`, `GL_NV_packed_float` | `verified-log` |
| Absent: `QCOM_tiled_rendering`, `EXT_multisampled_render_to_texture` (1 and 2), `EXT_shader_framebuffer_fetch` | `verified-log` |
| GPU is immediate-mode, not tile-based (Kepler lineage; the absent extensions are consistent with it) | `knowledge` |
| GPU: one GPC, one SMX, 192 CUDA cores, four ROPs, and a 128 KB GPU L2 between the ROPs and the memory interface (NVIDIA whitepaper) | `source-cited` |
| GPU compute capability 3.2 (NVIDIA Kepler Tuning Guide, NVIDIA developer forum) | `source-cited` |
| NVIDIA states the GPU supports DXT, ETC and ASTC texture compression (whitepaper; the datasheet lists ASTC) | `source-cited` |
| NVIDIA lists hierarchical on-chip Z cull, primitive culling, early-Z culling, and texture, Z and color compression (whitepaper). It calls its lossless frame-buffer compression "LightSpeed" | `source-cited` |
| NVIDIA claims LightSpeed gives "almost 40-70%" lower memory bandwidth and lower power in many scenarios it measured, and its examples are the Android UI background and icon layers and browser content. This is a vendor claim for UI and browser content, **not** a result for game frames. Do not quote it as an expected game gain | `source-cited` (vendor claim) |
| The datasheet (embedded K1 series, February 2015) lists OpenGL 4.4 and OpenGL ES 3.1. The tablet's driver reports ES 3.2 in the device log, so use the log | `source-cited` |
| DRAM interface (datasheet, embedded K1 series): DDR3L, described as "dual channel, 2 x 32-bit" in its summary table and as a 64-bit bus built from two x32 sub-partitions in its EMC section, with a maximum bus clock of 933 MHz (800 MHz on two of the four SKUs) and up to 4 GB; its block diagram also shows LPDDR3. The tablet's DRAM type and frequency are not in the datasheet | `source-cited` |
| Vulkan is supported on all Shield Tablet products | `source-cited` |
| NDK Choreographer (C++) is available from API 24 | `source-cited` |
| Android 7.0 sustained-performance mode exists, but only works if the OEM implemented it | `source-cited` |
| 2 GB RAM shared by CPU and GPU; 1920x1200 display | `source-cited` |
| CUDA: `__ldg` is documented only for compute capability 3.5 | `source-cited` |

**Not covered by either dump (treat as `unverified`):** most EGL extensions (including `EGL_KHR_create_context_no_error`), thermal behavior, NVIDIA's sustained-performance support, `tegrastats` and `dumpsys SurfaceFlinger --latency` availability, and CUDA runtime presence on the production image. GL limits, CPU clocks, memory bandwidth and an estimate of the busy GPU clock are now measured (section 2c). The refresh rate (59.9 to 60.0 Hz, one mode) and two EGL extensions (`EGL_ANDROID_presentation_time` present, `EGL_ANDROID_get_frame_timestamps` absent) are known from a game's log (section 2d). The dumps also do not state the OS build, so confirm they came from the Android 7.0 image (record `Build.FINGERPRINT` or `getprop ro.build.version.release` beside every dump).

Vulkan instance extensions are now measured (phase 5): `VK_KHR_surface`, `VK_KHR_android_surface`, `VK_EXT_debug_report`; no `VK_EXT_debug_utils`; no layers; a Vulkan 1.0 loader (`vkEnumerateInstanceVersion` absent).

### 2a. Vulkan driver (from `adb shell cmd gpu vkjson`)

All items below are `verified-log` unless marked otherwise. They describe what the driver *reports*, not how fast it is.

| Fact | Value |
|---|---|
| Device | "NVIDIA Tegra K1", vendor ID 4318 (0x10DE), device type 1 (integrated GPU) |
| Vulkan API version | **1.0.24** (reported `apiVersion` 4194328). No Vulkan 1.1+ core. |
| Driver version | Raw 1514143744, which decodes to 361.0.0 with the standard version bit layout. Consistent with the GL string "NVIDIA 361.00" (same driver stack; the decoding is an interpretation). |
| Device extensions (only these 4) | `VK_KHR_swapchain` (spec 68), `VK_KHR_sampler_mirror_clamp_to_edge`, `VK_NV_dedicated_allocation`, `VK_NV_glsl_shader` |
| Layers | None listed. Instance extensions are not in the dump (measured in phase 5; see section 2). |
| Not in the device extension list | `VK_GOOGLE_display_timing`, `VK_KHR_maintenance1`, `VK_KHR_dedicated_allocation` (the NV variant is present), `VK_EXT_debug_marker`, `VK_KHR_push_descriptor`, `VK_KHR_incremental_present` |
| Queues | One family: graphics + compute + transfer + sparse, **16 queues**, 64 timestamp bits |
| Timestamps | `timestampComputeAndGraphics` true; `timestampPeriod` reported as 3 (ns per tick). **The reported 3 ns is wrong: the real period is about 2.606 ns** (a 384 MHz counter), so raw deltas x 3 ns overstate GPU time by 15% (`measured`, phase 5). Calibrate against wall time, or use 2.606 ns on this device. |
| Memory | **One heap**, flagged device-local, size 0x51FB3554 (about 1.28 GiB, below the tablet's 2 GB RAM). Four memory types, all in that heap: types 0 and 1 are device-local only; type 2 is device-local + host-visible + host-coherent (flags 7); type 3 is device-local + host-visible + host-cached, **not coherent** (flags 11). Select by property flags, never by hard-coded index. |
| MSAA | Color, depth and stencil framebuffer sample counts 1, 2, 4 and 8 (mask 15). The datasheet's feature list says "5x MSAA with color and Z compression", which does not match these counts as written. Trust the dump for what can be requested, and measure MSAA cost |
| Key limits | 2D image 16384; push constants 256 B; uniform buffer range 65536; 8 bound descriptor sets; 12 uniform buffers and 16 storage buffers per stage; 8 fragment outputs; compute shared memory 49152 B; 1536 invocations per work group (size up to 1536x1024x64); anisotropy 16 |
| Alignments | Uniform buffer offset 256; texel buffer offset 256; storage buffer offset 32; non-coherent atom size 64; min memory map 64 |
| Surface (`measured`, phase 6) | Present modes MAILBOX and FIFO only; images 2–3 (MAILBOX returned 4); formats R8G8B8A8_UNORM, R8G8B8A8_SRGB, R5G6B5; composite alpha INHERIT only; `currentTransform` ROTATE_90 (the panel is natively portrait) |

**Features reported true:** geometry and tessellation shaders, multi-draw indirect, draw-indirect first instance, depth bounds, depth clamp, sample-rate shading, dual-source blend, independent blend, logic ops, multi-viewport, wide lines, large points, `fillModeNonSolid`, anisotropy, pipeline statistics queries, precise occlusion queries, `shaderFloat64`, `shaderInt64`, `sparseBinding`, ETC2, ASTC LDR and BC texture compression.

**Features reported false:** `shaderInt16`, `shaderStorageImageReadWithoutFormat`, `shaderResourceResidency`, `shaderResourceMinLod`, and all sparse residency features (buffer, image 2D/3D, 2/4/8/16 samples, aliased).

**Format support (optimal tiling, per the dump):**

| Format group | Result |
|---|---|
| RGBA8, BGRA8 (UNORM) | Sampled, storage, color attachment, blend, blit, linear filter |
| RGBA8, BGRA8 (SRGB) | Same, without storage |
| A2B10G10R10 UNORM, RGBA16F, RGBA32F, **B10G11R11 UFLOAT** | Sampled, storage, color attachment, blend, blit, linear filter |
| **R5G6B5 UNORM** | Sampled, blit source, linear filter per the dump. `measured` (phase 6): `vkGetPhysicalDeviceFormatProperties` reports **color attachment and blend** for optimal tiling, and rendering to it gave correct results. Query at runtime; do not trust either reading blindly. |
| E5B9G9R9 UFLOAT | Sampled, blit source and linear filter only |
| Depth: D16, X8_D24, D32F, D24_S8, D32F_S8 | Depth/stencil attachment capable. `S8_UINT` is **absent** from the list. |
| ETC2 and EAC, ASTC LDR (all 28 UNORM/SRGB block formats), BC1 to BC7 | Sampled, blit source and linear filter |

The Vulkan dump lists BC1 to BC7, while the GL extension log shows S3TC/DXT and LATC but no BPTC extension. Do not assume BPTC in GL.

### 2b. CPU: Cortex-A15 (from ARM's Technical Reference Manual and Programmer's Guide)

Sources: ARM Cortex-A15 MPCore TRM **r3p3** (DDI 0438H, "TRM"), which matches the K1's core revision; ARM Cortex-A Series Programmer's Guide v4.0 (DEN0013D, "PG"); NVIDIA Tegra K1 whitepaper V1.1 ("whitepaper"); and NVIDIA Tegra K1 series datasheet DS-06742-007 v02, February 2015 ("datasheet"). The datasheet covers the *embedded* K1 series (CD575M and CD575MI), not the Shield Tablet itself, so treat its clocks, memory and power figures as indicative. All rows are `source-cited` unless marked.

**Revision check.** The K1's cores are Cortex-A15 **r3p3**; NVIDIA's whitepaper says the K1 is the first mobile processor to use that revision. The r3p3 TRM gives main ID 0x413FC0F3, which matches the CPUID 41.3.7.C0F.3 in a third-party K1 listing. The TRM does not contain errata; ARM publishes those separately, and they were not supplied.

| Fact | Value |
|---|---|
| Pipeline | Out-of-order, superscalar, variable-length (TRM). Dynamic branch prediction with a branch target buffer, global history buffer, return stack and indirect predictor (TRM). PG Table 2-3 lists 3 instructions decoded per cycle, 15+ pipeline stages and a 48-entry return stack. NVIDIA's datasheet independently lists a triple-issue, out-of-order core with a 15-stage integer pipeline. |
| L1 caches | Instruction and data, each **32 KB, fixed, 2-way set-associative, 64-byte lines**, physically indexed and tagged, LRU replacement (TRM chapter 6; PG Table 8-1; the datasheet also gives 32 KB I and D per core). PG section 17.2.5 says ARM L1 caches are *normally* 4-way; the A15's are 2-way. |
| L1 geometry (arithmetic) | 16 KB per way, 256 sets. The set index is physical address bits 6–13. Bits 12–13 come from the physical page, which the kernel chooses, so a *virtual* 16 KB stride does not guarantee a conflict. Lines that share the same offset within a 4 KB page (bits 6–11) can only use 4 sets, which hold 8 lines. `measured` (K1Bench `alias`): a 16 KB stride was no worse than a 4 KB stride; same-offset lines slowed from 4–6 lines up (1.8 → 6.2 ns, about 10 ns at 16 lines); shifting each line by 64 bytes kept 16 lines at L1 speed. |
| L2 cache | Shared by the cores, 16-way, configurable 512 KB to 4 MB (TRM). The datasheet gives **2 MB** for the quad-core cluster: 16-way, 64-byte lines, 4-way address banking, inclusive of the L1 data caches, **no ECC**. |
| CPU clusters | The CPU complex is two clusters used in a **mutually exclusive switch model: only one cluster is active at a time** (datasheet). Cluster 0 is four A15 cores sharing the 2 MB L2. Cluster 1 is the single low-power "companion" A15 with its own 512 KB L2 and 32 KB L1 caches, with a 600 MHz crossover to the quad-core complex. The two L2 caches are not coherent with each other. So game threads run on at most four cores, and the companion core is never available alongside them. How the tablet's kernel and governor drive the switch is `unverified`. `measured`: in every K1Bench phase 1 test, including light 60 Hz loads, all four cores stayed online and no single-core period was seen; compute scaled 3.99x from 1 to 4 threads and not at all past 4. |
| Clocks | The datasheet's four embedded SKUs list per-core maximums of 2.2, 1.9, 2.1 and 1.9 GHz. `measured` (sysfs): the tablet's CPU runs 51 to **2218.5 MHz** in 21 steps under the `interactive` governor, and held 2218.5 MHz during continuous load. Under a periodic frame load it ran far lower (see 2c, frame loop). GPU clocks are `unverified` (sysfs nodes need root). |
| TLBs | 32-entry fully-associative L1 instruction TLB, plus separate 32-entry L1 data TLBs for loads and for stores. They cache 4 KB mappings only. A 4-way, 512-entry L2 TLB per core (TRM chapter 5). `measured` (K1Bench `tlb`): latency steps up after 32 pages (+3.2 ns, about 7 cycles) and again after 512 pages. |
| TLB reach (arithmetic, 4 KB pages) | 128 KB per L1 data TLB; 2 MB for the L2 TLB. |
| Prefetching | Automatic hardware prefetcher in the L2 system with programmable distances (TRM chapter 7). The configuration registers are privileged, so game code cannot and should not change them. |
| Unaligned access | Basic loads and stores support it (PG 2.5), but it can cost extra cycles (PG 17.2.4). The PMU counts unaligned accesses (events 0x68 to 0x6A). |
| FP and SIMD | VFPv4-D32 with all scalar operations in hardware; **VFP vector operations are not supported** and raise Undefined Instruction (TRM 14.1.2). Advanced SIMD (NEON) is an *optional* component of the A15 (TRM Table 14-1), so detect it at runtime. PG Table 2-3 lists NEONv2, VFPv4, half-precision, hardware integer divide and fused multiply-accumulate for the A15. NVIDIA's datasheet lists the K1 CPU as a Cortex-A15 MPCore "with NEON Technology" and "tightly integrated NEON and VFP", so NEON is present on the K1 series. It does not name the VFP version; VFPv4 and hardware divide for the K1 rest on the TRM and PG plus a user-submitted listing (valid.x86.fr, third-party) showing `NEON VFPV4 IDIVA IDIVT VFPD32`. `measured`: on the tablet, `/proc/cpuinfo` and `AT_HWCAP` report `neon vfpv4 idiva idivt vfpd32` on all four cores (r3p3), and VFPv4 (`vfma`) and `sdiv` code ran correctly. |
| PMU | PMUv2 with **six event counters plus a cycle counter** (TRM chapter 11; the datasheet also says six counters). User-mode access is disabled unless the PMU user-enable register is set, and its reset value is 0. |

**PMU events** (TRM Table 11-7; numbers not listed there are reserved). Confirm each event on the device before relying on it, for example from the PMU's common-event identification register or the profiler's event list.

| Event | Mnemonic | Use |
|---|---|---|
| 0x11 | CPU_CYCLES | Cycles; denominator for IPC |
| 0x08 | INST_RETIRED | Instructions architecturally executed |
| 0x1B | INST_SPEC | Instructions speculatively executed |
| 0x14 / 0x01 | L1I_CACHE / L1I_CACHE_REFILL | Instruction cache accesses and misses |
| 0x04 / 0x03 | L1D_CACHE / L1D_CACHE_REFILL | Data cache accesses and misses |
| 0x40, 0x41 / 0x42, 0x43 | L1D_CACHE_LD, _ST / L1D_CACHE_REFILL_LD, _ST | Read and write split |
| 0x15 | L1D_CACHE_WB | L1D write-backs |
| 0x16 / 0x17 | L2D_CACHE / L2D_CACHE_REFILL | L2 accesses and misses |
| 0x18 | L2D_CACHE_WB | L2 write-backs |
| 0x13 | MEM_ACCESS | Data memory accesses |
| 0x19 | BUS_ACCESS | Bus accesses (external traffic proxy) |
| 0x02 / 0x05 | L1I_TLB_REFILL / L1D_TLB_REFILL | TLB misses |
| 0x10 / 0x12 | BR_MIS_PRED / BR_PRED | Mispredicted or unpredicted branches, predictable branches |
| 0x68, 0x69, 0x6A | UNALIGNED_LD_SPEC, _ST_SPEC, _LDST_SPEC | Unaligned accesses |
| 0x6D / 0x6E | STREX_PASS_SPEC / STREX_FAIL_SPEC | Failed exclusive stores indicate lock or atomic contention |
| 0x74 / 0x75 | ASE_SPEC / VFP_SPEC | NEON and VFP instruction mix |
| 0x7C, 0x7D, 0x7E | ISB_SPEC, DSB_SPEC, DMB_SPEC | Barrier instructions |

**Derived metrics** (`knowledge`; these are standard definitions, not stated by the TRM): IPC = 0x08 / 0x11; L1D miss ratio = 0x03 / 0x04; L2 miss ratio = 0x17 / 0x16; branch mispredicts per 1000 instructions = 0x10 / 0x08 x 1000 (raw counts do not depend on how 0x12 is defined). With only six counters, measure no more than six events per run, or the tool multiplexes and scales the counts. Whether a non-root `simpleperf` or `perf` run can read the PMU on this Android 7.0 build is `unverified`; sampling with the software event `cpu-clock` works (`AGENTS.md` section 5).

**Other cores.** The PG also contains advice written for the Cortex-A8 and Cortex-A9 (for example a VFP/NEON mixing penalty on the A9). It is not stated for the A15, so do not apply it unless a source or a measurement says otherwise (`source-cited`).

### 2c. Measured on the device (K1Bench)

All rows are `measured` unless marked. 

#### Phase 1: CPU and memory

Cycle counts assume 2218.5 MHz, the clock sampled during these tests (`estimate`).

| Test | Result |
|---|---|
| L1D hit (dependent load) | 1.82 ns, about 4 cycles. Flat to 32 KB, rises at 40 KB |
| L2 hit | 10–13 ns (about 22–30 cycles) from 48 KB to 1 MB. Rises from 1.5 MB (21 ns) and 2 MB (39 ns) |
| DRAM, random 64-byte lines | 104 ns at 4 MB; 126–141 ns from 8 to 64 MB (includes page walks) |
| L1 DTLB / L2 TLB | Steps after 32 pages (+3.2 ns) and after 512 pages. L1 cache misses overlap the second step |
| L1 set conflicts | See 2b, L1 geometry. Rule: same offset within a 4 KB page is the risk, not a 16 KB stride |
| CPU read bandwidth (NEON loads, 16 MB per thread) | 3.4–3.9 GB/s on 1 thread, **about 4.5 GB/s ceiling** from 2 threads up |
| CPU write bandwidth (NEON stores) | 12.3 GB/s on 1 thread, 13.2–13.7 GB/s on 2–4 (about 92% of the datasheet's 14.9 GB/s; DRAM clock still `unverified`) |
| memcpy (read + write traffic) | 7.4–7.6 GB/s on 1 thread, falling to 6.5–6.7 GB/s on 4 |
| Atomic increments, 4 threads, one shared 64-byte line vs one line each | 133 vs 15 ns per op (**8.9x**). 2 threads: 52 vs 15. Plain stores: 3.7 vs 3.3 |
| NEON vs scalar VFP build (same C, clang -O2 -ffast-math) | 3–5x faster on float loops |
| `-mfpu=neon-vfpv4` vs `-mfpu=neon` | 14–29% faster (vec4 x mat4: 15.3 → 10.8 cycles per vector). Only this flag produced `vfma`; NEON builds used `vmul` + `vadd`, never `vmla`. FMA changed results by at most 2.4e-7 |
| Hardware integer divide | 123 → 16 cycles per divide (7.7x). It comes from `-mcpu=cortex-a15`; `-mfpu=neon-vfpv4` alone still calls `__aeabi_idiv` |
| Thread scaling, L1-resident compute | 1 → 4 threads: 3.99x. 5 or 6 threads: no gain |
| Frame loop (1 thread, 60 Hz, fixed work) | 2 / 8 / 14 ms of work took 3.5 / 13.0 / 23.8 ms, at mostly 1224 / 1326 / 1224–1530 MHz. Over budget: 0 / 0 / 600 of 600 frames. Periodic work still runs at about 55–65% of the 2218.5 MHz continuous-load speed |

#### Phase 2: OpenGL ES 3.2

Offscreen 1920x1200 renderbuffers on a pbuffer context; GPU time from `GL_EXT_disjoint_timer_query` (64-bit, no disjoint events; within 3% of CPU wall time with `glFinish`).

| Test | Result |
|---|---|
| GPU clock while busy | About **852 MHz** (`estimate`: constant-color fill ran at exactly 4 pixels per clock, the 4-ROP limit) |
| GL limits | Texture, renderbuffer and viewport 16384; 3D 2048; array layers 2048; MAX_SAMPLES 8 for every color format and D24S8; 8 color attachments; 16 vertex attribs; 1024 vertex and fragment uniform vectors; 31 varyings; 32 fragment and 192 combined texture units; UBO 64 KB, 84 bindings, offset alignment 256; 96 SSBO bindings; compute 1536 invocations, 48 KB shared; anisotropy 16; 1 program-binary format; 64-bit timer |
| RGB565 color buffer | Works: 16 ES3 window configs with 5/6/5; a 565 window surface was created, reported 5/6/5 bits and swapped without errors |
| `mediump` | **Ignored, computed as FP32**: 23-bit precision reported for highp, mediump and lowp; 300×300 in mediump gave 90000; identical ALU speed |
| Fill, opaque, ms per full-screen layer | RGBA8, RGB565, RGB10_A2, R11F_G11F_B10F: 0.676 (3.4 Gpixel/s, about 24 layers per 60 Hz frame). RGBA16F: 1.35. RGBA32F: 2.76 |
| Fill, blend, constant color | RGBA8 0.683 (free, thanks to frame-buffer compression); RGB10_A2 and R11F_G11F_B10F 1.36 (half rate); RGBA16F 1.37; RGBA32F 5.41 |
| Fill, per-pixel noise (incompressible) | Opaque: 1.03 for all 32-bit formats and RGB565 (**corrected in phase 3:** that was the test shader's own cost; with a cheap shader, opaque noise costs 0.75). Blend: RGBA8 1.39, RGB565 1.03, RGB10_A2 and R11F_G11F_B10F 1.49–1.50, RGBA16F 2.78. Implied traffic about 13–13.6 GB/s (`estimate`) |
| Clear | 0.10 ms for most formats; **RGB565 0.676** (no fast clear); RGBA16F 0.22 |
| Early / hierarchical Z | 16 layers of a costly shader: front to back 5.4 ms, back to front 81.3 ms, depth off 81.3 ms (**15x**) |
| Shader ALU | Multiply-add: 254 GFLOPS (about 78% of 192 × 2 × 852 MHz, `estimate`). `sin` about 10x the cost of a multiply-add |
| Texture sampling, 2048² no mips, ms per 1920x1200 pass at 1:1 / 2:1 minified | RGBA8 1.68 / 3.52; ETC2 RGB8 1.02 / 1.02; ETC2 RGBA8 + EAC 1.06 / 1.38; DXT1 1.06 / 1.03; ASTC 4x4 1.55 / 1.42; ASTC 6x6 1.16 / 1.10; ASTC 8x8 0.93 / 0.92. Random content; ASTC blocks were random legal blocks, not encoder output |
| MSAA, 11 520-triangle scene, draw + resolve blit | None 1.58 + 1.12 (copy); 2x 2.39 + 1.59; 4x 3.52 + 2.22; 8x 6.15 + 3.49 ms. `glInvalidateFramebuffer` after the resolve changed nothing (within 1%) |
| Draw-call CPU cost (CPU at 1224–1836 MHz) | About 0.45 µs per draw, 0.83 µs with one `glUniform4f` each (4000 draws: 1.8 / 3.3 ms). Instanced: 68 µs for 4000; `glMultiDrawArraysIndirectEXT`: 5 µs. `EXT_base_instance` and `EXT_multi_draw_indirect` work |
| CPU traffic vs a bandwidth-bound GPU pass (GPU kept busy) | memcpy on 1 thread: GPU +30%; 2 or 4 threads: +35–37%, and CPU copy speed fell to about 3.5 GB/s. Register-only CPU threads: no effect. GPU clock stayed at about 852 MHz |
| GPU after idling (one observation, from a flawed test version) | After 300 ms with the GPU idle, the next 0.7 s ran about 2x slower with an idle CPU and about 9x slower with busy CPU threads, as if the GPU clock stayed low. Treat as `unverified` until retested |

#### Phase 3: GPU memory, filtering and compression

Same harness as phase 2. 

| Test | Result |
|---|---|
| `lowp` | **Also FP32**, like `mediump`: 0.1 + 0.002 = 0.102, 3.0003 kept (no clamp at 2), 300×300 = 90000. Same ALU speed for highp, mediump and lowp |
| Texture filtering, 2048² mipmapped RGBA8, ms per full-screen pass | 1:1: 1.42 for every filter. Minified 4x: 11.35 without mips, 0.92 bilinear with mips, 1.01 trilinear. Steep floor: bilinear + mips 1.11, trilinear 1.36, anisotropic 2x 2.10, 4x 3.32, 8x 4.15, 16x 5.68 |
| Filtering, other formats | ETC2, DXT1 and ASTC on the floor: trilinear about 1.1, 16x anisotropic 3.4–3.7. RGBA16F: 21.86 minified 4x without mips, 9.98 at 16x anisotropic on the floor |
| Texture cache | Holds compressed blocks (`estimate`, from where the cost steps sit). Random `texelFetch` stays fast up to 32² for RGBA8, 128² for ETC2, 192² for ASTC 8x8; beyond 512² RGBA8 costs 9–12 ns per fetch. Coherent 1:1 access stays at about 0.59 ns per fetch |
| GPU memory latency (compute shader, dependent loads) | 155 ns up to 16 KB; 206–241 ns at 32–128 KB; 317–459 ns at 160 KB–4 MB; 609 ns at 8 MB; 1595 ns at 64 MB. Suggests about 16 KB L1 and the 128 KB L2 (`estimate`) |
| Frame-buffer compression, RGBA8, ms per blended layer | **4x4-pixel blocks:** solid 4x4 tiles or larger 0.70–0.72, 1x1 and 2x2 tiles 1.41. Gradients (any direction) 0.70–0.72. Noise of 2–8 levels on a base color 0.75–0.80; 16 or more levels 1.41. Noise in alpha only, or color only: 1.41. Flat: 0.68 |
| Opaque writes vs content | 0.70–0.75 ms for every pattern: opaque writes are ROP-bound, so compression saves time only when the target is read (blending, later sampling) |
| Compression by format, blend flat / noise, ms | RGBA8 0.68 / 1.41; RGB565 0.68 / 0.77; RGB10_A2 and R11F_G11F_B10F 1.36 / 1.53 (half-rate blend even when flat); RGBA16F 1.36 / 2.84; RGBA32F 5.41 / 5.80 |
| Starting a frame | Over old noisy content a flat layer costs 1.10 ms; after `glInvalidateFramebuffer` alone, still 1.10; after `glClear` (0.021 ms) 0.70. A scissored clear also restores compression |
| Depth, D24S8, ms per layer write / reject | One flat full-screen plane 0.113 / 0.014; grid of large triangles 0.65–0.67 / 0.045; tiny triangles at random depths 1.40 / 0.061. D32F about the same; D16 not faster in general |
| MSAA compression, draw / resolve ms | 4x: two triangles 0.88 / 1.15; triangle grid 2.33 / 2.16; tiny triangles 5.10 / 3.02. 8x tiny: 9.02 / 5.29. Resolve cost follows edge density (`estimate`: compressed MSAA) |
| Render to texture | Sampling a rendered vs an uploaded texture costs the same (flat 1.56 / 1.58; noise 3.12 / 3.12); content matters 2x, the source does not |

#### Phase 5: Vulkan 1.0 compute, memory and draws

| Test | Result |
|---|---|
| FP64 / int64 | **12 GFLOPS** FP64 (about 1/24 of FP32 peak); int64 multiply-add 11.3 Gops/s |
| Memory types, GPU read / write | Type 0 (device-local) 12.7 / 13.5 GB/s; type 2 (coherent) 12.8 / 11.5; type 3 (cached) 8.6 / 8.9 |
| Memory types, CPU | Type 2: read **0.14 GB/s** (uncached), write 2.2–2.8 GB/s. Type 3: read 3.5 GB/s, memset 10.8 GB/s; flush / invalidate of 32 MB 0.47 / 0.27 ms |
| Queues | The 16 queues **serialize**: work on two queues never overlapped. Independent dispatches in one command buffer without a barrier did overlap |
| Draw recording (CPU at 2218 MHz) | `vkCmdDraw` 0.013 µs; + push constants 0.06; + dynamic-offset descriptor bind 0.12; + pipeline bind 0.08. GPU front-end per draw: 0.13 µs plain, 0.31 with push constants, 0.14 with dynamic UBO offsets, **0.69 with a pipeline change** |

#### Phase 6: Vulkan vs OpenGL ES 3.2 on identical workloads

| Test | Result |
|---|---|
| Correctness | Vulkan matched GL and the CPU references in every test: rasterization, depth, 13 blend modes, sRGB, 6 render-target formats, MSAA sample positions and resolves, 9 texture formats, 14 math functions (bit-identical), integers, atomics, barriers, coherence |
| Float specials (both APIs) | Denormals flushed to zero; NaN output as `7fffffff`. `log` absolute error up to 1.05e-6 near 1.0 (the ES bound is 4.8e-7) |
| Vertex math | Not bit-identical between the GL compiler and the SPIR-V path (interpolated uv differs by a few ULP), so minified unmipmapped or anisotropic images differ between APIs; with mipmaps they match within 1 LSB |
| Fill, blending, clears, early-Z | Same speed in both (within about 1%; noisy opaque writes 4–5% slower in Vulkan). Load-op DONT_CARE saved nothing over LOAD in either API |
| Texture sampling | Same for compressed formats; uncompressed + anisotropic 25–31% faster in Vulkan (`estimate`: the drivers implement anisotropy differently) |
| **Shader ALU** | **Vulkan about 35% slower**: GL 238 GFLOPS in fragment and compute shaders, Vulkan 144–157. A `sin` chain 1.78x slower; a compute copy 7.9 vs 12.0 GB/s. Cause unverified (leading guess: loop overhead left in by the SPIR-V path) |
| Draw calls, 10000 per frame, CPU at about 1224 MHz | GL 1.04 µs per draw with a UBO range bind; Vulkan 0.40. Switching program every draw: **GL 8.7 µs**, Vulkan 0.78 (plus about 3 ms in `vkQueueSubmit`). Secondary command buffers on 4 threads: 0.58–0.68 µs, no better than inline, and 45% more GPU time per draw |
| Program / pipeline creation | Cold 6–16 ms in both. GL program binary 0.2–0.35 ms; Vulkan pipeline cache 0.3–0.5 ms |
| Presentation, 60 Hz | GL swap interval 1 and Vulkan FIFO both 59.9 fps with no hitches; p99 interval 17.2–17.3 ms |
| Memory limits | 256 MB single allocations work in both; at 384 MB Android's low-memory killer killed the app (about 645 MB was free). Each 4 KB `vkAllocateMemory` used about 74 KB of RAM. Vulkan commits at allocation (192 MB: 94 ms); GL `glBufferData` returns at once |

### 2d. Measured in a real game

All rows are `measured-game` unless marked. Source: a GameCube game ported to OpenGL ES 3.2 on the same tablet and Android build, December 2026. Its renderer turns the GameCube's graphics commands into GL draws and generates one shader per hardware state. Heavy scene: 660 to 720 draws. "2x" is about 1.1 million pixels (`estimate`), output 1280x720 with FSR. GPU times come from timer queries. Compare figures within a row or a stated run, not across tables: heat and clocks differ between runs.

#### GPU: what bounded a heavy scene

| Render scale, MSAA | GPU per frame | Frames per second (cap 30) |
|---|---|---|
| 2x, 4x MSAA | 33.9 ms | 24.5 |
| 1.5x, 4x MSAA | 20.7 ms | 29.0 |
| 2x, no MSAA | 21.2 ms | 30.0 |
| 1x, no MSAA | 10.4 ms | 30.0 |

The view turned slowly, so allow about 2 ms. In a light scene (265 draws) 4x MSAA cost about 7 ms (22.5 vs 15.4) and 2x MSAA about 5 (20.5).

Ceiling tests, view held still, 2x, 4x MSAA. Rows come from several runs, so compare each with the normal 30 to 32 ms:

| Test | GPU per frame | Reading |
|---|---|---|
| Normal | 30.1–30.8 ms | |
| Shaders reduced to texture x vertex color | 19.8 ms | All shader work together is about 10 ms |
| Color math in floats instead of GLSL `int` | 27.0–27.7 ms, against 32.0–32.4 in the same run | **About 5 ms saved** |
| Same integer math, simplified | 31.2 ms (own run) | No gain: the number type costs, not the operation count |
| Every texture from its smallest mips | 30.1 ms, against 31.9 | Texture reads are worth at most 1.8 ms |
| Opaque textures as DXT1 instead of RGBA8 (two thirds of the texels) | 31.4 ms, against 31.9 | 0.5 ms |
| No `discard` at all | 28.6 ms | At most 1.5–2 ms |
| Early depth test on discarding draws that write no depth | 30.0–30.7 ms | No gain |
| Depth never cleared (perfect order) | 30.2–31.0 ms | No gain. The log proves only that the switch acted at least once |
| Depth test always passes | 37.6 ms | Early Z already saves 5.5 ms |

#### Integer against float shader math

| Scene | `int` | `float` |
|---|---|---|
| Heavy, 4x MSAA | 31.8, 32.1 ms; 28.0–28.3 fps | 27.0 ms; 29.9 fps |
| Heavy, no MSAA | 22.0 ms | 16.9 ms |
| Light, 266 draws, 4x MSAA | 23.4 ms | 20.5 ms |

- Why: Kepler issues integer multiply, shift and int/float conversion on about 32 of 192 lanes per clock (`knowledge`, not isolated by a benchmark). `mediump` and `lowp` floats are plain FP32 (2c), so neither helps nor hurts.
- Keeping 8-bit results: hold values as 0..255 floats, round once at the end instead of after every step, and copy the original's rounding direction. Rounding fog to nearest instead of down made the picture 0.5–0.8 of 255 brighter; fixed, the mean difference was 0.1.
- Keep integers where bits matter: masks, wraps, exact compares, and texture coordinates built from bit operations.
- FP32 holds integers exactly up to 2^24 (arithmetic), so 8-bit times 8-bit math is safe.

#### GPU: smaller costs

| Item | Result |
|---|---|
| Upscale to 1280x720 | FSR 2.3–3.7 ms, SGSR 1.4 ms, plain copy 0.4 ms. Times move with the GPU clock |
| Dither at the final rounding | 0.7–0.8 ms per frame |
| Anisotropy 4x vs off | No difference beyond the view's own 2 ms, against 2.0 ms for a full-screen steep floor in K1Bench |
| Heat | The same scene took 22.5 ms cool and 25 ms warm |

#### CPU

| Item | Result |
|---|---|
| Vertex upload, about 750 draws: `glBufferData` per batch vs persistently mapped ring | 15–21 vs 6–7 ms per frame. Coherent and explicitly flushed mapping equally fast |
| Copy rate into the mapped ring | 1.1 GB/s in one scene, 0.55 in another; NEON with prefetch no faster. Sharing it with a helper thread: 8–25% faster |
| Render thread in a fight, 900–1070 draws | 33 ms of CPU per frame, about 30 µs per draw all-in (`estimate`), against 0.45–0.83 µs for the bare driver call (2c) |
| Render thread profile | GL driver 36–39%, `memcpy` 10–14%, kernel 12% |
| Vertex helper threads, 2 vs 1 | Game thread 24.7 vs 28.3 ms per frame |
| Pipeline stage moved to its own thread | Game thread 23.0–24.8 → 11.0 ms of CPU plus 4.0–4.8 ms waiting: 8–9 ms freed |
| Reuse of unchanged vertices, checked by hash | 91–92% reused, no net gain: hashing 2.6 MB per frame cost as much as converting |
| `fmaf` without VFPv4 | Software routine, 7% of the game thread. With `-mfpu=neon-vfpv4` the model math fell from 3.0 to 1.4 ms per frame |
| Android 7.0 32-bit `AudioTrack` thread | 95–100% of a core → 0.1% after `setPositionNotificationPeriod`. `AudioTrackThread` waits `INT64_MAX` ns, which overflows a 32-bit `time_t`, so the wait returns at once |
| CPU clock | 1.3–1.7 GHz while the GPU was the limit, 2.1–2.2 GHz while the CPU was. Cause of the lower clock not known |

#### Shader programs and textures

| Item | Result |
|---|---|
| Preparing about 11,000 program variants on a low-priority thread | Not finished after 7.5 minutes. Re-checking a complete list took 35 s per start until a "complete" mark was stored |
| Replacing mipmapped textures | About 5 ms each. A thread for the mip computation barely helped; a new texture with full storage, swapped in, took 2.8 ms on average, spikes to 56 ms |

---

## 3. Cost model (arithmetic and measured)

| Quantity | Value | Evidence |
|---|---|---|
| Pixels per 1920x1200 frame | about 2.3 million | `estimate` |
| One full-screen layer at 60 FPS | about 138 million pixels/s | `estimate` |
| Uncompressed RGBA8 full-screen write | about 9.2 MB | `estimate` |
| Blended full-screen layer (read + write) at 60 FPS | about 1.1 GB/s before compression and texture reads | `estimate` |
| 1280x800 render surface vs native | about 44% of the pixels | `estimate` |
| DRAM peak on a 64-bit bus, double data rate, from the datasheet's bus clocks | about 14.9 GB/s at 933 MHz, 12.8 GB/s at 800 MHz (a ceiling for the embedded part; the tablet may differ, so measure) | arithmetic |
| CPU DRAM bandwidth reached on the tablet | read about 4.5 GB/s, write about 13.7 GB/s, memcpy 6.5–7.6 GB/s of traffic | `measured` (2c) |
| Load latency: L1 / L2 / DRAM | 1.8 ns / 10–13 ns / 126–141 ns (about 4 / 22–30 / 280–310 cycles at 2218.5 MHz) | `measured` (2c) |
| CPU clock during a light 60 Hz frame loop | 564–1326 MHz, not 2218.5 MHz | `measured` (2c) |
| DXT1 vs RGBA16F storage | 4 bpp vs 64 bpp, 16x nominal footprint | arithmetic |
| L1 cache way size (32 KB, 2-way, 64 B lines) | 16 KB per way, 256 sets (physically indexed: lines sharing a 4 KB page offset can use only 4 sets) | arithmetic from TRM, `measured` (2b) |
| Floats (or 32-bit ints) per 64-byte line | 16 | arithmetic |
| L1 data TLB reach, 4 KB pages | 128 KB per TLB (32 entries) | arithmetic from TRM |
| L2 TLB reach, 4 KB pages | 2 MB (512 entries) | arithmetic from TRM |
| RGB565 vs RGBA8888 | 16 bpp vs 32 bpp. In GL/EGL a 565 window surface works; same opaque fill rate as RGBA8, cheaper noisy blending, but no fast clear (a clear costs a full layer). In Vulkan, R5G6B5 is reported attachment-capable at runtime and rendered correctly (phase 6) | arithmetic, `measured` (2c) |
| Full-screen layer at 1920x1200 | opaque 0.68 ms (any 32-bit format); blended real content 1.39 ms (RGBA8), 2.78 ms (RGBA16F) | `measured` (2c) |
| 4x MSAA at 1920x1200 | about +2.9 ms per frame including a 2.2 ms resolve | `measured` (2c) |
| 4x MSAA in a real game, about 1.1 million pixels | +7 ms (light scene) to +13 ms (heavy scene) | `measured-game` (2d) |
| GL draw call (CPU) | about 0.45 µs, 0.83 µs with a uniform update | `measured` (2c) |
| Draw call in a real renderer, everything included (CPU) | about 30 µs | `estimate` from 2d |
| Shader multiply-add throughput | about 254 GFLOPS (`mediump` and `lowp` same as `highp`) | `measured` (2c) |
| Frame-buffer compression block | 4x4 pixels; blended RGBA8 layer 0.68–0.80 ms if smooth, 1.41 ms if not | `measured` (2c) |
| Anisotropic filtering, steep full-screen floor, RGBA8 | trilinear 1.36 ms; 2x 2.10; 4x 3.32; 8x 4.15; 16x 5.68 | `measured` (2c) |
| GPU dependent-load latency | about 155 ns (L1), 206–241 ns (L2), 317–459 ns to 4 MB, 1.6 µs at 64 MB | `measured` (2c) |
| Vulkan draw (CPU), lean path | 0.40 µs (GL 1.04 µs with a UBO range bind, same test) | `measured` (2c) |
| Program switch per draw (CPU) | GL about 7.7 µs; Vulkan pipeline bind about 0.4 µs CPU + 0.7 µs GPU | `measured` (2c) |
| Shader ALU, Vulkan | about 144–157 GFLOPS vs GL 238 (same shader) | `measured` (2c) |
| Integer multiply, shift, int/float conversion in shaders | about 1/6 of the float rate; color math moved to floats saved about 5 of 32 ms in a game | `knowledge`; `measured-game` (2d) |
| FP64 shader rate | about 12 GFLOPS | `measured` (2c) |
| Program / pipeline creation | cold 6–16 ms; cached 0.2–0.5 ms | `measured` (2c) |

Overdraw tends to hit bandwidth before the 4-ROP limit. These numbers set expectations for where to look; they do not predict results.

---

## 4. Open items: do not assume

- EGL extension support: no-error context (presentation time is present, see 2d)
- `tegrastats` and `dumpsys SurfaceFlinger --latency` availability on this image
- CUDA runtime on the production image
- GPU clock steps below 852 MHz, how fast the GPU clock recovers after idling between frames, and thermal behavior under sustained load (busy clock and bandwidth are estimated in 2c)
- Why 2x magnification of RGBA8 without mips cost more than with mips (1.88 vs 1.2 ms), and why D16 depth was faster with random depths than flat (phase 3)
- Whether Vulkan memory type 1 (images only) differs from type 0 for sampling or rendering
- Errata for Cortex-A15 r3p3 (the TRM does not include them; ARM publishes them separately)
- The tablet's GPU clocks, DRAM type and frequency, and what makes its kernel switch to the companion core (CPU clock range is measured in 2b; no switch was seen in phase 1 tests)
- Whether sustained-performance mode, touch boosts or a busy render thread raise CPU clocks during a 60 Hz frame loop
- ASTC decode speed with real encoder output (phase 2 used random legal blocks)
- Whether the K1's PMU exposes every event in the r3p3 TRM table, and whether a non-root `simpleperf` run can read hardware counters on Android 7.0. The software event `cpu-clock` works with `run-as` on a debuggable app (`measured-game`)
- The GPU's texture-unit count (not stated in the NVIDIA whitepaper or datasheet; an earlier third-party figure of 8 was removed). FP64 is now measured at about 1/24 of FP32 (phase 5)
- Why the same shader runs about 35% slower under Vulkan than under GL (phase 6; untested hypothesis: loop overhead in the SPIR-V path)
- Compositor cost of a Vulkan swapchain with IDENTITY instead of the ROTATE_90 `currentTransform`
- The datasheet's "5x MSAA" statement versus the Vulkan dump's 1/2/4/8 sample counts
- Whether a `-mfpu=neon-vfpv4` build runs correctly on the original Shield Tablet (it ran correctly on the Shield Tablet K1)
- Huge-page or large-mapping support for game allocations on this image
- The exact rate of integer shader operations (only the effect in one game is measured; a K1Bench test would settle it)
- Why 4x MSAA costs several times more in a real game than in K1Bench (likely edge density, blending and overdraw; not isolated)
- Whether audio through OpenSL ES hits the same Android 7.0 `AudioTrack` thread problem
- The ARM NEON Programmer's Guide (DEN0018), which the PG points to for NEON programming, was not read

---

## 5. Sources

- NVIDIA Shield developer OS images (Vulkan support): https://developer.nvidia.com/shield-developer-os-images
- AnandTech, Android 7.0 for Shield Tablet: https://anandtech.com/print/11119/nvidia-releases-android-70-update-for-shield-tablet
- ComputerBase, Shield Tablet K1 Android 7.0: https://www.computerbase.de/2017-02/nvidia-shield-tablet-k1-android-7.0-nougat/
- NVIDIA Tegra K1 whitepaper V1.1 (supplied by the project owner): https://techpowerup.com/gpu-specs/docs/nvidia-tegra-k1-architecture.pdf
- NVIDIA Tegra K1 series datasheet DS-06742-007 v02, February 2015 (supplied by the project owner)
- NVIDIA Kepler Tuning Guide: https://docs.nvidia.com/cuda/archive/11.4.2/kepler-tuning-guide/index.html
- NVIDIA developer forum, SM 3.2 specs: https://forums.developer.nvidia.com/t/sm-3-2-specs/33662
- NVIDIA, Memory Statistics - Global (`__ldg` availability): https://docs.nvidia.com/gameworks/content/developertools/desktop/analysis/report/cudaexperiments/kernellevel/memorystatisticsglobal.htm
- Android Open Source Project, Performance management: https://source.android.com/docs/core/power/performance
- Android Developers, Frame Pacing library: https://developer.android.com/games/sdk/frame-pacing
- NVIDIA, Tegra Android Development Pack 3.0r2 release notes: https://docs.nvidia.com/gameworks/content/developertools/mobile/tadp_v3_0r2/tadp_release_notes.htm
- ARM, Cortex-A15 MPCore Technical Reference Manual r3p3 (DDI 0438H), supplied by the project owner
- ARM, Cortex-A Series Programmer's Guide v4.0 (DEN0013D): https://www.macs.hw.ac.uk/~hwloidl/Courses/F28HS/Docu/DEN0013D_cortex_a_series_PG.pdf (also supplied by the project owner)
- Third-party K1 CPU listing (CPUID 41.3.7.C0F.3, NEON/VFPv4 features): https://valid.x86.fr/a/sszv4k
- On-device OpenGL ES log supplied by the project owner
- On-device Vulkan `vkjson` dump (`adb shell cmd gpu vkjson`) supplied by the project owner
- Both dumps together provide the `verified-log` items
- K1Bench phases 1 (CPU and memory), 2 (OpenGL ES), 3 (GPU memory, filtering, compression), 5 (Vulkan compute, memory, draws) and 6 (Vulkan vs OpenGL ES), source and results in `E:\Claude\k1bench` on the project owner's machine (not reachable from CI), provide the `measured` items
- Real-game measurements (`measured-game`): CubeEvil4-Shield repository, `port/docs/shield-k1/findings.md`, sections 7 to 26, December 2026
