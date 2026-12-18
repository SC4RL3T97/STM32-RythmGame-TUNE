#include "game_app.h"
#include <stdio.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main(void){
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    for(unsigned t=0;t<GAME_TRACK_COUNT;t++){
        RgGame g;uint8_t judged[8192];
        const RgSong *s=game_tracks[t].modes[2];
        for(unsigned m=0;m<3;m++)if(s->end_sample!=game_tracks[t].modes[m]->end_sample)return 2;
        rg_start(&g,s,judged);g.automatic=1;
        fwrite(&s->end_sample,4,1,stdout);
        int32_t a=0,b=0;
        for(unsigned i=0;i<s->end_sample;i++){
            int16_t l,r;rg_audio(&g,&l,&r);
            int32_t x=rg_mix_mono(l,r);
            int16_t y=(x+2*a+b)/8;b=a;a=x;
            fwrite(&y,2,1,stdout);
        }
    }
    return ferror(stdout);
}
