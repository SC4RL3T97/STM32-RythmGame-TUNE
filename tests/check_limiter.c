#include "soft_limiter.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 for(int m=0;m<=128;++m){
  int prev=-32768;
  for(int x=-32768;x<=32767;++x){
   int y=soft_limit(x,m);
   assert(y>=prev);prev=y;
   if(!m || (x>=-2000 && x<=2000))assert(y==x);
   if(x>0)assert(y<=x && y==-soft_limit(-x,m));
   if(m==128)assert(y>-3500 && y<3500);
  }
 }
 assert(soft_limit(3500,128)==2750);
 puts("PASS 65536 samples x 129 blends");
}
