# Android guide

Guitar Hero 2 runs as an ARM64 Android app with Vulkan and OpenGL ES renderers.
The launcher and game use separate processes so each launch starts with fresh
game state. The application ID is `com.p4z8n1vr.gh2`.

## Disc setup and saves

The game requires the full US retail PS2 disc, **SLUS-21447**. Use your own
ISO, BIN or CHD image. The executable alone does not contain the songs or
graphics.

1. Open **Guitar Hero 2** and tap **Allow file access**. Enable **All files access** for the app in Android Settings.
2. Return to the launcher. It creates `GH2` at the root of primary shared storage. On the primary Android user profile the path is `/storage/emulated/0/GH2`.
3. Copy the image into that folder or its optional `ISO` subfolder. The launcher scans automatically and checks the retail executable, archive index and data files. It tries `GH2.iso` first, then other supported files. Use **Rescan** if a file manager has just finished a transfer.
4. Alternatively, tap **Import disc** to copy a file from another location. This requires free space for a complete copy. The importer checks the copy before publishing it and preserves existing files.
5. Tap **Play**. The game and touch editor request landscape in full screen and follow the available window in split-screen mode.

| Location under `GH2/` | Purpose |
| --- | --- |
| `GH2.iso` or `ISO/` | Recommended disc locations |
| `save.bin` | Career and player progress |
| `state.ini`, `settings.ini`, `input.ini` | Game state and native settings |
| `GHClassic.ps2` | Optional exported memory card |
| `GHClassic.log` | Runtime diagnostics |

Back up saves before replacing files. Other apps with broad storage access can
modify this directory. On upgrade, the launcher copies legacy private saves
and configuration only when the destination is missing. It can still read an
older private disc under `files/PUT_DISC_HERE/` without making a second copy.
This migration requires the same application ID and access to the old app data.

The touch layout, launcher preferences, driver libraries and Vulkan pipeline
cache stay in app-private storage. Clearing app data removes them.

## Controls

Use the arrows to navigate. Green selects and red goes back. During songs,
touch controls use the game’s native gamepad mode. Tap a fret to play a note
automatically. Tap multiple frets together for a chord, hold for a sustain,
or release and tap again for repeated notes. For open notes, tap ↑ or ↓ with
no frets held. Slide right on **Whammy** to bend sustained notes. Tap ★ for
Star Power or **Start** to pause. Touch scores use the gamepad category.

Tap the pencil at the top of the game screen to open **Customize controls**.
Drag a button to move it. Tap it to adjust its size (50–175%), position,
opacity or visibility. **Settings** includes global opacity (10–100%, default
65%), labels, haptics, left-handed mirroring and grid snapping. Button opacity
multiplies global opacity. At 80% global opacity a 50% button appears at 40%.

Use **Individual buttons** to recover hidden or overlapping buttons. Choose
**Test** to try chords, strumming and Whammy, then **Edit** and **Save** to
apply the layout. Connecting a gamepad automatically hides the touch overlay
and pencil. Disconnect it to resume touch input.

## Graphics and performance

Tap **Graphics** below the main button to adjust settings. Changes are saved
automatically. Use **Back** to return to the launcher and check the selected
renderer, resolution and frame limit before tapping **Play**.

| Setting | Options |
| --- | --- |
| Renderer | Auto (default), Vulkan or OpenGL |
| Frame limit | 30, 60 (default), 90 or 120 FPS |
| Render resolution | Native display, 480p, 720p (default), 1080p or 1440p |
| MSAA | Off, 2×, 4× (default) or 8×, subject to GPU support |
| Performance overlay | Off, FPS, frame-time graph or full timing breakdown |
| Presentation | VSync, widescreen or classic aspect ratio |
| Startup | Skip intro |
| Language | System default, English or Bahasa Indonesia |

### Language

Open **Graphics → Options → Language** at the bottom of the page. In
Indonesian, the path is **Grafis → Opsi → Bahasa**. Android remembers the
selection for the app. The launcher updates immediately and the next game
launch uses the same language for menus, prompts, tutorials and touch controls.
**System default** follows the device language and falls back to English.
The disc stays untouched. Songs, recorded audio, artwork and proper names
remain in their original form.

### Frame pacing

The launcher requests a compatible display mode. VSync, Android power policy,
thermal limits and GPU load can reduce the actual frame rate. Use the FPS
overlay to check frame pacing. Try 720p and lower MSAA if gameplay stutters.

### Choosing a renderer

**Graphics → Renderer** saves your selection for the next launch. **Auto**
tries Vulkan 1.0 first and falls back to OpenGL ES 3.1 if Vulkan fails to
initialize. If a custom driver cannot load, Auto tries system Vulkan first.
An explicit selection uses only that renderer. To troubleshoot artifacts or
a crash during play, change the renderer in the launcher and restart the game.

**OpenGL** uses the system OpenGL ES driver and the PS2 lighting path.
The launcher hides Vulkan driver controls and retains your selection for
later. Xbox 360 lighting, post-processing and GPU pass timings are Vulkan
features. Both renderers support display scaling, MSAA and the FPS overlay.

### Custom Vulkan drivers

The system driver is the default. On a compatible Qualcomm Adreno device,
open **Graphics → Vulkan driver** and tap **Install driver**. Choose a trusted
AdrenoTools ZIP with `meta.json` and ARM64 shared libraries at the root.
The metadata must specify the Vulkan library filename in `libraryName`.
The optional `name` field supplies the display name, which defaults to the
library filename. Packages can also specify `minApi`. The installer limits
packages to 32 entries, 128 MiB uncompressed and 64 KiB of metadata.

**Only install drivers you trust.** The driver runs native code with the app’s
permissions, including shared file access. Package validation cannot establish
trust or guarantee compatibility. The launcher never loads a custom driver
from shared storage.

Only one custom driver can be installed at a time. After installation, the
launcher shows the driver name and changes **Install driver** to **Uninstall driver**.
The driver is enabled for the next launch. Turn off the switch next to its
name to use the system driver while keeping the custom driver installed.
To change drivers, tap **Uninstall driver** and confirm. This deletes the
app’s private copy, restores the system driver and makes **Install driver**
available again. Your original ZIP is kept.

## Build from source

Use a full Git checkout with submodules. On a Linux build host, install Git,
Python 3.11+, CMake 3.25+, Ninja, a C/C++ compiler and a JDK. The tested
toolchain uses JDK 27, Gradle 9.9.4, AGP 9.5.3, Kotlin 2.5.0, Compose BOM
2026.12.00 and C++23. Set `JAVA_HOME` and `ANDROID_HOME` before building.

Place the original US executable at `assets/SLUS_214.47` in the repository
root. The translation step checks it against `config/executables.toml`. Keep
this file and any test image in the ignored `assets/` directory.

Run from the repository root.

```sh
git submodule update --init --recursive
"$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" \
  "platform-tools" "platforms;android-37.2-ext25" "build-tools;37.0.0" \
  "ndk;30.0.16248370" "cmake;4.4.5"
cd android
./gradlew :app:assembleDebug
"$ANDROID_HOME/platform-tools/adb" install -r app/build/outputs/apk/debug/app-debug.apk
```

The minimum API is 33, the target is 37 and the compile SDK is 37.2 with
extension 25. Gradle runs `:app:recompile` before CMake configuration.
Generated sources go to `build/android-recomp/output/` and logs to
`build/logs/` at the repository root. The first build downloads dependencies
and compiles thousands of functions. Set `CMAKE_BUILD_PARALLEL_LEVEL=1` to
reduce peak memory usage.

Gradle downloads the official SDL Android archive and verifies its SHA-256
checksum and Git revision before extracting the Java and ARM64 libraries.
Update the SDL submodule, archive version and checksum together. CMake uses
the submodule headers and applies the AdrenoTools patch to a separate build
directory for each variant. The source checkouts stay unchanged.

## Release builds

Gradle reads the version name from `android/version.txt` and computes the
version code with `git rev-list --count HEAD`. Run `git fetch --unshallow`
first if your checkout is shallow.

Export all four variables from a local secret store or CI before building an
APK for distribution. Keep the keystore outside the repository.

| Variable | Value |
| --- | --- |
| `GH2_KEYSTORE` | Absolute path or path relative to the repository root |
| `GH2_KEYSTORE_PASSWORD` | Keystore password |
| `GH2_KEY_ALIAS` | Release key alias |
| `GH2_KEY_PASSWORD` | Private key password |

Run the following commands from `android/`.

```sh
./gradlew :app:assembleRelease
./verify-apk.py --release
```

The release variant runs R8 and resource shrinking, then signs
`app/build/outputs/apk/release/app-release.apk` with V1, V2 and V3.
If any signing variable is missing or blank, Gradle warns and signs with
the local debug key. **Do not distribute debug-signed builds.** Invalid
credentials supplied as a complete set cause a build failure. Verify the
signer before distribution. Android updates require a matching signing key.
Keep `app/build/outputs/mapping/release/mapping.txt` for crash reports.

## Verification

Run from `android/` after building the corresponding variants.

```sh
./gradlew :app:testDebugUnitTest :app:lintDebug :app:lintRelease
./verify-apk.py
./verify-apk.py --release
./test-arm64.sh
./test-vulkan.sh
./test-gles.sh
```

- Unit tests exercise touch input, layout persistence, file discovery, save migration, launch arguments and driver archive validation.
- APK checks cover the manifest, version, signing schemes, JNI descriptors, ARM64 exports, 16 KiB alignment, shaders and exclusion of retail game files. Release verification uses `apksigner` from API 24 onward for V2 and V3. The JDK checks V1 on every payload entry, including `META-INF` resources, and compares its signer to the APK certificate.
- On Linux x86-64, the ARM64 test uses `qemu-aarch64` from qemu-user or `QEMU_AARCH64`. It checks translated dispatch, boot, input, saves, memory cards and chart handling. With `assets/GH2.iso` or an absolute path in `GHC_TEST_DISC`, it also validates the image and compares the in-memory archive index with `GEN/MAIN.HDR`. Optional tools `genisoimage` and `chdman` enable synthetic image tests.
- The Vulkan test uses the Android shaders and a host Vulkan driver. It checks twelve offscreen frames, including reduced depth-format and sample-count support. It uses SDK Emulator SwiftShader when available, or a driver selected by `VK_DRIVER_FILES`.
- The OpenGL ES test needs EGL and GLES development libraries. It uses a surfaceless EGL context to check depth, orientation, lighting, textures, screen copies, MSAA and presentation. Set `LIBGL_ALWAYS_SOFTWARE=1` to use Mesa software rendering.

On a physical device, test all three renderer choices, permission changes, automatic disc detection,
controller hot-plugging, editor save and resume, driver switching, audio sync,
frame pacing and progress after a cold start.
