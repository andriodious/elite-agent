// SPDX-License-Identifier: GPL-3.0-only
// Feed synthetic sensor data into the same steering code as the A3000.
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../presto/app/trio/pilot.c"

enum { SHIP=0x6a000, OWN=0x69560 };
static unsigned mem[0x80000/4], reads, moves, fault, checks;
static int x,y;
static bool read_byte(uint32_t a,uint8_t *out){
    assert(a<sizeof mem);
    if(!(a&3) && ++reads==fault)return false;
    *out=(uint8_t)(mem[a/4]>>(8*(a&3)));
    return true;
}
static void put(unsigned a,int n){assert(a%4==0 && a<sizeof mem);mem[a/4]=(unsigned)n;}
static bool mouse(int dx,int dy){assert(!moves++);x=dx;y=dy;return true;}
static Arc io={.read_byte=read_byte,.mouse=mouse};

static void reset(void){
    arm80=assigned80=pass80=0;
    invalid=guard=turn=witch=retreat=braked=rejoining=dodging=turn_until=run_since=glance=0;
    reads=moves=fault=held=shots=0;x=y=0;delay_frames=17;
    master_flight=classic=energy=1;state=APPROACH;front=13;
    elapsed=frames=100;bank=104;fore=aft=26;contact=fight.id=SHIP;
    fight.hp=20;fight.kind=4;fight.range=1200;fight.bursts=0;
    put(SHIP+56,1);put(SHIP+176,1);put(0x5a8f0,1);
    put(SHIP+144,OWN);put(SHIP+112,1);put(SHIP+116,20);put(SHIP+24,0);
    put(0x5a910,0);put(0x645d8,0);put(0x5a8e4,0);put(0x5a8ec,0);
    for(int i=0;i<3;i++){
        put(SHIP+68+16*i,0);
        for(int j=0;j<3;j++)put(OWN+60+16*i+4*j,i==j?32768:0);
    }
}
static void attempt(int a,int b,int c,bool locked,bool expected,int dx,int dy){
    unsigned prev_held=held,prev_arm=arm80,prev_contact=contact;
    assert(vector94(a,b,c,locked)==expected);
    assert(delay_frames==(expected?1u:17u));
    assert(x==dx && y==dy && moves==(unsigned)(dx||dy));
    assert(held==prev_held && arm80==prev_arm && contact==prev_contact);
    if(expected)assert(!invalid && reads==17);
    checks++;
}
static void negative(void){attempt(60,200,1000,false,false,0,0);}
static void guards(void){
#define NO(test) do{reset();test;negative();assert(!reads);}while(0)
    NO(arm80=1);NO(arm80=2);NO(master_flight=0);NO(classic=0);NO(front=5);
    NO(energy=0);NO(guard=1);NO(turn=1);NO(witch=1);NO(retreat=1);NO(braked=1);
    NO(rejoining=1);NO(dodging=1);NO(turn_until=elapsed+1);NO(run_since=1);NO(glance=1);
    NO(invalid=1);NO(state=0);NO(contact=0);NO(fight.id++);NO(fight.hp=0);NO(bank=0);
#undef NO
#undef NO
    int off[]={-1000,0,349,4801,INT_MAX};
    for(unsigned i=0;i<sizeof off/sizeof *off;i++){
        reset();attempt(0,0,off[i],false,false,0,0);
    }
    reset();attempt(301,-50,350,true,false,0,0);
    reset();attempt(49804,-49804,4800,true,false,0,0);
    unsigned f[]={0x5a910,0x645d8,SHIP+56,SHIP+176,0x5a8f0};
    for(int i=0;i<5;i++){reset();put(f[i],i<2?1:i==4?2:256);negative();}
    for(unsigned i=1;i<=17;i++){reset();fault=i;negative();assert(invalid);}
    for(int i=0;i<12;i++){
        unsigned addr=i<2?0x5a8e4+8*i:i==2?SHIP+24:i<6?SHIP+68+(i-3)*16:OWN+60+16*((i-6)/3)+4*(i%3);
        int limit=i<2?250:i==2?48:i<6?36044:34000;
        int bad[]={limit+1,i==2?-1:-limit-1,INT_MIN,INT_MAX};
        for(int j=0;j<4;j++){reset();put(addr,bad[j]);negative();}
    }
    printf("Fallback and malformed input checks %u\n",checks);
}
static void vectors(void){
    unsigned n=checks;
    for(int k=-1;k<=1;k+=2)for(int m=-1;m<=1;m+=2){
        reset();attempt(60*k,200*m,1000,false,true,-41*k*m,47*m);
        reset();held=112;attempt(60*k,200*m,1000,true,true,-41*k*m,47*m);
        reset();attempt(200*k,150*m,350,true,true,-60*k*m,25*m);
        reset();attempt(0,4800*m,4800,false,true,0,60*m);
        reset();put(0x5a8e4,250*k);put(0x5a8ec,250*m);
        attempt(0,0,1000,false,true,46*k,-46*m);
    }
    reset();attempt(2,0,1000,false,true,0,0);
    reset();attempt(-3,0,1000,false,true,43,0);
    reset();put(SHIP+24,10);put(SHIP+84,32768);
    attempt(0,0,1000,true,true,0,9);
    reset();put(SHIP+24,10);put(SHIP+68,32768);
    attempt(0,0,1000,true,true,-60,0);
    reset();put(SHIP+56,257);put(SHIP+176,-1);put(0x5a8f0,257);
    attempt(0,0,350,true,true,0,0);
    assert(clamp94(INT_MIN)==-60&&clamp94(INT_MAX)==60);
    for(int i=-61;i<=61;i++)assert(clamp94(i)==(i<=-60?-60:i>=60?60:i));
    printf("Exact vectors %u, scalar clamp probes 125\n",checks-n);
}
static int cap(int64_t n){return n>60?60:n< -60?-60:(int)n;}
static uint32_t seed=940027;
static int rnd(int n){seed=seed*1664525u+1013904223u;return (int)((seed>>3)%(unsigned)n);}
static void sweep(void){
    unsigned n=checks;
    for(int z=0;z<50000;z++){
        reset();
        int c=z<64?(z&1?350:4800):350+rnd(4451);
        int a=rnd(2*c+1)-c,room=c-abs(a),b=rnd(2*room+1)-room;
        int speed=z<64?48:rnd(49),r=rnd(501)-250,p=rnd(501)-250;
        put(0x5a8e4,r);put(0x5a8ec,p);put(SHIP+24,speed);
        int64_t u[3],v[2]={0};
        for(int j=0;j<3;j++){
            int d=z<64?((z>>j)&1?36044:-36044):rnd(72089)-36044;
            put(SHIP+68+16*j,d);
            int64_t t=(int64_t)d*speed;
            u[j]=(t-(t<0?16383:0))/16384;
        }
        for(int i=0;i<2;i++){
            for(int j=0;j<3;j++){
                int m=z<64?((z>>(j+3))&1?34000:-34000):rnd(68001)-34000;
                put(OWN+60+16*i+4*j,m);v[i]+=u[j]*m;
            }
            v[i]/=32768;
        }
        int64_t h=a+5*v[0],k=b+5*v[1];
        int64_t xref=(int64_t)3*r/16,yref=235*(b+2*v[1])/c;
        if(llabs(h)>2)xref-=145*h/(k<0?k-10:k+10);
        if(llabs(h)-12>llabs(k)/3 && abs(a)-8>c/50)yref/=4;
        yref-=(int64_t)3*p/16;
        attempt(a,b,c,z&1,true,cap(xref),cap(yref));
    }
    printf("64-bit reference comparisons %u\n",checks-n);
}
int main(void){
    hw=&io;
    guards();
    vectors();
    sweep();
}
