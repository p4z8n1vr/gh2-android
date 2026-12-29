# Android guide

[Project overview](../README.md) · [Credits](../CREDITS.md) · [License](../LICENSE)

Guitar Hero 2 runs on ARM64 devices with Android 13 or later and either
Vulkan 1.0+ or OpenGL ES 3.1+. The launcher and game run in separate
processes under the application ID `com.p4z8n1vr.gh2`.

- **Playing** — [Disc setup and saves](#disc-setup-and-saves) · [Updates](#updates) · [Controls](#controls) · [Graphics](#graphics-and-performance) · [Language](#language)
- **Building** — [Build from source](#build-from-source) · [Release builds](#release-builds) · [APK verification](#apk-verification)

## Disc setup and saves

Use your own US PlayStation 2 copy of *Guitar Hero II* (`SLUS-21447`).
Keep the complete ISO, BIN or CHD image on the device for gameplay.

1. Open **Guitar Hero 2** and tap **Allow file access**. Enable **All files
   access** for the app in Android Settings.
2. Return to the launcher. It creates a `GH2` folder in primary shared
   storage, usually `/storage/emulated/0/GH2/`.
3. Copy your image into `GH2/` or `GH2/ISO/`, or tap **Import disc** to copy
   it into `GH2/` from another location. Importing requires space for a
   full copy and preserves existing files.
4. Tap **Play**. If the guitar guide appears, press green to continue.
   Press **Start** on the title screen, then select a profile or **Guest**.

The launcher automatically scans `GH2/` before `GH2/ISO/` and tries `GH2.iso`
first in each folder. Tap **Rescan** if a new file has yet to appear.
The [disc checks](app/src/main/cpp/disc_image.h) verify the retail executable,
the archive index structure and the last byte of each archive part.
They can detect incomplete copies but cannot detect every damaged file.

### Files and backups

| Path under `GH2/` | Contents |
| --- | --- |
| `save.bin` | Career and player progress |
| `state.ini` | Profile and menu selections |
| `settings.ini`, `input.ini` | Game settings and controller bindings |
| `GHClassic.ps2` | Optional exported PS2 memory card |
| `songs/` | Custom song folders, scan results and `badsongs.txt` |
| `cache/` | Generated game data and the saved startup image |
| `GHClassic.log` | Runtime diagnostics, including renderer messages |

Back up your saves and settings before replacing files. Other apps with
broad storage access can modify this directory.

When upgrading an older installation, the launcher copies private saves
and settings only if the corresponding shared files are missing. It also
checks the old `files/PUT_DISC_HERE/` directory for a disc after scanning
both shared folders. Migration requires the same application ID and access
to the previous installation’s private data.

The app keeps the touch layout, launcher preferences, installed driver and
Vulkan pipeline cache in private storage. Clearing app data removes them.

## Updates

On startup, the launcher checks GitHub for a newer stable release in the
background. You can play offline. If a newer version is available, the
launcher shows both version numbers and offers three choices.

- **Update** opens the [latest stable release](https://github.com/p4z8n1vr/gh2-android/releases/latest)
  on GitHub. Download and install the APK yourself.
- **Ignore** skips that version. A newer release will trigger another prompt.
- **Cancel** closes the prompt for this launcher session.

Open **Settings → About** to see the installed version and build number
or open the source repository. Tap **Version** to check for updates,
including a release you previously ignored. The launcher tells you if
you’re up to date or if it couldn’t reach GitHub.

## Controls

Use ↑ and ↓ to navigate menus, green to select and red to go back.
The touch controls use the game’s native gamepad mode during songs.
Scores count toward the gamepad category.

| Action | Touch input |
| --- | --- |
| Play a note or chord | Tap one or more frets together. The game strums automatically. |
| Sustain or repeat | Hold a fret to sustain. Release and tap again to repeat. |
| Play an open note | Tap ↑ or ↓ with all frets released. |
| Bend a sustained note | Slide right on **Whammy**. |
| Activate Star Power | Tap ★. |
| Pause | Tap **Start**. |

The game and editor use landscape in full screen and adapt to the available
window in split-screen mode. Connecting a gamepad hides both the touch
controls and the pencil. Disconnect it to restore them. The performance
panel remains draggable while a gamepad is connected.

### Customize the touch layout

1. Tap the pencil at the top of the game screen to open **Customize controls**.
2. Drag a button to move it. Tap it to adjust size (50–175%), position,
   opacity or visibility. Use **Individual buttons** to find hidden controls.
3. Open **Settings** for labels, haptics, left-handed mirroring, grid snapping
   and global opacity (10–100%, default 65%). Button opacity multiplies the
   global value, so a 50% button at 80% global opacity appears at 40%.
4. Choose **Test** to try the layout, then **Edit** and **Save** to apply it.

## Graphics and performance

Open **Settings** in the launcher. Changes save automatically and apply on
the next game launch.

| Setting | Default | Available choices |
| --- | --- | --- |
| Renderer | Auto | Auto, Vulkan, OpenGL |
| Resolution | 720p | Native, 480p, 720p, 1080p, 1440p |
| Frame limit | 60 FPS | 30, 60, 90, 120 FPS |
| Anti-aliasing | MSAA 4× | Off, MSAA 2×, MSAA 4×, MSAA 8×, FXAA, TAA |
| FSR 1 (Quality) | Off | On or off, independent of anti-aliasing |
| Performance overlay | Off | Off, FPS, Graph, Full |
| VSync | On | On or off |
| Widescreen | On | 16:9 when on, 4:3 when off |
| Skip intro | Off | Enable to skip the startup logos and movie |

### Anti-aliasing and upscaling

Choose one **Anti-aliasing** mode under **Settings → Display**.

- **MSAA** samples geometry edges several times per pixel. The available
  sample count depends on your GPU.
- **FXAA** smooths high-contrast edges in each frame. It can soften text.
- **TAA** combines subpixel samples from consecutive frames to reduce
  shimmer. If fast-moving notes leave trails, try FXAA or MSAA.

**FSR 1 (Quality)** renders at two thirds of the selected width and height,
then upscales and sharpens the picture. For example, at 1080p the game
renders at 720p. FSR works with any anti-aliasing mode. The performance
panel and touch controls stay at screen resolution.

### Moving the performance panel

Choose **Settings → Display → Performance overlay** and select **FPS**,
**Graph** or **Full**. During play, drag the panel anywhere in the game
window, right up to any edge or corner. The game remembers the position
and keeps the panel on screen when the window changes size. The panel
stays hidden in the launcher, during startup and while movies play.

### Choosing a renderer

- **Auto** tries Vulkan first. If a custom driver fails to load, Auto tries
  system Vulkan. If Vulkan initialization fails, it switches to OpenGL ES.
- **Vulkan** uses only Vulkan. It supports custom Adreno drivers, Xbox 360
  lighting and post-processing, and GPU pass timings.
- **OpenGL** uses the system OpenGL ES 3.1 driver and the PS2 lighting path.
  The launcher hides Vulkan driver controls and remembers the installed
  driver for later.

Both renderers support MSAA, FXAA, TAA, FSR 1 and the FPS overlay. If a renderer
fails during play, select the other one and restart the game. Automatic
fallback happens during initialization.

### Frame pacing

The launcher requests a compatible display mode. VSync, power policy,
thermal limits and GPU load can affect the actual frame rate. Check the
**FPS** or **Graph** overlay. If play stutters, try 720p and lower MSAA.

### Custom Vulkan drivers

The system driver is the default. On a compatible Qualcomm Adreno device,
open **Settings → Vulkan driver → Install driver** and choose an AdrenoTools ZIP.

**Use only drivers you trust.** A driver runs native code with the app’s
permissions, including shared file access. The installer checks the package
format and copies it into private storage. These checks cannot establish
trust or guarantee compatibility.

The ZIP must contain `meta.json` and ARM64 shared libraries at its root.
The metadata requires `libraryName`, the Vulkan library filename. Optional
fields include `name` for display and `minApi` for the minimum Android API.
The installer accepts up to 32 entries, 128 MiB uncompressed and 64 KiB of
metadata.

Only one custom driver can be installed at a time. Installation enables it
for the next launch. Turn off the switch beside its name to use the system
driver temporarily. To replace it, choose **Uninstall driver** and confirm.
This removes the app’s copy and restores the system driver. The original
ZIP remains in place.

### Language

Choose **Settings → Options → Language** or **Setelan → Opsi → Bahasa**.
The choices are **System default**, **English** and **Bahasa Indonesia**.
The system setting falls back to English for unsupported languages.

The launcher updates immediately. The next game launch uses the selected
language for menus, prompts, tutorials and touch controls. The disc image,
recorded audio, artwork and proper names stay unchanged.

## Build from source

Use a Linux x86-64 host with Git, Python 3.11+, CMake 3.25+, Ninja, a C/C++
compiler and a JDK (tested with JDK 27). Install the Android SDK command-line
tools and set `JAVA_HOME` and `ANDROID_HOME`. The host tools use system CMake.
The Android build uses the SDK’s CMake package.

| Build component | Project configuration |
| --- | --- |
| Android | Minimum API 33, target API 37, compile SDK 37.2 with extension 25 |
| Native code | ARM64, C++23, NDK 30.0.16248370, SDK CMake 4.4.5 |
| Gradle | [Wrapper 9.9.4](gradle/wrapper/gradle-wrapper.properties), [Android Gradle Plugin 9.5.3](build.gradle.kts) |
| Android UI | [Kotlin Compose plugin 2.5.0](build.gradle.kts), [Compose BOM 2026.12.00](app/build.gradle.kts) |

### Prepare the checkout

Use a full Git checkout. If it is shallow, run `git fetch --unshallow`
before running Gradle. From the repository root, initialize the submodules
and install the SDK packages.

```sh
git submodule update --init --recursive
"$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" \
  "platform-tools" "platforms;android-37.2-ext25" "build-tools;37.0.0" \
  "ndk;30.0.16248370" "cmake;4.4.5"
```

Place your original US executable at `assets/SLUS_214.47`. The
[recompilation script](../tools/recompile.py) checks it against
[the executable manifest](../config/executables.toml). Keep the executable,
disc images, generated sources and signing credentials out of Git.

### Build and install a debug APK

Run these commands from the repository root with an ARM64 Android device
connected for the install step.

```sh
cd android
./gradlew :app:assembleDebug
version=$(cat version.txt)
"$ANDROID_HOME/platform-tools/adb" install -r "app/build/outputs/apk/debug/GH2_v${version}_arm64-v8a_debug.apk"
```

The first build downloads dependencies and compiles the translated game.
Set `CMAKE_BUILD_PARALLEL_LEVEL=1` to reduce peak memory use.
Gradle runs `:app:recompile` before configuring CMake. Generated sources go
to `build/android-recomp/output/` and logs to `build/logs/` at the repository
root. The [optional Python packages](../requirements.txt) are for rebuilding
artwork and fonts.

Gradle verifies the official SDL Android archive’s SHA-256 checksum and
Git revision before extracting its Java and ARM64 libraries. Update the
SDL submodule, archive version and checksum together. CMake uses the SDL
headers from the submodule and patches a separate copy of AdrenoTools for
each build variant.

## Release builds

Gradle reads the version name from [version.txt](version.txt) and uses
`git rev-list --count HEAD` for the version code. Build from the commit
you intend to distribute. For stable releases, match the GitHub tag to
the version name, for example `v0.3.0` for `0.3.0`. The launcher compares
the major, minor and patch numbers and accepts tags with or without `v`.

Keep the keystore outside the repository and provide all four variables
through your local secret store or CI.

| Variable | Value |
| --- | --- |
| `GH2_KEYSTORE` | Absolute path or a path relative to the repository root |
| `GH2_KEYSTORE_PASSWORD` | Keystore password |
| `GH2_KEY_ALIAS` | Release key alias |
| `GH2_KEY_PASSWORD` | Private key password |

Run from `android/`.

```sh
./gradlew :app:assembleRelease
./verify-apk.py --release
```

Gradle runs R8 and resource shrinking, then signs the APK with v1, v2 and v3.
The filename includes the version, ABI and build type. For version `0.3.0`,
the release APK is `app/build/outputs/apk/release/GH2_v0.3.0_arm64-v8a_release.apk`.
If a signing variable is blank or missing, Gradle warns and uses the local
debug key. Invalid credentials supplied as a complete set fail the build.

**Check the signing certificate before distribution.** The verification
script checks that the signatures agree. A debug key can also pass those
checks. Use the same release key for updates and keep
`app/build/outputs/mapping/release/mapping.txt` for crash reports.

## APK verification

Run the checks for your build from `android/`. The verifier compares the
APK version code with the current Git commit count, so rebuild after a commit.

| Variant | Lint | Verify the built APK |
| --- | --- | --- |
| Debug | `./gradlew :app:lintDebug` | `./verify-apk.py` |
| Release | `./gradlew :app:lintRelease` | `./verify-apk.py --release` |

[verify-apk.py](verify-apk.py) checks the manifest, version, signatures,
JNI descriptors, ARM64 exports, 16 KiB alignment, shaders and exclusion of
retail game files. For releases, `apksigner` checks v2 and v3 starting at
API 24. The JDK checks v1 on each payload entry, including `META-INF`
resources, and compares its signer with the APK certificate.

### Device checks

1. Check file access, disc detection and import. Start the game with
   **Skip intro** off, select a profile or **Guest**, and confirm the main
   menu appears. Open **Quick Play** and return to the menu.
2. Repeat with **Skip intro** on and test **Auto**, **Vulkan** and **OpenGL**
   on supported hardware. Check frame pacing and audio sync during a song.
3. Connect and disconnect a controller, save a touch layout and resume
   play. Restart the app and confirm that progress and settings persist.
4. On a compatible Adreno device, switch between the system and custom
   drivers. If startup fails, check `GH2/GHClassic.log` for driver and
   renderer messages.
