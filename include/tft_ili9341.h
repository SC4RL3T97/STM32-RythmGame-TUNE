#ifndef TFT_ILI9341_H
#define TFT_ILI9341_H
#include <stdint.h>
#include <stddef.h>
enum { TFT_WIDTH=320, TFT_HEIGHT=240 };
/* Provisional driver, valid only if the panel is actually ILI9341.
 * write must complete before returning. Return 0 on success. */
typedef struct {
    void *ctx;
    int (*write)(void *ctx, int data_mode, const uint8_t *bytes, size_t count);
    void (*reset)(void *ctx, int level);
    void (*delay_ms)(void *ctx, uint32_t ms);
    /* Optional paired callbacks. Only persistent patch buffers may be queued.
       finish must release the buffer and CS even on failure. */
    int (*queue_pixels)(void *ctx,const uint8_t *pixels,size_t count);
    int (*finish)(void *ctx);
} TftBus;
static inline int tft_finish(TftBus *b){return b->finish?b->finish(b->ctx):0;}
int tft_ili9341_init(TftBus *bus);
int tft_ili9341_fill(TftBus *bus, int x, int y, int w, int h, uint16_t rgb565);
/* RGB565 high byte first. With queue_pixels, keep pixels stable until tft_finish. */
int tft_ili9341_blit(TftBus *bus, int x, int y, int w, int h, const uint8_t *pixels);
#endif
