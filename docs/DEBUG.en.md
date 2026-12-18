# Troubleshooting and development notes

[한국어](DEBUG.md) · **English** · [Home](../README.en.md) · [Firmware design](ENGINE.en.md) · [Change songs](MUSIC.en.md)

## 1. A full frame would exceed SRAM

A single full-color frame would exceed available SRAM by 54 KiB. [display.c](../src/display.c) draws small patches into alternating buffers. Lanes, the judgment line and buttons take priority during fast passages. The score renderer compares old and new digits and redraws only the changed area.

**Check** the top of each lane and the judgment line during chords and holds. For stale pixels, verify that DMA has finished before a buffer is reused and that a failed transfer invalidates the cached state. Rapidly change selections and compare the highlighted entry with the song that starts. The current firmware simplifies scene transitions to fades.

## 2. Drawing time could shift input timing

If elapsed time came from display frames, a slow display transfer would delay judgment. [audio_fill](../src/main.c) processes input and synthesis together. The renderer derives note position from the difference between target and current samples. A four-beat count-in aligns with the first playable note.

**Check** both immediate starts and songs with a rest before the first note. [check_game.c](../tests/check_game.c) simulates a press 800 samples (50 ms) early for a first note at two seconds. It holds long notes through their tails and checks the result and best score. If the display feels late, inspect the counters below before changing calibration.

## 3. Crackle and buffer starvation can sound alike

During prototype tests the game sometimes kept running while sound broke up or disappeared. Swapping amplifiers alone did not eliminate the symptom. Trials included disabling OLED updates, removing the spectrum, limiting LED brightness and changing gain and filters. Those tests did not isolate a single failed component.

- **Missed buffer deadlines.** When HT and TC are both pending, the handler fills the half that DMA is not reading. The [board driver](../src/board_f401.c) monitors stalled streams and errors. The main loop defers OLED transfers when time is tight.
- **Distortion under heavy polyphony.** The mixer adjusts gain with active voice count, filters low frequencies and limits peaks. The filter reduced reported bass distortion. Residual noise in dense passages still needs hardware checks.
- **Isolate the condition.** Compare the same passage at 0%, 20% and 30% volume. Stop increasing volume if distortion appears. Hold volume constant and change one variable at a time, such as the limiter, LED load or OLED updates. Check supply branches, common ground, voltage at the amplifier and LRCLK, BCLK and DIN connections. Log a single click after saving separately from repeating playback noise.

[check_hpf.c](../tests/check_hpf.c) measures filter response at 50, 100, 150, 300, 500, 1,000 and 3,000 Hz and processes synthesized audio. [check_limiter.c](../tests/check_limiter.c) sweeps all signed 16-bit inputs across 129 blend levels and checks monotonicity, symmetry and limits. [check_poly.c](../tests/check_poly.c) exercises 1–16 voices and voice replacement. Physical amplifier noise requires a board and speaker test.

## 4. OLED transfers and lighting competed for resources

During play, only the lower bars update while the title stays in place. For a blank OLED, check addresses 0x3C and 0x3D, SDA/SCL order and the SSD1306 controller. The vertical strips do not line up with four horizontal keys. Both sides pulse white on the beat while the center indicates judgment color. A brightness cap limits load and DMA feeds PWM pulse widths.

## 5. Reordering songs could mix up scores

Display order and save slots are independent. Keep slot and revision fixed when reordering. Increment the affected song’s revision when chart changes make scores incomparable. If records disappear after a reboot, inspect the programming method, sector erase settings and slot changes. The programmer may erase save sectors even if the corresponding bytes in the BIN are all FF.

## On-board checks

| What to check | Procedure |
|---|---|
| Audio timing | Record changes in audio_late, audio_dma_overruns, audio_dma_errors and audio_dma_stalls across the same 30-second passage. |
| Display cadence | Divide the increase in tune_note_frames by measured gameplay seconds. Record tune_frame_overruns and tune_max_frame_ms as well. |
| Judgment | Test singles, two-hand chords, early and complete holds, the first note and the final note. |
| Persistence | Set a manual best, reset, run autoplay and confirm that the manual best survives. |
| Endurance | Repeat demos, retries and returns from results while checking sound and display behavior. |

Halting the CPU in a debugger can affect timing. Compare equal intervals under matching conditions.
