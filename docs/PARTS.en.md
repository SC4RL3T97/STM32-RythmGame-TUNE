# Choosing and replacing parts

[한국어](PARTS.md) · **English** · [Home](../README.en.md)

[Architecture](ARCHITECTURE.en.md) · [Source map](CODE.en.md) · [Resource budgets](RESOURCES.en.md) · [History](HISTORY.en.md)

Use this alongside the [wiring guide](PLAY.en.md). The comparisons follow constraints visible in the design and code. Alternatives are migration options, without implying a bench comparison of every candidate.

![결선도 / Wiring](wiring.png)

## Board and storage
A single **NUCLEO-F401RE** handles input, synthesis, display and scores. Internal flash holds song data. Input and audio share a sample clock. An external player could reduce synthesis work, but selectively silencing missed notes would require synchronization between devices.
Internal storage requires rebuilding to change music. An SD card would ease file replacement while adding parsing, buffering for read stalls and recovery logic. A board port should review the [driver](../src/board_f401.c), [save sectors](../src/save_flash_f401.c), [linker](../tools/link_macos.py) and [address checks](../build.py) together.

## Two displays with separate jobs
| Part | Benefit | What changes with an alternative |
|---|---|---|
| ILI9341 · 320×240 | SPI1 carries color lanes and scores as rectangular updates. | A parallel panel may increase throughput but needs more bus signals and a new driver. Check initialization, orientation and color order even at the same resolution. |
| SSD1306 · 128×64 | A separate I²C1 path keeps titles and meters outside the TFT playfield. | A single screen simplifies wiring but needs a new title layout. For another OLED, check page addressing and column offsets as well as the address. |

## Input and lighting
D와 START가 각각 한 입력을 쓰므로 여러 키를 한 번에 읽을 수 있습니다. 일반 순간동작 버튼으로 교체할 때는 손을 뗀 상태의 복귀와 빠른 연타, 두 키 동시 입력을 비교합니다. 매트릭스로 바꾸면 핀을 줄일 수 있지만 스캔 주기와 다중 키 오인식을 다시 설계해야 합니다.
WS2812B uses one data line to address eight pixels per side. One PWM LED can pulse to the beat but cannot show a spatial judgment gradient. Changing strip length affects [counts and slots](../include/rgb_led.h), [left/right indexing](../src/rgb_led.c), [DMA](../src/board_f401.c) and the [desktop preview](../editor/preview.py).

## Amplification and power
The MAX98357A reference design uses LRCLK, BCLK and DIN from I²S2. Both channels carry the same mono mix so one speaker reproduces melody and accompaniment. Separating channels requires changes to mono summing, channel duplication and filter state in [audio_fill](../src/main.c). An analog-input amplifier would require a digital-to-analog path.
The [power diagram](setup.png) shows a 5 V, 2 A example. Size the supply for the actual lights, amplifier and displays. Repeat the same passage changing volume alone, then LED load alone, to separate [signal processing and supply issues](DEBUG.en.md#case-3) before replacing hardware.
