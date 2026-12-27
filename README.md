# God of War Collection for Nintendo Switch 2

Play **God of War I and II** natively on a Switch 2 running kaiHEN with your own copy of the PlayStation Vita collection.

> [!TIP]
> **[Open the latest release](https://github.com/Hope-Goblin/GowCollectionNx2/releases/latest)** and download **`GowCollectionNx2-1.6-SD.zip`** under **Assets**.
> The SD ZIP includes both launchers and their files. **No compilation required.** You supply one decrypted PS Vita folder for both games.

*[En español](README.es.md)*

## Tutorial

Already playing on this card? [Back up your saves](#updating) before updating.

1. **Extract the SD ZIP to the root of your exFAT SD card** with at least **4 GB free**. Merge folders if prompted. You should see `/switch/` and `/gow-game/` side by side.
2. **Copy the entire unpacked, decrypted `PCSA00126` folder into `/gow-game/`.** Use your own US Vita copy of God of War Collection, version **1.00**. Check for `/gow-game/PCSA00126/System.psarc`.
3. **Hold R** while starting an installed game to open the Homebrew Menu. Choose **God of War I** or **God of War II**, then select **Play**.

### Which folder do I use?

| Folder on the SD card | What goes there |
| --- | --- |
| `/gow-game/` | **Your PS Vita game.** Place `PCSA00126` next to `GAME FILES GO HERE.txt` and leave it on the card. Both games read it directly. |
| `/switch/` | **The port's files.** Leave `GodOfWar1.nro`, `GodOfWar2.nro` and `gow-nx-sw2/` as extracted. |

If an older ZIP left a note inside `gow1/` or `gow2/`, you can ignore it. You only need one copy of `PCSA00126`.

| ![God of War](docs/menu1.jpg) | ![God of War II](docs/menu2.jpg) |
|---|---|

[Game requirements](#which-game-you-need) · [Game folder](#preparing-the-game-folder-yourself) · [Updating](#updating) · [Troubleshooting](#something-went-wrong) · [Questions](#questions) · [Thanks](#thanks)

## What you get

- Both games, each with its own icon and start screen, in English, Spanish and French.
- Up to 60 frames per second, with automatic resolution (720 to 1440 lines) or a fixed 1080p, 1440p or 4K.
- Shaders prepared before the game starts, so nothing has to be compiled while you play.
- Switch button prompts and trophies.
- Optional enemy health bars, automatic finishers, edge smoothing and an FPS counter.
- An optional check for new versions, off by default.

## Which game you need

You need your own unpacked, decrypted copy of the collection (about 3 GB). The same folder works for both games.

| | Supported version |
|---|---|
| Game | God of War Collection |
| Console | PlayStation Vita |
| Region | United States |
| Title ID | `PCSA00126` |
| Version | 1.00 |
| Content ID | `UP9000-PCSA00126_00-GOWCUS030100SHIP` |

Other Vita regions, the PS3 collection and the PS2 originals are incompatible. The launchers cannot open `.pkg`, `.vpk` or `.iso` files directly. This project does not provide tools or keys to decrypt games.

## Preparing the game folder yourself

Check that your copy includes these files and folders. Keep the rest of the folder intact.

```
gow-game/
  PCSA00126/
    System.psarc
    exec/gow1_psp2_SCEA.psarc
    exec/gow2_psp2_SCEA.psarc
    exec/_movies/
    sce_sys/
```

- Copy the whole folder and **leave the `.psarc` files packed**. The games open them directly.
- The folder must already be decrypted. To check on Windows, put your own path in this PowerShell command:

  ```powershell
  -join [char[]][IO.File]::ReadAllBytes("C:\path\to\PCSA00126\System.psarc")[0..3]
  ```

  It should print `PSAR`. Anything else means that the copy is still encrypted or damaged, and it will not work.
- **Do not delete `PCSA00126` from the SD card**, even after the games run. They read it every time. Once the card works, you can remove a duplicate on your PC, but keep a backup of your game somewhere.

## Updating

1. Back up both save folders on your SD card, `/switch/gow-nx-sw2/gow1/data/` and `/switch/gow-nx-sw2/gow2/data/`.
2. Extract the **`-SD.zip`** from the [latest release](https://github.com/Hope-Goblin/GowCollectionNx2/releases/latest) to the root of the card. Merge the folders and replace matching files. Keep your existing game folder and saves in place.

To move to a new card, repeat the [tutorial](#tutorial) and restore both save folders to the same paths.

Turn on **Look for new versions** in the start screen options to check GitHub on launch. It only shows a notice. You choose when to download and install updates.

## Something went wrong?

| What you see | What to do |
|---|---|
| The games are missing from the Homebrew Menu | Check that `GodOfWar1.nro` and `GodOfWar2.nro` are directly inside `/switch/`. |
| The launcher cannot find your copy | Check the [game version](#which-game-you-need) and the path `/gow-game/PCSA00126/System.psarc`. If you see two nested `PCSA00126` folders, move the inner one up a level. |
| **This copy of the game is encrypted** | Put a decrypted copy of `PCSA00126` in place of the one in `/gow-game/`. The same message appears if the game's archive is damaged. |
| **Not enough memory** | Hold **R** while starting an installed game. Opening the Homebrew Menu from the album leaves too little memory. |
| **Your game files are missing**, **The game file is damaged** or **Make your game file again** | [Back up your saves](#updating), then extract the full SD ZIP again. It includes `game.bin`, `shaders.pak`, `hlevars.txt` and `data/` for both games. You can skip the PC build mentioned in the error message. |
| **kaiHEN could not load the game** | Update kaiHEN, restart the console and try again. |
| The game stutters or closes | Open an issue with `log.txt` and `boot.txt` from `/switch/gow-nx-sw2/gow1/` or `/switch/gow-nx-sw2/gow2/`. |

Please never attach game files to an issue. That includes `game.bin`, `shaders.pak` and the contents of `PCSA00126`.

## Questions

**Do I need to compile anything or prepare separate ELF files?**

No. The SD ZIP works for first installs and updates. You only need to add your own decrypted `PCSA00126` folder.

**What can I share?**

Share the [release page](https://github.com/Hope-Goblin/GowCollectionNx2/releases/latest). Keep your game files and saves private.

**Where are my saved games?**

Each game has its own `data` folder. See [Updating](#updating) for both paths and how to back them up.

**Where do the games write data?**

The games write inside `/switch/gow-nx-sw2/` on the SD card. As with all homebrew, you use it at your own risk.

**Can I donate?**

Thank you, but there's no need. Each time you open a game, it suggests a kind thing to do instead. There are thirty of them.

## For the curious

- [How the Vita code and shaders run on Switch 2](docs/HOW-IT-WORKS.md)
- [Optional source build and start screen customization](docs/BUILDING.md)
- [What changed in each version](CHANGELOG.md)

## Thanks

- **Guto Recomp**, for the first Switch port ([gow-collection-nx](https://github.com/gerisson1996/gow-collection-nx)) and the renderer this one started from.
- **luisxl15**, for the vitaRT runtime and the [PC](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION) and [Android](https://github.com/luisxl15/GOD-OF-WAR-HD-COLLECTION-ANDROID-PORT) ports.
- **sp00nznet** and **soyjxck**, for [vitarecomp](https://github.com/soyjxck/vitarecomp).
- **ouncebrew**, **fincs**, **devkitPro** and the kaiHEN developers, for everything that makes a Switch 2 program possible.

Switch 2 port by **Hope Goblin**. The code here is under the [MIT licence](LICENSE). [Third-party software](THIRD_PARTY_NOTICES.md) has its own terms.

*God of War was made by Santa Monica Studio, and the HD Collection by Bluepoint Games and Sanzaru Games. The names belong to
Sony Interactive Entertainment. This is a fan project with no ties to any of them.*
