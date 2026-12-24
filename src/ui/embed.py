#!/usr/bin/env python3
"""embed.py <1|2> <ui_data.S>: the fonts and that game's pictures into the program (assembler .incbin)"""
import os, sys
g, out = sys.argv[1:3]; here = os.path.dirname(os.path.abspath(__file__))
f = [("k_font_title", "fonts/Cinzel-Bold.ttf"), ("k_font_head", "fonts/Cinzel-SemiBold.ttf"), ("k_font_body", "fonts/AlegreyaSans-Medium.ttf"),
     ("k_font_strong", "fonts/AlegreyaSans-Bold.ttf"), ("k_scene_a", f"art/scene{g}0.jpg"), ("k_scene_b", f"art/scene{g}1.jpg")]
with open(out, "w") as o:
    o.write('.section .rodata,"a"\n')
    for n, p in f:
        o.write(f'.global {n}\n.global {n}_size\n.balign 16\n{n}:\n.incbin "{here}/{p}"\n{n}_end:\n.balign 4\n{n}_size:\n.long {n}_end - {n}\n')
    o.write('.section .note.GNU-stack,"",@progbits\n')
