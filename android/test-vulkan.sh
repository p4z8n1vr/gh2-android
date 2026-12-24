#!/usr/bin/env bash
# Render offscreen with the Android build's SPIR-V, using a Linux host driver.
set -euo pipefail
cd "$(dirname "$0")/.."
base=${1:-}
if [[ -z "$base" ]]; then
    for dir in android/app/.cxx/Debug/*/arm64-v8a; do
        if [[ -f "$dir/shaders/mesh_vert.inc" && "$dir/build.ninja" -nt "$base/build.ninja" ]]; then
            base="$dir"
        fi
    done
fi
if [[ ! -f "$base/shaders/mesh_vert.inc" ]]; then
    echo 'Build :app:assembleDebug first or specify the arm64-v8a CMake build directory.' >&2
    exit 1
fi
out=build/android-tests
mkdir -p "$out"
volk=$(cat "$base/_deps/volk-src.path")
includes=(-isystem "$volk" -isystem "$(cat "$base/_deps/vulkanheaders-src.path")/include"
          -isystem "$(cat "$base/_deps/vulkanmemoryallocator-src.path")/include")
"${CC:-cc}" "${includes[@]}" -c "$volk/volk.c" -o "$out/volk.o"
"${CXX:-c++}" -std=c++23 -DVK_NO_PROTOTYPES "${includes[@]}" -Isrc -I"$base/shaders" \
    tests/android_vulkan_test.cpp src/host/scene_renderer.cpp src/render/camera.cpp \
    src/host/vma.cpp "$out/volk.o" -ldl -o "$out/renderer"

# On headless hosts the SDK Emulator provides both SwiftShader and validation.
swift="${ANDROID_HOME:-}/emulator/lib64/vulkan"
if [[ -f "$swift/vk_swiftshader_icd.json" && -z "${VK_DRIVER_FILES:-}${VK_ICD_FILENAMES:-}" ]]; then
    export LD_LIBRARY_PATH="$swift:$swift/..${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
    export VK_DRIVER_FILES="$swift/vk_swiftshader_icd.json"
    if [[ -f "$swift/layers/VkLayer_khronos_validation.json" ]]; then
        export VK_LAYER_PATH="$swift/layers"
        export VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
    fi
fi
"$out/renderer"
"$out/renderer" --mobile
