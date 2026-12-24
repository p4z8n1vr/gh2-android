"""Build disposable ISO and raw sector fixtures using the local build input."""

import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def check(folder, command, boot_command=None):
    tree = folder / "disc"
    gen = tree / "GEN"
    gen.mkdir(parents=True)
    elf = Path("build/android-recomp/retail.elf")
    shutil.copyfile(elf, tree / "SLUS_214.47")
    cnf = tree / "SYSTEM.CNF"
    boot = b"BOOT2 = cdrom0:\\SLUS_214.47;1\r\n"
    cnf.write_bytes(boot)
    # A v3 header with a single dummy file. No songs or graphics are needed.
    part = gen / "MAIN_0.ARK"
    part.write_bytes(bytes(2048))
    header = gen / "MAIN.HDR"
    strings = b"test\0.\0"
    table = struct.pack("<5I", 3, 1, 1, 2048, len(strings)) + strings
    table += struct.pack("<9I", 2, 0, 5, 1, 0, 0, 1, 16, 0)
    header.write_bytes(table)

    def image(label, result="reject"):
        path = folder / (label + ".iso")
        subprocess.run(["genisoimage", "-quiet", "-o", path, tree], check=True)
        command.extend([path, result])
        return path

    iso = image("complete", "accept")
    raw = folder / "raw.bin"
    with iso.open("rb") as source, raw.open("wb") as output:
        while sector := source.read(2048):
            output.write(bytes(16) + sector + bytes(288))
    command.extend([raw, "accept", elf, "reject"])
    readable = [iso, raw]
    if shutil.which("chdman"):
        chd = folder / "complete.chd"
        subprocess.run(["chdman", "createdvd", "-i", iso, "-o", chd], check=True)
        command.extend([chd, "accept"])
        readable.append(chd)

    cnf.write_bytes(boot + bytes(64 * 1024))
    image("oversized-config")
    cnf.write_bytes(boot)
    header.write_bytes(table[:-1])
    image("short-index")
    header.write_bytes(table[:16] + b"\xff" * 4 + table[20:])
    image("invalid-string-length")
    header.write_bytes(table)
    part.write_bytes(bytes(1024))
    image("short-part")
    part.unlink()
    image("missing-part")
    part.write_bytes(bytes(2048))
    (tree / "SLUS_214.47").write_bytes(b"incorrect version")
    image("wrong-elf")
    cnf.write_bytes(b"BOOT2 = cdrom0:\\GEN\\MAIN_0.ARK;1\r\n")
    with part.open("r+b") as stream:
        stream.truncate(32 * 1024 * 1024 + 1)
    image("archive-as-boot")
    subprocess.run(command, check=True)
    if boot_command:
        for path in readable:
            subprocess.run([*boot_command, elf, path], check=True, timeout=120)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(dir="build/android-tests") as tmp:
        check(Path(tmp), sys.argv[1:3], [sys.argv[1], sys.argv[3]] if len(sys.argv) > 3 else None)
