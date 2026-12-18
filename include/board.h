#ifndef BOARD_H
#define BOARD_H
#include <stddef.h>
#include <stdint.h>
#define AUDIO_BLOCK_FRAMES 64u
#define GAME_BEAT_LED_MAX 1000u
void board_init(void);
uint32_t board_ms(void);
uint32_t board_subtick(void);
void board_delay(void *ctx, uint32_t ms);
uint8_t board_buttons(void);
int board_tft_write(void *ctx, int data, const uint8_t *bytes, size_t count);
int board_tft_queue(void *ctx,const uint8_t *pixels,size_t count);
int board_tft_finish(void *ctx);
void board_tft_reset(void *ctx, int level);
int board_oled_write(void *ctx, uint8_t addr, const uint8_t *bytes, size_t count);
void board_audio_start(void);
void board_audio_suspend(void);
void board_audio_resume(void);
void board_audio_service(void);
void board_beat_led_set(uint16_t duty);

void audio_fill(int16_t *buffer);
void board_idle(void);
#endif
