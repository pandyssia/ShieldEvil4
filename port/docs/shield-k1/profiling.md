# Profiling on the Shield Tablet

The first K1 profiles were taken on 2026-12-12 (findings.md sections 12, 13).

## Recipe that works on the Shield

From the owner's PC with `adb`, game running at the spot to measure.

- Test switches: `am force-stop com.ast.cubeevil4`, then `am start -n com.ast.cubeevil4/com.ast.re4decomp.MainActivity --es coreSettings 'NAME=1'`. They last until the app is closed. Useful: `RE4_GX_THREADS`, `RE4_GX_REUSE` (0 off, 1 on, 2 check, 3 counts unchanged scenery and whether the cache flushes tell of every change, 4 keeps it in graphics memory, 5 checks what 4 would keep), `RE4_GX_CULL` (0 off, 1 draws beside the picture left out, 2 drawn and checked, 3 the check of the check), `RE4_GX_MIPS_NOW`, `RE4_GX_DRAW_SIZE`.
- Log: `/sdcard/Android/data/com.ast.cubeevil4/files/logs/core-log.txt`; every 600 pictures it gives the game thread's time, the render thread's split and the ring copy.
- Thread load: read `/proc/<pid>/task/*/stat` twice, 40 s apart.
- The GitHub APK is a release build since 2026-12-17, which `run-as` refuses: profiling needs a debug build (`assembleCoreDebug` in the workflow).
- Profiler: the 32-bit ARM `simpleperf` from AOSP, copied to `/data/local/tmp`, then into the app's folder with `run-as com.ast.cubeevil4 cp`. First `adb shell setprop security.perf_harden 0` (lasts until reboot).
- Record with `-e cpu-clock -f 2000` for 30 s; DWARF call chains do not work on this device. Report: `run-as com.ast.cubeevil4 ./simpleperf report -i perf.data --tids <tid> --sort dso,symbol`.
- Function names need the unstripped libraries of the same build (artifact `symbols-<commit>`, kept 14 days).
- Afterwards: delete both copies of `simpleperf` and `perf.data`, and set `security.perf_harden` back to 1.
- **Profile build (2026-12-22):** `gh workflow run android.yml --ref <branch> -f profile=true`: optimised like the release but debuggable; artifact `profiler-<sha>` has simpleperf and the libraries with symbols.
- **`run-as` fails when the app's data was moved to the SD card** ("corrupt installation"). Then let the app run the profiler itself: `adb forward tcp:8700 jdwp:<pid>`, connect `jdb`, stop in `CoreActivity.dispatchTouchEvent` (tap the screen), `print java.lang.Runtime.getRuntime().exec("/system/bin/sh <script in the app's external files folder>")`, then `cont`.
- **Compare options inside one run**, never two starts (heat): `RE4_GPU_BENCH=S/M/A/D/I/T/H/P/G/U/F,...` (G smooth gradients, U upscaler: 0 off, 1 SGSR, 2 FSR; F float shaders 0/1) with `RE4_GPU_BENCH_DELAY` and `RE4_GX_WARM=0`; 15 s a step.
- The performance lines are **off by default**: start with `RE4_GX_STATS=1` (findings.md section 26).
- Log lines every 10 s: `GX present:` (screen passes, upscaler), `GX menu settings:` (the menu's values, not test switches).

## Without `adb`

- The app keeps its own log: **SELECT > Management > Error log > Save report** gives a zip with `logs/core-log.txt` (this run), `logs/previous/` and `logs/last-crash/`. Save it before closing the game, or take the previous run from the next one. Check the times: an old crash stays in `last-crash`.
- Test switches cannot be set from the menu. A test build has to turn them on itself (`CoreActivity`, gated on `Build.DEVICE` `shieldtablet`) on its own branch.
- When comparing halves or runs, compare cycles (ms x MHz): a lighter load lowers the clock and inflates the milliseconds. A test that alternates every 30 s in one view compares best.

## Reading `core-log.txt`

- `GX core: 600 chunks, ...` every 600 game pictures: time per picture, waiting for the renderer, idle, FIFO and list bytes, vertices, processor time, clock. With the layer thread on, the processor time is the layer thread's.
- `GX thread: the layer on its own thread` once, when the thread starts.
- `VIFlush` comes twice per game picture, so anything counted per `VIFlush` is per half picture.
- `GX: the command stream lost its place` or `unknown command`: the decoder is out of step; the lines before it matter.
- Threads worth looking at: the game thread, `re4-gx-layer`, the two vertex helpers, the render thread, `AudioTrack`.

## Reading a `simpleperf` profile with upstream's tool

```
python3 port/tools/android_profile.py RAW.txt THREADS.txt [symbol dirs...]
```
- `RAW.txt`: `simpleperf report --sort tid,dso,vaddr_in_file -n`
- `THREADS.txt`: `simpleperf report --sort tid,comm -n`
- Needs the NDK (`ANDROID_NDK_HOME`, default `/opt/android-ndk-r28c`) for `llvm-symbolizer`, and the unstripped libraries of the same build.

## Static check

```
python3 port/docs/shield-k1/reference/k1_lint.py --root . --format text
```
Last run on upstream `dd6efc3a`: 0 errors, 164 warnings, 2,226 notices (mostly `double` noise). Only a handful of render-path hits are real candidates; see findings.md section 4.

## Handoff convention

Only the fork owner can run the tablet: give exact PowerShell or `adb` commands to copy, or ask for the saved report, and say what to do in the game while it records.
