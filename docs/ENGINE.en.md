# Firmware design

[한국어](ENGINE.md) · **English** · [Home](../README.en.md) · [Troubleshooting](DEBUG.en.md)

## Audio keeps time

Counting display frames would make timing depend on how long the previous frame took to draw. TUNE tracks song position in 16 kHz audio samples. The display reads the current game state.

```mermaid
flowchart TD
  A["Boot and load settings"] --> B["Initialize displays and start I²S DMA"]
  B --> C["Audio DMA interrupt every 4 ms"]
  B --> D["Main loop on a 1 ms SysTick clock"]
  C --> E["Read switches, debounce and judge"]
  E --> F["Synthesize 64 frames into the free half"]
  D --> G["Copy game state"]
  G --> H["Update lanes and score"]
  G --> I["Update OLED and LEDs"]
  G --> J["Save changed records"]
```

1. [startup.S](../src/startup.S) initializes memory. [main.c](../src/main.c) prepares the clock, peripherals, game state, saved records and displays.
2. [DMA1 Stream 4](../src/board_f401.c) sends 16-bit audio to I²S2. At half transfer (HT), the CPU refills the first half while DMA reads the second. Transfer complete (TC) reverses the roles. Each half lasts 64 ÷ 16,000 = 4 ms.
3. Each audio_fill call samples GPIO once, handles input and synthesizes the next block. Debounce requires 8 ms for lane keys during play, 20 ms in menus, and 4 ms down or 8 ms up for START. These are stability thresholds, not measured end-to-end latency.
4. If an interrupt changes audio_epoch during a foreground snapshot, the main loop rejects the inconsistent copy and retries.

## Judgment and scoring

[The engine](../src/rhythm.c) compares the corrected input sample to the target on the same lane. One millisecond equals 16 samples.

| Absolute error | Judgment | Points |
|---|---|---:|
| 0–1,120 samples, up to 70 ms | PERFECT | 100 |
| 1,121–1,599 samples, below 100 ms | GOOD | 50 |
| 1,600 samples or more | Input outside the window. An unhit note becomes MISS when the window expires. | 0 |

A hold remembers its initial judgment. Release at or after 80% of its duration, rounded up to the next sample, or hold to the end to earn that judgment. Releasing earlier gives a MISS. A 500 ms note therefore requires holding through the 400 ms point measured from the chart onset.

Accuracy is the score divided by the maximum possible score. Clearing requires at least 80% before rounding. With 113 notes the maximum is 11,300 points and the threshold is 9,040. The example of 106 PERFECT, 5 GOOD and 2 MISS yields 10,850 points or 96.0%. Timing statistics classify hits at or before −20 ms as FAST, at or after +20 ms as SLOW and the rest as ON TIME. Extra presses, peak combo and perfect count determine the completion award.

## Audio and display budgets

The synth allocates eight melody voices, three bass voices and five drum voices. Gain ramps down from four active voices. The mono mix passes through a three-sample smoothing stage, a 300 Hz high-pass filter, volume scaling and a soft limiter. The limiter leaves magnitudes up to 2,000 unchanged. At full strength it maps 3,500 to 2,750. Switching the limiter takes 128 samples (8 ms) to avoid a step. Both output channels carry the same mono signal.

| Output | Refresh interval | Strategy |
|---|---|---|
| Falling notes | About 16.7 ms target | SPI1 at 9.5 MHz with DMA2. Combine adjacent changed rows and prioritize lanes. |
| Score and combo / progress | At least 32 ms / 100 ms | Send changed digits and regions only. |
| OLED spectrum | Up to 8 Hz | Eight 4-bit bands per 2,000 samples |
| Side LEDs | About 32 ms | TIM3 CH1 PWM and DMA1 Stream 2. White beats and mirrored judgment colors. |

![OLED title and spectrum](oled.png)

[spectrum.py](../tools/spectrum.py) analyzes autoplay audio during the build. [spectrum.inc](../src/spectrum.inc) looks up bars by playback position. The bars represent the prepared music, independent of microphone input. Refreshing 128 of the 1,024 display bytes cuts pixel traffic by 87.5%.

## Memory and persistence

The Cortex-M4 runs at 76 MHz with 96 KiB of SRAM. A 320 × 240 RGB565 frame needs 153,600 bytes (150 KiB). Two 10 KiB buffers let DMA send one patch while the CPU draws the next. A 1 ms SysTick supplies the clock for scheduling foreground work.

Two 16 KiB banks at 0x08004000–0x0800BFFF hold records in the 512 KiB flash. [save_store.c](../src/save_store.c) tracks checksums and sequence numbers. Firmware briefly suspends audio DMA for writes. Best scores, scroll speed, timing correction and limiter settings persist. Autoplay cannot replace a manual best score.

The four-song demonstration image occupied 384,152 bytes, leaving 140,136 bytes. Two additional songs of comparable size would bring the estimate to six. Nine save slots do not guarantee room for nine songs. Note count, charts and spectrum length determine the final size. Check the linker report for your catalog. Static SRAM excludes the runtime stack.
