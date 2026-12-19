# From a MIDI file to the board

[한국어](ARCHITECTURE.md) · **English** · [Home](../README.en.md)

[Source map](CODE.en.md) · [Resource budgets](RESOURCES.en.md) · [Part choices](PARTS.en.md) · [History](HISTORY.en.md)

TUNE prepares songs and charts on the computer and synthesizes audio on the board. Input judgment and synthesis share a 16 kHz sample clock. Displays and lighting read the latest state. A slow display update therefore does not add its duration to the next note’s timestamp.

![소프트웨어 구조 / Architecture](architecture.png)

## 1. How a song enters the firmware
1. The [catalog](../tools/catalog.py) checks IDs, score slots, display strings and MIDI paths. A local catalog takes precedence. List position determines selection order, while the slot identifies saved records.
2. The [MIDI reader](../tools/midi.py) accumulates delta ticks per track and integrates tempo events into seconds. The [converter](../tools/convert.py) rounds start and end times to samples at 16,000 Hz and adds 32,000 samples of lead-in. An onset at 0.5 seconds appears at sample 8,000 in the editor and 40,000 on the board. This lead-in is separate from the musical four-beat countdown.
3. The [packer](../tools/pack.py) calls `arrange` per difficulty in automatic mode or reads three JSON files in manual mode. Both paths enter `convert`, so the same hold conflicts and invalid references are rejected.
4. Each `generated/pack_<id>.c` contains one note array plus chart rows, note references and a manual-play mask per difficulty. One press can reference a chord. The mask keeps player-triggered sounds out of the automatic backing.
5. The [build script](../build.py) uses host objects to generate spectrum data and run tests, then compiles for ARM. The [linker](../tools/link_macos.py) places the vector table and save region. The board reads embedded tables directly. No MIDI or JSON sidecar is required.

## 2. From reset to the title
`Reset_Handler` sets the vector base, copies initialized data, clears BSS and calls `main`. After `board_init`, the game creates defaults and applies a valid save. The board then sets volume to 50% on every boot. This explains why the previous score can return with a different volume.
After TFT initialization the application tries OLED addresses 0x3C and 0x3D. If both fail, it disables OLED writes and proceeds to audio startup. A working title and buttons with a dark OLED help isolate a secondary-display problem.

## 3. Following a key press
| Step | Owner | State change |
|---|---|---|
| 1 | `DMA1_Stream4_IRQHandler` | Selects the inactive buffer half for `audio_fill`. |
| 2 | `board_buttons → buttons_update_play` | Produces stable levels for holds and new press bits for taps. |
| 3 | `game_app_filter_start → game_app_press` | Interprets START duration and routes input to navigation or gameplay. |
| 4 | `play_manual_keys → play_lane → rg_press` | Finds a hittable row on the lane and triggers its notes. Hold heads defer final scoring. |
| 5 | `game_app_sample → rg_audio` | Advances voices and song time sample by sample. `rg_update_holds` evaluates held keys and releases. |
| 6 | `rg_mix_mono → audio_hpf300 → soft_limit` | Sums, smooths, filters, scales and limits the signal, duplicating mono to both channels. |
| 7 | `snapshot → game_frame → display_frame` | The foreground loop draws positions, score and feedback from a consistent copy. |

## 4. State boundaries
- **Selection and play** use separate `RgGame` instances, `GameApp.preview` and `GameApp.game`. Preview position and mixer attenuation do not carry into the performance.
- **Entry** starts with `queue_play` after difficulty confirmation. Once the intro and lane reveal complete, the main loop checks the run ID before calling `game_app_reveal_complete`. A stale reveal cannot advance a restarted run.
- **Results** feed manual best scores and settings into `save_capture`. Only changes are written, outside active play. Autoplay and idle demos do not compete for best scores.
- **Desktop and board** share the C engine for Play, Auto and Game, compiled with current charts in a temporary folder. Listen uses a simplified per-part synthesizer. The desktop substitutes keyboard input, a memory display, host audio and a local score file. Physical contacts and SPI or DMA deadlines require board-side observation.

[Source map](CODE.en.md) · [Resource budgets](RESOURCES.en.md) · [Scoring](ENGINE.en.md)
