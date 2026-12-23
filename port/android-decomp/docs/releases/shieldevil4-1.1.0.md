# ShieldEvil4 1.1.0

A fork of [CubeEvil4 by Andiweli](https://github.com/Andiweli/CubeEvil4-Android), modified by
[pandyssia](https://github.com/pandyssia) for the NVIDIA Shield Tablet. Not the original CubeEvil4 and not an
official release. Based on CubeEvil4 1.3.5.

> Keep a copy of your saves (app menu → Management → Export Player Data (.zip)). If an official CubeEvil4 is
> installed, Android refuses this APK until you uninstall it, which deletes its data.

For 32-bit ARM with VFPv4 (Cortex-A7, A15 or newer), Android 7.0 or later. Tested on a Shield Tablet K1 only.

## Fixed

- Textures no longer sharpen in steps when you enter an area (Shield Tablet).

## New

- "Film grain" option (Display > Effects): the game's own grain on or off, on by default.
- "Smooth gradients" option: fine grain instead of visible colour bands in light and fog.

## Changed

- Lighter shaders on the Shield Tablet: about 5 ms less graphics time a picture at the lake.
- Objects completely outside the picture are not drawn (Shield Tablet).
- Unchanging scenery stays in graphics memory instead of being copied for every picture (Shield Tablet).
- The upscaler runs once per game picture instead of at every screen refresh.

Not measured yet: heavy fights and the 60 FPS mode.

Source code: the tag `shieldevil4-1.1.0` of this repository, under the licences in [LICENSE](../../../../LICENSE)
and [port/LICENSE](../../../LICENSE).

---

Unofficial fan project, not affiliated with Capcom, Nintendo or CRI Middleware. You need your own copy of the game
(both discs); no game data is included.
