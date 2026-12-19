# The 4 ms deadline and memory layout

[한국어](RESOURCES.md) · **English** · [Home](../README.en.md)

[Architecture](ARCHITECTURE.en.md) · [Source map](CODE.en.md) · [Part choices](PARTS.en.md) · [History](HISTORY.en.md)

These memory figures come from a clean build with Test.mid and three difficulties. Time budgets below are calculated from clock rates. They describe available time, not measured execution time.

![플래시와 SRAM / Flash and SRAM](memory.png)

## CPU and transfer time
| Calculation | Interpretation |
|---|---|
| 76 MHz ÷ 16,000 = 4,750 | Average core cycles available per audio frame. Both channels share one mono sample. |
| 64 × 4,750 = 304,000 | Total shared cycles in 4 ms. Input, synthesis, interrupt overhead, graphics preparation and other work compete for this budget. |
| 320 × 240 × 16 ÷ 9.5 MHz ≈ 129.35 ms | Minimum full TFT transfer time. Even ignoring commands and stalls, the ceiling is about 7.73 full frames per second. |
| 9.5 MHz ÷ 16 ÷ 60 ≈ 9,896 | Ideal RGB565 pixels per 60 Hz interval. That is only 12.9% of the panel, motivating dirty-region transfers. |

The [main loop](../src/main.c) targets about 16.7 ms in the real-time play phase and 33.3 ms elsewhere. It carries the fractional millisecond remainder forward to avoid rounding drift. The 60 Hz target applies to note updates. When many notes appear on screen at once, the larger redraw area can cause brief stutters in note movement. The TFT_TARGET_FPS definition alone does not determine cadence.
An audio fault counter change sets a pressure counter to 30. Ordinary OLED pages require 5 ms of slack, with a 24 ms starvation override outside real-time play. Lane repair requires 5 ms and spectrum updates require 6 ms. Pressure suppresses both. These are [scheduling thresholds](../src/main.c), not measured task durations.

## Static RAM by object
| .bss | B | Contents |
|---|---:|---|
| display.c | 51,280 | Patch buffers, display caches, digit and key images |
| main.c | 15,492 | Game state, snapshot, 8,192-byte judgment array and OLED data |
| board_f401.c | 1,892 | Audio and LED transfer storage, timers and error state |
| **Total** | **68,664** | About 69.85% of 98,304 bytes |

One 153,600-byte framebuffer exceeds all SRAM by 55,296 bytes. Two patch buffers together take 20,480 bytes. SPI DMA reads one while the CPU draws into the other. The remaining 29,640 bytes also hold the stack. After the linker’s 4,096-byte minimum, the theoretical extra static allocation is 25,544 bytes. Leave room for nested interrupts and local variables.

## BIN size and save banks
- `0x08000000–0x08003FFF` holds a 404-byte vector table and unused space. Including the next two banks, the [linker](../tools/link_macos.py) reserves a 49,152-byte prefix.
- `0x08004000–0x0800BFFF` holds two 16 KiB banks. Each record is 32 words or 128 bytes, giving 128 records per bank. The [writer](../src/save_store.c) writes data and checksum first and the identifying word last so an interrupted write cannot mask the previous committed record.
- Starting at `0x0800C000`, code, constants and alignment take 63,004 bytes, including 7,924 bytes of read-only song object data. The 112,156-byte BIN leaves 412,132 bytes at the end of 512 KiB flash. Counting the unused prefix again would overstate available space.

## Comparing revisions
1. Keep the catalog and compiler fixed. Record the last two lines of `python -B build.py`. Run the following from the repository root to inspect ARM sections. Use the linked result for alignment and reserved space.

```python
from pathlib import Path
from tools.link_macos import Object

for path in sorted(Path("build").glob("*.o")):
    obj = Object(path)
    sizes = {}
    for name, section in zip(obj.names, obj.sections):
        if section[2] & 2:
            sizes[name] = sizes.get(name, 0) + section[5]
    print(path.name, sizes)
```

2. Compare the same dense passage for 30 seconds. Divide the change in tune_note_frames by elapsed seconds. Similar averages can hide worse tune_frame_overruns and tune_max_frame_ms. Check the [audio counters](DEBUG.en.md#case-3) too.
3. CPU utilization requires separate instrumentation. For example, divide the mean and maximum cycle counts around audio_fill by 304,000 to estimate its shares of the 4 ms budget. This does not include all foreground work.
