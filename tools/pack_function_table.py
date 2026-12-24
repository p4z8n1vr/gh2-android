"""Pack PS2Recomp's Android dispatch table without changing runtime lookups."""

import re
import sys
from pathlib import Path


def pack(source):
    # Keep the generator's includes, writable table, and initialization order.
    # A single function containing 229k stores takes Clang minutes to compile.
    begin = "    GeneratedFunctionTableInitializer() {\n"
    end = "    }\n};\n"
    before, found_begin, body = source.partition(begin)
    body, found_end, after = body.partition(end)
    size = re.search(r"g_ps2RecompiledFunctionTableSlotCount = (\d+)u;", before)
    if not found_begin or not found_end or not size or not body:
        raise ValueError("Unrecognized PS2Recomp function table initializer")
    slots = int(size[1])
    assignment = re.compile(r"\s*g_ps2RecompiledFunctionTable\[(\d+)\] = (\w+); // 0x[0-9a-f]+")
    functions = {}
    entries = []
    previous = 0
    for line in body.splitlines():
        match = assignment.fullmatch(line)
        if not match:
            raise ValueError(f"Unexpected statement in dispatch table: {line}")
        slot = int(match[1])
        delta = slot - previous
        index = functions.setdefault(match[2], len(functions))
        if not (0 <= delta <= 0xffff and index <= 0xffff and slot < slots):
            raise ValueError(f"Cannot encode dispatch table slot {slot} and function {index}")
        entries.append((delta << 16) | index)
        previous = slot

    names = ",\n".join(functions)
    packed = "\n".join("".join(f"0x{word:08x}u," for word in entries[i:i + 8])
                       for i in range(0, len(entries), 8))
    return before + begin + f"""
        static constexpr PS2Runtime::RecompiledFunction targets[] = {{
{names}
        }};
        static constexpr uint32_t entries[] = {{
{packed}
        }};
        uint32_t slot = 0;
        for (uint32_t entry : entries) {{
            slot += entry >> 16;
            g_ps2RecompiledFunctionTable[slot] = targets[entry & 0xffffu];
        }}
""" + end + after


if __name__ == "__main__":
    src, dst = map(Path, sys.argv[1:])
    dst.write_text(pack(src.read_text()))
