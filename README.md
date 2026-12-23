# ShieldEvil4

A fork of **[CubeEvil4 by Andiweli](https://github.com/Andiweli/CubeEvil4-Android)**, modified by
[pandyssia](https://github.com/pandyssia) to run well on the **NVIDIA Shield Tablet** (Tegra K1, 32-bit ARM,
Android 7.0). It is not the original CubeEvil4 and not an official release.

**Download:** [releases](https://github.com/pandyssia/ShieldEvil4/releases). Current version: 1.1.0, based on
CubeEvil4 1.3.5.

ShieldEvil4 is an unofficial, non-commercial fan port that runs the original code of the GameCube version of
Resident Evil 4 natively on Android. This repository contains no game data: you need your own images of both
discs of your own copy.

## What this fork adds

### Speed (for the Shield Tablet)

| Change | Effect on the tablet |
|---|---|
| The layer that stands in for the GameCube's graphics chip runs on its own processor core (Shield Tablet only) | about 8-9 ms of each 33 ms game frame off the busiest core |
| Two vertex helper threads instead of one | about 3.5 ms a picture off the game thread |
| The 32-bit core is built for VFPv4 | about 1.5 ms a picture off the game's model work |
| Vertex ring buffer on by default | the app's benchmark at 2× went from 24.6 to 29.4 pictures a second |
| Fixed a sound thread that ran in a busy loop on 32-bit Android 7 | freed almost a whole processor core |
| Faster texture decoding, skinning, sound mixing and texture fingerprinting (NEON) | not timed on the tablet |
| Mipmaps made before a texture is first drawn (Shield Tablet only) | textures no longer sharpen in steps; a new view's first picture takes longer (129 instead of 115 ms at the lake) |
| 3D objects completely outside the picture are not drawn (Shield Tablet only) | about 2.5 ms a picture off the render thread at the lake |
| Unchanging scenery stays in graphics memory (Shield Tablet only) | 3-7 ms less copying a picture; no frame rate gain measured where the graphics chip is the limit |

The 32-bit build therefore **needs a processor with VFPv4** (Cortex-A7, A15 or newer). It does not run on
Cortex-A8 or A9 devices. Measurements and notes are in [port/docs/shield-k1/](port/docs/shield-k1/README.md).

### Picture

- Mipmaps for the game's textures, which end the shimmering of distant surfaces.
- Texture filter choices: Bilinear, Trilinear, and 2× to 16× anisotropic.
- "Distance sharpness" (mipmap bias): Normal, Sharp or Sharpest.
- "Smooth cutout edges" (alpha to coverage with MSAA), off by default.
- "Film grain": the game's own grain on or off, on by default.

### Menu and app

- Each option's explanation opens from a **?** button at the end of its row, one at a time. On a controller, press
  **Y** (**H** on a keyboard).
  
### Building on your own PC

You need Linux or WSL with the Android SDK, NDK 28.2.13676358, CMake 3.22.1 and Ninja, plus JDK 17. First the
game core, then the app, as the workflow does:

```sh
bash port/tools/whole_build_android.sh --ndk <path to the NDK> --abi armeabi-v7a
cd port/android-decomp
./gradlew :app:assembleCoreRelease
```

The APK is `port/android-decomp/app/build/outputs/apk/core/release/app-core-release-unsigned.apk`. Gradle leaves
it unsigned: sign it with `apksigner` before installing. A longer guide, in German and written for the upstream
author's setup, is [port/docs/lokal-bauen.md](port/docs/lokal-bauen.md).

## Installing

Use a device with **32-bit ARM support (`armeabi-v7a`) and Android 7.0 or later**. The APK has no 64-bit game
core, so a device that runs only 64-bit apps cannot play it.

```sh
adb install -r ShieldEvil4-<version>.apk
```

This fork uses the app ID of the original (`com.ast.cubeevil4`). If a version signed with a different key is
installed, Android refuses the update, and uninstalling **deletes the app's data**, including imported discs and
saves. This includes the official CubeEvil4. Export your saves first: app menu → Management → Export Player Data
(.zip).

On first start, import **Disc 1** and **Disc 2** (ISO, GCM or RVZ) of the same retail release: European
(`G4BP08`), US (`G4BE08`) or Japanese (`G4BJ08`).

For controls, texture packs and the other features, see the
[original project](https://github.com/Andiweli/CubeEvil4-Android) and its
[wiki](https://github.com/Andiweli/CubeEvil4-Android/wiki).

## Repository layout

| Path | Contents |
|---|---|
| `port/android-decomp/` | the Android app (Gradle project) |
| `port/whole/` | builds the whole game for Android: source rewrites, patches and the platform layer |
| `port/tools/` | build and check scripts |
| `port/docs/` | plans, status and the notes of this fork (`port/docs/shield-k1/`) |
| `port/android/` | the earlier port app, kept as reference only |
| `src/`, `include/` | the decompiled game, left unchanged |
| `configure.py`, `tools/`, `config/`, `docs/`, `orig/` | the decompilation's own build system, for the GameCube original; not needed for the Android app |
| `.github/workflows/android.yml` | the APK build |

The decompilation underneath is by [adonis-singh](https://github.com/adonis-singh/re4).

## Credits and license

**CubeEvil4 by Andiweli** - https://github.com/Andiweli/CubeEvil4-Android

| What | Whose | License |
|---|---|---|
| The Android port in `port/` | Andiweli; changes in this fork by pandyssia | GPL-3.0-or-later, with an additional permission for the game code and additional terms (attribution, modified versions, the name): [port/LICENSE](port/LICENSE) |
| The decompilation's own tools, configuration and documentation (`configure.py`, `tools/`, `config/`, `docs/`) | the decompilation's authors | CC0 1.0: [LICENSE](LICENSE) |
| The game code (`src/`, `include/`) | Capcom | none of these: Capcom's property |
| The GameCube SDK and the CRI middleware (`src/lib/`) | Nintendo, CRI Middleware | none of these: their property |
| Libraries and icons from others in `port/` | their authors | their own licenses, see their notices |
| Game data | Capcom | not included: you need your own copy of the game |

## Legal

- **Unofficial fan project.** Not affiliated with, endorsed by, sponsored by or approved by Capcom Co., Ltd.,
  Nintendo Co., Ltd. or CRI Middleware Co., Ltd.
- **Trademarks.** Resident Evil, Biohazard and related names, characters and logos are trademarks of Capcom.
  GameCube and Nintendo are trademarks of Nintendo. CRI, ADX and Sofdec are trademarks of CRI Middleware. Android
  is a trademark of Google LLC.
- **Copyright.** Resident Evil 4 © CAPCOM CO., LTD. 2005. The reconstructed game and SDK source in this
  repository remains the property of its owners and is published for research, interoperability and
  preservation only.
- **No game data or textures.** No game data, disc images or replacement textures are included or distributed.
- **No warranty.** Provided "as is". Use it at your own risk.
- **Rights holders.** If you represent Capcom, Nintendo or CRI Middleware and have concerns, please contact the
  maintainer of this fork.

If you do not own the game, please buy it, for example Capcom's
[Resident Evil 4 remake](https://www.residentevil.com/re4/).
