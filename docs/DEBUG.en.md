# Troubleshooting and development notes

[한국어](DEBUG.md) · **English** · [Home](../README.en.md) · [Firmware design](ENGINE.en.md) · [Change songs](MUSIC.en.md)

## Find a symptom

- [1. A full frame would exceed SRAM](#case-1)
- [2. Drawing time could shift input timing](#case-2)
- [3. Crackle and buffer starvation can sound alike](#case-3)
- [4. OLED transfers and lighting competed for resources](#case-4)
- [5. Reordering songs could mix up scores](#case-5)
- [6. Duplicate presses and missed taps](#case-6)
- [7. Separating a timing offset from inconsistent taps](#case-7)
- [8. Turning musical notes into playable inputs](#case-8)
- [9. Song count alone cannot predict capacity](#case-9)
- [10. Manual charts stopped matching after a MIDI edit](#case-10)
- [11. A saved project is missing on another computer](#case-11)
- [On-board checks](#case-12)

<a id="case-1"></a>

## 1. A full frame would exceed SRAM

A single full-color frame would exceed available SRAM by 54 KiB. [display.c](../src/display.c) draws small patches into alternating buffers. Lanes, the judgment line and buttons take priority during fast passages. The score renderer compares old and new digits and redraws only the changed area.

When many notes appear on screen at once, the larger redraw area can cause brief stutters in note movement. Judgment timing follows the audio sample clock.

**Check** the top of each lane and the judgment line during chords and holds. For stale pixels, verify that DMA has finished before a buffer is reused and that a failed transfer invalidates the cached state. Rapidly change selections and compare the highlighted entry with the song that starts. The current firmware simplifies scene transitions to fades.

### When a note stays at the top of a lane

A note appeared stuck near the top of lane three. Check whether scoring and audio keep advancing. If only the pixels stay put, inspect the display path first. A dirty-row renderer may skip a region indefinitely if its cache records a failed transfer as successful.

The renderer invalidates the cache after a failed patch. During spare time, `display_repair` rotates through the four lanes in 14-row strips. This repairs stale pixels. The original report did not establish a unique cause. If the same note repeatedly fails to register, also check its [chart time and lane](MUSIC.en.md).

### Song selection and transitions

A full fade on every move made rapid browsing hard to follow. Within song selection, updates focus on the song number, title, artist and BPM. Fades remain between scenes. Cached digits, key images and beam intensities reduce repeated work at the cost of RAM. Move through three tracks quickly and check that the title and audio preview settle on the same song.

<a id="case-2"></a>

## 2. Drawing time could shift input timing

If elapsed time came from display frames, a slow display transfer would delay judgment. [audio_fill](../src/main.c) processes input and synthesis together. The renderer derives note position from the difference between target and current samples. A four-beat count-in aligns with the first playable note.

**Check** both immediate starts and songs with a rest before the first note. [check_game.c](../tests/check_game.c) simulates a press 800 samples (50 ms) early for a first note at two seconds. It holds long notes through their tails and checks the result and best score. If the display feels late, inspect the counters below before changing calibration.

### The first note and the opening animation

When only the opening feels late, isolate the transition before changing the global offset. The game waits on `waiting_reveal` until the renderer calls `game_app_reveal_complete`. Compare a song with an immediate onset against one with a long intro. Four beats take two seconds at 120 BPM. A fixed two-second countdown would drift at other tempos.

An audio interrupt can change the score or note position while the display is copying state. The [main loop](../src/main.c) compares `audio_epoch` before and after the copy. If the retry also fails, it skips that update instead of queuing stale frames.

<a id="case-3"></a>

## 3. Crackle and buffer starvation can sound alike

During prototype tests the game sometimes kept running while sound broke up or disappeared. Swapping amplifiers alone did not eliminate the symptom. Trials included disabling OLED updates, removing the spectrum, limiting LED brightness and changing gain and filters. Those tests did not isolate a single failed component.

- **Missed buffer deadlines.** When HT and TC are both pending, the handler fills the half that DMA is not reading. The [board driver](../src/board_f401.c) monitors stalled streams and errors. The main loop defers OLED transfers when time is tight.
- **Distortion under heavy polyphony.** The mixer adjusts gain with active voice count, filters low frequencies and limits peaks. During play on the board, some speaker noise remained, but it was quiet enough that it no longer interfered with gameplay.
- **Isolate the condition.** Compare the same passage at 0%, 20% and 30% volume. Stop increasing volume if distortion appears. Hold volume constant and change one variable at a time, such as the limiter, LED load or OLED updates. Check supply branches, common ground, voltage at the amplifier and LRCLK, BCLK and DIN connections. Log a single click after saving separately from repeating playback noise.

[check_hpf.c](../tests/check_hpf.c) measures filter response at 50, 100, 150, 300, 500, 1,000 and 3,000 Hz and processes synthesized audio. [check_limiter.c](../tests/check_limiter.c) sweeps all signed 16-bit inputs across 129 blend levels and checks monotonicity, symmetry and limits. [check_poly.c](../tests/check_poly.c) exercises 1–16 voices and voice replacement. Physical amplifier noise requires a board and speaker test.

### Distorted kicks on a small speaker

A rough kick, a click when many notes begin together and complete loss of sound were tracked separately. Bass can strain a small speaker. Mix peaks, power delivery and data starvation can produce similar symptoms, so the investigation separated tone, amplitude and data delivery.

![Attenuation by frequency and mixer gain by active voice count](audio.png)

1. **Choosing a cutoff.** An initial 120 Hz integer filter raised some instantaneous peaks without a clear audible improvement. The [300 Hz high-pass filter](../include/audio_hpf.h) follows mono summing and three-sample smoothing. It cuts about 10 dB at 100 Hz and 0.37 dB at 1 kHz. The tradeoff is less bass weight. The team did not apply a blanket cut to both bass and kick tracks.

2. **Handling dense chords.** The [mixer](../src/rhythm.c) supports eight melody, three bass and five drum voices. Gain stays at unity through three voices and targets 72% from nine voices up. Full attenuation takes 50 samples (3.125 ms) and recovery takes 700 (43.75 ms). When replacing a bass or drum voice, the mixer blends the previous sample into the new waveform over 32 samples (2 ms).

3. **Catching the remaining peaks.** The limiter knee and span moved from 4,608/4,096 through 4,000/4,000 to [2,000/1,500](../include/soft_limiter.h). After volume adjustment, magnitudes up to 2,000 pass unchanged. With limiting fully active, 3,500 becomes 2,750. The bypass crossfade lasts 8 ms to soften the transition.

The left chart measures a digital test signal through the filter alone. The right chart gives mixer targets. Neither measures acoustic noise or sound pressure. If the bass improves but dropouts remain, inspect DMA and power separately.

### Locating a dropout

At 16 kHz the DMA consumes one 64-frame half-buffer in 4 ms. Compare counter deltas immediately around the dropout. A single incident can increment several counters.

| Counter | Trigger and response |
|---|---|
| `audio_late` | A new boundary arrived during refill. Compare the same passage with less display work. |
| `audio_dma_overruns` | Both half and full flags are pending. The handler reads the remaining transfer count and fills only the inactive half. |
| `audio_dma_errors` | A DMA fault stops transfer requests. The main loop restarts the stream. |
| `audio_dma_stalls` | Progress stopped without a fault flag. The service routine rechecks with interrupts masked before restarting. |

If the counters stay flat while the amplifier goes silent, check volume, amplifier supply voltage, common ground and I²S signals in order. The [prototype power diagram](setup.png) shows separate branches for the board, amplifier and LEDs. Disabling a display or lighting changes both current draw and processing load, so an improvement alone cannot identify a faulty module.

<a id="case-4"></a>

## 4. OLED transfers and lighting competed for resources

During play, only the lower bars update while the title stays in place. For a blank OLED, check addresses 0x3C and 0x3D, SDA/SCL order and the SSD1306 controller. The vertical strips do not line up with four horizontal keys. Both sides pulse white on the beat while the center indicates judgment color. A brightness cap limits load and DMA feeds PWM pulse widths.

### Keeping the display while reducing traffic

Turning off the OLED entirely helped isolate load but removed song information. The final design [precomputes eight bands](../tools/spectrum.py) every 2,000 samples and [looks up the current frame](../src/spectrum.inc) during play. A full 128×64 frame costs 1,024 bytes. The lower 64×16 region costs 128 bytes, cutting pixel traffic per update by 87.5%. Unchanged bars skip the transfer. I²C still uses polling.

For a white TFT, compare RESET, CS, DC, SPI clock and data with the [wiring diagram](wiring.png). A lit backlight alone does not establish that the controller received initialization commands. If the OLED title appears but the bars stop, check playback position, duplicate frames and whether audio pressure deferred updates.

### Reading vertical light strips

Mapping four horizontal buttons to two vertical strips made individual key flashes ambiguous. A three-step brightness menu was also retired to control load. [Eight LEDs per side](../src/rgb_led.c) pulse white on the beat, with judgment color spreading from the center. The [18/255 cap](../include/rgb_led.h) limits channel values. It does not specify total device current.

<a id="case-5"></a>

## 5. Reordering songs could mix up scores

Display order and save slots are independent. Keep slot and revision fixed when reordering. Increment the affected song’s revision when chart changes make scores incomparable. If records disappear after a reboot, inspect the programming method, sector erase settings and slot changes. The programmer may erase save sectors even if the corresponding bytes in the BIN are all FF.

### A single interruption after saving

Writing internal flash can stall instruction fetches. The [save loop](../src/main.c) avoids gameplay, intros, calibration and celebrations. It waits 300 ms after the last settings change but attempts a result save immediately. It suspends and resumes audio DMA around writes and retries after one second on failure. This explains why a pause after saving warrants a different investigation from periodic silence during a song.

<a id="case-6"></a>

## 6. Duplicate presses and missed taps

Mechanical contacts can bounce, while an overly long debounce interval can hide a short tap. [buttons.c](../src/buttons.c) tracks a candidate state and change time for each key. It requires 20 ms of stability in menus and 8 ms during play or calibration. START uses 4 ms on press and 8 ms on release. A bitmask passes all keys confirmed in the same update together.

Pausing immediately on START would interfere with long presses. The [input filter](../src/game_app.c) handles a short press on release, restarts at two seconds and returns to the title at ten. Test a short pause, resume play, then hold for two seconds and release. The release should not pause the restarted song.

<a id="case-7"></a>

## 7. Separating a timing offset from inconsistent taps

An offset helps when taps consistently arrive late. It cannot correct widely scattered taps. Listen to four beats in calibration, then tap A or B 16 times. The game accepts one tap per beat within ±150 ms. It sorts raw offsets independently of the previous correction and averages the middle two values.

Fewer than ten taps within ±40 ms of the median flag an unstable run. The suggested correction is limited to ±50 ms, so a +65 ms median yields +50 ms. If only one song feels off, inspect MIDI onsets and chart placement before changing the global setting.

<a id="case-8"></a>

## 8. Turning musical notes into playable inputs

Assigning each chord tone and ornament a separate key can overload one hand. The [generator](../tools/arrange.py) groups simultaneous melody notes and reserves a tapped lane for 150 ms. Expert folds onsets less than 100 ms from the previous retained input into that input, retaining their relative playback timing. Three onsets at 0, 60 and 120 ms therefore take two presses at 0 and 120 ms.

A hold needs release time before the next tap. The [converter](../tools/convert.py) rejects holds longer than their sustained source note and same-lane inputs less than 100 ms after the tail. In play, a 500 ms hold needs 400 ms of coverage to retain its initial grade. A GOOD head stays GOOD even if held to the end.

Autoplay checks timing and result flow. Use F5 in the [editor](EDITOR.en.md) to check reach by hand. Move a note if a chord overloads one hand or a hold forces rapid taps on that hand. Remove an added drum accent if it obscures the melody. Changing the displayed level leaves the pattern intact.

<a id="case-9"></a>

## 9. Song count alone cannot predict capacity

All three charts share source notes. Each chart stores timing, lanes and references to those notes. Precomputed spectra also consume flash. A four-song prototype used 384,152 bytes, leaving 140,136 bytes out of 512 KiB. In a separate build, the team tested six songs on the NUCLEO-F401RE with 18 charts across three difficulties. Nine score slots do not guarantee room for nine songs.

Compare flash and static RAM separately at the end of the [build](../build.py). Trim unnecessary passages or duplicate tracks if flash overflows. Inspect buffers and caches if RAM overflows. An earlier prototype required 24 KiB free. The [public linker](../tools/link_macos.py) reserves at least 4 KiB for the stack. Static RAM figures exclude runtime stack use.

<a id="case-10"></a>

## 10. Manual charts stopped matching after a MIDI edit

A chart stores the onset and pitch of each melody note. Inserting a note shifts later indices. The [loader](../tools/chart.py) stops on a signature mismatch. Accents also reference the full note list and must match time, part and pitch. Editing only the backing can therefore invalidate an accent.

Copy the MIDI and all three charts together first. Restore the corresponding MIDI to retain the arrangement, or follow the [recovery procedure](EDITOR.en.md) with `--regenerate` to rebuild from the new MIDI. Generate in the UI affects one difficulty. The launch option recreates all three. Compare before saving.

<a id="case-11"></a>

## 11. A saved project is missing on another computer

The editor uses a separate catalog to keep private music and charts out of public commits. The [catalog selector](../tools/catalog.py) prefers `.tune/catalog.json` over the root `catalog.json`. A fresh public checkout therefore shows only the sample. Editing the root list alone can also appear to have no effect.

Transfer `midi/`, `charts/` and the hidden `.tune/` folder as a set. The [save routine](../editor/project.py) checks all three charts and backs up changed files. If another program changed files on disk, saving stops. Preserve both versions before reopening and comparing. Desktop scores and board flash records are independent.

<a id="case-12"></a>

## On-board checks

| What to check | Procedure |
|---|---|
| Audio timing | Record changes in audio_late, audio_dma_overruns, audio_dma_errors and audio_dma_stalls across the same 30-second passage. |
| Display cadence | Divide the increase in tune_note_frames by measured gameplay seconds. Record tune_frame_overruns and tune_max_frame_ms as well. |
| Judgment | Test singles, two-hand chords, early and complete holds, the first note and the final note. |
| Persistence | Set a manual best, reset, run autoplay and confirm that the manual best survives. |
| Endurance | Repeat demos, retries and returns from results while checking sound and display behavior. |

Halting the CPU in a debugger can affect timing. Compare equal intervals under matching conditions.
