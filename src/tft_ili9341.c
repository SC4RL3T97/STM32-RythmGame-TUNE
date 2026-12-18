#include "tft_ili9341.h"
#include "board_config.h"
static int cmd(TftBus *b, uint8_t command, const uint8_t *data, size_t n) {
    if(b->write(b->ctx,0,&command,1)) return -1;
    return n && b->write(b->ctx,1,data,n) ? -1 : 0;
}
int tft_ili9341_init(TftBus *b) {
    if(!b || !b->write || !b->delay_ms || !b->reset) return -1;
    b->reset(b->ctx,0); b->delay_ms(b->ctx,20);
    b->reset(b->ctx,1); b->delay_ms(b->ctx,150);
    if(cmd(b,0x01,0,0)) return -1;
    b->delay_ms(b->ctx,150);
    if(cmd(b,0x11,0,0)) return -1;
    b->delay_ms(b->ctx,120);
    const uint8_t pix=0x55, orientation=TFT_FLIP_LANDSCAPE ? 0xe8 : 0x28;
    if(cmd(b,0x3a,&pix,1) || cmd(b,0x36,&orientation,1)) return -1;
    if(cmd(b,0x29,0,0)) return -1;
    b->delay_ms(b->ctx,20); return 0;
}
static int window(TftBus *b,int x,int y,int w,int h) {
    if(tft_finish(b))return -1;
    uint16_t x2=(uint16_t)(x+w-1),y2=(uint16_t)(y+h-1);
    uint8_t col[4]={(uint8_t)(x>>8),(uint8_t)x,(uint8_t)(x2>>8),(uint8_t)x2};
    uint8_t row[4]={(uint8_t)(y>>8),(uint8_t)y,(uint8_t)(y2>>8),(uint8_t)y2};
    return cmd(b,0x2a,col,4)||cmd(b,0x2b,row,4)||cmd(b,0x2c,0,0) ? -1 : 0;
}
int tft_ili9341_fill(TftBus *b,int x,int y,int w,int h,uint16_t color) {
    if(!b || !b->write) return -1;
    if(w<=0 || h<=0 || x>=TFT_WIDTH || y>=TFT_HEIGHT || x<=-w || y<=-h) return 0;
    if(x<0) {w+=x; x=0;} if(y<0) {h+=y; y=0;}
    if(w>TFT_WIDTH-x) w=TFT_WIDTH-x;
    if(h>TFT_HEIGHT-y) h=TFT_HEIGHT-y;
    if(window(b,x,y,w,h)) return -1;
    size_t remaining=(size_t)w*(size_t)h*2;
    uint8_t pixels[512];
    size_t prepared=remaining<sizeof(pixels) ? remaining : sizeof(pixels);
    for (size_t i=0;i<prepared;i+=2) {
        pixels[i]=(uint8_t)(color>>8);
        pixels[i+1]=(uint8_t)color;
    }
    while(remaining){size_t count=remaining<sizeof(pixels)?remaining:sizeof(pixels);if(b->write(b->ctx,1,pixels,count))return -1;remaining-=count;}
    return 0;
}
int tft_ili9341_blit(TftBus *b,int x,int y,int w,int h,const uint8_t *pixels) {
    if(!b || !b->write || !pixels || x<0 || y<0 || x>=TFT_WIDTH || y>=TFT_HEIGHT ||
       w<=0 || h<=0 || w>TFT_WIDTH-x || h>TFT_HEIGHT-y) return -1;
    if(window(b,x,y,w,h)) return -1;
    size_t bytes=(size_t)w*(size_t)h*2u;
    if(bytes>=128u && b->queue_pixels && b->finish)
        return b->queue_pixels(b->ctx,pixels,bytes);
    return b->write(b->ctx,1,pixels,bytes);
}
