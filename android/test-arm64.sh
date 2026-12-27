#!/usr/bin/env bash
# Run after :app:assembleDebug on Linux with qemu-user. Static Android
# executables use the same NDK, generated sources and runtime as the APK.
set -euo pipefail
cd "$(dirname "$0")/.."
base=${1:-}
if [[ -z "$base" ]]; then
    for dir in android/app/.cxx/Debug/*/arm64-v8a; do
        if [[ -f "$dir/lib/PS2Recomp/ps2xRuntime/libps2_runtime.a" && "$dir/build.ninja" -nt "$base/build.ninja" ]]; then
            base="$dir"
        fi
    done
fi
if [[ ! -f "$base/CMakeCache.txt" ]]; then
    echo 'Build :app:assembleDebug first or specify the arm64-v8a CMake build directory.' >&2
    exit 1
fi
ndk=$(sed -n 's/^CMAKE_ANDROID_NDK:[^=]*=//p' "$base/CMakeCache.txt")
cc="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android33-clang++"
qemu=${QEMU_AARCH64:-qemu-aarch64}
generated=build/android-recomp/output
out=build/android-tests
mkdir -p "$out"
# Bionic normally uses /data/local/tmp, absent on a Linux qemu-user host.
TMPDIR=$(mktemp -d "$PWD/$out/tmp.XXXXXXXX")
export TMPDIR
trap 'rmdir "$TMPDIR" 2>/dev/null || true' EXIT
flags=(-std=c++23 -O2 -static -ffunction-sections -fdata-sections -Wl,--gc-sections
       -Isrc -Iandroid/SDL/include -I"$generated" -Ilib/PS2Recomp/ps2xRuntime/include
       -Ilib/PS2Recomp/ps2xIOP/include -Ilib/PS2Recomp/ps2xRuntime/src/lib/Kernel
       -I"$(cat "$base/_deps/sse2neon-src.path")" -I"$(cat "$base/_deps/raylib-src.path")/src"
       -DUSE_SSE2NEON -DPS2X_EE_RAM_MB=128 -DPS2X_ENABLE_IOP_RPC_TRACE=0)
"$cc" "${flags[@]}" tests/android_touch_test.cpp -o "$out/touch"
"$qemu" "$out/touch"
echo 'ARM64 touch tests passed'
objects="$base/CMakeFiles/GHClassic.dir"
# Only the generated game code participates in the target's unity build.
"$cc" "${flags[@]}" -Wl,--threads=1,-s tests/android_recomp_test.cpp tests/android_headless_raylib.cpp \
    "$objects"/src/{script,content/locale,render/frame,ui/language,ui/locale}.cpp.o \
    "$objects"/src/host/input.cpp.o "$objects"/src/disc/{ark,crypt,volume}.cpp.o \
    "$objects"/Unity/*.o "$objects/register_functions.cpp.o" \
    "$base"/lib/PS2Recomp/ps2xRuntime/libps2_runtime.a "$base"/lib/PS2Recomp/ps2xIOP/libps2_iop.a \
    "$base"/lib/libchdr/{*.a,deps/*/*.a} -o "$out/recomp"
timeout 120s "$qemu" "$out/recomp" build/android-recomp/retail.elf
disc=${GHC_TEST_DISC:-assets/GH2.iso}
if [[ -n "${GHC_TEST_DISC:-}" && ! -f "$disc" ]]; then
    echo "Cannot read test disc $disc" >&2
    exit 1
fi

# Run the existing controller, save and chart regressions with Android's
# libc++ as well. These targets need neither a display nor a game disc.
"$cc" "${flags[@]}" -O1 tests/seats_test.cpp src/host/seats.cpp -o "$out/seats"
"$qemu" "$out/seats"
miniz=(lib/libchdr/deps/miniz-*)
"$cc" "${flags[@]}" -O1 -DMINIZ_NO_ARCHIVE_APIS -DMINIZ_NO_STDIO -DMINIZ_NO_TIME \
    -I"${miniz[0]}" tests/save_test.cpp src/save/{best,gh2_stream,gh2_text,ps2_card,store}.cpp \
    "$base"/lib/libchdr/deps/miniz-*/libminiz.a -o "$out/save"
"$qemu" "$out/save"
"$cc" "${flags[@]}" -O1 -I"$base/dta" tests/custom_chart_test.cpp \
    src/custom/{cast,catalog,chart,chart_rules,gh2_chart,index,library,lipsync,notes_chart,notes_mid,song_facts,song_ini,text}.cpp \
    src/custom/stage/{band,stage,venue}.cpp src/formats/{md5,midi,sng}.cpp -o "$out/chart"
"$qemu" "$out/chart"

if [[ -f "$disc" ]] || command -v genisoimage >/dev/null; then
    retail=$(sha1sum build/android-recomp/retail.elf | cut -d' ' -f1)
    "$cc" "${flags[@]}" -DPS2X_HAS_CHD=1 -DGHC_RETAIL_SHA1="\"$retail\"" \
        -Iandroid/app/src/main/cpp -I"$base/dta" -Ilib/libchdr/include \
        tests/android_disc_test.cpp src/disc/{disc,volume,sha1}.cpp src/content/games.cpp \
        "$base"/lib/PS2Recomp/ps2xRuntime/libps2_runtime.a "$base"/lib/libchdr/{*.a,deps/*/*.a} \
        -o "$out/disc"
    if [[ -f "$disc" ]]; then
        "$qemu" "$out/disc" "$disc" accept
        timeout 120s "$qemu" "$out/recomp" build/android-recomp/retail.elf "$disc"
    fi
    if command -v genisoimage >/dev/null; then
        python3 tests/android_disc_test.py "$qemu" "$out/disc" "$out/recomp"
    fi
else
    echo 'Skipping disc validation tests because genisoimage is unavailable.' >&2
fi
