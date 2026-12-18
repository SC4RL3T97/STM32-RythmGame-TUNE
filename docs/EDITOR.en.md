# TUNE Chart Studio

[한국어](EDITOR.md) · **English** · [Home](../README.en.md) · [MIDI format](MUSIC.en.md) · [Wiring and controls](PLAY.en.md)

![Expert chart and MIDI onsets](editor.png)

## First launch

Extract the [complete project](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/archive/refs/heads/main.zip) to a writable folder. Install [64-bit Python 3.12](https://www.python.org/downloads/). On first launch the scripts create a local virtual environment and download NumPy and pygame-ce. Editing, saving and listening work without a compiler.

| System | Start editor | Additional tools for Play, Auto, Game and Build |
|---|---|---|
| Windows x64 | Add Python to PATH and run Start.bat | Install [LLVM](https://releases.llvm.org/) with clang on PATH and [Visual Studio Build Tools](https://visualstudio.microsoft.com/downloads/) with Desktop development with C++ and Windows SDK |
| macOS | Run `sh Start.command` in the project folder | Install Command Line Tools with `xcode-select --install` |

Reopen the terminal and check `clang --version`. If installation fails, run the launcher from a terminal to see the error. The editor opens the Expert chart of the sample.

## Make a chart

1. **Open** a catalog song or drop a MIDI file into the window. A + marks files available to import from `midi/`. Arrow keys and Enter select a song.
2. **Info** edits title, artist, BPM, preview start and length in beats, and score revision. New tracks default to 120 BPM. Match the MIDI tempo and keep the preview within the song. Use uppercase Latin letters and digits. Changing revision resets previous best scores for that song.
3. Select **Easy, Hard or Expert**. Use − and + to set the displayed level from 1 to 10. **Generate** replaces only the active chart. Switching tabs preserves edits.
4. Toggle **Lead, Back, Drum** and use **Listen** for a simplified mix from the cursor. **Play** uses the firmware synthesizer.
5. **Save** checks all three charts, then writes the MIDI, manual charts and local catalog. An asterisk means unsaved edits. Previous files are backed up under `.tune/backups/`. If another program changed the files, reload before saving.
6. Confirm **Build** to save and compile the entire catalog to `build/TUNE.bin`. Check the terminal for errors. Follow the [flashing guide](PLAY.en.md). The prebuilt v1.0.0 binary contains the sample only.

## Shortcuts

| Action | Control |
|---|---|
| Place or move | Select a MIDI dot or note, then press A/B/C/D or click an empty lane |
| Delete | Right-click, Delete or Backspace |
| Split a chord / add a backing or drum accent | S / J |
| Toggle hold / adjust by 25 ms | H / keyboard − or = |
| Shift tap by 10 ms | [ or ] within 150 ms before the first assigned pitch |
| Page / zoom | Wheel or arrow keys / Shift + wheel |
| Seek / listen | Click the time ruler / Space |
| Switch difficulty | 1 / 2 / 3 |
| Open, save, undo, redo | Ctrl or Cmd with O, S, Z, Shift+Z |

Read each column from bottom to top, then move right. A bright MIDI dot indicates unused melody notes. Leave 100 ms between the end of a hold and the next input on that lane. Play chords by hand to check reach.

## Playtest

![Firmware simulation with OLED and lane keys](playtest.png)

**Play (F5)** launches the current chart. **Auto (F6)** plays it automatically. **Game (F7)** starts at boot and includes the tutorial, song selection, options and results. Unsaved edits are compiled in a temporary directory. Use D F J K for A B C D, Enter for START, U for USER and Esc to return to editing. Open OPTIONS for speed, volume, timing, calibration and limiter. Desktop scores and settings are saved separately on exit. Audio and input latency may differ from the board.

## Moving projects

Keep a private copy of **midi/, charts/ and the hidden .tune/ folder** together and restore them into a fresh checkout. Recreate the virtual environment locally. When present, `.tune/catalog.json` takes precedence over the public catalog for the editor and builder. Edit that file when working by hand.

If the melody changes, back up these folders first. Run `python chart_editor.py midi/Test.mid --regenerate` in the virtual environment with the corresponding MIDI path. Saving replaces all three charts. Keep personal music and backups out of public commits.
