# Third-party notices

This repository holds the port's own code, code derived from two MIT projects (first table) and patches. Everything else is
downloaded by whoever builds it and keeps its own terms.

## In this repository

| What | From | Licence |
|---|---|---|
| `src/gxm_dk.cpp` | [gerisson1996/gow-collection-nx](https://github.com/gerisson1996/gow-collection-nx), by Guto Recomp, reworked | MIT |
| `shaders/gxp_vt.c`, the added lines of `patches/vitarecomp.patch` | [soyjxck/vitarecomp](https://github.com/soyjxck/vitarecomp), by sp00nznet, reworked | MIT |
| `src/third_party/stb_truetype.h` | [nothings/stb](https://github.com/nothings/stb), by Sean Barrett | public domain / MIT |
| `src/ui/fonts/Cinzel-*.ttf` | Cinzel, by Natanael Gama | SIL OFL 1.1 (`Cinzel-OFL.txt`) |
| `src/ui/fonts/AlegreyaSans-*.ttf` | Alegreya Sans, by Juan Pablo del Peral | SIL OFL 1.1 (`AlegreyaSans-OFL.txt`) |

The pictures in `src/ui/art` are original: `scene.c` draws them from formulas.

## Downloaded by the build

| What | Revision | Licence |
|---|---|---|
| [luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT): the vitaRT runtime | `301e251` | **none stated** (see below) |
| [luisxl15/GOD-OF-WAR-HD-COLLECTION](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION): the Options menu tools | `75e7d94` | **none stated** (see below) |
| [soyjxck/vitarecomp](https://github.com/soyjxck/vitarecomp) | `5a095d7` | MIT |
| [vitasdk/vita-headers](https://github.com/vitasdk/vita-headers): the names of the system's calls | `c00157c` | MIT |
| [Thealexbarney/LibAtrac9](https://github.com/Thealexbarney/LibAtrac9), stb_image, font8x8 (inside vitaRT) | | MIT, public domain |
| [brendongl/blur-nx](https://github.com/brendongl/blur-nx): the safety checks, only run during the build | `b0edbfa` | GPL-3.0 |
| [devkitPro](https://devkitpro.org), [ouncebrew](https://github.com/ouncebrew): devkitA64, libounce, drako3d (from deko3d, by fincs), uam2 | see `docker/Dockerfile` | their own; libounce and drako3d (ISC, zlib) are linked into the programs |

**About the vitaRT runtime.** Its repositories are public but state no licence, so its author keeps all rights. This repository
does not copy it: `patches/vitart.patch` and `patches/menu.patch` hold only this port's changes and the lines around them that a patch needs, as
gow-collection-nx does. `GodOfWar1.nro` and `GodOfWar2.nro` do contain it, compiled, so sharing them takes luisxl15's permission.

## The game

*God of War*, *God of War II* and everything in them belong to Sony Interactive Entertainment. Nothing of them is here, and what
the build makes from your copy (`game.bin`, `shaders.pak`) must not be distributed.
