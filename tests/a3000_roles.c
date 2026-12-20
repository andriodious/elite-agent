// SPDX-License-Identifier: GPL-3.0-only
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../presto/app/trio/pilot.c"
int main(void){
    static Arc io;
    hw=&io;result=waiting;char msg[8];
    assert(classic && !guard && !neural && active_role==CLASSIC && requested_role==CLASSIC);
    assert(!cmd("predict",msg,8) && !cmd("raid",msg,8) && !cmd("normalflight",msg,8));
    assert(!cmd("trader",msg,2));
    master_flight=true;front=13;ecm=energy=1;bank=100;fore=aft=26;
    state=APPROACH;score=6;route=7;
    assert(homeward());
    puts(status());
    assert(cmd("explorer",msg,8) && active_role==CLASSIC && route==7);
    puts(status());
    state=BUY;apply_role();assert(!route && defensive_role() && patrol_choice()==1);
    record_destination(1);assert(patrol_choice()==7);
    record_destination(7);assert(patrol_choice()==5);
    record_destination(5);assert(patrol_choice()==6);
    record_destination(6);assert(patrol_choice()==1);
    puts(status());
    assert(cmd("trader",msg,8));apply_role();assert(defensive_role() && patrol_choice()==1);
    puts(status());
    assert(cmd("mercenary",msg,8));apply_role();state=APPROACH;
    assert(!defensive_role() && !homeward());score=8;assert(homeward());
    score=6;fore=9;assert(homeward());fore=26;
    puts(status());
    assert(cmd("classic",msg,8));apply_role();assert(homeward() && active_role==CLASSIC);
    puts(status());
}
