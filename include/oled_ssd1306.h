#ifndef OLED_SSD1306_H
#define OLED_SSD1306_H
#include <stdint.h>
#include <stddef.h>
/* SSD1306 or SH1106 128x64, selected at build time. 7-bit I2C address. */
typedef int (*OledWrite)(void *ctx,uint8_t address,const uint8_t *data,size_t length);
typedef struct { OledWrite write; void *ctx; uint8_t address; } OledBus;
enum { OLED_PAGES=8, OLED_COLUMNS=128 };
int oled_init(OledBus *b);
int oled_contrast(OledBus *b,uint8_t level);
int oled_visible(OledBus *b,int visible);
int oled_page(OledBus *b,unsigned page,const uint8_t pixels[OLED_COLUMNS]);
#endif
