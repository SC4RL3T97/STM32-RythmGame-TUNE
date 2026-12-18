#include "game_screen.h"
#define TRY(x) do {if((x)!=0)return -1;} while(0)
int rg_draw_game(const RgGame *g,RgRect draw,void *ctx) {
    if(!g || !g->song || !draw) return -1;
    static const uint16_t colors[4]={0x5e9f,0x9d3f,0xfe66,0xfc10};
    TRY(draw(ctx,0,0,240,320,0x0842));
    for(int lane=0;lane<4;lane++) TRY(draw(ctx,28+lane*46,18,44,258,0x10a4));
    const uint32_t lookahead=RG_SAMPLE_RATE*2u;
    for(uint16_t i=g->next_miss;i<g->song->chart_count;i++) {
        const RgChart *note=&g->song->chart[i];
        if(note->start>g->sample && note->start-g->sample>lookahead) break;
        if(g->judged[i] || note->lane>3) continue;
        int32_t diff=(int32_t)note->start-(int32_t)g->sample;
        int y=252-(int)(diff*230/(int32_t)lookahead);
        if(y<18 || y>270) continue;
        TRY(draw(ctx,30+note->lane*46,y,40,7,colors[note->lane]));
    }
    TRY(draw(ctx,28,252,182,3,0xffff));
    for(int lane=0;lane<4;lane++) TRY(draw(ctx,30+lane*46,282,40,15,colors[lane]));
    return 0;
}
