# Guitar Hero 2 for Android

An experimental Android port of the US PlayStation 2 release of *Guitar Hero II*.
The game runs as native ARM64 code translated by PS2Recomp. You supply the
original disc image for the songs, menus and other game data.

[Android guide](android/README.md) · [Build from source](android/README.md#build-from-source) · [Credits](CREDITS.md) · [License](LICENSE)

## Requirements

| Component | Requirement |
| --- | --- |
| Device | Android 13 or later on 64-bit ARM (`arm64-v8a`) |
| Graphics | Vulkan 1.0+ or OpenGL ES 3.1+ |
| Disc | US PS2 release (`SLUS-21447`) in ISO, BIN or CHD format |
| Input | Touchscreen, gamepad or keyboard |

## Start playing

1. Install the APK from the [latest stable release](https://github.com/p4z8n1vr/gh2-android/releases/latest),
   open **Guitar Hero 2** and tap **Allow file access**.
   Enable **All files access** in Android Settings, then return to the app.
2. Tap **Import disc** to copy your image, or put it in
   `/storage/emulated/0/GH2/` yourself. The launcher checks the executable
   and archive before enabling **Play**.
3. Tap **Play**. On the title screen, press **Start** and choose a profile
   or **Guest**. Use ↑ and ↓ to navigate, green to select and red to go back.

Touch frets strum automatically. Tap several together for a chord or hold
for a sustain. Tap the pencil to [customize the controls](android/README.md#controls).

The launcher checks for [updates](android/README.md#updates) on startup.
You can play offline.

## Graphics and language

Under **Settings → Renderer**, **Auto** tries Vulkan first and switches to
OpenGL ES if Vulkan fails to initialize. The **OpenGL** option selects
OpenGL ES directly. See [renderer settings](android/README.md#choosing-a-renderer)
for driver support and troubleshooting.

Open **Settings → Options → Language** to choose **System default**,
**English**, **Bahasa Indonesia**, **Русский**, **Español**, **हिन्दी** or **Français**.
The launcher and touch editor switch immediately. Game menus and tutorials
use it the next time you start the game.

## Build from source

You need a full Git checkout with submodules and your own US retail executable
at `assets/SLUS_214.47`. Follow the [build guide](android/README.md#build-from-source)
for SDK setup, signing and APK verification.

## Credits

[p4z8n1vr](https://github.com/p4z8n1vr) ported
[GHClassic](https://github.com/noahbaxter/GHClassic) by Noah Baxter to Android.
The port uses [PS2Recomp](https://github.com/noahbaxter/PS2Recomp/tree/ghrecomp)
and [SDL3](https://github.com/libsdl-org/SDL) with
[Vulkan](https://github.com/KhronosGroup/Vulkan-Docs) and [OpenGL ES](https://www.khronos.org/opengles/)
renderers.

See [all credits and acknowledgments](CREDITS.md) for contributors, libraries,
tools, artwork and references.

## License

The project code is licensed under the [GNU GPL version 3](LICENSE).
[Fonts and third-party components](CREDITS.md#licenses-and-notices) have
their own terms.

This unofficial fan project is independent of Activision, Harmonix and
RedOctane. Guitar Hero and related names, games and trademarks belong to
their respective owners. The repository excludes the retail executable
and disc images.
