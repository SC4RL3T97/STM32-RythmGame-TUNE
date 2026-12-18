#include "rhythm.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 RgGame g; uint8_t judged[1];int16_t l,r;
 RgNote notes[RG_VOICES+1]={0};
 RgSong s={.notes=notes,.end_sample=4000};
 for(unsigned n=1;n<=RG_VOICES;n++){
  s.note_count=n;
  for(unsigned j=0;j<n;j++)notes[j]=(RgNote){.length=128,.part=j<8?0:j<11?1:2,.pitch=36};
  rg_start(&g,&s,judged);g.automatic=1;
  for(int i=0;i<128;i++){
   int old=g.reduction;rg_audio(&g,&l,&r);
   assert(g.reduction>=old && g.reduction-old<=56);
  }
  assert(g.reduction==(n<=3?0:n==4?500:n<=6?1200:n<=8?2000:2800));
  for(int i=0;i<700;i++){
   int old=g.reduction;rg_audio(&g,&l,&r);
   assert(old>=g.reduction && old-g.reduction<=4);
  }
  assert(!g.reduction);
 }
 for(unsigned part=1;part<=2;part++){
  unsigned cap=part==1?RG_BASS_VOICES:RG_DRUM_VOICES;
  for(unsigned j=0;j<=cap;j++)notes[j]=(RgNote){.length=512,.start=j==cap?64:0,.part=part,.pitch=36,.step=123456};
  s.note_count=cap+1;rg_start(&g,&s,judged);g.automatic=1;
  for(int i=0;i<64;i++)rg_audio(&g,&l,&r);
  RgVoice *v=&g.voice[part==1?RG_LEAD_VOICES:RG_LEAD_VOICES+RG_BASS_VOICES];
  int prev=v->last;rg_audio(&g,&l,&r);
  assert(prev && v->age==1 && v->last==prev);
 }
 puts("PASS: 1..16 voice gain ramps and bass/drum replacement continuity");
}
