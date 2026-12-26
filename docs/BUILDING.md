# Building

The two programs come ready made on the [Releases page](https://github.com/Hope-Goblin/GowCollectionNx2/releases/latest). For a new installation you also need the game files, made from your own copy: run `make-game-files.bat` (Windows) or `./make-game-files.sh your-game`, with the folder described below. The rest of this page is for building all of it from source.

## What you need

- Docker (on Windows: Docker Desktop with WSL 2, and run this from a WSL terminal), a connection for the first run, and some 25 GB of disk.
- **Your own copy** of God of War Collection for the PS Vita, the US version (`PCSA00126`, version 1.00), already decrypted. This
  repository has no tool or key for that step and does not explain it. The folder you give to `build.sh` looks like this:

```
your-game/
  PCSA00126/                 the installed game
    exec/gow1_psp2_SCEA.psarc
    exec/gow2_psp2_SCEA.psarc
    exec/_movies/...
    System.psarc
    sce_sys/param.sfo, trophy/...
  elf/                       its programs, as plain ELF files
    gow1.elf  gow2.elf  libc.elf  libfios2.elf
```

`tools/elf.sha256` says exactly which programs these are. Any other version stops the build at once.

## Running it

```
./build.sh your-game                  # everything
./build.sh your-game console package  # only some steps
```

| Step | What it makes | First time (2 cores) |
|---|---|---|
| `sources` | the projects below, at fixed revisions, with `patches/` applied | a minute |
| `game` | nothing: checks your copy | seconds |
| `recompile` | the game's code as C | a minute |
| `shaders` | `shaders.pak`, the game's shaders for the Switch 2 | 5 minutes |
| `gamefile` | `game1.bin`, `game2.bin`: the game's code compiled, which the port loads | 25 minutes |
| `menu` | the port's lines in the game's Options menu, the Switch's button pictures | a minute |
| `console` | `GodOfWar1.nro`, `GodOfWar2.nro`, after the safety checks | 5 minutes |
| `package` | `dist/`, ready for the SD card | a minute |

`make-game-files` runs every step but `console`, in a smaller container. `release` is not run unless you name it: it makes the
two files for the Releases page in `dist-release/`, after comparing the programs with the game.

When a change breaks the agreement between the port and the game files (`src/game_file.h`, `arc_abi.h`, `arc_host.h` or what
`recomp/` makes), raise `GF_ABI` in `src/game_file.h`: players are then told to make theirs again. `latest.txt` is what the
version check reads; change it when the release is public.

The container itself takes about an hour to make, once. Everything lands in `work/` and `dist/`, both ignored by git; running
it again only makes what changed. `NO_GAME=1` leaves the game's own files out of `dist/`.

## Working on the start screen

`src/ui/preview.sh 1 0 /tmp/out` draws every page of it on the PC in seconds (first number: the game; second: 0 English, 1
Spanish, 2 French). The pictures behind the menus come out of formulas in `src/ui/art/scene.c`; `src/ui/art/make.sh` draws them again.

To add a message to the thirty, write it in three languages in `src/ui/deeds.h` and change the number at the end of that file. Two
rules: something a person can really do, and nothing that takes a side in politics.

## Before publishing anything

`tools/clean_check.sh` fails if a game file, a key or a built program would be in the repository. The two `.nro` files hold nothing of
the game, and `release` checks it. Never publish `work/`, `dist/`, `game.bin` or `shaders.pak`: they are your copy of the game.
The `.nro` files do hold luisxl15's vitaRT; see [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md).
