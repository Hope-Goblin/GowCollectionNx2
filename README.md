# God of War Collection for Nintendo Switch 2

Welcome! This project lets you play **God of War I and II** natively on a Nintendo Switch 2 with kaiHEN, using your own copy
of the PlayStation Vita collection. It is not an emulator: the games' code is converted to run directly on the Switch 2.

You don't need to know how to program. Download the port, drag your game folder onto one file, wait, and copy the result to your SD card.

*[En español](README.es.md)*

| ![God of War](docs/menu1.jpg) | ![God of War II](docs/menu2.jpg) |
|---|---|

**In this page:** [Which game you need](#which-game-you-need) · [Tutorial](#tutorial) · [Something went wrong?](#something-went-wrong) · [Questions](#questions) · [Thanks](#thanks)

## What you get

- Both games, each with its own icon and start screen, in English, Spanish and French.
- Up to 60 frames per second, with automatic resolution (720 to 1440 lines) or a fixed 1080p, 1440p or 4K.
- Shaders prepared before the game starts, so nothing has to be compiled while you play.
- Switch button pictures in the on-screen hints, and trophies.
- Optional extras: enemy health bars, automatic finishers, edge smoothing and an FPS counter.
- An optional check for new versions, off until you turn it on.

## Which game you need

One game gives you both God of War I and II:

| | The version that works |
|---|---|
| **Game** | God of War Collection |
| **Console** | PlayStation **Vita** |
| **Region** | United States |
| **Title ID** | **`PCSA00126`** |
| **Version** | **1.00** |
| **Content ID** | `UP9000-PCSA00126_00-GOWCUS030100SHIP` |

**Other versions will not work.** That includes Vita copies from other regions, the PS3 collection and the PS2 originals. The
port is made for the exact programs in this version, so the build checks yours and stops if they are different.

### In which form?

| You have | Accepted | What to do with it |
|---|---|---|
| **The decrypted game folder `PCSA00126`, and its programs as `.elf`** | **Yes** | Put both in one folder, as in [Step 2](#step-2-get-your-game-folder-ready) |
| The game folder with its programs still as `.self` and `.suprx` | Not yet | The programs have to be decrypted to `.elf` first |
| A `.pkg` or `.vpk` file, or an encrypted copy | No | It has to be unpacked and decrypted first |
| A disc image (`.iso`) | No | That is the PS2 or the PS3 version, with other programs |

On the SD card the game stays an unpacked folder: `gow-game/PCSA00126`.

> **The game is not included.** You need your own copy, already decrypted. A `.pkg` file will not work as it is. This project has
> no tools or keys for decrypting it, and we can't help with that step or with finding the game.

## How it fits together

| | What it is | Where it comes from |
|---|---|---|
| **The port** | `GodOfWar1.nro` and `GodOfWar2.nro` | Download it here. There is nothing of the game in it. |
| **Your game files** | The games' code and shaders, converted for the Switch 2 | You make them on your PC, from your own copy. |

You make your game files **once**. After that, updating the port usually means replacing two small files.

## Tutorial

### Before you start

- [ ] A Nintendo Switch 2 that already runs **kaiHEN** and its Homebrew Menu
- [ ] At least one installed game on it (you will open the Homebrew Menu through it)
- [ ] An SD card with 4 GB free
- [ ] Your game, as described [above](#which-game-you-need)
- [ ] A PC with Windows or Linux and an Intel or AMD processor, 25 GB free and an internet connection

Set aside an hour or two for the first time. Nearly all of it is waiting.

### Step 1: Download the port

Go to [**Releases**](https://github.com/Hope-Goblin/GowCollectionNx2/releases), download the `GowCollectionNx2` zip of the newest version, the one without "update" in its name, and extract it.

*No release there yet? You can build the port yourself from this source: [docs/BUILDING.md](docs/BUILDING.md).*

### Step 2: Get your game folder ready

Make a folder called `my-game`, with two folders inside:

```
my-game/
├── PCSA00126/                      the whole decrypted game folder
│   ├── exec/
│   │   ├── gow1_psp2_SCEA.psarc
│   │   ├── gow2_psp2_SCEA.psarc
│   │   └── _movies/
│   ├── sce_sys/
│   │   ├── param.sfo
│   │   └── trophy/
│   └── System.psarc
└── elf/                            the game's programs, decrypted to ELF
    ├── gow1.elf
    ├── gow2.elf
    ├── libc.elf
    └── libfios2.elf
```

The names have to match exactly, including capital letters.

### Step 3: Install Docker

Docker downloads and runs the converting tools for you, so there is nothing else to set up.

- **Windows:** install [Docker Desktop](https://www.docker.com/products/docker-desktop/), restart if it asks, and open it. Leave it open.
- **Linux:** install [Docker Engine](https://docs.docker.com/engine/install/).

### Step 4: Make your game files

- **Windows:** drag your `my-game` folder onto **`make-game-files.bat`**.
- **Linux:** run `./make-game-files.sh /path/to/my-game`

It prepares its tools first, which only happens once. Then it checks that your game is the right version and stops
straight away if it isn't. If it gets interrupted, do the same again: it keeps the steps it had finished.

### Step 5: Copy it to the SD card

Copy **everything inside the `dist` folder** to the root of the SD card. If Windows asks about merging or replacing, say yes. The card should look like this:

```
SD card/
├── gow-game/
│   └── PCSA00126/                  your game, as it is
└── switch/
    ├── GodOfWar1.nro
    ├── GodOfWar2.nro
    └── gow-nx-sw2/                 made from your game
        ├── gow1/                   game.bin, shaders.pak...
        └── gow2/
```

### Step 6: Play

1. Put the SD card back in the console and start kaiHEN as usual.
2. **Hold R while you start an installed game**, until the Homebrew Menu opens.
3. Choose **God of War I** or **God of War II**.
4. Pick your options, press **Play**, and enjoy!

Don't open the Homebrew Menu from the album. It works for small programs, but leaves too little memory for these games.

## A clean SD card later

You make your game files only once. Keep a copy of the whole `dist` folder on another drive: to install again, on this card or a
new one, copy what is inside it to the root of the card and play. No PC tools, and nothing to build.

Before you wipe a card, copy `switch/gow-nx-sw2/gow1/data` and `gow2/data`. Your saved games are there.

## Updating

1. Download `GowCollectionNx2-<version>-update.zip` from [Releases](https://github.com/Hope-Goblin/GowCollectionNx2/releases).
2. Copy what is inside to the root of the SD card and replace the old files.

That's all, unless the game says **Make your game file again**. In that case, download the full version and repeat steps 4 and 5.

To hear about new versions, turn on **Look for new versions** in the start screen's options. It asks GitHub once at each
start and only shows a notice. It never downloads or installs anything.

## Something went wrong?

| What you see | What to do |
|---|---|
| `missing: ...` | That file isn't where it's expected. Compare your folder with [Step 2](#step-2-get-your-game-folder-ready). |
| `another version of the game` | Your copy isn't the one in [Which game you need](#which-game-you-need). |
| Docker Desktop is not running | Open Docker Desktop, wait until it says it is running, and try again. |
| `permission denied` from Docker on Linux | Add your user to the `docker` group, then sign out and in again. |
| `is not reachable` | One of the downloads failed. Check your connection and try again. |
| **Not enough memory** on the console | The Homebrew Menu was opened from the album. Hold R while starting an installed game instead. |
| **Game files missing** or **The game file is damaged** | Copy everything inside `dist` again, to the root of the SD card. |
| **Make your game file again** | Your game files were made for another version. Repeat steps 4 and 5 with the new download. |
| **kaiHEN could not load the game** | Update kaiHEN, restart the console and try again. |
| The game stutters or closes | Open an issue and attach `log.txt` and `boot.txt` from `switch/gow-nx-sw2/gow1` (or `gow2`) on the SD card. |

Please never attach game files to an issue. That includes `game.bin` and `shaders.pak`.

## Questions

**What can I share?**
The port: the two `.nro` files hold nothing of the game. Never share `game.bin`, `shaders.pak` or the `PCSA00126` folder. Those are your copy of the game.

**Why can't the Switch make the game files by itself?**
Converting the games means compiling some 30 MB of code and thousands of shaders, with tools that need a PC. It only has to be done once.

**Where are my saved games?**
In `switch/gow-nx-sw2/gow1/data` and `gow2/data` on the SD card. Updating doesn't touch them, but a backup never hurts.

**Is it safe for my console?**
Every version is checked before it is released, and the check fails if it finds anything able to write to the console's internal
storage. The games write only inside `switch/gow-nx-sw2` on the SD card. As with all homebrew, you use it at your own risk.

**Can I donate?**
Thank you, but there's no need. Each time you open a game, it suggests a kind thing to do instead. There are thirty of them.

## For the curious

- [How it works](docs/HOW-IT-WORKS.md): from the Vita's code and shaders to the Switch 2.
- [Building it yourself](docs/BUILDING.md): the port from source, each step on its own, and how to change the start screen.
- [What changed in each version](CHANGELOG.md)

## Thanks

- **Guto Recomp**, for the first Switch port ([gow-collection-nx](https://github.com/gerisson1996/gow-collection-nx)) and the renderer this one started from.
- **luisxl15**, for the vitaRT runtime and the [PC](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION) and [Android](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT) ports.
- **sp00nznet** and **soyjxck**, for [vitarecomp](https://github.com/soyjxck/vitarecomp).
- **ouncebrew**, **fincs**, **devkitPro** and the kaiHEN developers, for everything that makes a Switch 2 program possible.

Switch 2 port by **Hope Goblin**. The code here is under the [MIT licence](LICENSE); what it downloads has its own terms: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

*God of War was made by Santa Monica Studio, and the HD Collection by Bluepoint Games and Sanzaru Games. The names belong to
Sony Interactive Entertainment. This is a fan project with no ties to any of them.*
