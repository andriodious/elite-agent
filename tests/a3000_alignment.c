#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#define mag abs
static bool invalid,approach_hit;
static int lane_side,lane_ship,rear_ship;
static int a,b,f;
static unsigned get(unsigned p){
    switch(p){
    case 0x64634:return f;
    case 0x64614:return a;
    case 0x64624:return b;
    default:abort();
    }
}
#include "../presto/app/trio/alignment.inc"
int main(void){
    f=29934;a=2379;b=1930;
    assert(aligned_rejoin(-97,-96,253838));
    assert(!aligned_rejoin(-100,-96,253838));
    assert(!aligned_rejoin(-97,100,253838));
    assert(!aligned_rejoin(0,0,252999));
    assert(!aligned_rejoin(0,0,254000));
    lane_ship=1;assert(!aligned_rejoin(0,0,253100));lane_ship=0;
    rear_ship=1;assert(!aligned_rejoin(0,0,253100));rear_ship=0;
    lane_side=-1;assert(!aligned_rejoin(0,0,253100));lane_side=0;
    approach_hit=true;assert(!aligned_rejoin(0,0,253100));approach_hit=false;
    invalid=true;assert(!aligned_rejoin(0,0,253100));invalid=false;
    f=32000;b=0;a=4000;assert(!aligned_rejoin(0,0,253001));
    a=-3999;assert(aligned_rejoin(0,0,253001));
    a=0;f=-32000;assert(!aligned_rejoin(0,0,253001));
    f=27852;assert(!aligned_rejoin(0,0,253001));
    f=36045;assert(!aligned_rejoin(0,0,253001));
    f=32768;assert(aligned_rejoin(0,0,240000));
    puts("16 alignment tests passed");
}
