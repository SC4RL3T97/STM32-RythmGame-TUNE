# Controls and hardware

[한국어](PLAY.md) · **English** · [Home](../README.en.md) · [Firmware design](ENGINE.en.md)

## From boot to results

After two boot screens, press START at the title to practice taps, chords and holds for ten seconds each. Press START during practice to skip it. Leave the title idle for 30 seconds to launch an Easy demo lasting about 30 seconds.

![Tap, chord and hold practice, options, calibration and suggested offset](settings.png)

| Screen | Controls |
|---|---|
| Song select | A/B move through the list, START confirms, C goes back. The sample catalog has only one entry. |
| Difficulty | A/B select EASY, HARD, EXPERT, OPTIONS or BACK. C/D change scroll speed. START confirms. |
| Options | A/B select an item and C/D adjust it. Set autoplay, volume from 0 to 100% in 10% steps, timing within ±50 ms in 1 ms steps, one of 15 speeds, calibration or the limiter. Boot volume is 50%. |
| Calibration | Listen for four beats, then tap A or B sixteen times. START applies the suggestion, D retries and C cancels. The screen distinguishes uneven taps from reaching the offset limit. |
| Play | Match A/B/C/D to the lanes from left to right. Hit yellow pairs together and sustain long notes. A short START press and release stops the run. Hold for two seconds to restart or ten seconds to return to the title. |
| Results | After manual play, C toggles statistics, D retries and START returns to selection. Stopped runs and autoplay have fewer choices. |

![Song card, count-in, play, hold, All Perfect and failure](stage.png)

Scroll speed changes how far ahead you see notes. Music tempo stays constant. An average offset of +8 ms means successful inputs landed eight milliseconds late on average. The ±20 ms statistics boundaries are independent of the [scoring windows](ENGINE.en.md).

## Parts and pin assignments

**[TUNE v1.0.0](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/releases/tag/v1.0.0)** · [NUCLEO-F401RE BIN](https://github.com/SC4RL3T97/STM32-RythmGame-TUNE/releases/download/v1.0.0/TUNE-NUCLEO-F401RE-v1.0.0.bin) · [ST UM1724, Table 29](https://www.st.com/resource/en/user_manual/DM00105823-.pdf#page=59)

![Signal wiring](wiring.png)

![Power and flashing sequence](setup.png)

| Part | Quantity | Wiring |
|---|---:|---|
| NUCLEO-F401RE | 1 | STM32F401RE, Arm Cortex-M4 |
| Sanwa OBSA-45UK-LN or equivalent switches | 4 | PC10 A, PC11 B, PC2 C, PC3 D |
| START and onboard USER | 1 each | PC4 and PC13. Internal pull-ups, active low. Close the switches to GND. |
| 2.8-inch ILI9341 TFT | 1 | SPI1 PA5 SCK, PA7 MOSI, PB6 CS, PB5 DC, PA9 RESET |
| 0.96-inch SSD1306 OLED | 1 | I²C1 PB8 SCL, PB9 SDA. The driver tries 0x3C then 0x3D. |
| MAX98357A mono amplifier and speaker | 1 each | I²S2 PB12 LRCLK, PB13 BCLK, PB15 DIN. Connect the speaker across the amplifier’s + and − outputs. |
| WS2812B | 2 strips of 8 | PB4 to the first DIN, then DOUT to the next DIN. Sixteen pixels in GRB order. |
| DC jack and regulated adapter | 1 each | The demo used 5 V, 2 A. Split the supply at the jack between E5V, amplifier and LEDs, with common ground. |

Check the board revision and each module’s supply and logic levels before connecting power. For the MB1136 external E5V setup, disconnect power, select E5V on JP5 and remove JP1. Power the board externally before connecting USB for debugging. Keep amplifier and LED supply current off the board pins. Size the supply for the actual load. See [ST board documentation and UM1724](https://www.st.com/en/evaluation-tools/nucleo-f401re.html#documentation).

The demo enclosure has both displays above four front buttons, vertical LED strips on the sides, a rear speaker grille and side openings for DC and ST-LINK. Check display orientation and button order before securing the wiring.
