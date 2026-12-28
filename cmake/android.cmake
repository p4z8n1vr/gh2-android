# Cross-compile the actual game. The analyzer, recompiler and shader compiler
# all have to run on the build host.
if(NOT ANDROID_ABI STREQUAL "arm64-v8a")
    message(FATAL_ERROR "Guitar Hero 2 requires arm64-v8a")
endif()
set(CMAKE_CXX_STANDARD 23)
# No modules here. A host clang-scan-deps cannot read NDK precompiled headers.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(GHC_GENERATED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/build/android-recomp/output" CACHE PATH "Android recompiler output")
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# SDL requires a library target to expose SDL3::Headers. Keep the static
# target excluded so only the verified import below can supply libSDL3.so.
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_ANDROID_JAR OFF CACHE BOOL "" FORCE)
add_subdirectory(android/SDL EXCLUDE_FROM_ALL)
# Use the submodule's headers with the matching Java and native binaries from
# the same Android release. AGP packages this imported library with libmain.
add_library(gh2_sdl SHARED IMPORTED)
set_target_properties(gh2_sdl PROPERTIES
    IMPORTED_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/android/app/build/sdl/libSDL3.so"
    INTERFACE_LINK_LIBRARIES SDL3::Headers)

# Native dependencies for the Android runtime.
include(FetchContent)
function(ghc_android_dependency name repo tag)
    FetchContent_Declare(${name} GIT_REPOSITORY https://github.com/${repo}.git
        GIT_TAG ${tag} GIT_SHALLOW TRUE SYSTEM)
endfunction()
ghc_android_dependency(VulkanHeaders KhronosGroup/Vulkan-Headers v1.4.372)
ghc_android_dependency(volk zeux/volk vulkan-sdk-1.4.370.0)
ghc_android_dependency(vk-bootstrap charles-lunarg/vk-bootstrap v1.4.372)
ghc_android_dependency(VulkanMemoryAllocator GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator v3.5.0)
# A shallow checkout avoids downloading the entire raylib history.
ghc_android_dependency(raylib raysan5/raylib 6.2)
ghc_android_dependency(opus xiph/opus v1.6.1)
FetchContent_Declare(ogg GIT_REPOSITORY https://github.com/xiph/ogg.git
    GIT_TAG v1.3.6 GIT_SHALLOW TRUE SOURCE_SUBDIR none)
FetchContent_Declare(stb GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 21866938dc8288aec83f31bb02e655a0d3847cd7)

file(GLOB NDK_SHADER_TOOLS "${CMAKE_ANDROID_NDK}/shader-tools/*")
find_program(GHC_GLSLC glslc PATHS ${NDK_SHADER_TOOLS} NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH REQUIRED)

function(ghc_android_game)
    # SDLActivity owns startup. The runtime links raylib for its fallback
    # backend and codecs, but raylib's NativeActivity never initializes its
    # asset manager. Keep fopen on Bionic, including during launcher imports.
    get_target_property(raylib_options raylib INTERFACE_LINK_OPTIONS)
    if(raylib_options)
        list(REMOVE_ITEM raylib_options "-Wl,--wrap=fopen")
        set_property(TARGET raylib PROPERTY INTERFACE_LINK_OPTIONS "${raylib_options}")
    endif()
    # Convert the recompiler's large sequence of pointer stores to data.
    # Keep the original around for comparison and isolate each build variant.
    find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
    set(table "${GHC_GENERATED_DIR}/register_functions.cpp")
    set(packed "${CMAKE_CURRENT_BINARY_DIR}/register_functions.cpp")
    set(packer "${CMAKE_CURRENT_SOURCE_DIR}/tools/pack_function_table.py")
    list(REMOVE_ITEM GHC_GENERATED_SOURCES "${table}")
    add_custom_command(OUTPUT "${packed}"
        COMMAND "${Python3_EXECUTABLE}" "${packer}" "${table}" "${packed}"
        DEPENDS "${table}" "${packer}" VERBATIM)
    set_source_files_properties("${packed}" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON
        SKIP_PRECOMPILE_HEADERS ON)
    # Keep JNI separate from generated game code.
    set(bridge android/app/src/main/cpp/disc_check.cpp)
    set_source_files_properties("${bridge}" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
    add_library(GHClassic SHARED ${GHC_GENERATED_SOURCES} "${packed}" ${GHC_GAME_SOURCES} "${bridge}")
    set_target_properties(GHClassic PROPERTIES OUTPUT_NAME main CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN YES)
    set_target_properties(ps2_runtime ps2_iop PROPERTIES CXX_STANDARD 23)
    # The EE dispatcher and IOP run on the hot path as well as the
    # generated guest. Keep assertions and source lines in debug APKs.
    target_compile_options(GHClassic PRIVATE "$<$<CONFIG:Debug>:-O1;-gline-tables-only>")
    foreach(runtime IN ITEMS ps2_runtime ps2_iop)
        target_compile_options(${runtime} PRIVATE "$<$<CONFIG:Debug>:-O2;-gline-tables-only>")
    endforeach()
    # Discard the unused android_main (which calls main) in debug builds too.
    target_link_options(GHClassic PRIVATE "-Wl,--exclude-libs,ALL" "-Wl,--gc-sections"
        "-Wl,-z,max-page-size=16384")
endfunction()

# Keep the optional Adreno loader out of libmain and the launcher process.
function(gh2_driver)
    # Apply NDK compatibility fixes to a per-variant copy. Keep both
    # AdrenoTools and its nested linker submodule at their pinned revisions.
    set(upstream "${CMAKE_CURRENT_SOURCE_DIR}/android/adrenotools")
    set(staged "${CMAKE_CURRENT_BINARY_DIR}/adrenotools-src")
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS RELATIVE "${upstream}"
        "${upstream}/CMakeLists.txt" "${upstream}/*.cpp" "${upstream}/*.c" "${upstream}/*.h")
    foreach(source IN LISTS sources)
        configure_file("${upstream}/${source}" "${staged}/${source}" COPYONLY)
    endforeach()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS cmake/adrenotools.patch)
    file(RELATIVE_PATH stage_path "${CMAKE_CURRENT_SOURCE_DIR}" "${staged}")
    execute_process(COMMAND git apply "--directory=${stage_path}" cmake/adrenotools.patch
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" COMMAND_ERROR_IS_FATAL ANY)
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory("${staged}" android/adrenotools EXCLUDE_FROM_ALL)
    add_library(gh2vulkan SHARED android/app/src/main/cpp/driver.cpp)
    target_link_libraries(gh2vulkan PRIVATE adrenotools dl log)
    target_link_options(gh2vulkan PRIVATE "-Wl,--exclude-libs,ALL")
    add_dependencies(gh2vulkan main_hook hook_impl)
endfunction()
gh2_driver()
