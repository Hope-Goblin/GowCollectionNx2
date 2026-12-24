#!/usr/bin/env python3
"""elf_gxp.py <module.elf> <out folder>: every shader program packed in one of the game's programs. They sit in gzip blocks
(one per effect file) and loose; each is saved under the name the runtime looks it up by, its FNV-1a 64."""
import os
import re
import struct
import sys
import zlib

data, out = open(sys.argv[1], 'rb').read(), sys.argv[2]
os.makedirs(out, exist_ok=True)


def fnv(x):
    h = 0xCBF29CE484222325
    for c in x:
        h = ((h ^ c) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


blobs = [data]
for m in re.finditer(rb'\x1f\x8b\x08[\x00-\x1f]', data):
    try:
        blobs.append(zlib.decompressobj(31).decompress(data[m.start():]))
    except zlib.error:
        pass  # not a gzip block after all
seen = set()
for d in blobs:
    p = 0
    while (p := d.find(b'GXP\0', p)) >= 0:
        size = struct.unpack_from('<I', d, p + 8)[0] if p + 12 <= len(d) else 0
        if 0x98 <= size <= 0x100000 and p + size <= len(d) and d[p:p + size] not in seen:
            seen.add(d[p:p + size])
            with open(f'{out}/{fnv(d[p:p + size]):016x}.gxp', 'wb') as f:
                f.write(d[p:p + size])
        p += 4
print(os.path.basename(sys.argv[1]), len(blobs) - 1, 'packed effects,', len(seen), 'shader programs')
