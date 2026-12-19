# Source map and call paths

[한국어](CODE.md) · **English** · [Home](../README.en.md)

[Architecture](ARCHITECTURE.en.md) · [Resource budgets](RESOURCES.en.md) · [Part choices](PARTS.en.md) · [History](HISTORY.en.md)

Paths start at the repository root. Arrows indicate calls or processing order. Bus callbacks and generated files are identified separately.

## Board and gameplay
| Source | Responsibility and connection |
|---|---|
| [startup.S](../src/startup.S) · [runtime.c](../src/runtime.c) | Reset vectors, IRQ entry points and freestanding memory helpers. Check the vector position when adding an interrupt. |
| [main.c](../src/main.c) · [board.h](../include/board.h) | Owns buffer filling, foreground deadlines, state snapshots and save timing. Start here for priority changes. |
| [board_f401.c](../src/board_f401.c) · [board_config.h](../include/board_config.h) | Configures clocks, GPIO, SPI, I²C, I²S, TIM3 and DMA. Compare pin declarations with register setup before rewiring. |
| [buttons.c](../src/buttons.c) · [buttons.h](../include/buttons.h) | Debounces individual keys. START duration is interpreted by the game layer. |
| [game_app.c](../src/game_app.c) · [game_app.h](../include/game_app.h) | Owns scenes, retries, lessons, demos, options, calibration and results. Change both input and presentation state for a new menu. |
| [rhythm.c](../src/rhythm.c) · [rhythm.h](../include/rhythm.h) | RgGame advances the notes and chart in RgSong. Judgment, holds, misses, voice allocation and synthesis meet here. |
| [audio_hpf.h](../include/audio_hpf.h) · [soft_limiter.h](../include/soft_limiter.h) | Integer filter and limiter used by audio_fill. Review boundary tests with threshold changes. |
| [ui_audio.c](../src/ui_audio.c) · [ui_audio.h](../include/ui_audio.h) | ui_audio_enter initializes scene audio and ui_audio_trigger schedules effects. Distinguish menu cues from song notes. |
| [song_catalog.c](../src/song_catalog.c) | Includes generated catalog.inc and binds difficulty symbols to game_tracks. |
| [display.c](../src/display.c) · [display.h](../include/display.h) · [duo_ui.inc](../src/duo_ui.inc) · [oled_large.inc](../src/oled_large.inc) | game_frame prepares presentation data and display_frame draws dirty regions. The includes provide scene layouts and large OLED lettering. |
| [tft_ili9341.c](../src/tft_ili9341.c) · [tft_ili9341.h](../include/tft_ili9341.h) | tft_ili9341_blit uses TftBus callbacks wired to board_tft_queue and board_tft_finish. Wait for completion before buffer reuse. |
| [oled_ssd1306.c](../src/oled_ssd1306.c) · [oled_ssd1306.h](../include/oled_ssd1306.h) · [spectrum.inc](../src/spectrum.inc) | oled_page and spectrum_send use board_oled_write through OledBus for pages and lower bars. |
| [rgb_led.c](../src/rgb_led.c) · [rgb_led.h](../include/rgb_led.h) | rgb_led_render → rgb_led_loading → board_rgb_led_submit. rgb_led_encode converts colors to PWM widths. |
| [save_store.c](../src/save_store.c) · [save_store.h](../include/save_store.h) · [save_flash_f401.c](../src/save_flash_f401.c) | save_open selects a valid record and save_apply restores it. save_append uses SaveFlash callbacks for device access. |
| [game_screen.c](../src/game_screen.c) · [game_screen.h](../include/game_screen.h) | rg_draw_game is a separate portrait renderer. Start in display.c for the active landscape UI. |

## Editor and build tools
| File | Processing path |
|---|---|
| [Start.bat](../Start.bat) · [Start.command](../Start.command) · [chart_editor.py](../chart_editor.py) | Environment setup → argument parsing → Project → Studio.run. Accepts difficulty and regeneration options. |
| [studio.py](../editor/studio.py) · [grid.py](../editor/grid.py) | Studio.event and do route menus and keys. Editor.click and place map screen coordinates to chart positions. |
| [project.py](../editor/project.py) | Chart owns undo, chord splits, accents and holds. Project.stage checks all three files before save backs up and replaces them. |
| [preview.py](../editor/preview.py) · [host.c](../editor/host.c) | prepare → temporary shared library → boot → audio and screen → record_save. TFT commands become in-memory pixels. |
| [template.py](../tools/template.py) · [midi.py](../tools/midi.py) | compose rebuilds the sample. read_midi extracts timing, channels, pitches and parts. Regeneration overwrites the sample. |
| [catalog.py](../tools/catalog.py) · [pack.py](../tools/pack.py) | sync writes catalog headers and tables. The packer iterates songs and modes. Edit the inputs rather than generated outputs. |
| [arrange.py](../tools/arrange.py) · [chart.py](../tools/chart.py) · [convert.py](../tools/convert.py) | arrange places inputs, build_chart checks references and convert emits C arrays. Start with arrange for placement rules. |
| [spectrum.py](../tools/spectrum.py) · [spectrum_pcm.c](../tools/spectrum_pcm.c) · [pcm.c](../tools/pcm.c) | spectrum_pcm renders autoplay audio for spectrum.py to compress into bars. pcm.c supplies all difficulties for filter tests. |
| [build.py](../build.py) · [host.py](../tools/host.py) · [link_macos.py](../tools/link_macos.py) · [stm32f401re.ld](../stm32f401re.ld) | Separates host flags, ARM compilation and linking. Both systems use the Python linker. Changing the ld script alone leaves the default BIN unchanged. |

## Regression checks
| Change | Run and observe |
|---|---|
| [check_game.c](../tests/check_game.c) | Check first and last notes, manual and automatic input, holds and results. |
| [check_hpf.c](../tests/check_hpf.c) · [check_limiter.c](../tests/check_limiter.c) · [check_poly.c](../tests/check_poly.c) | Inspect frequency response, limiter symmetry and bounds, then continuity across voice-count changes and replacement. |
| [editor_test.py](../tests/editor_test.py) | Uses a temporary folder for save and reload, invalid holds, a second song, stale writes and autoplay results. |

Run `python -B tests/editor_test.py` and `python -B build.py` in the virtual environment. The first exercises the desktop workflow. The second includes C tests and ARM linking. See [troubleshooting](DEBUG.en.md) for device checks.
