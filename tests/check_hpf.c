#include "audio_hpf.h"
#include "soft_limiter.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
int main(void){
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
#endif
 const int freq[]={50,100,150,300,500,1000,3000};
 const double target[]={-15.69,-10.01,-7.0,-3.01,-1.33,-0.37,-0.034};
 for(unsigned j=0;j<7;j++){
  int32_t state=0;double a=0,b=0;
  for(int i=0;i<32000;i++){
   int x=(int)(12000*sin(6.283185307179586*freq[j]*i/16000));
   int y=audio_hpf300(&state,x);
   if(i>=16000){a+=x*x;b+=y*y;}
  }
  double db=10*log10(b/a);
  printf("%d Hz %.3f dB\n",freq[j],db);
  assert(fabs(db-target[j])<0.08);
 }
 int32_t st=0;
 for(int k=0;k<12;k++){
  int y=0;
  for(int j=0;j<1024;j++){
   y=audio_hpf300(&st,k%3==0?16384:k%3==1?-16384:0);
   assert(y>=-32768 && y<=32767);
  }
  assert(!y);
 }
 int peak[11]={0};int16_t v[2];int a=0,b=0;unsigned n=0;st=0;
 while(fread(v,sizeof v,1,stdin)==1){
  int x=v[0]+v[1];
  if(x>24000)x=24000+(x-24000)/3;
  if(x< -24000)x=-24000+(x+24000)/3;
  int y=audio_hpf300(&st,(x+2*a+b)/8);b=a;a=x;
  assert(y>=-32768 && y<=32767);
  for(int m=0;m<=10;m++){
   int z=soft_limit(y*m/10,128);
   if(z<0)z=-z;
   assert(z<3500);
   if(z>peak[m])peak[m]=z;
  }
  n++;
 }
 printf("Peaks 40/50/100: %d %d %d\n",peak[4],peak[5],peak[10]);assert(n>0);printf("PASS HPF %u samples\n",n);
}
