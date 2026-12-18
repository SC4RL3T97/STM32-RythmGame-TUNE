#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H
/* Default NUCLEO-F401RE wiring. Select a legal alternate function for each signal. */
#define TFT_SPI_SCK_PORT 'A'
#define TFT_SPI_SCK_PIN 5
#define TFT_SPI_MOSI_PORT 'A'
#define TFT_SPI_MOSI_PIN 7
#define TFT_CS_PORT 'B'
#define TFT_CS_PIN 6
#define TFT_DC_PORT 'B'
#define TFT_DC_PIN 5
#define TFT_RESET_PORT 'A'
#define TFT_RESET_PIN 9
#define OLED_SCL_PORT 'B'
#define OLED_SCL_PIN 8
#define OLED_SDA_PORT 'B'
#define OLED_SDA_PIN 9
#define OLED_ADDR_7BIT 0x3c
/* Beat LED on Arduino D5 / CN10-27, driven by TIM3 channel 1. */
#define BEAT_LED_PORT 'B'
#define BEAT_LED_PIN 4
#define BEAT_LED_AF 2
#define I2S_WS_PORT 'B'
#define I2S_WS_PIN 12
#define I2S_CK_PORT 'B'
#define I2S_CK_PIN 13
#define I2S_SD_PORT 'B'
#define I2S_SD_PIN 15
/* Buttons: each switch shorts the input to GND; enable 3.3V pull-up. */
#define KEY_A_PORT 'C'
#define KEY_A_PIN 10
#define KEY_B_PORT 'C'
#define KEY_B_PIN 11
#define KEY_C_PORT 'C'
#define KEY_C_PIN 2
#define KEY_D_PORT 'C'
#define KEY_D_PIN 3
#define KEY_START_PORT 'C'
#define KEY_START_PIN 4
#define KEY_USER_PORT 'C'
#define KEY_USER_PIN 13
#define BUTTON_DEBOUNCE_MS 20u
#define TFT_SPI_AF 5u
/* Set to 1 for a TFT mounted 180 degrees from the default landscape direction. */
#define TFT_FLIP_LANDSCAPE 1
#define I2S_AF 5u
#define OLED_I2C_AF 4u
#define BOARD_CORE_MHZ 76u
#define TFT_SPI_PRESCALER 2u /* APB2 / 8 = 9.5 MHz, below the ILI9341 write limit. */
#define TFT_TARGET_FPS 30u
#endif
