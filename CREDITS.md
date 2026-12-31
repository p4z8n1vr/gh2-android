# Credits and acknowledgments

[Project overview](README.md) · [Android guide](android/README.md) · [License](LICENSE)

## Game and port

- **Harmonix** developed the original *Guitar Hero II* for PlayStation 2.
  **RedOctane** published the game.
- **[Noah Baxter](https://github.com/noahbaxter)** created
  [GHClassic](https://github.com/noahbaxter/GHClassic), the basis for this
  port, including its native Vulkan renderer and traced fonts.
- **[p4z8n1vr](https://github.com/p4z8n1vr)** developed the Android port,
  launcher, touch editor, OpenGL ES renderer, custom driver support and
  Indonesian localization.
- **[PS2Recomp](https://github.com/ran-j/PS2Recomp)** provides the static
  recompiler and runtime. This project uses Noah Baxter’s
  [ghrecomp fork](https://github.com/noahbaxter/PS2Recomp/tree/ghrecomp).
- **[luisfelipe1004](https://github.com/luisfelipe1004)** contributed
  [frame pacing improvements](https://github.com/noahbaxter/GHClassic/compare/a04cdbfc...d3485bef)
  to GHClassic.

## Graphics and Android

The Khronos Group maintains the [OpenGL ES](https://www.khronos.org/opengles/)
and [Vulkan](https://github.com/KhronosGroup/Vulkan-Docs) graphics standards. This project
implements both renderers and uses the device’s graphics drivers.

| Component | Role in the port |
| --- | --- |
| [OpenGL ES 3.1](src/host/gles_renderer.cpp) | The launcher’s **OpenGL** option. The [shader tool](tools/gles_shaders.py) adapts the shared mesh and display shaders to GLSL ES. |
| [Vulkan 1.0](src/host/vulkan_frontend.cpp) | First choice in **Auto** mode. The [scene renderer](src/host/scene_renderer.cpp) handles drawing and post-processing. |
| [FXAA](https://developer.download.nvidia.com/assets/gamedev/files/sdk/11/FXAA_WhitePaper.pdf) | Timothy Lottes at NVIDIA developed the edge-smoothing technique used in the [display shader](src/host/shaders/filter.frag). |
| [AMD FidelityFX Super Resolution 1](https://gpuopen.com/fidelityfx-superresolution/) | The [FSR 1 algorithms](https://github.com/GPUOpen-Effects/FidelityFX-FSR) provide edge-adaptive spatial upsampling and contrast-adaptive sharpening. |
| [AMD FidelityFX Super Resolution 2.2.1](https://github.com/GPUOpen-Effects/FidelityFX-FSR2/tree/v2.2.1) | The [Vulkan renderer](src/host/fsr2.cpp) uses AMD’s temporal upscaling shaders with game motion vectors and depth. The APK includes the [MIT license](android/app/src/main/assets/licenses/FidelityFX-FSR2.txt). |
| [Vulkan-Headers](https://github.com/KhronosGroup/Vulkan-Headers), [volk](https://github.com/zeux/volk) and [vk-bootstrap](https://github.com/charles-lunarg/vk-bootstrap) | Vulkan API declarations, function loading and device setup |
| [Vulkan Memory Allocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) | GPU memory allocation |
| [AdrenoTools](https://github.com/bylaws/libadrenotools) and [liblinkernsbypass](https://github.com/bylaws/liblinkernsbypass) | Optional custom Vulkan driver loading on compatible Adreno devices |
| [SDL3](https://github.com/libsdl-org/SDL) | Android window management, input, audio and graphics integration |
| [Kotlin](https://kotlinlang.org/), [AndroidX](https://developer.android.com/jetpack/androidx), [Jetpack Compose](https://developer.android.com/compose) and [Material 3](https://developer.android.com/jetpack/androidx/releases/compose-material3) | Launcher, graphics settings, activity lifecycle and touch editor |

## Runtime and media

| Component | Role in the port |
| --- | --- |
| [sse2neon](https://github.com/DLTcollab/sse2neon) | ARM NEON implementations of SSE intrinsics used by PS2Recomp |
| [libchdr](https://github.com/rtissera/libchdr) | CHD disc images, including support for [LZMA](https://www.7-zip.org/sdk.html), [Zstandard](https://github.com/meta/zstd) and FLAC |
| [miniz](https://github.com/richgel999/miniz) | Compression for disc data, saves and cached files |
| [libmpeg2](https://code.videolan.org/videolan/libmpeg2) | MPEG-2 video decoding for the intro and other movies |
| [Ogg](https://github.com/xiph/ogg), [Vorbis](https://github.com/xiph/vorbis), [Opus](https://github.com/xiph/opus) and [opusfile](https://github.com/xiph/opusfile) | Vorbis and Opus decoding in Ogg containers |
| [raylib](https://github.com/raysan5/raylib) and [dr_libs](https://github.com/mackron/dr_libs) | PS2Recomp’s host support and MP3/WAV decoders. libchdr uses `dr_flac` for FLAC. |
| [Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) and [Linear](https://github.com/Signalsmith-Audio/linear) | Tempo changes that preserve pitch |
| [stb](https://github.com/nothings/stb) | Image loading, resizing and font rasterization for venue posters |

## Build and asset tools

- The [Android build](android/app/build.gradle.kts) uses
  [Gradle](https://gradle.org/), the Android Gradle Plugin, the Android SDK
  and NDK, [CMake](https://cmake.org/), [Ninja](https://ninja-build.org/)
  and Python. The NDK supplies the Vulkan shader compiler.
- PS2Recomp’s host tools use [ELFIO](https://github.com/serge1/ELFIO),
  [libdwarf](https://github.com/davea42/libdwarf-code),
  [Rabbitizer](https://github.com/Decompollaborate/rabbitizer),
  [toml11](https://github.com/ToruNiina/toml11),
  [JSON for Modern C++](https://github.com/nlohmann/json) and
  [fmt](https://github.com/fmtlib/fmt).
- The [optional artwork and font tools](requirements.txt) use Pillow,
  NumPy, SciPy, scikit-image, FontTools and resvg-py.

## Research and community resources

- **Project Deluge** supplied the debug builds used to match
  [function names](config/gh2-retail.symbols) to the retail executable.
- **[MiloHax](https://github.com/hmxmilohax)** collected those builds in
  the [Milo executable library](https://github.com/hmxmilohax/milo-executable-library)
  and provided [menu script references](https://github.com/hmxmilohax/milo-script-library)
  and [GH2 calibration fix](https://github.com/hmxmilohax/gh2-calibration-fix).
- **[PCSX2](https://github.com/PCSX2/pcsx2)** and
  **[psx-spx](https://psx-spx.consoledev.net/)** informed the SPU2 sound
  implementation, including reverb coefficients.
- **[ps2tek](https://github.com/PSI-Rockin/ps2tek)** documented PS2 hardware.
  **[ps2sdk](https://github.com/ps2dev/ps2sdk)** and **mymc** provided
  references for the memory card format and sound library names.
- **Redump** provided disc identification references
  for GHClassic. The Android launcher [checks the executable and archive](android/app/src/main/cpp/disc_image.h).

## Licenses and notices

- The project code uses the [GNU General Public License, version 3](LICENSE).
- The [traced fonts](fonts/vector_fonts.bin) are copyright 2026 Noah Baxter and use the
  [SIL Open Font License 1.1](fonts/OFL.txt).
- Russian game text uses a [Cyrillic subset](fonts/cyrillic/DejaVuSansCondensed-Bold.ttf)
  of [DejaVu Sans Condensed Bold](https://dejavu-fonts.github.io/).
  The APK includes the [font license and copyright notice](android/app/src/main/assets/licenses/DejaVu.txt).
- Hindi game text uses [Noto Sans Devanagari Bold](https://github.com/notofonts/devanagari)
  version 2.001, copyright 2015 Google Inc. The [word atlas](fonts/devanagari/words.bin)
  was generated with [Pillow](https://python-pillow.org/), libraqm and HarfBuzz.
  The APK includes the [SIL Open Font License 1.1 and copyright notice](android/app/src/main/assets/licenses/NotoSansDevanagari.txt).
- The [full combo crown](assets/crown/crown.svg) uses the public-domain
  [Simple gold crown](https://commons.wikimedia.org/wiki/File:Simple_gold_crown.svg)
  by **Staszek Szybki Jest** on Wikimedia Commons.
- The [Zstandard notice](config/licenses/zstd.txt) accompanies the decoder.
  See each upstream project for its own license and notices.

The [submodule list](.gitmodules), [native build](CMakeLists.txt) and
[Android CMake configuration](cmake/android.cmake) identify the upstream
sources used by this checkout.
