# Tegra K1 facts relevant to this project (condensed)

Source: the user's K1Bench measurements and guideline set in [reference/](reference/). Device: NVIDIA Shield Tablet (Cortex-A15 Tegra K1), Android 7.0 build `nvidia/sb_na_wf/shieldtablet:7.0/NRD90M/1928188_904.2811`. Denver-core K1 devices are out of scope. Open `reference/k1-reference.md` for the original test names and numbers; open only the section needed. All numbers below are `measured-K1` unless tagged.

## CPU
- 4x Cortex-A15 r3p3, max 2218.5 MHz, `interactive` governor, 32-bit ARM (`armeabi-v7a`). All four cores stayed online in the tests.
- Under a periodic 60 Hz load clocks sat around 1.2-1.5 GHz; 14 ms of work took 23.8 ms.
- `-mfpu=neon-vfpv4` gave 14-29% on float kernels. `-mcpu=cortex-a15` enables hardware `sdiv` (7.7x on integer division). NEON was 3-5x faster than scalar VFP on float loops, but that benchmark used `-ffast-math` (not acceptable blindly here).
- CPU read bandwidth ceiling about 4.5 GB/s; DRAM latency 126-141 ns. 2 GB RAM shared with the GPU.

## GPU and GL
- Kepler immediate-mode GPU, 192 CUDA cores, 128 KB GPU L2, no tile memory. GL ES 3.2, driver string "NVIDIA 361.00". Display 1920x1200.
- Present: `EXT_buffer_storage`, `EXT_multi_draw_indirect`, `EXT_base_instance`, `NV_draw_instanced`, `EXT_disjoint_timer_query`, `OES_get_program_binary`, compute shaders.
- Absent: `EXT_multisampled_render_to_texture`, `QCOM_tiled_rendering`, `EXT_shader_framebuffer_fetch`. Bindless textures are not in the documented list.
- GL draw call 0.45 us (0.83 us with a uniform update). GL program switch 7.7-8.7 us. Program-binary load 0.2-0.35 ms vs 7.5-13.6 ms cold compile.
- Full-screen layer: 0.68 ms opaque, 1.39 ms blended with real content. 4x MSAA about +2.9 ms at native resolution. Anisotropy 16x about 4.2x the trilinear cost.
- Hierarchical-Z: front-to-back draw order was 15x faster than back-to-front.
- Shader ALU: GL 238 vs Vulkan 144-157 GFLOPS (Vulkan about 35% slower). FP64 about 12 GFLOPS (1/24 of FP32).
- ETC2 textures sampled faster than RGBA8.
- GLSL `int` multiply, shift and int/float conversion are slow (about 1/6 of float, `reference`). Writing the TEV in floats saved about 5 of 32 ms (`measured-K1`, findings.md section 25). Use floats in any new shader.

## Vulkan (not used, see decisions.md)
- Only Vulkan 1.0.24 with four device extensions. `timestampPeriod` is reported as 3 ns but the real value is about 2.606 ns (about 15% overstatement).

## Software environment
- Android 7.0 (API 24). No `APerformanceHint` (Android 13+). `ANDROID_PLATFORM=android-21` in this project's core build.
- ART's heap may overlap the fixed MEM1 address `0x80000000`; this project then uses a core process (`port/docs/32bit-kernprozess.md`). On a Galaxy S5+ (Android) Nightjar logged heap `0x7C480000-0x91480000` overlapping MEM1. Shield behavior `unverified`.

## Practical meaning for this project
- GL (not Vulkan) is the renderer. The driver is cheap per call (0.45-0.83 us), so the cost the user sees comes from the port's own per-draw work and per-frame decode, not from the driver.
- Persistent mapped buffers, multi-draw indirect, base-instance, instancing and compute shaders exist for a GPU-driven design.
- No tile memory, so MSAA costs real bandwidth; keep it optional.
