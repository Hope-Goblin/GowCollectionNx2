# God of War Collection for Nintendo Switch 2

A native port of God of War I and II (the PlayStation Vita HD Collection, `PCSA00126`) to the Nintendo Switch 2 as
homebrew under kaiHEN. The games' own code runs as a program of the console, not in an emulator, and is drawn by the Switch 2's GPU at up to 60 pictures a second.

*[En español](README.es.md)*

| ![God of War](docs/menu1.jpg) | ![God of War II](docs/menu2.jpg) |
|---|---|

**There is nothing of the game here.** This repository holds the port's own code and pictures, and patches for the
projects it stands on. You build it from your own copy of the game, and what comes out is for you alone: it contains the game, so it must not be shared.

## What it does

- Both games, each from its own icon and its own start screen (English, Spanish, French).
- 60 pictures a second. *Auto* resolution moves between 720 and 1440 lines by what the GPU has room for; 1080p, 1440p and 4K can be fixed.
- Every shader is compiled on the PC and loaded before the game starts: nothing is compiled while you play.
- The game's archive is read into memory while the menus are up: levels, effects and sounds do not wait for the SD card.
- The Switch's own button pictures in every on-screen hint, trophies, optional enemy health bars and automatic finishers.
- It asks for no donations. Each start suggests something better to do with the kindness, from a list of thirty.

## Building

You need Docker, some 25 GB of disk, and the files listed in [docs/BUILDING.md](docs/BUILDING.md).

```
./build.sh /path/to/your/game
```

Copy what is in `dist/` to the root of the SD card. On the console, open the Homebrew Menu **by holding R while starting
an installed game** (from the album there is not enough memory) and choose God of War I or II.

## How it works

[docs/HOW-IT-WORKS.md](docs/HOW-IT-WORKS.md) goes through it: the game's ARM code becomes C, the Vita's shaders become
Switch 2 shaders, and a runtime answers the calls the game makes to the Vita's system.

## Safety on the console

The programs use no system calls that kaiHEN does not allow, write only inside `switch/gow-nx-sw2` on the SD card, and are
checked before they are written: a build that links anything able to touch the console's internal storage stops there.

## Thanks

- **Guto Recomp**, for the first Switch port ([gow-collection-nx](https://github.com/gerisson1996/gow-collection-nx)) and the renderer this one started from.
- **luisxl15**, for the vitaRT runtime and the [PC](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION) and [Android](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT) ports.
- **sp00nznet** and **soyjxck**, for [vitarecomp](https://github.com/soyjxck/vitarecomp).
- **ouncebrew**, **fincs**, **devkitPro** and the kaiHEN developers, for everything that makes a Switch 2 program possible.

Switch 2 port by **HopeGobling**. The code here is under the [MIT licence](LICENSE); what it downloads has its own terms: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

*God of War was made by Santa Monica Studio, and the HD Collection by Bluepoint Games and Sanzaru Games. The names belong to
Sony Interactive Entertainment. This is a fan project with no ties to any of them.*
