#!/usr/bin/env python3
"""Shape Hindi words once for the game's single-byte text renderer."""

import argparse
import json
import re
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PACK = ROOT / "fonts/devanagari/words.bin"
SOURCES = ("src/ui/dta/locale_hi.dta", "src/ui/language.cpp", "src/streak/note_streak.cpp")
WIDTH, HEIGHT, BASELINE = 2048, 54, 37


def vocabulary():
    return sorted({word for path in SOURCES
                   for word in re.findall(r"[\u0900-\u097f]+", (ROOT / path).read_text(encoding="utf-8"))})


def bake(path):
    # Only maintainers regenerating the pack need Pillow with libraqm.
    from PIL import ImageFont, features

    if not features.check("raqm"):
        raise SystemExit("Hindi shaping requires Pillow with libraqm")
    font = ImageFont.truetype(str(path), 38, layout_engine=ImageFont.Layout.RAQM)
    x = y = 0
    rows = []
    pixels = bytearray(WIDTH * HEIGHT)
    for word in vocabulary():
        mask, (_, top) = font.getmask2(word, "L", anchor="ls", language="hi")
        w, h = mask.size
        top += BASELINE
        if top < 1 or top + h >= HEIGHT or w + 2 > WIDTH:
            raise SystemExit(f"Glyph bounds exceed the Hindi atlas cell for {word}")
        if x + w + 2 > WIDTH:
            x = 0
            y += HEIGHT
            pixels.extend(bytes(WIDTH * HEIGHT))
        # A transparent pixel on either side keeps texture filtering inside the word.
        data = bytes(mask)
        for line in range(h):
            pos = (y + top + line) * WIDTH + x + 1
            pixels[pos:pos + w] = data[line * w:(line + 1) * w]
        rows.append([word, x, y, w + 2])
        x += w + 2
    if len(rows) > 4096 or y + HEIGHT > 4096:
        raise SystemExit("Hindi vocabulary exceeds the renderer's atlas limits")
    index = json.dumps([WIDTH, y + HEIGHT, HEIGHT, rows], ensure_ascii=False, separators=(",", ":"))
    PACK.write_bytes(index.encode() + b"\n" + zlib.compress(pixels, 9))


def read_pack():
    index, bitmap = PACK.read_bytes().split(b"\n", 1)
    width, height, cell, rows = json.loads(index)
    if [row[0] for row in rows] != vocabulary():
        raise SystemExit("Rebuild the Hindi font with tools/hindi_font.py --font NotoSansDevanagari-Bold.ttf")
    if len(zlib.decompress(bitmap)) != width * height:
        raise SystemExit("Invalid Hindi atlas size")
    return width, height, cell, rows, bitmap


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font", type=Path, help="Regenerate the pack using Noto Sans Devanagari Bold")
    parser.add_argument("--header", type=Path, help="Emit the C++ header used by the Android build")
    args = parser.parse_args()
    if args.font:
        bake(args.font)
    width, height, cell, rows, bitmap = read_pack()
    print(f"Hindi font: {len(rows)} words, {width} x {height} pixels")
    if args.header:
        with args.header.open("w", encoding="utf-8") as out:
            out.write(f"constexpr int kWidth = {width}, kHeight = {height}, kCell = {cell};\n")
            out.write("constexpr Word kWords[] = {\n")
            for word, x, y, w in rows:
                out.write(f'    {{"{word}", {x}, {y}, {w}}},\n')
            out.write("};\nconstexpr unsigned char kMask[] = {\n")
            for i in range(0, len(bitmap), 32):
                out.write(",".join(map(str, bitmap[i:i + 32])) + ",\n")
            out.write("};\n")


if __name__ == "__main__":
    main()
