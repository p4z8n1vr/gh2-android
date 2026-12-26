#!/usr/bin/env bash
# Exercise the same shaders and scene renderer used by the Android ES frontend.
set -euo pipefail
cd "$(dirname "$0")/.."
out=build/android-tests/gles
mkdir -p "$out"
python3 tools/gles_shaders.py "$out/gles_shaders.h"
"${CXX:-c++}" -std=c++23 -Isrc -I"$out" tests/android_gles_test.cpp \
    src/host/gles_renderer.cpp src/render/camera.cpp -lEGL -lGLESv2 -o "$out/test"
EGL_PLATFORM="${EGL_PLATFORM:-surfaceless}" "$out/test"
