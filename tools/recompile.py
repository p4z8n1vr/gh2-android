#!/usr/bin/env python3
"""Build PS2Recomp on the host and generate the Android game's C++ sources."""

import hashlib
import json
import subprocess
import sys
import tempfile
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build"
TOOLS = BUILD / "tools"
LOGS = BUILD / "logs"
RECOMP = BUILD / "android-recomp"


def run(name, *args):
    log = LOGS / f"{name}.log"
    print(f"{name} → {log}", flush=True)
    with log.open("w") as output:
        result = subprocess.run(args, cwd=ROOT, stdout=output, stderr=subprocess.STDOUT)
    if result.returncode:
        sys.exit("\n".join(log.read_text(errors="replace").splitlines()[-20:]) + f"\nFailed: {name}")


def main():
    config = ROOT / "config"
    builds = tomllib.loads((config / "executables.toml").read_text())
    game = next(entry for entry in builds["executable"] if entry["name"] == "GH2 retail")
    source = ROOT / "assets" / game["file"]
    if not source.is_file():
        sys.exit(f"Place the original US executable at {source}")
    data = source.read_bytes()
    if hashlib.sha1(data).hexdigest() != game["sha1"]:
        sys.exit(f"{source} does not match Guitar Hero II (USA) retail")

    LOGS.mkdir(parents=True, exist_ok=True)
    run("tools-configure", "cmake", "-G", "Ninja", "-S", ROOT / "lib/PS2Recomp", "-B", TOOLS,
        "-DCMAKE_BUILD_TYPE=Release", "-DPS2X_BUILD_RUNTIME=OFF", "-DPS2X_BUILD_TEST=OFF",
        "-DPS2X_BUILD_STUDIO=OFF", f"-DCMAKE_PROJECT_TOP_LEVEL_INCLUDES={ROOT}/cmake/dep_cache.cmake",
        f"-DGHC_DEP_CACHE={BUILD}/.cache/GHClassic/deps")
    run("tools", "cmake", "--build", TOOLS, "--target", "ps2_analyzer", "ps2_recomp")

    RECOMP.mkdir(exist_ok=True)
    retail = RECOMP / "retail.elf"
    retail.write_bytes(data)
    elf = RECOMP / "gh2.elf"
    run("symbolize", sys.executable, ROOT / "tools/symbolize.py", retail, config / "gh2-retail.symbols", elf)
    toml = RECOMP / "gh2.toml"
    run("analyzer", TOOLS / "ps2xAnalyzer/ps2_analyzer", elf, toml)

    # Let PS2Recomp generate the game's own implementations of these functions.
    deny = [line for line in (config / "stub-denylist.txt").read_text().splitlines()
            if line and not line.startswith("#")]
    text = toml.read_text()
    if "[general]\n" not in text:
        sys.exit("Missing [general] table in the analyzer output")
    text = text.replace("[general]\n", f"[general]\nstub_denylist = {json.dumps(deny)}\n", 1)
    toml.write_text(text)

    # Keep the previous sources until generation succeeds. Preserving timestamps
    # on identical headers avoids rebuilding all of the NDK's unity batches.
    output = RECOMP / "output"
    with tempfile.TemporaryDirectory(dir=RECOMP) as tmp:
        staging = Path(tmp) / "output"
        config_file = Path(tmp) / "gh2.toml"
        config_file.write_text(text.replace(output.as_posix(), staging.as_posix()))
        if Path(tomllib.loads(config_file.read_text())["general"]["output"]) != staging:
            sys.exit("Unexpected output path from ps2_analyzer")
        run("recomp", TOOLS / "ps2xRecomp/ps2_recomp", config_file)
        if not any(staging.glob("*.cpp")):
            sys.exit("ps2_recomp generated no C++ files")
        output.mkdir(exist_ok=True)
        old = set(output.iterdir())
        for source_file in staging.iterdir():
            dest = output / source_file.name
            old.discard(dest)
            if not dest.exists() or source_file.read_bytes() != dest.read_bytes():
                source_file.replace(dest)
        for obsolete in old:
            obsolete.unlink()


if __name__ == "__main__":
    main()
