# Guitar Hero 2 for Android

An experimental ARM64 port of the US PlayStation 2 release of *Guitar Hero II*.
PS2Recomp translates the game executable to C++ at build time. The Android
runtime uses SDL3 with Vulkan or OpenGL ES. The Kotlin launcher uses Jetpack
Compose and Material 3.

| Requirement | Supported configuration |
| --- | --- |
| Android | Android 13 or later, 64-bit ARM |
| Graphics | Vulkan 1.0+ or OpenGL ES 3.1+ |
| Game | US PS2 release, `SLUS-21447`, in ISO, BIN or CHD format |
| Input | Touchscreen, gamepad or keyboard |

## Start playing

1. Install the APK and open **Guitar Hero 2**.
2. Tap **Allow file access**, grant **All files access** in Android Settings, then return to the app.
3. Place your own disc image in `/storage/emulated/0/GH2/` or use **Import disc** to copy it there. The launcher checks the executable and archive before enabling **Play**.
4. Tap **Play** to enter landscape mode. Use the pencil icon to edit the touchscreen layout. Connecting a gamepad hides the overlay, and disconnecting it restores the controls.

Touch controls use automatic strumming. Tap a fret to play, tap several
together for a chord or hold to sustain a note.

Under **Graphics → Renderer**, **Auto** tries Vulkan first and switches to
OpenGL ES if Vulkan fails to initialize. Select **Vulkan** or **OpenGL** to
use a specific renderer on every launch.

Choose **English**, **Bahasa Indonesia** or **System default** at the bottom
of **Graphics → Options → Language**. The same choice applies to the launcher,
the in-game menus and the touchscreen editor.

Start with the default 60 FPS cap. The launcher
also offers 30, 90 and 120 FPS limits, render resolution, anti-aliasing, VSync,
widescreen, a performance overlay and optional custom drivers for compatible
Adreno devices. Actual frame rates depend on the device.

See the [Android guide](android/README.md) for save locations, controls,
driver compatibility, build instructions, APK signing and verification.
Building requires your own `assets/SLUS_214.47`. Keep disc images, the
original executable, generated code and signing credentials out of Git.

## Credits

This port builds on [GHClassic](https://github.com/noahbaxter/GHClassic) by Noah Baxter.

- [SDL3](https://github.com/libsdl-org/SDL) for Android integration, audio and input
- [AdrenoTools](https://github.com/bylaws/libadrenotools) for optional Vulkan driver loading
- [PS2Recomp](https://github.com/ran-j/PS2Recomp) ([fork](https://github.com/noahbaxter/PS2Recomp/tree/ghrecomp))
- [luisfelipe1004](https://github.com/luisfelipe1004): [performance patches](https://github.com/noahbaxter/GHClassic/compare/a04cdbfc...d3485bef) for steady frame pacing
- Project Deluge: debug builds of GH1, GH2 and Rocks the 80s that the function names come from, matched onto the retail executable
- [MiloHax](https://github.com/hmxmilohax): those builds collected ([milo-executable-library](https://github.com/hmxmilohax/milo-executable-library)), menu script references ([milo-script-library](https://github.com/hmxmilohax/milo-script-library)), and [gh2-calibration-fix](https://github.com/hmxmilohax/gh2-calibration-fix)
- [PCSX2](https://github.com/PCSX2/pcsx2) and [psx-spx](https://psx-spx.consoledev.net/): SPU2 reference code/reverb coefficients
- [ps2tek](https://github.com/PSI-Rockin/ps2tek): PS2 hardware reference
- [ps2sdk](https://github.com/ps2dev/ps2sdk) and mymc: memory card format, sound library names
- [libchdr](https://github.com/rtissera/libchdr): reading `.chd` disc images
- [Redump](http://redump.org/): disc hashes the images are checked against
- ["Silent Hill 3 Ps2 Game cover"](https://skfb.ly/oR9ZT) by eyewideasca, [CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/): the campaign picker's game case
- [Staszek Szybki Jest](https://commons.wikimedia.org/wiki/File:Simple_gold_crown.svg) on Wikimedia Commons: the full combo crown (public domain)

## License

GPL-3.0, see [LICENSE](LICENSE).

This is an unofficial fan project, not affiliated with or endorsed by Activision, Harmonix or RedOctane. Guitar Hero and all related names, marks and games belong to their owners. This repository does not include any game assets. You need your own copy of the game to build or play it.
