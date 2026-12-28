// SPDX-License-Identifier: GPL-3.0-only
// Replay control and camera signals through the actual optional A3000 pilot.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../presto/app/trio/pilot.c"

enum { OWN=0x69560, NODE=0x6a000, SHIP=0x6a100, LATERAL=0x6a300 };
static unsigned memory[0x80000/4],fault,motions,keys,last_key,normal_speed;
static bool missed;
static bool read_byte(uint32_t a,uint8_t *out){
    assert(a<sizeof memory);
    if(a==fault)return false;
    *out=(uint8_t)(memory[a/4]>>(8*(a%4)));
    return true;
}
static void put(unsigned a,int n){assert(a%4==0 && a<sizeof memory);memory[a/4]=(unsigned)n;}
static bool mouse(int dx,int dy){assert(!dy && (dx==58 || dx==14));motions++;return !missed;}
static void key(int row,int col,bool down){
    if(down){keys++;last_key=row*16+col;}
}
static void speed95(bool on){assert(!on);normal_speed++;}
static Arc io={.read_byte=read_byte,.mouse=mouse,.base={.key=key}};
static void orient(int degrees){
    double rad=degrees*M_PI/180.0;
    int c=lround(32768*cos(rad)),s=lround(32768*sin(rad));
    int basis[9]={c,s,0,-s,c,0,0,0,32768};
    for(int i=0;i<9;i++)put(OWN+60+16*(i/3)+4*(i%3),basis[i]);
}
static void setup(void){
    memset(memory,0,sizeof memory);
    hw=&io;boost=speed95;state=APPROACH;flourishes=3;
    motions=keys=last_key=normal_speed=held=release_in=0;
    fault=~0u;invalid=manual=witch=false;
    contact=turn=braked=brake_frames=retries=last_damage=saving_step=0;
    clear_run();delay_frames=49;aligned_jump=true;escaped_leg=missed=false;
    elapsed=frames=5000;age=2000;bank=104;fore=aft=26;
    score=banked=9800;ship_views=aft_views=victory_rolls=0;
    fight=(struct Run69){.id=SHIP,.kind=19,.start=elapsed-70,.points=score,.locks=1,.bursts=2};
    put(0x5a8f0,1);orient(0);
}
static void step(unsigned n){elapsed+=n;frames+=n;age+=n;}
static void earn(unsigned wait){score++;win80();step(wait);}
// A single clear survey must never be enough to start a roll.
static void prime(unsigned wait){
    earn(wait);scene80();assert(!motions && !roll_start && !keys);
    step(2);delay_frames=47;
}
static void traffic95(int z){
    put(0x5adcc,NODE);put(NODE+8,SHIP);
    put(SHIP+108,19);put(SHIP+116,3);put(SHIP+104,z);
}
static void threat(unsigned kind){
    traffic95(-8000);put(SHIP+108,kind);put(SHIP+144,OWN);put(SHIP+112,1);
}
static void unsafe95(unsigned i){
    switch(i){
    case 0:fore=25;break;
    case 1:aft=25;break;
    case 2:bank=99;break;
    case 3:last_damage=elapsed-199;break;
    case 4:contact=SHIP;break;
    case 5:turn=1;break;
    case 6:run_since=elapsed;break;
    case 7:witch=true;break;
    case 8:retries=1;break;
    case 9:put(OWN+60,0);break;
    case 10:threat(54);break;
    case 11:threat(19);break;
    case 12:put(0x5adcc,NODE+1);break;
    case 13:fault=0x5adcc;break;
    case 14:saving_step=1;break;
    case 15:brake_frames=3;break;
    case 16:manual=true;break;
    case 17:traffic95(-800);break;
    case 18:flourishes=0;break;
    case 19:held=112;break;
    case 20:escaped_leg=true;break;
    case 21:score=banked+3;break;
    case 22:score=banked-1;break;
    case 23:traffic95(-6500);put(SHIP+116,10001);break;
    default:assert(0);
    }
}
static void no_action(void){scene80();assert(!roll_start && !glance && !motions && !keys);}
static void test_roll(void){
    for(unsigned i=0;i<24;i++){
        setup();prime(300);unsafe95(i);no_action();
        setup();prime(300);scene80();assert(roll_start && motions==1);
        step(2);unsafe95(i);scene80();assert(!roll_start && !victory_rolls && motions==1);
    }
    setup();step(300);no_action(); // no fight
    setup();win80();step(300);no_action(); // no points
    setup();fight.locks=0;prime(300);no_action();
    setup();fight.bursts=0;prime(300);no_action();
    setup();fight.bursts=3;prime(300);no_action();
    setup();fight.locks=2;prime(300);no_action();
    setup();fight.passes=1;prime(300);no_action();
    setup();fight.start=elapsed-151;prime(300);no_action();
    setup();prime(199);no_action();
    setup();earn(800);last_damage=elapsed-499;scene80();step(2);delay_frames=47;no_action();
    setup();earn(300);last_damage=elapsed-300;scene80();step(2);delay_frames=47;no_action();
    setup();earn(300);last_damage=elapsed-301;scene80();step(2);delay_frames=47;scene80();
    assert(roll_start && motions==1);yield_to_guide();
    setup();earn(800);last_damage=elapsed-500;scene80();step(2);delay_frames=47;scene80();
    assert(roll_start && motions==1);yield_to_guide();
    setup();earn(800);last_damage=elapsed-100;scene80();step(2);delay_frames=47;no_action();
    setup();prime(1200);no_action();
    setup();prime(300);clear_run();no_action();
    setup();prime(300);traffic95(-6950);no_action();
    setup();prime(300);put(0x5a8ec,1);no_action();
    setup();prime(300);put(0x645d8,3);no_action();
    setup();prime(300);put(0x5a910,3);no_action();
    setup();prime(300);scene80();step(125);scene80();assert(!roll_start && !victory_rolls);
    setup();prime(300);scene80();step(2);traffic95(-6800);scene80();assert(!roll_start && !victory_rolls);
    setup();prime(300);aligned_jump=false;no_action();
    setup();earn(300);delay_frames=47;no_action();
    setup();earn(300);put(0x5a8ec,1);scene80();put(0x5a8ec,0);step(2);delay_frames=47;no_action();
    setup();earn(300);aligned_jump=false;scene80();aligned_jump=true;step(2);delay_frames=47;no_action();
    setup();prime(300);put(0x5a8e4,20);no_action();
    setup();prime(300);delay_frames=44;no_action();
    setup();escaped_leg=true;prime(350);assert(!last_win);no_action();
    setup();prime(300);step(1);no_action();
    setup();prime(300);score++;no_action();
    setup();prime(300);missed=true;scene80();assert(!roll_start && !victory_rolls && motions==1);
    setup();prime(300);scene80();yield_to_guide();assert(!roll_start && !victory_rolls);
    setup();score++;fight.points=score;prime(300);no_action(); // two points at risk
    setup();score++;fight.points=score;prime(498);no_action();
    setup();score++;fight.points=score;prime(500);scene80();assert(roll_start);yield_to_guide();
    setup();prime(300);bank=103;no_action();
    setup();prime(300);traffic95(-8300);no_action();
    setup();prime(300);traffic95(-8450);scene80();assert(roll_start);yield_to_guide();
    setup();score+=2;fight.points=score;prime(300);no_action();
    setup();prime(920);scene80();
    assert(roll_start && normal_speed==1 && motions==1);
    for(int d=15;d<=360;d+=15){step(1);orient(d);scene80();}
    assert(roll_start && !victory_rolls);
    for(int i=0;i<7;i++){step(1);scene80();}
    assert(!roll_start && victory_rolls==1 && !keys && !glance);
    scene80();assert(!roll_start && victory_rolls==1);
}
static void first(void){scene80();assert(!glance && !keys && !motions);step(5);delay_frames=44;}
static void after_pass(void){
    setup();traffic95(-5100);first();put(SHIP+104,-5200);scene80();
    assert(sight_ship==SHIP && glance==3 && last_key==2 && keys==1 && normal_speed==1);
}
static void test_look(void){
    setup();traffic95(-4199);first();put(SHIP+104,-4300);no_action();
    setup();traffic95(-4200);first();put(SHIP+104,-4300);scene80();
    assert(glance==3 && watch80());
    setup();traffic95(-4950);first();orient(2);put(SHIP+104,-5100);no_action();
    setup();traffic95(-4950);first();orient(1);put(SHIP+104,-5100);scene80();
    assert(glance==3 && watch80());orient(2);assert(!watch80());
    after_pass();release();put(0x5a910,3);put(0x645d8,3);step(1);
    assert(check_flank(false) && look_end==elapsed+30);
    step(29);assert(check_flank(false) && last_key==2);
    step(1);assert(check_flank(false) && last_key==1);
    setup();glance=3;look_start=elapsed;look_retry=look_end=0;put(0x5a910,3);put(0x645d8,3);
    assert(check_flank(true) && look_end==elapsed+18);
    step(18);assert(check_flank(true) && last_key==1 && rear_checks==1);rear_checks=0;
    setup();fight.bursts=4;earn(550);first();no_action();
    setup();score++;traffic95(-4600);first();put(SHIP+104,-4700);no_action();
    setup();age=590;traffic95(-4600);first();put(SHIP+104,-4700);no_action();
    setup();traffic95(-6600);first();put(SHIP+104,-6750);scene80();assert(glance==3);
    put(SHIP+104,-7300);assert(watch80());
    put(SHIP+104,-8399);assert(watch80());
    put(SHIP+104,-8400);assert(!watch80());
    // A different ship in the bubble must not validate the first at the boundary.
    put(NODE,NODE+16);put(NODE+24,LATERAL);
    put(LATERAL+108,21);put(LATERAL+116,4);put(LATERAL+72,2000);
    assert(!watch80());put(NODE,0);
    put(SHIP+104,-8401);assert(!watch80());
    after_pass();delay_frames=8;assert(!watch80());
    after_pass();score++;assert(!watch80());
    // A side-only contact cannot consume our aft check.
    setup();traffic95(0);put(SHIP+72,4600);first();put(SHIP+72,4900);no_action();
    // A clean score on a temporarily unsettled heading keeps its roll opportunity.
    setup();earn(340);aligned_jump=false;first();no_action();
    assert(!pass_used && !roll_used);
    step(44);aligned_jump=true;delay_frames=49;scene80();step(2);delay_frames=47;scene80();
    assert(roll_start);yield_to_guide();
    setup();age=2000;
    traffic95(-5000);put(NODE,NODE+16);put(NODE+24,LATERAL);
    put(LATERAL+108,21);put(LATERAL+116,4);put(LATERAL+72,2000);
    first();put(SHIP+104,-5100);no_action();
    setup();traffic95(-5000);first();put(SHIP+104,-5100);scene80();
    assert(glance==3 && last_key==2 && watch80());
    put(NODE,NODE+16);put(NODE+24,LATERAL);
    put(LATERAL+108,21);put(LATERAL+116,4);put(LATERAL+72,2000);
    assert(!watch80());put(NODE,0);
    assert(watch80());put(SHIP+104,-5090);assert(!watch80());
    setup();traffic95(-6950);first();put(SHIP+104,-7050);no_action();
    setup();age=950;traffic95(-5100);first();put(SHIP+104,-5200);scene80();
    assert(glance==3 && last_key==2);
    setup();traffic95(-4600);first();put(SHIP+104,-4500);no_action();
    setup();traffic95(-4600);first();put(SHIP+104,-4700);put(SHIP+108,20);no_action();
    setup();traffic95(-4600);first();put(SHIP+104,-4700);step(1);no_action();
    setup();traffic95(-4600);first();put(SHIP+104,0);put(SHIP+72,4800);no_action();
    setup();flourishes=1;earn(350);first();traffic95(5000);no_action();
    for(unsigned i=0;i<24;i++){
        setup();traffic95(-5100);first();put(SHIP+104,-5200);unsafe95(i);no_action();
        after_pass();unsafe95(i);assert(!watch80());
    }
    after_pass();release();put(0x5a910,3);step(5);
    assert(check_flank(false) && !aft_views); // one selector has not changed
    put(0x645d8,3);step(1);
    assert(check_flank(false) && aft_views==1 && !ship_views);
    step(1);threat(54);assert(check_flank(false) && last_key==1);
    release();put(0x5a910,0);step(5);
    assert(check_flank(false) && glance==3); // second selector still aft
    put(0x645d8,0);step(1);
    assert(!check_flank(false) && !glance && !sight_ship);
    assert(!rear_checks && aft_views==1 && keys==2);
    delay_frames=49;scene80();assert(!glance && !roll_start && !motions);
}
static void hostile_check(unsigned power,unsigned front_shield,unsigned back_shield,unsigned show){
    setup();bank=power;fore=front_shield;aft=back_shield;flourishes=show;
    traffic95(-2200);put(0x695f4,SHIP);put(SHIP+144,OWN);put(SHIP+112,1);put(SHIP+176,1);
    run_since=elapsed-8;run_end=elapsed+142;
}
static void test_emergency(void){
    for(unsigned n=0;n<=14;n++)for(unsigned m=0;m<=3;m++){
        hostile_check(n,0,0,m);
        bool permit=!m || n>13;
        assert(check_flank(true)==permit && (glance==3)==permit && keys==permit);
        assert(!motions && run_since==elapsed-8 && run_end==elapsed+142);
    }
    hostile_check(22,0,0,3);last_damage=elapsed;assert(!check_flank(true) && !keys);
    hostile_check(26,0,0,3);last_damage=elapsed-24;assert(!check_flank(true) && !keys);
    hostile_check(26,0,0,3);last_damage=elapsed-25;assert(check_flank(true) && glance==3);
    hostile_check(27,0,0,3);last_damage=elapsed;assert(check_flank(true) && glance==3);
    hostile_check(22,0,0,0);last_damage=elapsed;assert(check_flank(true) && glance==3);
    hostile_check(22,0,1,3);last_damage=elapsed;assert(check_flank(true) && glance==3);
    hostile_check(1,0,1,3);assert(check_flank(true) && glance==3);
    hostile_check(1,1,0,3);assert(check_flank(true) && glance==3);
    hostile_check(14,0,0,3);assert(check_flank(true) && glance==3);
    release();put(0x5a910,3);put(0x645d8,3);step(2);
    assert(check_flank(true) && look_end==elapsed+18);
    bank=13;step(1);assert(check_flank(true) && last_key==1);
    release();put(0x5a910,0);step(2);assert(check_flank(true) && glance==3);
    put(0x645d8,0);step(1);assert(!check_flank(true) && !glance && !motions);
}
static void test_toggle(void){
    char response[8];
    setup();prime(400);scene80();assert(roll_start);
    assert(cmd("plain",response,sizeof response) && !roll_start && !victory_rolls);
    assert(cmd("show",response,sizeof response) && !last_win && roll_used);
    scene80();assert(!roll_start);
    after_pass();release();put(0x5a910,3);put(0x645d8,3);step(6);
    assert(check_flank(false) && aft_views==1);
    assert(cmd("plain",response,sizeof response) && !flourishes);
    assert(check_flank(false) && glance==3 && last_key==1);
    release();put(0x5a910,0);put(0x645d8,0);step(5);
    assert(!check_flank(false) && !glance);
}
int main(void){
    assert(!flourishes);
    test_roll();test_look();test_toggle();test_emergency();
    puts("PASS clean shooting, full roll, isolated aft traffic, two camera selectors and 24 interruption cases");
}
