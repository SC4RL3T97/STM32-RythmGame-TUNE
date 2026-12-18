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
 for(unsigned t=0;t<GAME_TRACK_COUNT;t++)for(unsigned m=0;m<3;m++){
  RgGame g;uint8_t judged[8192];const RgSong*s=game_tracks[t].modes[m];
  rg_start(&g,s,judged);g.automatic=1;
  for(unsigned i=0;i<s->end_sample;i++){
   int16_t v[2];rg_audio(&g,v,v+1);fwrite(v,sizeof v,1,stdout);
  }
 }
}
