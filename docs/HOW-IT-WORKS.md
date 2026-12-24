# How it works

```
gow1.elf  ──armrecomp──▶ C ──┐
psarc ─── GXP shaders ──▶ GLSL ──uam2──▶ shaders.pak     (loaded whole before the first picture)
runtime (vitaRT) + src/ ─────┴──devkitA64──▶ GodOfWar1.nro
```

**The game's code.** `armrecomp` turns the Vita's ARM instructions into C, one function for each of the game's. `recomp/genmod.py`
runs it and adapts the result: the processor's registers live in a structure that each thread has, calls between functions are direct, and the few instructions it leaves out are written by hand in `simd_extra.py`.

**The Vita's system.** The game asks its system for threads, files, sound and pictures. luisxl15's vitaRT answers those calls;
`patches/vitart.patch` teaches it the Switch 2 and removes what slowed it there.

**The pictures.** The game's drawing thread hands each draw to a ring (`gxm_backend.cpp`), and another thread turns them into GPU
commands (`src/gxm_dk.cpp`). *Auto* resolution reads how long the GPU took for each picture and picks a height that fits in the time there is.

**The shaders.** Each of the game's 4,900 programs per game is translated to GLSL (`shaders/gxp2glsl.c`). The Vita computes in 16
bits in many places; reproducing that step by step made programs ten times longer, so `halfpass.py` keeps those values as ordinary numbers wherever nothing can tell the difference.

**No waiting.** Whatever can take long happens before it is needed or on a thread of its own: `src/nx_ram.cpp` holds the game's
archive in memory, saves and trophies are written by a thread of theirs, all the shaders and the GPU's image memory are ready before the first picture.

**When something stops anyway,** `gowN/log.txt` says so. A line starting with `hitch` has how long the picture took, what
the game's threads were working on, and the time spent on files, textures and memory. `src/spike.h` is where that is measured.

## What the console allows

kaiHEN lets a program use a short list of system calls and ends it on any other, or on reading the virtual timer (`cntvct_el0`). There
are no crash reports, so `boot.txt` marks each step of the start, and the program always closes through the console's own way out. Memory given to a system service disappears from the program while the call lasts; that is why file reads go through buffers of their own.

## Files on the SD card

```
switch/GodOfWar1.nro, GodOfWar2.nro
switch/gow-nx-sw2/game/PCSA00126/      your game
switch/gow-nx-sw2/gow1/, gow2/         shaders.pak, log.txt, boot.txt
switch/gow-nx-sw2/gowN/data/           saved games, options, trophies
```
