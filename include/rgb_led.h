#ifndef RGB_LED_H
#define RGB_LED_H
#include "display.h"
#define RGB_LED_COUNT 16u
/* Limit each channel to half of the original 36/255. */
#define RGB_LED_LIMIT 18u
#define RGB_LED_RESET_SLOTS 256u
#define RGB_LED_SLOTS (24u*RGB_LED_COUNT+RGB_LED_RESET_SLOTS)
typedef struct { uint8_t r,g,b; } RgbLed;
typedef struct {
    RgbLed last[RGB_LED_COUNT], from[RGB_LED_COUNT];
    uint32_t started;
    uint8_t phase; /* 0 normal, 1 fading out/black, 2 fading in */
} RgbLedTransition;
void rgb_led_loading(RgbLedTransition *t,RgbLed pixels[RGB_LED_COUNT],
                     int loading,int bypass,uint32_t ms);
/* Hardware driver: returns 1 when frame accepted, 0 when busy. */
int board_rgb_led_submit(const RgbLed pixels[RGB_LED_COUNT]);
void rgb_led_render(RgbLed pixels[RGB_LED_COUNT],const GameFrame *frame,
                    uint16_t beat,uint32_t ms);
int rgb_led_same_output(const RgbLed *a,const RgbLed *b);
void rgb_led_encode(uint16_t slots[RGB_LED_SLOTS],const RgbLed pixels[RGB_LED_COUNT],
                    uint16_t zero_high,uint16_t one_high);
#endif
