# Changes

## Next
- God of War: saving no longer stops the game. A part of the game's code, the save screen, had not been translated, in every version so far. The port now runs that part from your copy of the game, so `game.bin` stays as it is.
- Both games: the same fault was in what happens after a save that fails and after a file that cannot be read.
- The quick time events show the Switch's buttons too. God of War II drew all of its own with the PlayStation symbols, and God of War the one of pressing Circle again and again.
- The button that turns over an enemy's head, the one that starts a quick time event, shows the Switch's A too, in both games.
- A new option in the start screen, Button pictures: Switch or PlayStation. Only the pictures change; every action stays on the same button. It needs new menu files, made with `make-game-files`.

## 1.6
- The games start every time. With the loading page on screen, the game could stop before its first picture; that page is gone, and the start screen closes before the game opens the GPU.
- Closing the game, from the HOME Menu or from its own menu, ends it cleanly. The drawing thread was still showing pictures while the program closed, and that ended in an error.
- If the program breaks, `crash.txt` in the game's folder says where.
- When the copy of the game is still encrypted, the start screen says so. Before, the game opened and closed by itself seconds later.

## 1.5
- The game has a folder of its own at the root of the SD card: `gow-game`. Paste your unpacked `PCSA00126` there, as it is. The old place, `switch/gow-nx-sw2/game`, still works.
- When something is missing, the start screen says whether it is the game or the files that the PC makes, and where they go.

## 1.4
- The port and the game are now separate files. The port holds nothing of the game; each player makes `game.bin` and `shaders.pak` once, from their own copy.
- `make-game-files`: drag your game folder onto it, and it makes everything the SD card needs.
- The options can look for new versions at each start. It is off until you turn it on.
- Clear messages when a game file is missing, damaged or made for another version.

## 1.3
- A start screen for each game: play, options, controls, credits, in English, Spanish and French, and a loading page that shows the shaders being prepared.
- Thirty things to consider instead of donating, a different one at each start.
- The game's archive is held in memory, read ahead while the menus are up.
- Saved games and trophies are written by a thread of their own; the game does not stop for them.
- Textures are decoded four times faster on the drawing thread, and the GPU's image memory is all reserved at the start.
- `log.txt` says what every part was doing when a picture took too long.
- New icons and trophy notice, all of them drawn for this port.

## 1.2
- The games' shaders are ten times shorter, and all are loaded before the first picture.
- A new Auto resolution, by the GPU's time for each picture.
- The queue of draws no longer copies or allocates; the log is written in the background.

## 1.1
- First version that ran on the console.
