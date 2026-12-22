# Syncing the local copy with GitHub and building the app (Windows PC)

Project owner's request (22 Oct 2026): after changes that belong in the app, every session includes
these commands. Folder: repository `E:\Development\Android\CubeEvil4\RE4-Fixed`, branch
`beta-updates` (working branch since 26 Oct 2026, project owner's decision; before that
`claude/adoring-pasteur-h5s2fw`, and before that `gui-optimisations` and `beta-optimisations`, all contained in it).

## 1. Get the current state from GitHub (PowerShell)

```powershell
cd E:\Development\Android\CubeEvil4\RE4-Fixed
git status
git pull --no-rebase origin beta-updates
```

- Does `git status` show changed files (`modified: …`)? Then another chat is currently working in
  this folder. Ask it to commit its changes, merge with `git pull --no-rebase origin
  beta-updates` and push; then run `git pull` here again.
  Untracked files (`Untracked files: AGENTS.md, core/, …/src/core/assets/`) do no harm.
- If the output of `git pull` contains **CONFLICT**: do not continue, send the output to the
  chat.

## 2. Build the game core (PowerShell, runs in WSL)

```powershell
wsl --exec bash -lc "if [ ! -d ~/re4-build/.git ]; then git -c safe.directory='*' clone -q /mnt/e/Development/Android/CubeEvil4/RE4-Fixed ~/re4-build; fi && cd ~/re4-build && git -c safe.directory='*' fetch -q /mnt/e/Development/Android/CubeEvil4/RE4-Fixed HEAD && git checkout -q --detach FETCH_HEAD && git log -1 --format='Stand: %h %s' && port/tools/whole_build_android.sh --into /mnt/e/Development/Android/CubeEvil4/RE4-Fixed/port/android-decomp/app --abi all"
```

- Builds the core from the state fetched in step 1, in its own WSL folder (`~/re4-build`): the
  room tour (`~/re4-kern`) is not disturbed. The first time takes 10–60 minutes, after that only
  what changed is built (a few minutes if the core did not change).
- The first line `Stand: …` ("state") names the commit; it must be the one the chat named.
- Good: `0 failed build steps` twice and `Kern-Bibliotheken …` ("core libraries") twice. If it says
  **FEHLER** ("error"), send the output to the chat.
- Always run this, even if only the app changed: without changes it finishes quickly.

## 3. Build the app and put it on the Retroid

Build in Android Studio as usual (variant "core") and install on the Retroid (Run with the Retroid
connected). If a chat is currently running device tests over ADB, install only after they finish
(`port/docs/adb-coordination.md`).

The sideload APK (data folder of your choice, from 1.0) is the variant "sideload": Build → Generate Signed App Bundle or
APK → APK → the same signature as for "core" → Build Variant `sideloadRelease`. For the GitHub release, upload it as
`CubeEvil4-<Version>-Android-sideload.apk` next to the normal APK. It needs the same game core from
step 2 and installs over the normal app (and vice versa).

### Texture Packer (separate app, branch `textures`)

In Android Studio, choose "packer" instead of "app" in the run configuration selector at the top, then build
and install as usual. It does not need the game core from step 2. Without Android Studio (PowerShell in the folder
`port\android-decomp`): `.\gradlew.bat :packer:assembleDebug`; the APK is then at
`port\android-decomp\packer\build\outputs\apk\debug\packer-debug.apk`.

### Texture Packer for Windows (window and command line)

Needs neither WSL nor Android Studio, only Visual Studio (C++) and CMake. PowerShell:

```powershell
cd E:\Development\Android\CubeEvil4\RE4-Fixed\port\tools\texpack
powershell -ExecutionPolicy Bypass -File .\build.ps1 -Out "E:\Development\Android\CubeEvil4\builds\converter-tool"
```

Good: `… checks, 0 failed` and `Built …` twice. After that, `CubeEvil4-TexturePacker.exe` (the window) and
`CubeEvil4-TexturePacker-Console.exe` (the command line) are in the given folder (`port/docs/textur-packer-windows.md`).

## Switching to `beta-updates` (once)

If you are still on `claude/adoring-pasteur-h5s2fw`, `beta-optimisations`, `gui-optimisations`,
`claude/re4-start-controls` or `performance` (all are contained in `beta-updates`; the old
branches no longer exist on GitHub, so a `git pull` on them fails):

```powershell
cd E:\Development\Android\CubeEvil4\RE4-Fixed
git status
git fetch origin beta-updates
git switch beta-updates
git pull --no-rebase origin beta-updates
```
