#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#define mag abs
enum {APPROACH=3};
static int state=APPROACH;
static bool master_flight=1,classic=1,ecm=1,energy=1,turn,witch,invalid,collision;
static unsigned front=13,held,elapsed,brake_frames,brake_count;
static int direction[3]={4096,0,32000},speed=16;
static bool breaking_off(void){return collision;}
static unsigned get(unsigned p){
 if(p==0x70000+56)return 1;
 if(p==0x70000+24)return speed;
 if(p==0x70000+108)return 17;
 for(int i=0;i<3;i++){
  if(p==0x70000+68+16*i)return direction[i];
  for(int j=0;j<3;j++)if(p==0x69560+60+i*16+j*4)return i==j?32768:0;
 }
 abort();
}
static void tap(unsigned key,unsigned n,unsigned wait){
 assert(!held && !invalid && !wait && n>=4 && n<=6);
 held=key;
}
#include "../presto/app/trio/chase.inc"
int main(void){
 int lead[2]={0};
 assert(!pace(0x70000,500,0,1200,0,lead));
 assert(!held);
 elapsed=3;
 assert(pace(0x70000,240,0,1200,0,lead) && lead[0]==12);
 assert(pace(0x70000,241,0,1200,0,lead) && lead[0]==8); elapsed=10;
 assert(pace(0x70000,500,0,1200,0,lead)&&held==113&&brake_frames==6&&lead[0]==8);
 held=0;elapsed=11;
 assert(pace(0x70000,500,0,1200,0,lead)&&!held);
 elapsed=25;speed=28;
 assert(pace(0x70000,500,0,1200,1,lead)&&!held);
 assert(pace(0x70000,10,0,1200,0,lead)&&!held);
 assert(pace(0x70000,300,0,1200,0,lead)&&held==114&&!brake_frames);
 held=0;elapsed=50;
 direction[2]=-32000;assert(!pace(0x70000,500,0,1200,0,lead));
 direction[2]=32000;turn=1;assert(!pace(0x70000,500,0,1200,0,lead));
 turn=0;collision=1;assert(!pace(0x70000,500,0,1200,0,lead));
 collision=0;energy=0;assert(!pace(0x70000,500,0,1200,0,lead));
 energy=1;invalid=1;assert(!pace(0x70000,500,0,1200,0,lead)&&!held);
 puts("Lead, brake, acceleration and inhibition checks passed");
}
