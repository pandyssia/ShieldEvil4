# Project: Resident Evil 4 (GameCube debug build G4BE08) → Android

if using adb to control tablet, turn screen off if not testing, turn screen on before running tests. tablet loses charge when screen on.

## Working together

- All project work is in English: chat replies, documentation, code comments and commit
  messages (project owner's decision, 2026-12-21; replaces the earlier rule to reply in
  German).
- The project owner does not program. Avoid jargon and briefly explain technical terms.
- Texts we build into the app or the game (menus, messages, error report, file names for
  testers) are in English (project owner's decision, 17 Oct 2026). Exception: the in-game
  app menu follows the phone's language (English as fallback, project owner's decision,
  21 Oct 2026; texts in
  `port/android-decomp/app/src/main/res/values*/strings_ingame.xml`, checked with
  `port/android-decomp/tools/check_translations.py`). All other texts, the error report
  and file names stay English.
- At the end of every task, say in a few sentences: what was achieved, what was tested
  (with the result), what comes next.
- Ask before every fundamental decision (architecture, changing the rules in this file).
  Make small technical decisions yourself.
- If a step needs the Windows PC or the Retroid (testing, fetching a report), always
  include the exact PowerShell commands to copy (repository
  `E:\Development\Android\CubeEvil4\RE4-Fixed`, disc data
  `E:\Development\Android\CubeEvil4\RE4-Discdata`; results are on the desktop in
  `RE4-Kern-App` or `RE4-Kern-Pruefung`). Project owner's decision, 15 Oct 2026.
- After every change that belongs in the app, include the commands for syncing with
  GitHub and for building: `git pull`, core build in WSL, then Android Studio; template
  and notes in `port/docs/lokal-bauen.md` (project owner's request, 22 Oct 2026).
- With every new alpha release, include the changes directly in the chat, short and to the
  point (English, for testers: Fixed / New / Changed, one sentence per item); the release
  text in `port/android-decomp/docs/releases/` stays just as short (project owner's
  decision, 21 Oct 2026).
- At the end of every milestone, output the finished start prompt for the next milestone
  as a code block to copy. It names the branch, the recommended intelligence level, and
  whether the work has to run in the cloud or locally on the Windows PC (with
  Retroid/disc data).

## Goal and strategy (binding)

Goal: the complete original game running natively on Android, with the original code from `src/`.

**End product (project owner's decision, 14 Oct 2026):** the app
**RE4-Android-Decomp** in `port/android-decomp/` (since 18 Oct 2026 the app is called
**CubeEvil4**, package name `com.ast.cubeevil4`, with its own icon instead of the Capcom
artwork; project owner's decision, because "Resident Evil" is a trademark) (Android Studio
2025, Gradle project of the app; taken over by subtree merge from the branch
`re4-standalone`, which itself stays unchanged as a reference state). There, the original
game core from the whole-program build (`port/whole/`) takes over all game logic. The app
remains a shell: disc import, GLES3 graphics, controller, sound output, menu. **No more
rebuilding room, enemy or event logic by hand**; the app's own game modules
(`r100_scenario.cpp`, `enemy_encounter.cpp`, `event_playback.cpp` …) are not extended and
are switched off in core mode.

- **Core mode:** `armeabi-v7a` (ARM32) for now, because only there does the core run
  without pointer truncation (see "ARM32 first").
- **The app's previous ARM64 mode** (its own game modules) is kept in parallel and stays
  buildable until the core replaces it completely.
- `port/android/` (old port app, Vulkan) is no longer the end product; it is only a source
  of individual proven parts.

**Whole-program approach:** all game code (`src/` except `src/lib/`) is compiled at once.
Only the platform layer is replaced (GX, VI, OS, DVD, PAD, AX, CARD, ARAM, CRI video). No
more extracting function by function. The generators and fingerprint manifests in
`port/tools/generate_*.py` and `port/config/*-sources.json` are not extended. They are
retired as soon as the whole-program build covers them.

**Recreating GX (project owner's decision, 15 Oct 2026):** the app shows what the game
itself draws through the GX graphics interface (logos, title menu, rooms, characters,
effects, submenus, HUD, subtitles). The GX library from `src/lib/` is compiled in; a
recreation of the graphics processor translates its commands (the GX FIFO) to GLES3. The
state bridge (redrawing models from the game state) remains a transitional and diagnostic
tool until GX shows everything. Plan and steps: `port/docs/gx-plan.md`.

**ARM32 first:** make `armeabi-v7a` playable first, then ARM64.
Reasons and numbers: `port/docs/whole-program-probe.md`
(ARM32: 133 errors, ARM64: an additional ~2900 pointer truncations).

**Stubs are allowed and welcome:** missing platform functions are generated automatically
as stubs that write to the log once, on their first call. Then run, find the crash
location, fix it, repeat.

## Rules

- Do not change `src/` and `include/`. The GameCube build (`ninja`) must keep matching the
  SHA1 checksums. Adaptations for the port are made as mechanical rewrites at build time
  (`port/tools/whole_prepare.py`), as replacement headers (`port/whole/include/`) or as
  small reviewed patches (`port/whole/patches/`). Every new rule and every patch is
  recorded in `port/docs/whole-program-status.md`.
- Port code lives in `port/`. Keep using proven parts: scheduler
  (`port/src/scheduler.cpp`, `stack_context.cpp`), file I/O, Yz2, ADB scripts; from the
  app (`port/android-decomp/`) disc import, GLES3 renderer, controller, sound output and
  the verified big-endian readers (as a comparison for the format converters).
- Disc data is big-endian: convert it when loading, never silently assume.
- Bugs of the prototype (original code that matches the SHA1 checksum) that the finished
  game does not have are fixed: as a patch in `port/whole/patches/`, marked in the patch
  header as "a bug of the prototype" (project owner's decision, 22 Oct 2026).
- No game files and no disc images in the repository.

## Testing

- **Cloud (Linux):** 32-bit host build with `-m32` (same pointer width as ARM32). The
  start script `.claude/hooks/session-start.sh` installs the compilers automatically in
  every cloud session. Game logic, loading and crashes are checked here. There is no disc
  data in the cloud. Tests that need it run locally.
- **Local (Windows PC + Retroid Pocket Flip 2 over ADB):** device tests only through the
  existing scripts, with the lock from `port/docs/adb-coordination.md`.
- A milestone only counts as reached once its test has actually been run. Explicitly
  label anything untested as such.

## Milestones

Progress and results are in `port/docs/whole-program-status.md`.
Every session reads that file first and updates it at the end.
Build and check: `port/tools/whole_build.sh`.

1. ✅ Trial run of whole-program compilation (`port/docs/whole-program-probe.md`)
2. ✅ All 600 game files compile without errors for ARM32 and 32-bit Linux
3. ✅ Linking: stub generator for all missing SDK/CRI functions, runnable 32-bit Linux
   program, every REL module as its own library
4. ✅ Boot with real disc data up to `gameRoomInit` (use the existing file/Yz2/scheduler code)
   — part A ✅ (cloud: platform layer without disc data), part B ✅ (local with disc data, i686 and armhf/qemu)
4.5 ✅ Make the core correct: C replacements for assembler functions, byte aggregates,
   `__FILE__` length (state in the status file)
5. ✅ First room (r100): game loop runs 10,000 frames without a crash, still without a picture
   (local with disc data, i686; format comparison and coverage without errors)
6. ✅ K2 "core into the app": ARM32 build of RE4-Android-Decomp with the core libraries,
   state bridge to the app's GLES3 renderer, title screen and r100 visible
   (Retroid, 16 Oct 2026)
6b. ✅ Recreate GX (`port/docs/gx-plan.md`): logos, title menu and r100 the way the game
   draws them (Retroid, 16 Oct 2026; r101 smooth at 1080p; open graphics bugs in the
   status file)
7. ✅ Controls: Retroid buttons like the GameCube controller, vibration
   (Retroid, 16 Oct 2026; touch later)
8. ✅ Audio: SDK sound libraries from `src/lib/` unchanged, DSP/AI recreated
   (Retroid, 16 Oct 2026; CRI ADX belongs to the movies)
9. ✅ Videos (SFD/MPV): CRI middleware from `src/lib`, picture through GX, ADX sound,
   START skips (Retroid and PC check, 16 Oct 2026)
10. ✅ Saving/loading: CARD library from `src/lib`, memory card as a file in the app,
   saving at the typewriter, loading, system data
   (Retroid and PC check, 17 Oct 2026)
11. ✅ Android polish (before 10b, project owner's decision, 17 Oct 2026: after that the
   APK goes to testers): app menu via SELECT (graphics options, memory card import/export
   `.gci` for Dolphin and GameCube, error log, depth of field with autofocus), holding
   SELECT for 1 second = the game's debug menu, diagnostic overlay removed, performance,
   Super Magnum reloading clarified (Retroid and PC check, 17 Oct 2026)
12. ✅ ARM64: fix pointer truncations, one APK for 32- and 64-bit devices
   (before 10b, project owner's decision, 17 Oct 2026: a tester has a device that only
   runs 64-bit apps; finish M11 first). Approach (project owner's decision, 17 Oct 2026,
   after the survey `port/docs/arm64-bestandsaufnahme.md`): **approach A, native 64 bit** –
   everything the game code points to lies below 4 GB; structures with a fixed layout
   (fixed slots, save game, data from the disc) keep their 32-bit layout
   (completed by project owner's decision, 27 Oct 2026: one APK with both ABIs since
   0.9.0-beta, ARM64 played on the Retroid)
10b. ✅ Room tour: play through many rooms via room select, collect crashes and graphics
   bugs (project owner's decision, 16 Oct 2026: after sound, videos and saving/loading;
   since 17 Oct 2026 after M11 and M12; since 27 Oct 2026 with both kinds of disc, branch
   `retail-eu-testrun`). State on 27 Oct 2026: tour on the PC with debug and EU discs 126/126 each
   (stage 4 with EU data, patch 0131), the three EU game messages resolved (0132 event subtitles in
   English), radio calls 13/14/15/17, eighth merchant marker (0133) and cheats during the tour checked
   on the PC; two more chapters on the Retroid without findings, bosses confirmed with one-hit kill;
   controller configuration (A, B, L2, R2, START, SELECT, D-pad fixed; X, Y, L1, R1, L3, R3 free;
   project owner's proposal, 27 Oct 2026) confirmed on the Retroid; ARM32 saving/loading confirmed on
   the Retroid, completed 27 Oct 2026 (intermediate steps 1.5×/2.5×/3.5× and stutter fix confirmed on
   the Retroid)
13. ✅ Retail discs (EU): CubeEvil4 also plays with the European retail discs (`G4BP08`), in
   parallel to the debug disc, which remains the reference (project owner's decisions, 26 Oct 2026:
   in parallel, no mixing of versions; debug menu hidden with EU discs, replaced by a cheat menu in
   the in-game menu, checked on the PC 27 Oct 2026, `port/docs/cheat-menu-plan.md`; all languages of
   the EU discs playable, step R7, chosen in the app's in-game menu, "LANGUAGE SELECT" removed from
   the title menu). Plan and steps R0–R8: `port/docs/retail-eu-plan.md`, branch `retail-eu`; R0, R1,
   R2 ✅ (26 Oct 2026); R4 (app import) and R7 (languages) confirmed on the Retroid (27 Oct 2026); R3
   (text tables, radio call bar) confirmed on the Retroid, R6 (no debug menu) checked on the PC, R5
   108/126 rooms (stage 4 open), R8 largely: ARM32 and ARM64 on the Retroid, version 0.92.0-beta
   (27 Oct 2026); completed 27 Oct 2026: two chapters with EU discs in German played through on the
   Retroid without findings, cheat menu confirmed on the Retroid; stage 4 with EU data in the test
   run and three game messages move to room tour 10b
14. ✅ Everything in `master` (project owner's decision, 27 Oct 2026): `retail-eu-testrun` (with
   `beta-updates` and `retail-eu`) merged into `master`, the three branches stay for now (do not
   delete); then release 0.93.0-beta from `master` (PC check of both kinds of disc, short test on the
   Retroid, 27 Oct 2026)

## Git

`master` has been the working state since milestone 14 (27 Oct 2026); `beta-updates`, `retail-eu`
and `retail-eu-testrun` are contained in it and stay until further notice. Working branch as
specified by the session. Commit and push after every completed step. Commit messages in English,
short and descriptive.
