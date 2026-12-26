#!/usr/bin/env python3
"""Write a symbols file into a copy of a stripped ELF as a real symbol table.

    tools/symbolize.py <stripped.elf> <symbols> <out.elf>

Every function gets a symbol, because the recompiler takes symbol sizes as
function bounds. Starts are the named addresses plus the heuristic split
below; each function runs to the next start. Unnamed ones
are called func_XXXXXXXX. Program headers are untouched, so the result loads
exactly like the original.
"""
import struct
import sys
from pathlib import Path

CODE_SECTIONS = (".text", "obj_load", "rnd_load", "rnd_draw")
JAL = 0x03
LUI = 0x0F
JR_RA = 0x03E00008
NOP = 0


def parse_elf(data):
    shoff, = struct.unpack_from("<I", data, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    headers = [struct.unpack_from("<IIIIIIIIII", data, shoff + i * shentsize)
               for i in range(shnum)]
    strtab_off = headers[shstrndx][4]

    def name_at(table_off, off):
        end = data.index(b"\0", table_off + off)
        return data[table_off + off:end].decode("latin-1")

    sections = {name_at(strtab_off, h[0]): h for h in headers}
    return sections, headers, name_at


def code_sections(sections):
    """The code sections this ELF has. GH1 predates obj_load and rnd_*."""
    return [sections[n] for n in CODE_SECTIONS if n in sections]


def code_words(data, sections):
    """(address, word) for every instruction in the code sections, in address order."""
    out = []
    for _, _, _, addr, off, size, *_ in code_sections(sections):
        words = struct.unpack_from(f"<{size // 4}I", data, off)
        out.extend((addr + i * 4, w) for i, w in enumerate(words))
    return out


def entry_point(data):
    return struct.unpack_from("<I", data, 0x18)[0]


def data_code_refs(data, sections, addrs):
    """Code addresses held in .data, as two sets.

    vtable: the function word of a gcc 2 vtable entry, which is 8 bytes, a
    word of short delta and short index then the function at +4. Always a
    function start. Most deltas are 0; a nonzero one (a base's vtable inside
    a derived class, like RndParticleSys's RndDrawable at -0xd0) counts only
    beside another entry, since a lone small integer before a code address
    is sometimes plain data.
    table: any code address after a zero or another code address, which also
    takes in callback tables. A function start only right after a return.

    Jump tables live in .rodata and point inside functions, so it is left
    out, as are code-range values among plain integers (unwind records,
    constants like 0x400000)."""
    if ".data" not in sections:
        return set(), set()
    _, _, _, base, off, size, *_ = sections[".data"]
    words = struct.unpack_from(f"<{size // 4}I", data, off)
    vtable, table = set(), set()
    for i in range(1, len(words)):
        w, prev = words[i], words[i - 1]
        if w not in addrs:
            continue
        if (base + 4 * i) % 8 == 4 and prev >> 16 == 0:
            beside = (i >= 2 and words[i - 2] in addrs) or (i + 2 < len(words) and words[i + 2] in addrs)
            if prev == 0 or beside:
                vtable.add(w)
        if prev == 0 or prev in addrs:
            table.add(w)
    return vtable, table


def code_built_refs(code, addrs, window=8):
    """Code addresses built in code by `lui rX, hi` then `addiu/ori rY, rX, lo`
    within a few instructions: function pointers passed as arguments, like a
    qsort comparator."""
    stores = {0x28, 0x29, 0x2B, 0x3F}  # sb, sh, sw, sd leave rt unchanged
    out = set()
    for i, (_, w) in enumerate(code):
        if w >> 26 != LUI:
            continue
        base, hi = (w >> 16) & 31, (w & 0xFFFF) << 16
        for _, w2 in code[i + 1:i + 1 + window]:
            op, rs, rt = w2 >> 26, (w2 >> 21) & 31, (w2 >> 16) & 31
            if op in (0x09, 0x0D) and rs == base:  # addiu, ori
                lo = w2 & 0xFFFF
                if op == 0x09 and lo & 0x8000:
                    lo -= 0x10000
                target = (hi + lo) & 0xFFFFFFFF
                if target in addrs:
                    out.add(target)
                break
            if rt == base and op not in stores:
                break
    return out


def retail_function_starts(data, sections, code):
    """Addresses that begin a function: the ELF entry point, every jal target,
    every vtable entry, and whatever follows a return that is a stack-frame
    prologue, a table entry or an address built in code. The entry needs
    naming outright: nothing calls _start, and the function before it in GH2
    is the main loop, which never returns. Vtable entries catch leaf virtuals
    like AsyncFile::Fail, two instructions with no prologue that nothing calls
    directly; they need no return before them because filler between
    functions is not always nops. Built addresses catch callbacks like
    DataArray::Sort's qsort comparator. Checked against the GH1, GH2 and 80s
    debug symbol tables, none of these rules adds a false start."""
    addrs = {a for a, _ in code}
    vtable, refs = data_code_refs(data, sections, addrs)
    refs |= code_built_refs(code, addrs)
    starts = {entry_point(data)} | vtable | {(w & 0x3FFFFFF) << 2 for _, w in code if w >> 26 == JAL}
    for i in range(len(code) - 2):
        if code[i][1] != JR_RA:
            continue
        j = i + 2  # past the delay slot
        while j < len(code) and code[j][1] == NOP:
            j += 1
        if j == len(code):
            continue
        a, w = code[j]
        # addiu $sp, $sp, -N
        if (w >> 16 == 0x27BD and w & 0x8000) or a in refs:
            starts.add(a)
    return sorted(s for s in starts if s in addrs)

STB_GLOBAL, STT_FUNC = 1, 2
SHT_SYMTAB, SHT_STRTAB = 2, 3


def read_symbols(path):
    out = {}
    for line in Path(path).read_text().splitlines():
        if line and not line.startswith("#"):
            addr, name = line.split(" ", 1)
            out[int(addr, 16)] = name
    return out


def align(buf, n):
    buf.extend(b"\0" * (-len(buf) % n))


def symbolize(data, names):
    sections, headers, _ = parse_elf(data)
    if ".symtab" in sections:
        raise ValueError("ELF already has a symbol table")
    code = code_words(data, sections)
    starts = sorted(set(names) | set(retail_function_starts(data, sections, code)))

    # Section index and end for each code section, to bound the last function.
    section_of = []
    for index, h in enumerate(headers):
        if h in code_sections(sections):
            section_of.append((h[3], h[3] + h[5], index))

    strtab = bytearray(b"\0")
    symtab = bytearray(16)  # entry 0 is the null symbol
    for i, start in enumerate(starts):
        lo, hi, index = next(s for s in section_of if s[0] <= start < s[1])
        end = min(starts[i + 1] if i + 1 < len(starts) else hi, hi)
        name = names.get(start, f"func_{start:08x}")
        symtab += struct.pack("<IIIBBH", len(strtab), start, end - start,
                              (STB_GLOBAL << 4) | STT_FUNC, 0, index)
        strtab += name.encode() + b"\0"

    # New .shstrtab with the two names added, then .strtab, .symtab and a
    # section header table, all appended after the original contents.
    shnum, shstrndx = struct.unpack_from("<HH", data, 0x30)
    old_shstr = headers[shstrndx]
    shstr = bytearray(data[old_shstr[4]:old_shstr[4] + old_shstr[5]])
    symtab_name = len(shstr)
    shstr += b".symtab\0"
    strtab_name = len(shstr)
    shstr += b".strtab\0"

    out = bytearray(data)
    align(out, 4)
    shstr_off = len(out)
    out += shstr
    align(out, 4)
    strtab_off = len(out)
    out += strtab
    align(out, 4)
    symtab_off = len(out)
    out += symtab
    align(out, 4)
    new_shoff = len(out)

    for index, h in enumerate(headers):
        h = list(h)
        if index == shstrndx:
            h[4], h[5] = shstr_off, len(shstr)
        out += struct.pack("<IIIIIIIIII", *h)
    strtab_index = shnum + 1
    out += struct.pack("<IIIIIIIIII", symtab_name, SHT_SYMTAB, 0, 0, symtab_off,
                       len(symtab), strtab_index, 1, 4, 16)
    out += struct.pack("<IIIIIIIIII", strtab_name, SHT_STRTAB, 0, 0, strtab_off,
                       len(strtab), 0, 0, 1, 0)

    struct.pack_into("<I", out, 0x20, new_shoff)
    struct.pack_into("<H", out, 0x30, shnum + 2)
    named = sum(1 for s in starts if s in names)
    return bytes(out), named, len(starts)


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    elf = Path(sys.argv[1]).read_bytes()
    out, named, total = symbolize(elf, read_symbols(sys.argv[2]))
    Path(sys.argv[3]).write_bytes(out)
    print(f"{total} functions, {named} named, {total - named} func_XXXXXXXX")


if __name__ == "__main__":
    main()
