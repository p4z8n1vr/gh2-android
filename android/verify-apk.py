#!/usr/bin/env python3
"""Check packaged Android entry points, translations and graphics backends."""

import argparse
import json
import os
import re
import struct
import subprocess
from pathlib import Path
from zipfile import ZipFile


REPO = Path(__file__).resolve().parents[1]
APP = REPO / "android/app"
REQUIRED = {
    "libmain.so": {
        "SDL_main",
        "Java_com_p4z8n1vr_gh2_DiscImporter_matchesBuild",
        "Java_com_p4z8n1vr_gh2_GameActivity_movePanel",
        "Java_com_p4z8n1vr_gh2_TouchControls_setButtons",
    },
    "libgh2vulkan.so": {"vkGetInstanceProcAddr", "gh2OpenVulkan"},
    "libhook_impl.so": {"init_hook_param"},
    "libmain_hook.so": {"android_dlopen_ext"},
    "libSDL3.so": {"JNI_OnLoad"},
}
JNI_METHODS = {
    ("DiscImporter", "matchesBuild", "(Ljava/lang/String;)Z"),
    ("GameActivity", "movePanel", "(FF)V"),
    ("TouchControls", "setButtons", "(IF)V"),
}


def require(condition, problem):
    if not condition:
        raise SystemExit(problem)


def check_game_locales(library):
    # The original English strings come from the disc. All translations
    # must supply the same tokens and preserve the game's arguments.
    def read_catalog(tag):
        path = REPO / f"src/ui/dta/locale_{tag}.dta"
        source = path.read_text(encoding="utf-8")
        require(source.encode() in library, f"Missing or outdated {path.name} in libmain.so")
        entries = {}
        for number, line in enumerate(source.splitlines(), 1):
            if not line or line.startswith(";"):
                continue
            match = re.fullmatch(r'\((\S+) "([^"]+)"\)', line)
            require(match, f"Invalid translation at {path.name}:{number}")
            token, value = match.groups()
            require(token not in entries, f"Duplicate token {token} in {path.name}")
            if tag == "ru":
                require(re.fullmatch(r"[ -~А-Яа-яЁё]+", value), f"Unsupported Russian glyph in {token}")
            if tag == "es":
                require(re.fullmatch(r"[ -~áéíóúüñÁÉÍÓÚÜÑ¡¿]+", value), f"Unsupported Spanish glyph in {token}")
            if tag == "fr":
                require(re.fullmatch(r"[ -~àâçéèêëîïôùûüÀÂÇÉÈÊËÎÏÔÙÛÜ]+", value), f"Unsupported French glyph in {token}")
            if tag == "hi":
                require(re.fullmatch(r"[ -~\u0900-\u097f]+", value), f"Unsupported Hindi glyph in {token}")
            entries[token] = (re.findall(r"%[dis%]", value), sorted(re.findall(r"\{[^}]+\}", value)))
        return entries

    reference = read_catalog("id")
    for tag in ("ru", "es", "hi", "fr"):
        catalog = read_catalog(tag)
        diff = reference.keys() ^ catalog.keys()
        require(not diff, f"Game locale tokens differ for {tag}: {diff}")
        for token in reference:
            require(reference[token] == catalog[token], f"Game locale arguments differ for {tag}/{token}")
    font = REPO / "fonts/cyrillic/DejaVuSansCondensed-Bold.ttf"
    require(font.read_bytes() in library, "Missing or outdated Cyrillic font in libmain.so")
    atlas = REPO / "fonts/devanagari/words.bin"
    _, mask = atlas.read_bytes().split(b"\n", 1)
    require(mask and mask in library, "Missing or outdated Hindi word atlas in libmain.so")
    print(f"Verified {len(reference)} game tokens in all translation catalogs and the Cyrillic and Devanagari fonts")


def check_launcher_locales(apk, tools):
    dump = [tools / "aapt2", "dump"]
    resources = subprocess.check_output([*dump, "resources", apk], text=True)

    def resource(name):
        match = re.search(rf"resource \S+ {name}\n((?: {{6,}}.*\n?)+)", resources)
        require(match, f"Missing launcher resource {name}")
        return match[1]

    # Release builds shorten the packaged XML filename.
    path = re.search(r"\(file\) (\S+\.xml)", resource("xml/locales_config"))
    require(path, "Cannot locate the packaged locale configuration")
    config = subprocess.check_output([*dump, "xmltree", "--file", path[1], apk], text=True)
    tags = resource("string/game_language")
    labels = resource("array/language_labels")
    languages = ["English", "Bahasa Indonesia", "Русский", "Español", "हिन्दी", "Français"]
    for locale, game in (("en", "en"), ("in", "id"), ("ru", "ru"), ("es", "es"), ("hi", "hi"), ("fr", "fr")):
        require(f'="{locale}"' in config, f"Android locale {locale} is missing")
        qualifier = "" if locale == "en" else locale
        require(f'({qualifier}) "{game}"' in tags, f"Wrong game language for {locale}")
        # aapt2 wraps long arrays across lines. Check the ordered values
        # after the localized system-default label.
        choices = re.search(rf"\({qualifier}\) \(array\).*\n\s*(\[[^\]]+\])", labels)
        require(choices and json.loads(choices[1])[1:] == languages,
                f"Missing or reordered language choices for {locale}")
    print("Verified Android locales, language choices and game language tags")


def check_native(readelf, name, data):
    elf = subprocess.check_output([readelf, "-Whld", "--dyn-syms", "-"], input=data).decode()
    require(re.search(r"Machine:\s+AArch64", elf), f"{name} is not ARM64")
    loads = [line.split() for line in elf.splitlines() if line.strip().startswith("LOAD ")]
    require(loads and all(int(row[-1], 16) >= 16384 for row in loads), f"Bad ELF alignment in {name}")
    exports = {line.split()[-1].split("@")[0] for line in elf.splitlines()
               if "GLOBAL DEFAULT" in line and " UND " not in line}
    missing = REQUIRED.get(name, set()) - exports
    require(not missing, f"{name} is missing {missing}")
    if name == "libmain.so":
        check_game_locales(data)
        require("Shared library: [libSDL3.so]" in elf, "Game library is not linked with SDL3")
        require("Shared library: [libGLESv3.so]" in elf, "OpenGL ES renderer missing")
        require("Shared library: [libvulkan.so]" not in elf, "Vulkan must load dynamically")
    print(f"{name} passed ARM64, 16 KiB alignment and export checks")


def check_jni(apk, tools):
    # A short JNI export name does not encode its argument types. Verify
    # that the packaged Kotlin declarations agree with the native methods.
    found = set()
    panel_callback = False
    with subprocess.Popen([tools / "dexdump", "-n", apk], stdout=subprocess.PIPE, text=True,
                          errors="replace") as process:
        for line in process.stdout:
            if "(in Lcom/p4z8n1vr/gh2/" not in line:
                continue
            owner = line.rsplit("/", 1)[1].split(";", 1)[0]
            name = next(process.stdout, "").partition(":")[2].strip().strip("'")
            descriptor = next(process.stdout, "").partition(":")[2].strip().strip("'")
            if "NATIVE" in next(process.stdout, ""):
                found.add((owner, name, descriptor))
            elif (owner, name, descriptor) == ("GameActivity", "setPanelSize", "(FF)V"):
                panel_callback = True
        require(process.wait() == 0, "Could not read the APK's DEX files")
    require(JNI_METHODS == found, f"Unexpected native declarations: {JNI_METHODS ^ found}")
    require(panel_callback, "Missing GameActivity.setPanelSize(float, float) callback")
    print("Kotlin JNI method descriptors passed")


def check_signatures(apk, tools, release):
    # apksigner loads Conscrypt's native implementation on recent JDKs.
    command = [tools / "apksigner", "-J-enable-native-access=ALL-UNNAMED", "verify", "--verbose", "--Werr"]
    if release:
        # Include API 24 for v2 in addition to v3 on supported devices. Use
        # JarFile for v1 because the API 23 verifier skips META-INF resources.
        command.extend(["--min-sdk-version", "24", "--print-certs"])
    result = subprocess.run([*command, apk], text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    require(result.returncode == 0, result.stdout)
    if not release:
        print(result.stdout, end="")
        return
    for scheme in ("v2", "v3"):
        require(re.search(rf"^Verified using {scheme} scheme .*: true$", result.stdout, re.M),
                f"Missing or invalid {scheme} signature")
    certs = re.findall(r"certificate SHA-256 digest: ([0-9a-fA-F]{64})", result.stdout)
    require(len(certs) == 1, "Expected a single APK signing certificate")
    print("Verified APK v2 and v3 signatures", flush=True)
    subprocess.run(["java", APP.parent / "VerifyJar.java", apk, certs[0]], check=True)


def check_apk(apk, tools, readelf, variant):
    version = (APP.parent / "version.txt").read_text().strip()
    expected = f"GH2_v{version}_arm64-v8a_{variant}.apk"
    require(apk.name == expected, f"Expected {expected}, got {apk.name}")
    subprocess.run([tools / "zipalign", "-c", "-P", "16", "4", apk], check=True)
    check_signatures(apk, tools, release=variant == "release")
    manifest = subprocess.check_output([tools / "aapt2", "dump", "badging", apk], text=True)
    count = subprocess.check_output(["git", "rev-list", "--count", "HEAD"], cwd=REPO, text=True).strip()
    for key in ("package: name='com.p4z8n1vr.gh2'", f"versionCode='{count}'", f"versionName='{version}'",
                "application-label:'Guitar Hero 2'", "minSdkVersion:'33'", "targetSdkVersion:'37'",
                "uses-permission: name='android.permission.INTERNET'",
                "uses-permission: name='android.permission.MANAGE_EXTERNAL_STORAGE'",
                "launchable-activity: name='com.p4z8n1vr.gh2.MainActivity'",
                "uses-feature-not-required: name='android.hardware.vulkan.version' version='4194304'"):
        require(key in manifest, f"Missing manifest value {key}")
    tree = subprocess.check_output([tools / "aapt2", "dump", "xmltree", "--file", "AndroidManifest.xml", apk], text=True)
    activity = next((a for a in tree.split("E: activity (") if '"com.p4z8n1vr.gh2.GameActivity"' in a), "")
    editor = next((a for a in tree.split("E: activity (") if '"com.p4z8n1vr.gh2.TouchEditorActivity"' in a), "")
    for component in (activity, editor):
        require("android:screenOrientation(" not in component, "Game and editor must adapt to multi-window mode")
        require('":game"' in component, "Game and editor must share the game process")
    require(re.search(r"android:extractNativeLibs\([^)]*\)=.*(true|0xffffffff)", tree),
            "Driver hooks must be extracted into nativeLibraryDir")
    check_launcher_locales(apk, tools)
    check_jni(apk, tools)
    retail = (REPO / "assets/SLUS_214.47").read_bytes()
    with ZipFile(apk) as package:
        for notice in ("FidelityFX-FSR2.txt", "DejaVu.txt", "NotoSansDevanagari.txt"):
            license_path = f"assets/licenses/{notice}"
            require(license_path in package.namelist() and
                    package.read(license_path) == (APP / "src/main" / license_path).read_bytes(),
                    f"Missing or altered {notice} license")
        found = set()
        for entry in package.infolist():
            path = Path(entry.filename)
            require(path.name.upper() != "SLUS_214.47" and path.suffix.lower() not in {".elf", ".iso", ".chd"},
                    f"Unexpected game file {path}")
            if entry.file_size < len(retail) and path.suffix != ".so":
                continue
            data = package.read(entry)
            require(retail not in data, f"Retail ELF embedded in {path}")
            if path.suffix == ".so":
                require(path.parent.as_posix() == "lib/arm64-v8a", f"Unexpected native library {path}")
                check_native(readelf, path.name, data)
                found.add(path.name)
        require(found.issuperset(REQUIRED), f"Missing libraries {REQUIRED.keys() - found}")


def check_shaders(folder, tools):
    files = sorted((folder / "shaders").glob("*.inc"))
    expected = {
        "mesh_vert", "mesh_frag", "x360_vert", "x360_frag", "motion_vert", "motion_frag",
        "post_vert", "post_frag", "post_ms_frag", "filter_frag", "fsr2_prepare",
        "fsr2_reconstruct_previous_depth", "fsr2_depth_clip", "fsr2_lock", "fsr2_accumulate",
    }
    missing = expected - {path.stem for path in files}
    require(not missing, f"Missing shaders under {folder}: {sorted(missing)}")
    for path in files:
        words = [int(value, 16) for value in re.findall(r"0x[0-9a-fA-F]+", path.read_text())]
        code = struct.pack(f"<{len(words)}I", *words)
        subprocess.run([tools / "spirv-val", "--target-env", "vulkan1.0", "-"], input=code, check=True)
        asm = subprocess.check_output([tools / "spirv-dis", "-"], input=code)
        if path.stem == "fsr2_depth_clip":
            require(b" Rgba16f" in asm, "FSR 2 prepared color must preserve signed chroma")
        require(b"OpCapability ClipDistance" not in asm, f"{path.name} requires shaderClipDistance")
    print(f"All {len(files)} shader modules passed Vulkan 1.0 validation")


def check_dispatch(folder):
    original = (REPO / "build/android-recomp/output/register_functions.cpp").read_text()
    packed = (folder / "register_functions.cpp").read_text()
    targets = packed.split("targets[] = {", 1)[1].split("};", 1)[0].strip().split(",\n")
    words = packed.split("entries[] = {", 1)[1].split("};", 1)[0]
    expected = re.finditer(r"g_ps2RecompiledFunctionTable\[(\d+)\] = (\w+);", original)
    entries = re.finditer(r"0x([0-9a-f]+)u", words)
    slot = count = 0
    for assignment, encoded in zip(expected, entries, strict=True):
        value = int(encoded[1], 16)
        slot += value >> 16
        require(slot == int(assignment[1]) and targets[value & 0xffff] == assignment[2],
                f"Wrong dispatch table entry for {assignment[2]}")
        count += 1
    require(count, "Empty dispatch table")
    print(f"All {count} dispatch entries match PS2Recomp")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--release", action="store_true", help="Check the release build")
    args = parser.parse_args()
    variant = "release" if args.release else "debug"
    folder = APP / "build/outputs/apk" / variant
    metadata = folder / "output-metadata.json"
    require(metadata.is_file(), f"Build :app:assemble{variant.title()} first")
    apk = folder / json.loads(metadata.read_text())["elements"][0]["outputFile"]
    require(apk.is_file(), f"Build :app:assemble{variant.title()} first")
    dirs = (APP / ".cxx" / ("RelWithDebInfo" if args.release else "Debug")).glob("*/arm64-v8a")
    cache = max((d / "CMakeCache.txt" for d in dirs if (d / "build.ninja").is_file()),
                key=lambda path: path.stat().st_mtime, default=None)
    require(cache, "Cannot find the CMake build directory")
    ndk = Path(re.search(r"^CMAKE_ANDROID_NDK:[^=]+=(.+)$", cache.read_text(), re.M)[1])
    sdk = Path(os.environ.get("ANDROID_HOME", ndk.parents[1]))
    readelf = ndk / "toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf"
    check_apk(apk, sdk / "build-tools/37.0.0", readelf, variant)
    check_shaders(cache.parent, ndk / "shader-tools/linux-x86_64")
    check_dispatch(cache.parent)
    print(f"{apk.relative_to(REPO)} passed")


if __name__ == "__main__":
    main()
