# God of War Collection for Nintendo Switch 2

Welcome! This project lets you play **God of War I and II** natively on a Nintendo Switch 2 with kaiHEN, built from your
own copy of the PlayStation Vita collection. It is not an emulator: the games' code is converted into a program for the Switch 2.

You don't need to know how to program. Get your game ready, run one command, wait, and copy the result to your SD card.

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

> **The game is not included.** You need your own copy, already decrypted. A `.pkg` file will not work as it is. This project has
> no tools or keys for decrypting it, and we can't help with that step or with finding the game.

## Tutorial

### Before you start

- [ ] A Nintendo Switch 2 that already runs **kaiHEN** and its Homebrew Menu
- [ ] At least one installed game on it (you will open the Homebrew Menu through it)
- [ ] An SD card with 4 GB free
- [ ] Your game, as described [above](#which-game-you-need)
- [ ] A PC with Windows or Linux, 25 GB free and an internet connection

The first build takes one and a half to two hours, but nearly all of that is waiting.

### Step 1: Get your game folder ready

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

### Step 2: Install Docker

Docker downloads and runs all the building tools for you, so there is nothing else to set up.

**On Windows**

1. Open PowerShell as administrator, run `wsl --install`, and restart the PC.
2. Install [Docker Desktop](https://www.docker.com/products/docker-desktop/) and open it.
3. In Docker Desktop, go to **Settings → Resources → WSL integration** and turn on **Ubuntu**.
4. Open **Ubuntu** from the Start menu. Type the commands in the next steps there.

**On Linux**, install [Docker Engine](https://docs.docker.com/engine/install/) and use your usual terminal.

### Step 3: Download this project

```
cd ~
git clone https://github.com/hopegoblin-cr/GowCollectionNx2.git
cd GowCollectionNx2
```

### Step 4: Check your game (a few seconds)

This tells you if you have the right version before you spend time building. Change the path to where your folder is. On
Windows, `C:\Users\you\my-game` is written `/mnt/c/Users/you/my-game`.

```
(cd "/mnt/c/Users/you/my-game/elf" && sha256sum -c ~/GowCollectionNx2/tools/elf.sha256)
```

You want to see four lines ending in **OK**. If any says **FAILED**, that copy is a different version and can't be used.

### Step 5: Build it

```
./build.sh "/mnt/c/Users/you/my-game"
```

Now go and do something nice. When it says `Copy what is in dist/ to the root of the SD card`, it's done. If it gets
interrupted, run the same command again: it keeps the steps it had already finished.

### Step 6: Copy it to the SD card

Open the `dist` folder. On Windows, this command opens it for you:

```
explorer.exe dist
```

Copy **everything inside it** to the root of the SD card. If Windows asks about merging or replacing, say yes. The card should look like this:

```
SD card/
└── switch/
    ├── GodOfWar1.nro
    ├── GodOfWar2.nro
    └── gow-nx-sw2/
```

### Step 7: Play

1. Put the SD card back in the console and start kaiHEN as usual.
2. **Hold R while you start an installed game**, until the Homebrew Menu opens.
3. Choose **God of War I** or **God of War II**.
4. Pick your options, press **Play**, and enjoy!

Don't open the Homebrew Menu from the album. It works for small programs, but leaves too little memory for these games.

## Something went wrong?

| What you see | What to do |
|---|---|
| `missing: ...` while building | That file isn't where the build expects it. Compare your folder with [Step 1](#step-1-get-your-game-folder-ready). |
| `another version of the game` | Your copy isn't the one in [Which game you need](#which-game-you-need). |
| `docker: command not found` | On Windows, open Docker Desktop and check the WSL integration in [Step 2](#step-2-install-docker). |
| `permission denied` from Docker on Linux | Add your user to the `docker` group, then sign out and in again. |
| `is not reachable` | One of the downloads failed. Check your connection and run the command again. |
| **Not enough memory** on the console | The Homebrew Menu was opened from the album. Hold R while starting an installed game instead. |
| **Game files missing** on the console | Copy everything inside `dist` again, to the root of the SD card. |
| The game stutters or closes | Open an issue and attach `log.txt` and `boot.txt` from `switch/gow-nx-sw2/gow1` (or `gow2`) on the SD card. |

Please never attach game files or the built `.nro` files to an issue.

## Questions

**Can I download the finished `.nro` files?**
No. They contain the games' own code, converted for the Switch 2, so they can't be shared. Please don't share yours either.

**How do I update?**
Run `git pull` in the project folder, build again, and copy `dist` to the SD card again.

**Where are my saved games?**
In `switch/gow-nx-sw2/gow1/data` and `gow2/data` on the SD card. Updating doesn't touch them, but a backup never hurts.

**Is it safe for my console?**
Every build is checked and stops if it finds anything able to touch the console's internal storage. The games write only inside
`switch/gow-nx-sw2` on the SD card. As with all homebrew, you use it at your own risk.

**Can I donate?**
Thank you, but there's no need. Each time you open a game, it suggests a kind thing to do instead. There are thirty of them.

## For the curious

- [How it works](docs/HOW-IT-WORKS.md): from the Vita's code and shaders to the Switch 2.
- [Building in detail](docs/BUILDING.md): each step on its own, and how to change the start screen.
- [What changed in each version](CHANGELOG.md)

## Thanks

- **Guto Recomp**, for the first Switch port ([gow-collection-nx](https://github.com/gerisson1996/gow-collection-nx)) and the renderer this one started from.
- **luisxl15**, for the vitaRT runtime and the [PC](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION) and [Android](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT) ports.
- **sp00nznet** and **soyjxck**, for [vitarecomp](https://github.com/soyjxck/vitarecomp).
- **ouncebrew**, **fincs**, **devkitPro** and the kaiHEN developers, for everything that makes a Switch 2 program possible.

Switch 2 port by **Hope Goblin**. The code here is under the [MIT licence](LICENSE); what it downloads has its own terms: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

*God of War was made by Santa Monica Studio, and the HD Collection by Bluepoint Games and Sanzaru Games. The names belong to
Sony Interactive Entertainment. This is a fan project with no ties to any of them.*
