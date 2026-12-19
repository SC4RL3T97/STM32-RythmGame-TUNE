# TUNE · Four-key rhythm game for STM32

[한국어](README.md) · **English**

Play the melody with four buttons. Miss a note and that sound drops out while the backing track and drums keep playing. One **NUCLEO-F401RE** handles input, scoring, up to 16 simultaneous voices, two displays and lighting. Once flashed, the game runs without a computer or SD card.

![Title, song selection, difficulty, gameplay, score and timing breakdown](docs/flow.png)

**[Controls and wiring](docs/PLAY.en.md) · [Add a MIDI file](docs/MUSIC.en.md) · [Firmware design](docs/ENGINE.en.md) · [11 engineering problems and fixes](docs/DEBUG.en.md)**

**Engineering guide**　[Architecture](docs/ARCHITECTURE.en.md) · [Source map](docs/CODE.en.md) · [Resource budgets](docs/RESOURCES.en.md) · [Part choices](docs/PARTS.en.md) · [History](docs/HISTORY.en.md)

## Chart Studio · Windows / macOS

[Download the complete project](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/archive/refs/heads/main.zip) · [Installation and controls](docs/EDITOR.en.md)

Extract the ZIP and install Python 3.12. Start with **Start.bat** on Windows or **sh Start.command** on macOS. Playtesting and firmware builds also require Clang and the platform C toolchain.

![TUNE Chart Studio](docs/editor.png)

## Add your own song

Open [Test.mid](midi/Test.mid) in a MIDI editor such as FL Studio. Edit the three tracks **Main - Playable** (player melody), **Backing** (accompaniment) and **Drums** (percussion). Export a new file, add it to [catalog.json](catalog.json) and rebuild. The build generates Easy, Hard and Expert charts automatically. [Add a second song and edit individual notes](docs/MUSIC.en.md).

## Flash the prebuilt firmware

**[TUNE v1.0.0](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/releases/tag/v1.0.0)** · [NUCLEO-F401RE BIN](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/releases/download/v1.0.0/TUNE-NUCLEO-F401RE-v1.0.0.bin) · [ST UM1724, Table 29](https://www.st.com/resource/en/user_manual/DM00105823-.pdf#page=59)

![Signal wiring](docs/wiring.png)

![Power and flashing sequence](docs/setup.png)

## Build and play

The repository ships with one original song, [Pulse Lab](midi/Test.mid). It runs for about 32 seconds at 120 BPM in 4/4 time. Its 16 bars produce 60, 68 and 113 playable notes on Easy, Hard and Expert. The screenshots above come from the firmware renderer with simulated input.

**Song capacity** — During development, the NUCLEO-F401RE ran six songs with three difficulty charts each (18 charts in total). You can add songs while the firmware fits in the remaining flash and a catalog slot is available. The current catalog supports up to nine songs.

Use **Build** in [Chart Studio](docs/EDITOR.en.md) or run `python -B build.py` from the repository root in an activated virtual environment with the dependencies installed.

1. **Test without hardware.** The build converts MIDI, generates spectrum data, simulates manual and automatic play, runs audio checks, then links the ARM image. Look for `OK  build/TUNE.bin`.
2. **Flash the board.** Check [power and wiring](docs/PLAY.en.md) first. Back up flash if you need existing scores. Connect the ST-LINK USB port, choose ST-LINK/SWD in STM32CubeProgrammer and write `build/TUNE.bin` at `0x08000000`. Verify and reset.
3. **Try a song.** Press START on the title screen. Press it again to skip the tutorial. Select PULSE LAB and EASY. The blue USER button starts an Expert autoplay test of the first song.

## Where to make changes

| Task | Start here |
|---|---|
| Replace the music | [Catalog](catalog.json), [MIDI generator](tools/template.py), [chart generator](tools/arrange.py) |
| Adjust timing windows, voice counts or sound | [Constants and data](include/rhythm.h), [synth and scoring](src/rhythm.c) |
| Change controls, tutorial or results | [Game states](src/game_app.c), [button handling](src/buttons.c) |
| Customize visuals | [Renderer](src/display.c), [layouts](src/duo_ui.inc), [LED effects](src/rgb_led.c) |
| Change pins, DMA or interrupts | [Pin definitions](include/board_config.h), [board driver](src/board_f401.c), [main loop](src/main.c) |
| Work on persistence | [Record format](src/save_store.c), [flash driver](src/save_flash_f401.c) |

## Distribution

The demonstration build contained four songs and twelve charts. This edition uses the same game architecture with an original sample and a general-purpose converter. It excludes the original songs, charts, derived audio and spectrum data, old binaries and the original slide deck. The guides cover the technical content of the presentation. Enclosure CAD files and demonstration videos are outside this release.

The [MIT license](LICENSE) covers the code, documentation and original sample included here. Check distribution rights separately before publishing additional music.
