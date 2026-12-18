#ifndef GAME_SCREEN_H
#define GAME_SCREEN_H
#include "rhythm.h"
typedef int (*RgRect)(void *ctx,int x,int y,int w,int h,uint16_t color);
/* Portrait 240x320. Drawing uses simple rectangles; bus transfer is external. */
int rg_draw_game(const RgGame *game,RgRect draw,void *ctx);
#endif
