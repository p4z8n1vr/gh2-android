cmake_minimum_required(VERSION 3.25)
project(GHClassic LANGUAGES C CXX)

if(NOT ANDROID)
    message(FATAL_ERROR "Use the Gradle project in android/ with the Android NDK")
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
include(cmake/android.cmake)

# Gradle builds the analyzer and recompiler separately on the build host.
set(PS2X_BUILD_RECOMP OFF CACHE BOOL "" FORCE)
set(PS2X_BUILD_ANALYZER OFF CACHE BOOL "" FORCE)
set(PS2X_BUILD_TEST OFF CACHE BOOL "" FORCE)
set(PS2X_BUILD_STUDIO OFF CACHE BOOL "" FORCE)
set(PS2X_ENABLE_DEBUG_UI OFF CACHE BOOL "" FORCE)
# Movies decode through libmpeg2 (below), so no FFmpeg to find or ship.
set(PS2X_ENABLE_FFMPEG OFF CACHE BOOL "" FORCE)

# The runtime's logs are on upstream. With them on, song select misses a
# press every run. Off unless asked for with -D.
set(PS2X_ENABLE_RUNTIME_LOGS OFF CACHE BOOL "")
set(PS2X_ENABLE_AGRESSIVE_LOGS OFF CACHE BOOL "")
set(PS2X_ENABLE_IOP_RPC_TRACE OFF CACHE BOOL "")

# A dev unit's 128MB rather than retail's 32MB. GH2 sizes its own heaps and
# leaves the rest to libc, so the extra room keeps later additions out of
# the out-of-memory paths retail runs close to.
set(PS2X_EE_RAM_MB 128 CACHE STRING "" FORCE)

# The runtime reads .chd images when chdr-static exists, so libchdr comes
# first. EXCLUDE_FROM_ALL builds only the static library it links.
set(CHDR_WANT_TESTS OFF CACHE BOOL "" FORCE)
# Its miniz also deflates save.bin, so it keeps the compressor.
set(MINIZ_DEFLATE_APIS ON CACHE BOOL "" FORCE)
add_subdirectory(lib/libchdr EXCLUDE_FROM_ALL)
target_include_directories(miniz INTERFACE lib/libchdr/deps/miniz-3.1.2)

# EXCLUDE_FROM_ALL keeps upstream's own ps2EntryRunner out of the default
# build, leaving GHClassic and what it links.
add_subdirectory(lib/PS2Recomp EXCLUDE_FROM_ALL)
set(PS2X_RUNTIME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib/PS2Recomp/ps2xRuntime")
# The port renders its own geometry and decodes Ogg through libvorbis.
# Avoid compiling raylib's unused par_shapes and stb_vorbis implementations.
target_compile_definitions(raylib PRIVATE SUPPORT_MESH_GENERATION=0 SUPPORT_FILEFORMAT_OGG=0)

# Vulkan is resolved at runtime through SDL and volk.
set(VOLK_PULL_IN_VULKAN OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(VulkanHeaders volk vk-bootstrap VulkanMemoryAllocator)
target_link_libraries(volk PUBLIC Vulkan::Headers)

# MPEG-2 video for the movies: libmpeg2 (GPL-2.0-or-later), its portable C
# only, with no CPU detection or assembly. Upstream builds with autotools, so
# it is built here; the commit is 0.5.1 plus fixes, past the last tag.
FetchContent_Declare(libmpeg2
    GIT_REPOSITORY https://code.videolan.org/videolan/libmpeg2.git
    GIT_TAG 946bf4b518aacc224f845e73708f99e394744499)
FetchContent_MakeAvailable(libmpeg2)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/libmpeg2/config.h"
    CONTENT "#define ATTRIBUTE_ALIGNED_MAX 64\n#define HAVE_BUILTIN_EXPECT 1\n")
add_library(mpeg2 STATIC)
foreach(MPEG2_SOURCE alloc cpu_accel cpu_state decode header idct motion_comp slice)
    target_sources(mpeg2 PRIVATE "${libmpeg2_SOURCE_DIR}/libmpeg2/${MPEG2_SOURCE}.c")
endforeach()
target_include_directories(mpeg2 SYSTEM PUBLIC "${libmpeg2_SOURCE_DIR}/include")
target_include_directories(mpeg2 PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/libmpeg2")
set_target_properties(mpeg2 PROPERTIES C_STANDARD 99)

# stb_truetype, the venue posters' lettering (hub/venue_posters.cpp).
# Public domain, headers only.
FetchContent_MakeAvailable(stb)

# Ogg Vorbis for 360 GH2's .mogg audio: libogg and libvorbis (BSD-3-Clause),
# the decoder and vorbisfile only. Their own CMake wants an older CMake and
# an installed Ogg, so their sources are built here (the lists in their
# CMakeLists.txt); SOURCE_SUBDIR names no CMakeLists.txt, so MakeAvailable
# only fetches. raylib's bundled stb_vorbis rules that one out: its symbols
# would clash.
FetchContent_Declare(vorbis
    GIT_REPOSITORY https://github.com/xiph/vorbis.git
    GIT_TAG 0657aee69dec8508a0011f47f3b69d7538e9d262 # v1.3.7
    SOURCE_SUBDIR none)
FetchContent_MakeAvailable(ogg vorbis)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/ogg/ogg/config_types.h"
    CONTENT "#ifndef __CONFIG_TYPES_H__\n#define __CONFIG_TYPES_H__\n#include <stdint.h>\n\
typedef int16_t ogg_int16_t;\ntypedef uint16_t ogg_uint16_t;\ntypedef int32_t ogg_int32_t;\n\
typedef uint32_t ogg_uint32_t;\ntypedef int64_t ogg_int64_t;\ntypedef uint64_t ogg_uint64_t;\n#endif\n")
add_library(vorbisfile STATIC)
target_sources(vorbisfile PRIVATE "${ogg_SOURCE_DIR}/src/bitwise.c" "${ogg_SOURCE_DIR}/src/framing.c")
foreach(VORBIS_SOURCE mdct smallft block envelope window lsp lpc analysis synthesis psy info floor1 floor0
        res0 mapping0 registry codebook sharedbook lookup bitrate vorbisfile)
    target_sources(vorbisfile PRIVATE "${vorbis_SOURCE_DIR}/lib/${VORBIS_SOURCE}.c")
endforeach()
target_include_directories(vorbisfile SYSTEM PUBLIC
    "${ogg_SOURCE_DIR}/include" "${CMAKE_CURRENT_BINARY_DIR}/ogg" "${vorbis_SOURCE_DIR}/include")
target_include_directories(vorbisfile PRIVATE "${vorbis_SOURCE_DIR}/lib")
set_target_properties(vorbisfile PROPERTIES C_STANDARD 99)

# The rest of the audio custom songs come in. Opus: libopus and opusfile
# (BSD-3-Clause), opusfile's sources built here on the Ogg above, as its own
# CMake wants an installed Ogg and Opus. MP3 and WAV: dr_mp3 and dr_wav
# (public domain or MIT-0), as the runtime's raylib already builds them into
# raudio: its copies' headers, so the two agree.
FetchContent_Declare(opusfile
    GIT_REPOSITORY https://github.com/xiph/opusfile.git
    GIT_TAG a55c164e9891a9326188b7d4d216ec9a88373739 # v0.12
    SOURCE_SUBDIR none)
set(OPUS_INSTALL_PKG_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
set(OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(opus opusfile)
target_compile_options(opus PRIVATE "$<$<CONFIG:Debug>:-O2>")
add_library(opusfile STATIC)
foreach(OPUSFILE_SOURCE info internal opusfile stream)
    target_sources(opusfile PRIVATE "${opusfile_SOURCE_DIR}/src/${OPUSFILE_SOURCE}.c")
endforeach()
target_include_directories(opusfile SYSTEM PUBLIC "${opusfile_SOURCE_DIR}/include")
target_link_libraries(opusfile PUBLIC opus vorbisfile)
set_target_properties(opusfile PROPERTIES C_STANDARD 99)

# Songs slowed and sped up with their pitch kept: Signalsmith Stretch and
# its Linear (MIT), header-only.
FetchContent_Declare(signalsmith-linear
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/linear.git
    GIT_TAG 7bb1c8f36794d6980080ce817c91f8da8fe56a66) # 0.6.6
FetchContent_Declare(signalsmith-stretch
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git
    GIT_TAG 88061fd4eda56a2353c5d65c74aa3f4ccf76f9da) # 1.4.0, on Linear 0.6.6
FetchContent_MakeAvailable(signalsmith-linear signalsmith-stretch)

file(GLOB GHC_GENERATED_SOURCES CONFIGURE_DEPENDS
    "${GHC_GENERATED_DIR}/*.cpp"
)
if(NOT GHC_GENERATED_SOURCES)
    message(FATAL_ERROR "Run :app:recompile before configuring the Android target")
endif()

# The game layer: GH2's hooks, installed through the runtime's override
# registry, and the host window and renderer they draw through.
set(GHC_GAME_SOURCES
    src/main.cpp
    src/build_info.cpp
    src/game.cpp
    src/frame_step.cpp
    src/lefty_guitarist.cpp
    src/script.cpp
    src/worker.cpp
    src/content/campaigns.cpp
    src/content/card.cpp
    src/content/crowd_presence.cpp
    src/content/encores.cpp
    src/content/quickplay.cpp
    src/content/games.cpp
    src/content/heaps.cpp
    src/content/locale.cpp
    src/content/mogg.cpp
    src/content/hidden_guitars.cpp
    src/content/payouts.cpp
    src/content/setlist_look.cpp
    src/content/setlist_paper.cpp
    src/content/setlist_printout.cpp
    src/content/setlist_window.cpp
    src/content/setlists.cpp
    src/content/songs.cpp
    src/content/song_speed.cpp
    src/content/practice_sounds.cpp
    src/content/tour_or_higher.cpp
    src/content/vgs.cpp
    src/content/vorbis.cpp
    src/content/audio_file.cpp
    src/custom/audio.cpp
    src/custom/cast.cpp
    src/custom/catalog.cpp
    src/custom/chart.cpp
    src/custom/chart_rules.cpp
    src/custom/command.cpp
    src/custom/gh2_chart.cpp
    src/custom/index.cpp
    src/custom/install.cpp
    src/custom/library.cpp
    src/custom/lipsync.cpp
    src/custom/notes_chart.cpp
    src/custom/notes_mid.cpp
    src/custom/song_facts.cpp
    src/custom/song_files.cpp
    src/custom/song_ini.cpp
    src/custom/songs.cpp
    src/custom/stage/band.cpp
    src/custom/stage/stage.cpp
    src/custom/stage/venue.cpp
    src/custom/text.cpp
    src/dev/null_rnd.cpp
    src/dev/timing.cpp
    src/disc/ark.cpp
    src/disc/crypt.cpp
    src/disc/disc.cpp
    src/disc/made_cache.cpp
    src/disc/sha1.cpp
    src/formats/bitmap.cpp
    src/formats/dtb.cpp
    src/formats/ps2_icon.cpp
    src/formats/dtb_text.cpp
    src/formats/dxt.cpp
    src/formats/md5.cpp
    src/formats/midi.cpp
    src/formats/sng.cpp
    src/gameplay/engine/hopo_lock.cpp
    src/gameplay/engine/no_autoplay.cpp
    src/gameplay/engine/no_fail.cpp
    src/gameplay/engine/star_power_overlap.cpp
    src/gameplay/engine/strum_limit.cpp
    src/gameplay/engine/sustain_release.cpp
    src/gameplay/engine/track_start.cpp
    src/gameplay/engine/whammy_hold.cpp
    src/gameplay/extended/guitar/gem_kinds.cpp
    src/gameplay/extended/guitar/hammer_ons.cpp
    src/gameplay/extended/guitar/lane_hits.cpp
    src/gameplay/extended/guitar/open_chord_hits.cpp
    src/gameplay/extended/guitar/sustain_hold.cpp
    src/highway/cyan_stars.cpp
    src/highway/extended/guitar/lane_bands.cpp
    src/highway/extended/guitar/open_bursts.cpp
    src/highway/extended/guitar/open_gems.cpp
    src/highway/extended/guitar/open_pieces.cpp
    src/highway/extended/guitar/open_tails.cpp
    src/highway/extended/guitar/sustain_flames.cpp
    src/highway/extended/guitar/sustain_tails.cpp
    src/highway/extended/guitar/tap_gems.cpp
    src/highway/extended/guitar/tap_line.cpp
    src/highway/extended/guitar/tap_pieces.cpp
    src/highway/gem_looks.cpp
    src/highway/note_speed.cpp
    src/highway/retrack.cpp
    src/gh2x/classes.cpp
    src/gh2x/focus.cpp
    src/gh2x/install.cpp
    src/gh2x/models.cpp
    src/gh2x/scene.cpp
    src/gh2x/shadows.cpp
    src/gh2x/textures.cpp
    src/gh2x/track.cpp
    src/hub/hub_scene.cpp
    src/hub/menu_guitarist.cpp
    src/hub/picture.cpp
    src/hub/poster_meshes.cpp
    src/hub/venue_posters.cpp
    src/milo/clip_set.cpp
    src/milo/milo.cpp
    src/milo/scene.cpp
    src/milo/objects.cpp
    src/movie/movie.cpp
    src/movie/pss.cpp
    src/movie/screen.cpp
    src/save/profiles.cpp
    src/save/best.cpp
    src/save/card.cpp
    src/save/gh2_stream.cpp
    src/save/gh2_text.cpp
    src/save/ps2_card.cpp
    src/save/results.cpp
    src/save/save.cpp
    src/save/store.cpp
    src/settings/latency.cpp
    src/settings/settings.cpp
    src/settings/video_options.cpp
    src/streak/counter.cpp
    src/streak/counter_motion.cpp
    src/streak/counter_scene.cpp
    src/streak/note_streak.cpp
    src/synth/module.cpp
    src/synth/reverb.cpp
    src/synth/spu.cpp
    src/synth/synth.cpp
    src/synth/timeline.cpp
    src/ui/background_save.cpp
    src/ui/fast_boot.cpp
    src/ui/language.cpp
    src/ui/locale.cpp
    src/ui/help_bar.cpp
    src/ui/players.cpp
    src/ui/controllers.cpp
    src/ui/classic_scene.cpp
    src/ui/list_scroll.cpp
    src/ui/transitions.cpp
    src/ui/press_size.cpp
    src/ui/screen_loads.cpp
    src/guest/bin_reads.cpp
    src/ui/text_fit.cpp
    src/ui/menus.cpp
    src/ui/meta_music.cpp
    src/ui/photo_mode.cpp
    src/ui/slider_scale.cpp
    src/ui/song_crown.cpp
    src/ui/song_progress.cpp
    src/ui/faceoff_hud.cpp
    src/ui/hud_messages.cpp
    src/host/audio.cpp
    src/host/bindings.cpp
    src/host/capture.cpp
    src/host/device.cpp
    src/host/device_screen.cpp
    src/host/input.cpp
    src/host/layouts.cpp
    src/host/log.cpp
    src/host/menu_layer.cpp
    src/host/pad.cpp
    src/host/perf.cpp
    src/host/profiles.cpp
    src/host/song_log.cpp
    src/host/sdl_devices.cpp
    src/host/seats.cpp
    src/host/boot_picture.cpp
    src/host/frontend.cpp
    src/host/gles_frontend.cpp
    src/host/gles_renderer.cpp
    src/host/vulkan_frontend.cpp
    src/host/vma.cpp
    src/host/scene_renderer.cpp
    src/host/fsr2.cpp
    src/render/camera.cpp
    src/render/frame.cpp
    src/render/look.cpp
    src/render/char_lod.cpp
    src/render/draw_hue.cpp
    src/render/localized_font.cpp
    src/ui/hindi.cpp
    src/render/font_bake.cpp
    src/render/mesh_capture.cpp
    src/render/native_cull.cpp
    src/render/native_environ.cpp
    src/render/native_mat.cpp
    src/render/native_mesh.cpp
    src/render/native_particles.cpp
    src/render/native_points.cpp
    src/render/native_rect.cpp
    src/render/native_rnd.cpp
    src/render/texture_capture.cpp
    src/render/texture_store.cpp
    src/render/vector_fonts.cpp
    src/render/outline.cpp
)

ghc_android_game()

# Compile to SPIR-V headers with the NDK shader compiler.
set(GHC_SHADER_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${GHC_SHADER_DIR}")
set(GHC_SHADER_HEADERS)
function(ghc_shader shader id var)
    cmake_path(ABSOLUTE_PATH shader BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/src/host/shaders" OUTPUT_VARIABLE src)
    set(header "${GHC_SHADER_DIR}/${id}.h")
    file(CONFIGURE OUTPUT "${header}" CONTENT
        "static const uint32_t ${var}[] =\n#include \"${id}.inc\"\n;\n")
    set(output "${GHC_SHADER_DIR}/${id}.inc")
    add_custom_command(OUTPUT "${output}"
        COMMAND "${GHC_GLSLC}" --target-env=vulkan1.0 ${ARGN}
                -mfmt=c -o "${output}" "${src}"
        DEPENDS "${src}" "${GHC_GLSLC}" VERBATIM)
    set(GHC_SHADER_HEADERS ${GHC_SHADER_HEADERS} "${output}" PARENT_SCOPE)
endfunction()
include(cmake/fsr2.cmake)
ghc_shader(mesh.vert mesh_vert kMeshVert)
ghc_shader(mesh.frag mesh_frag kMeshFrag)
ghc_shader(x360.vert x360_vert kX360Vert)
ghc_shader(x360.frag x360_frag kX360Frag)
ghc_shader(post.vert post_vert kPostVert)
ghc_shader(filter.frag filter_frag kFilterFrag)
ghc_shader(post.frag post_frag kPostFrag)
ghc_shader(post.frag post_ms_frag kPostMsFrag -DMULTISAMPLED)
ghc_shader(motion.vert motion_vert kMotionVert)
ghc_shader(motion.frag motion_frag kMotionFrag)
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
set(GHC_GLES_HEADER "${GHC_SHADER_DIR}/gles_shaders.h")
add_custom_command(OUTPUT "${GHC_GLES_HEADER}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/gles_shaders.py" "${GHC_GLES_HEADER}"
    DEPENDS tools/gles_shaders.py src/host/shaders/mesh.vert src/host/shaders/mesh.frag
            src/host/shaders/post.vert src/host/shaders/filter.frag VERBATIM)
add_custom_target(GHClassic_shaders DEPENDS ${GHC_SHADER_HEADERS} "${GHC_GLES_HEADER}")
add_dependencies(GHClassic GHClassic_shaders)
target_include_directories(GHClassic PRIVATE "${GHC_SHADER_DIR}")

# The port's own game scripts, compiled in as strings (dta.h); editing one
# reconfigures.
set(GHC_DTA_DIR "${CMAKE_CURRENT_BINARY_DIR}/dta")
file(READ src/ui/dta/lag_panel.dta GHC_LAG_PANEL_DTA)
file(READ src/ui/dta/highscore_panel.dta GHC_HIGHSCORE_PANEL_DTA)
file(READ src/ui/dta/main_menu.dta GHC_MAIN_MENU_DTA)
file(READ src/ui/dta/fast_boot.dta GHC_FAST_BOOT_DTA)
file(READ src/ui/dta/locale.dta GHC_LOCALE_DTA)
file(READ src/ui/dta/locale_id.dta GHC_LOCALE_ID_DTA)
file(READ src/ui/dta/locale_es.dta GHC_LOCALE_ES_DTA)
configure_file(src/ui/dta/locale_es.h.in "${GHC_DTA_DIR}/locale_es.h" @ONLY)
file(READ src/ui/dta/locale_fr.dta GHC_LOCALE_FR_DTA)
configure_file(src/ui/dta/locale_fr.h.in "${GHC_DTA_DIR}/locale_fr.h" @ONLY)
file(READ src/ui/dta/locale_hi.dta GHC_LOCALE_HI_DTA)
configure_file(src/ui/dta/locale_hi.h.in "${GHC_DTA_DIR}/locale_hi.h" @ONLY)
file(READ src/ui/dta/locale_ru.dta GHC_LOCALE_RU_DTA)
configure_file(src/ui/dta/locale_ru.h.in "${GHC_DTA_DIR}/locale_ru.h" @ONLY)
file(READ src/ui/dta/crowd.dta GHC_CROWD_DTA)
file(READ src/ui/dta/sel_character.dta GHC_SEL_CHARACTER_DTA)
file(READ src/ui/dta/quickplay.dta GHC_QUICKPLAY_DTA)
file(READ src/ui/dta/campaigns.dta GHC_CAMPAIGNS_DTA)
file(READ src/content/guitar_copy.dta GHC_GUITAR_COPY_DTA)
file(READ src/hub/preshow_picks.dta GHC_PRESHOW_PICKS_DTA)
# The menus' rules (config/menus.toml), checked and written out for the
# shared scripts (src/ui/dta/shared/) that apply them.
file(MAKE_DIRECTORY "${GHC_DTA_DIR}")
execute_process(
    COMMAND "${Python3_EXECUTABLE}" tools/menus.py config/menus.toml "${GHC_DTA_DIR}/menu_rules.dta"
            "${GHC_DTA_DIR}/menu_rules.inc"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    RESULT_VARIABLE GHC_MENUS_RESULT
    ERROR_VARIABLE GHC_MENUS_ERROR)
if(NOT GHC_MENUS_RESULT EQUAL 0)
    message(FATAL_ERROR "${GHC_MENUS_ERROR}")
endif()
file(READ "${GHC_DTA_DIR}/menu_rules.dta" GHC_MENU_RULES_DTA)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS config/menus.toml tools/menus.py)
file(READ src/ui/dta/shared/sfx.dta GHC_SFX_DTA)
file(READ src/ui/dta/shared/frets.dta GHC_FRETS_DTA)
file(READ src/ui/dta/shared/picker.dta GHC_PICKER_DTA)
file(READ src/ui/dta/quickplay_pickers.dta GHC_QUICKPLAY_PICKERS_DTA)
file(READ src/ui/dta/quickplay_setup.dta GHC_QUICKPLAY_SETUP_DTA)
file(READ src/ui/dta/multiplayer.dta GHC_MULTIPLAYER_DTA)
file(READ src/ui/dta/preshow_guitarist.dta GHC_PRESHOW_GUITARIST_DTA)
file(READ src/ui/dta/in_song.dta GHC_IN_SONG_DTA)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    src/ui/dta/shared/sfx.dta src/ui/dta/shared/frets.dta src/ui/dta/shared/picker.dta src/ui/dta/shared/box.dta
    src/ui/dta/lag_panel.dta src/ui/dta/highscore_panel.dta src/ui/dta/main_menu.dta src/ui/dta/fast_boot.dta
    src/ui/dta/locale.dta src/ui/dta/locale_id.dta src/ui/dta/locale_es.dta
    src/ui/dta/locale_fr.dta src/ui/dta/locale_hi.dta src/ui/dta/locale_ru.dta
    src/ui/dta/crowd.dta src/ui/dta/sel_character.dta src/ui/dta/quickplay.dta
    src/ui/dta/campaigns.dta src/ui/dta/quickplay_pickers.dta
    src/ui/dta/quickplay_setup.dta src/ui/dta/multiplayer.dta src/ui/dta/preshow_guitarist.dta src/ui/dta/in_song.dta
    src/content/guitar_copy.dta src/hub/preshow_picks.dta src/ui/dta/game_settings.dta src/ui/dta/photo_mode.dta
    src/ui/dta/note_streak.dta src/ui/dta/streak_counter.dta src/ui/dta/song_progress.dta src/ui/dta/faceoff_hud.dta src/ui/dta/no_fail.dta src/ui/dta/crowd_presence.dta src/ui/dta/players.dta
    src/ui/dta/controllers.dta src/ui/dta/profiles.dta)
file(READ src/ui/dta/shared/box.dta GHC_BOX_DTA)
file(READ src/ui/dta/note_streak.dta GHC_NOTE_STREAK_DTA)
file(READ src/ui/dta/streak_counter.dta GHC_STREAK_COUNTER_DTA)
file(READ src/ui/dta/song_progress.dta GHC_SONG_PROGRESS_DTA)
file(READ src/ui/dta/faceoff_hud.dta GHC_FACEOFF_HUD_DTA)
file(READ src/ui/dta/no_fail.dta GHC_NO_FAIL_DTA)
file(READ src/ui/dta/crowd_presence.dta GHC_CROWD_PRESENCE_DTA)
file(READ src/ui/dta/game_settings.dta GHC_GAME_SETTINGS_DTA)
file(READ src/ui/dta/photo_mode.dta GHC_PHOTO_MODE_DTA)
file(READ src/ui/dta/players.dta GHC_PLAYERS_DTA)
file(READ src/ui/dta/profiles.dta GHC_PROFILES_DTA)
file(READ src/ui/dta/controllers.dta GHC_CONTROLLERS_DTA)
configure_file(src/ui/dta/dta.h.in "${GHC_DTA_DIR}/dta.h" @ONLY)
file(READ config/settings.template.ini GHC_SETTINGS_TEMPLATE)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS config/settings.template.ini)
configure_file(src/settings/settings_template.h.in "${GHC_DTA_DIR}/settings_template.h" @ONLY)
# Official songs' bands (custom/song_facts.h), stored in assets/song_facts.tsv.
file(READ assets/song_facts.tsv GHC_SONG_FACTS)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/song_facts.tsv)
configure_file(src/custom/song_facts_table.h.in "${GHC_DTA_DIR}/song_facts_table.h" @ONLY)
# The vector fonts text is drawn from (render/vector_fonts.h), tools/fontpack.py's pack.
file(READ fonts/vector_fonts.bin GHC_VECTOR_FONTS_PACK HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," GHC_VECTOR_FONTS_PACK "${GHC_VECTOR_FONTS_PACK}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS fonts/vector_fonts.bin)
configure_file(src/render/vector_fonts_pack.h.in "${GHC_DTA_DIR}/vector_fonts_pack.h" @ONLY)

# The pre-shaped Hindi words use the same single-byte layout as other game text.
set(GHC_HINDI_HEADER "${GHC_DTA_DIR}/hindi_font.h")
add_custom_command(OUTPUT "${GHC_HINDI_HEADER}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/hindi_font.py" --header "${GHC_HINDI_HEADER}"
    DEPENDS tools/hindi_font.py fonts/devanagari/words.bin src/ui/dta/locale_hi.dta
            src/ui/language.cpp src/streak/note_streak.cpp VERBATIM)
target_sources(GHClassic PRIVATE "${GHC_HINDI_HEADER}")

# The Russian subset of DejaVu Sans Condensed Bold.
file(READ fonts/cyrillic/DejaVuSansCondensed-Bold.ttf GHC_CYRILLIC_FONT HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," GHC_CYRILLIC_FONT "${GHC_CYRILLIC_FONT}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS fonts/cyrillic/DejaVuSansCondensed-Bold.ttf)
file(CONFIGURE OUTPUT "${GHC_DTA_DIR}/cyrillic_font.h"
    CONTENT "inline constexpr unsigned char kCyrillicFont[] = {@GHC_CYRILLIC_FONT@};\n" @ONLY)

# The Controllers screen's black poster (ui/controllers.cpp), a 360 bitmap.
file(READ assets/controllers_poster.bin GHC_CONTROLLERS_POSTER HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," GHC_CONTROLLERS_POSTER "${GHC_CONTROLLERS_POSTER}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/controllers_poster.bin)
configure_file(src/ui/controllers_poster.h.in "${GHC_DTA_DIR}/controllers_poster.h" @ONLY)
# The faces the pre-show's venue posters are lettered in (hub/venue_posters.h).
foreach(GHC_FACE rokk/Rokk helveticablackcondensed/Helveticablackcondensed)
    get_filename_component(GHC_FACE_NAME "${GHC_FACE}" NAME)
    string(TOUPPER "${GHC_FACE_NAME}" GHC_FACE_UPPER)
    file(READ fonts/${GHC_FACE}.otf GHC_POSTER_FACE_${GHC_FACE_UPPER} HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," GHC_POSTER_FACE_${GHC_FACE_UPPER} "${GHC_POSTER_FACE_${GHC_FACE_UPPER}}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS fonts/${GHC_FACE}.otf)
endforeach()
configure_file(src/hub/poster_faces.h.in "${GHC_DTA_DIR}/poster_faces.h" @ONLY)
file(READ assets/classic/gh2.bin GHC_CLASSIC_GH2 HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," GHC_CLASSIC_GH2 "${GHC_CLASSIC_GH2}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/classic/gh2.bin)
configure_file(src/ui/classic_logo.h.in "${GHC_DTA_DIR}/classic_logo.h" @ONLY)
# The song lists' full combo crown (ui/song_crown.cpp), tools/procedural/crown.py's bitmap.
file(READ assets/crown/crown.bin GHC_CROWN HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," GHC_CROWN "${GHC_CROWN}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/crown/crown.bin)
configure_file(src/ui/crown_bitmap.h.in "${GHC_DTA_DIR}/crown_bitmap.h" @ONLY)
# The custom list printout's instrument icons (content/setlist_printout.cpp), tools/procedural/instrument_icons.py's bitmaps.
foreach(GHC_PART guitar bass drums vocals)
    string(TOUPPER "${GHC_PART}" GHC_PART_UPPER)
    file(READ assets/instruments/${GHC_PART}.bin GHC_ICON_${GHC_PART_UPPER} HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," GHC_ICON_${GHC_PART_UPPER} "${GHC_ICON_${GHC_PART_UPPER}}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/instruments/${GHC_PART}.bin)
endforeach()
configure_file(src/content/instrument_icons.h.in "${GHC_DTA_DIR}/instrument_icons.h" @ONLY)
# Practice's metronome and note click (content/practice_sounds.cpp), tools/procedural/practice_sounds.py's.
file(READ assets/practice_sounds/practice_sounds.bin GHC_PRACTICE_SOUNDS HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," GHC_PRACTICE_SOUNDS "${GHC_PRACTICE_SOUNDS}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/practice_sounds/practice_sounds.bin)
configure_file(src/content/practice_sounds_bin.h.in "${GHC_DTA_DIR}/practice_sounds_bin.h" @ONLY)
# The help bar's glyphs (ui/help_bar.cpp), tools/procedural/helpbar_glyphs.py's sheet.
file(READ assets/helpbar/glyphs.bin GHC_HELPBAR_GLYPHS HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," GHC_HELPBAR_GLYPHS "${GHC_HELPBAR_GLYPHS}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/helpbar/glyphs.bin)
configure_file(src/ui/helpbar_glyphs.h.in "${GHC_DTA_DIR}/helpbar_glyphs.h" @ONLY)
target_include_directories(GHClassic PRIVATE "${GHC_DTA_DIR}")

# The launcher and the native menu share a version.
file(STRINGS android/version.txt GHC_VERSION LIMIT_COUNT 1)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS android/version.txt)
set_source_files_properties(src/build_info.cpp PROPERTIES COMPILE_DEFINITIONS "GHC_VERSION=\"${GHC_VERSION}\"")

# Unity batches are for the generated code; game files stay separate units.
set_source_files_properties(${GHC_GAME_SOURCES} PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)

# miniz comes with libchdr; its target leaves out its own include path.
target_include_directories(GHClassic PRIVATE "${GHC_GENERATED_DIR}" src lib/libchdr/deps/miniz-3.1.2)
target_include_directories(GHClassic SYSTEM PRIVATE "${stb_SOURCE_DIR}")
FetchContent_GetProperties(raylib)
target_include_directories(GHClassic SYSTEM PRIVATE "${raylib_SOURCE_DIR}/src/external")
target_link_libraries(GHClassic PRIVATE
    miniz
    ps2_runtime
    gh2_sdl
    GLESv3
    volk::volk
    vk-bootstrap::vk-bootstrap
    GPUOpen::VulkanMemoryAllocator
    mpeg2
    vorbisfile
    opusfile
    signalsmith-stretch
    miniz # libchdr's, for save.bin
)
# Calls go through volk's pointers, never a linked loader.
target_compile_definitions(GHClassic PRIVATE VK_NO_PROTOTYPES)

# The game runs the executable off the player's disc, which must be the one
# the generated code came from (disc/disc.cpp).
set(GHC_RETAIL_ELF "${GHC_GENERATED_DIR}/../retail.elf" CACHE FILEPATH "The ELF the generated code came from")
if(NOT EXISTS "${GHC_RETAIL_ELF}")
    message(FATAL_ERROR "No ${GHC_RETAIL_ELF}; run :app:recompile")
endif()
file(SHA1 "${GHC_RETAIL_ELF}" GHC_RETAIL_SHA1)
target_compile_definitions(GHClassic PRIVATE GHC_RETAIL_SHA1="${GHC_RETAIL_SHA1}")
# Upstream sets its platform setup (sse2neon on ARM) at directory scope, so it
# reaches only targets inside lib/PS2Recomp. Generated code needs it too.
foreach(PROP INCLUDE_DIRECTORIES COMPILE_DEFINITIONS COMPILE_OPTIONS)
    get_property(PS2X_DIR_${PROP} DIRECTORY lib/PS2Recomp PROPERTY ${PROP})
endforeach()
target_include_directories(GHClassic PRIVATE ${PS2X_DIR_INCLUDE_DIRECTORIES})
target_compile_definitions(GHClassic PRIVATE ${PS2X_DIR_COMPILE_DEFINITIONS})
target_compile_options(GHClassic PRIVATE ${PS2X_DIR_COMPILE_OPTIONS})
# Same batching and precompiled headers upstream uses for its runner. Without
# them a cold build of the generated code takes several times longer.
set_target_properties(GHClassic PROPERTIES
    UNITY_BUILD ON
    UNITY_BUILD_BATCH_SIZE 32
)
target_precompile_headers(GHClassic PRIVATE
    "${PS2X_RUNTIME_DIR}/include/ps2_runtime_macros.h"
    "${PS2X_RUNTIME_DIR}/include/ps2_runtime.h"
    "${GHC_GENERATED_DIR}/ps2_recompiled_functions.h"
    "${GHC_GENERATED_DIR}/ps2_recompiled_stubs.h"
    "${PS2X_RUNTIME_DIR}/include/ps2_syscalls.h"
    "${PS2X_RUNTIME_DIR}/include/ps2_stubs.h"
)
