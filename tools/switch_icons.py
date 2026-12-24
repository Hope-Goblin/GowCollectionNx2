#!/usr/bin/env python3
"""switch_icons.py <menu tools folder> <gow1|gow2> <game .psarc> <output folder>

The Switch's buttons in the game's font. The font's picture is read from your own copy of the game, enlarged eight times,
and the cells of the PlayStation buttons are drawn again. Nothing of it is in this repository."""
import os
import sys

import cairocffi as cairo
import numpy as np
from PIL import Image

sys.path.insert(0, sys.argv[1])
import kbm_atlas as K  # noqa: E402  (where each button sits in the font)
import psarc_gxp as P  # noqa: E402

SCALE = 8
AT = {'gow1': 0x29522E, 'gow2': 0x24E54E}  # the font in wad/r_perma.wad_psp2: 256 x 256, BC3, in the Vita's Z order
BUTTON = {'CROSS': 'B', 'CIRCLE': 'A', 'SQUARE': 'Y', 'TRIANGLE': 'X', 'L1': 'L', 'R1': 'R', 'L2': 'ZL', 'R2': 'ZR', 'START': '+', 'SELECT': '-'}


def font(psarc, game):
    with open(psarc, 'rb') as f:
        ents, zs, block = P.entries(f)
        names = P.read_file(f, ents[0], zs, block).split(b'\n')
        d = P.read_file(f, ents[names.index(b'wad/r_perma.wad_psp2') + 1], zs, block)[AT[game]:][:65536]
    if '%016x' % P.fnv1a64(b'\0\1\0\0\0\1\0\0' + d[:4096]) != K.FONT_KEY.lower():
        sys.exit('switch_icons: the font is not where it should be (another version of the game?)')
    b = np.frombuffer(d, np.uint8).reshape(-1, 16)
    # colours of each 4 x 4 block
    c = b[:, 8:12].copy().view('<u2').astype(np.int32)
    rgb = np.stack([(c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31], -1)
    pal = np.stack([rgb[:, 0], rgb[:, 1], (2 * rgb[:, 0] + rgb[:, 1]) // 3, (rgb[:, 0] + 2 * rgb[:, 1]) // 3], 1)
    sel = b[:, 12:16].copy().view('<u4')[:, 0]
    px = pal[np.arange(4096)[:, None], np.stack([sel >> 2 * i & 3 for i in range(16)], 1)]
    # their transparency
    a0, a1 = b[:, 0].astype(np.int32), b[:, 1].astype(np.int32)
    more = np.stack([a0, a1] + [((7 - i) * a0 + i * a1) // 7 for i in range(1, 7)], 1)
    less = np.stack([a0, a1] + [((5 - i) * a0 + i * a1) // 5 for i in range(1, 5)] + [0 * a0, 0 * a0 + 255], 1)
    ap = np.where((a0 > a1)[:, None], more, less)
    bits = sum(b[:, 2 + i].astype(np.uint64) << np.uint64(8 * i) for i in range(6))
    al = np.stack([ap[np.arange(4096), (bits >> np.uint64(3 * i) & np.uint64(7)).astype(int)] for i in range(16)], 1)
    out = np.zeros((256, 256, 4), np.uint8)
    for y in range(64):
        for x in range(64):
            z = sum((y >> i & 1) << 2 * i | (x >> i & 1) << 2 * i + 1 for i in range(6))
            out[4 * y:4 * y + 4, 4 * x:4 * x + 4] = np.concatenate([px[z], al[z][:, None]], 1).reshape(4, 4, 4)
    return out


def icon(name, w, h):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h)
    c = cairo.Context(s)
    d, cx, cy = min(w, h), w / 2, h / 2
    lw = d * .055
    face = name in 'ABXY+-'
    if face:
        c.arc(cx, cy, d / 2 - lw * .6, 0, 6.2832)
    else:  # a shoulder button: its outer top corner is rounder, as on the controller
        bw, bh = w - lw * 1.4, h * .74
        x, y = lw * .7, (h - bh) / 2
        big, small = bh * .42, bh * .18
        a, b = (big, small) if 'L' in name else (small, big)
        c.new_path()
        c.arc(x + bw - b, y + b, b, -1.5708, 0)
        c.arc(x + bw - small, y + bh - small, small, 0, 1.5708)
        c.arc(x + small, y + bh - small, small, 1.5708, 3.1416)
        c.arc(x + a, y + a, a, 3.1416, 4.7124)
        c.close_path()
    g = cairo.LinearGradient(0, 0, 0, h)
    g.add_color_stop_rgb(0, .23, .23, .25)
    g.add_color_stop_rgb(1, .09, .09, .10)
    c.set_source(g)
    c.fill_preserve()
    c.set_source_rgb(.93, .93, .93)
    c.set_line_width(lw)
    c.stroke()
    if name in '+-':
        t, l = d * .13, d * .27
        c.rectangle(cx - l, cy - t / 2, 2 * l, t)
        if name == '+':
            c.rectangle(cx - t / 2, cy - l, t, 2 * l)
        c.fill()
    else:
        c.select_font_face('DejaVu Sans', cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD)
        c.set_font_size(d * (.62 if face else .60 if len(name) == 1 else .50))
        xb, yb, tw, th, _, _ = c.text_extents(name)
        c.move_to(cx - tw / 2 - xb, cy - th / 2 - yb)
        c.show_text(name)
    a = np.frombuffer(bytes(s.get_data()), np.uint8).reshape(h, s.get_stride() // 4, 4)[:, :w].astype(np.float32)
    al = a[..., 3:]
    rgb = np.where(al > 0, a[..., :3] * 255 / np.maximum(al, 1), 0)[..., ::-1]
    return Image.fromarray(np.concatenate([rgb, al], -1).clip(0, 255).astype(np.uint8), 'RGBA')


def main():
    game, psarc, out = sys.argv[2:5]
    S = SCALE
    at = np.array(Image.fromarray(font(psarc, game), 'RGBA').resize((256 * S, 256 * S), Image.LANCZOS))
    at[..., :3] = 255
    at = Image.fromarray(at, 'RGBA')
    for label, g in K.ICON_GLYPH.items():
        u0, u1, v0, v1 = K.CELLS[g]
        at.paste((0, 0, 0, 0), (round((u0 - 1.4) * S), round((v0 - 1.8) * S), round((u1 + 1.4) * S), round((v1 + 1.8) * S)))
        x0, x1, y0, y1 = round(u0 * S + 2), round(u1 * S - 2), round(v0 * S + 2), round(v1 * S - 2)
        at.paste(icon(BUTTON[K.PAD[game][label]], x1 - x0, y1 - y0), (x0, y0))
    d = f'{out}/texpack_switch/{game}'
    os.makedirs(d, exist_ok=True)
    at.save(d + '/font_switch.png')
    with open(d + '/index.tsv', 'w') as f:
        f.write(K.FONT_KEY + '\tfont_switch.png\n')
    print(f'{game}: button pictures done')


main()
