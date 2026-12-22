#!/usr/bin/env python3
"""K1 static rules for the Shield Tablet (Tegra K1, Android 7.0) guidelines.

Implements the rules in AGENTS.md section 3. Standard library only.

Usage:
  python3 tools/k1_lint.py --root . --format github
  python3 tools/k1_lint.py --root . --changed-files changed.txt --format github
  python3 tools/k1_lint.py --root . --format text --fail-on none

Exit code: 1 if any `error` severity hit was found (unless --fail-on none), else 0.
A hit is a prompt for review, not proof of a defect.
"""
import argparse
import fnmatch
import os
import re
import sys

C_CPP = ["*.c", "*.cc", "*.cpp", "*.cxx", "*.h", "*.hh", "*.hpp", "*.hxx", "*.inl"]
JVM = ["*.java", "*.kt"]
SHADERS = ["*.glsl", "*.vert", "*.frag", "*.comp", "*.geom", "*.tesc", "*.tese"]
BUILD = ["CMakeLists.txt", "*.cmake", "Android.mk", "Application.mk", "*.gradle", "*.gradle.kts"]
CUDA = ["*.cu", "*.cuh"]

# (id, regex, globs, evidence, severity, message)
RULES = [
    ("K1-ABI-001", r"-mfloat-abi=hard", BUILD, "knowledge", "warning",
     "Android armeabi-v7a uses softfp. Suggest -mfloat-abi=softfp."),
    ("K1-CUDA-001", r"\b__ldg\s*\(", CUDA, "source-cited", "warning",
     "__ldg is documented for compute capability 3.5 only (K1 is 3.2). Ask the author to check generated SASS."),
    ("K1-GL-001", r"texture_compression_astc_hdr", C_CPP + JVM, "verified-log", "error",
     "Device log lists ASTC LDR only. Do not ship HDR ASTC or require this extension."),
    ("K1-GL-002",
     r"QCOM_tiled_rendering|EXT_shader_framebuffer_fetch|EXT_multisampled_render_to_texture|ARM_shader_framebuffer_fetch",
     C_CPP + JVM + SHADERS, "verified-log", "warning",
     "Extension is absent on this device. Require a runtime extension check and a fallback."),
    ("K1-GL-003", r"\bglReadPixels\s*\(", C_CPP, "knowledge", "warning",
     "Can stall the pipeline. Confirm it is off the per-frame path or use a PBO."),
    ("K1-GL-004", r"\bglFinish\s*\(", C_CPP, "knowledge", "warning",
     "Blocks until the GPU is idle. Remove from the frame loop unless measured."),
    ("K1-PACE-001", r"eglSwapInterval\s*\([^,]+,\s*0\s*\)", C_CPP, "source-cited", "warning",
     "Uncapped submission adds latency. Cap deliberately or use frame pacing."),
    ("K1-RT-001", r"GL_RGBA16F", C_CPP, "measured", "notice",
     "RGBA16F renders at half the RGBA8 rate (opaque and blended). R11F_G11F_B10F is usually the cheaper HDR target "
     "when alpha is not needed. Time the pass with real content."),
    ("K1-GL-005", r"\bglProgramBinary\s*\(", C_CPP, "knowledge", "notice",
     "Cache key should include GL_VERSION, GL_RENDERER and build fingerprint; OTA updates can invalidate binaries."),
    ("K1-GL-006", r"\b[iu]vec[234]\b", SHADERS, "measured-game", "notice",
     "Integer multiply, shift and int/float conversion are slow on Kepler. Moving color math from int to float saved "
     "about 5 of 32 ms per frame in a real game. Fine for texelFetch coordinates and exact bit operations."),
    ("K1-VK-001", r"VK_FORMAT_R5G6B5_UNORM_PACK16", C_CPP, "measured", "notice",
     "Reported attachment- and blend-capable at runtime and renders correctly, contrary to the vkjson reading. "
     "Keep a runtime format-feature query."),
    ("K1-VK-002", r"VK_FORMAT_S8_UINT", C_CPP, "verified-log", "warning",
     "Absent from the format list. Use D24_UNORM_S8_UINT or D32_SFLOAT_S8_UINT for stencil. Query at runtime."),
    ("K1-VK-003", r"VK_GOOGLE_display_timing", C_CPP, "verified-log", "warning",
     "Not in the device extension list. Require a runtime check and a Choreographer or timer fallback for pacing."),
    ("K1-VK-004",
     r"VK_KHR_maintenance[1-9]|VK_EXT_debug_marker|VK_KHR_dedicated_allocation|VK_KHR_push_descriptor|VK_KHR_incremental_present",
     C_CPP, "verified-log", "warning",
     "Not in the device extension list. Enable only if enumeration reports it, with a fallback."),
    ("K1-VK-005", r"VK_API_VERSION_1_[1-9]|VK_MAKE_VERSION\(\s*1\s*,\s*[1-9]", C_CPP, "verified-log", "warning",
     "Device reports Vulkan 1.0.24. Do not require 1.1+ features or request a higher API version without a fallback."),
    ("K1-VK-006", r"\bvkCreatePipelineCache\s*\(", C_CPP, "knowledge", "notice",
     "Validate the cache header (pipelineCacheUUID, driver version) and discard on mismatch; OTA driver updates change it."),
    ("K1-VK-007", r"timestampPeriod", C_CPP, "measured", "warning",
     "The driver reports 3 ns; the real period is about 2.606 ns (15% error). Calibrate GPU timings against wall time "
     "or apply the measured value."),
    ("K1-VK-008", r"\bvkAllocateMemory\s*\(", C_CPP, "measured", "notice",
     "Each allocation costs at least about 74 KB of RAM and Vulkan commits memory at allocation. "
     "Suballocate buffers and images from large blocks."),
    ("K1-VK-009", r"VK_COMMAND_BUFFER_LEVEL_SECONDARY", C_CPP, "measured", "notice",
     "Multithreaded recording into secondary command buffers was no faster than inline recording on one thread and "
     "cost 45% more GPU time per draw. Require profiling evidence."),
    ("K1-VK-010", r"\bshaderFloat64\b|\bdouble\b|\bdvec[234]\b", SHADERS + C_CPP, "measured", "notice",
     "FP64 runs at about 12 GFLOPS (1/24 of FP32). Keep it out of hot shader code."),
    ("K1-CPU-001", r"-mfpu=neon(?![-\w])", BUILD, "measured", "notice",
     "-mfpu=neon means VFPv3. On the tablet, -mfpu=neon-vfpv4 was 14-29% faster on float kernels. Pair it with "
     "-mcpu=cortex-a15 (hardware divide, 7.7x). That code faults on devices without VFPv4 or IDIV, so keep it in a "
     "K1 variant. Check the disassembly for vfma and sdiv before claiming a gain."),
    ("K1-CPU-002", r"\b(sched|pthread)_setaffinity(_np)?\s*\(", C_CPP, "source-cited", "notice",
     "Affinity can help scheduling but breaks load balancing. Core hotplug behavior on this image is unverified. "
     "Require frame-time evidence."),
    ("K1-CPU-003", r"\b__builtin_prefetch\s*\(", C_CPP, "source-cited", "notice",
     "The A15 already prefetches in hardware. Software prefetch needs a measured gain in L1D refills and cycles."),
    ("K1-CPU-004", r"__attribute__\s*\(\(\s*(__)?packed|#pragma\s+pack\s*\(", C_CPP, "source-cited", "notice",
     "Unaligned accesses work but can cost extra cycles. Fine for file and network formats; "
     "check hot loops with PMU events 0x68 to 0x6A."),
    ("K1-AUD-001", r"\bnew\s+AudioTrack\s*\(|\bAudioTrack\.Builder\b", JVM, "measured-game", "notice",
     "On Android 7.0 a 32-bit app's AudioTrack thread can burn a whole core. Call setPositionNotificationPeriod with "
     "a finite period (no listener needed) and check the thread's CPU time."),
]

# Rule discipline from AGENTS.md: only these evidence levels may use `error`.
ERROR_OK = {"verified-log", "source-cited"}

SKIP_DIRS = {".git", "node_modules", "build", ".gradle", ".cxx", ".idea", "__pycache__", "out"}
NON_PROD = re.compile(r"(^|/)(tests?|tools?|editor|samples?|examples?|third_party|thirdparty|external|vendor|docs?)(/|$)",
                      re.IGNORECASE)
MAX_BYTES = 2_000_000

COMPILED = []
for rid, pat, globs, ev, sev, msg in RULES:
    assert sev != "error" or ev in ERROR_OK, f"{rid}: error severity needs verified-log or source-cited"
    COMPILED.append((rid, re.compile(pat), globs, ev, sev, msg))


def matches_glob(name, globs):
    return any(fnmatch.fnmatch(name, g) for g in globs)


def gh_escape_message(s):
    return s.replace("%", "%25").replace("\r", "%0D").replace("\n", "%0A")


def gh_escape_prop(s):
    return gh_escape_message(s).replace(":", "%3A").replace(",", "%2C")


def is_comment(line):
    t = line.lstrip()
    return t.startswith(("//", "/*", "*"))


def iter_files(root, changed):
    if changed is not None:
        for rel in changed:
            p = os.path.join(root, rel)
            if os.path.isfile(p):
                yield rel.replace(os.sep, "/")
        return
    for dp, dns, fns in os.walk(root):
        dns[:] = [d for d in dns if d not in SKIP_DIRS]
        for fn in fns:
            rel = os.path.relpath(os.path.join(dp, fn), root).replace(os.sep, "/")
            yield rel


def lint(root, changed):
    hits = []
    for rel in iter_files(root, changed):
        base = os.path.basename(rel)
        rules = [r for r in COMPILED if matches_glob(base, r[2])]
        if not rules:
            continue
        path = os.path.join(root, rel)
        try:
            if os.path.getsize(path) > MAX_BYTES:
                continue
            with open(path, "r", encoding="utf-8", errors="replace") as f:
                lines = f.read().splitlines()
        except OSError:
            continue
        non_prod = bool(NON_PROD.search(rel))
        for n, line in enumerate(lines, 1):
            for rid, rx, _g, ev, sev, msg in rules:
                if rx.search(line):
                    notes = []
                    if non_prod:
                        notes.append("path looks like test, tool, sample or vendored code")
                    if is_comment(line):
                        notes.append("line looks like a comment")
                    hits.append((rel, n, rid, ev, sev, msg, notes))
    hits.sort(key=lambda h: (h[0], h[1], h[2]))
    return hits


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--root", default=".", help="repository root (default: .)")
    ap.add_argument("--changed-files", help="text file with one repo-relative path per line; lint only these")
    ap.add_argument("--format", choices=["github", "text"], default="github")
    ap.add_argument("--fail-on", choices=["error", "none"], default="error")
    args = ap.parse_args(argv)

    changed = None
    if args.changed_files:
        with open(args.changed_files, encoding="utf-8") as f:
            changed = [ln.strip() for ln in f if ln.strip()]

    hits = lint(args.root, changed)
    for rel, n, rid, ev, sev, msg, notes in hits:
        full = msg + (" (" + "; ".join(notes) + ")" if notes else "")
        if args.format == "github":
            print(f"::{sev} file={gh_escape_prop(rel)},line={n},title={gh_escape_prop(f'{rid} [{ev}]')}::{gh_escape_message(full)}")
        else:
            print(f"{rel}:{n}: {sev}: {rid} [{ev}] {full}")

    counts = {s: sum(1 for h in hits if h[4] == s) for s in ("error", "warning", "notice")}
    print(f"k1_lint: {counts['error']} error, {counts['warning']} warning, {counts['notice']} notice", file=sys.stderr)
    return 1 if (counts["error"] and args.fail_on == "error") else 0


if __name__ == "__main__":
    sys.exit(main())
