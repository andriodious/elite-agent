// SPDX-License-Identifier: GPL-3.0-only
// Local-chart retry boundaries. No real commander, ROM or disc required.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../presto/app/trio/pilot.c"

enum { LARAIS=179, LEGEES=33, LAEDEN=226, TEAATIS=17 };
static unsigned ram[0x70000/4],clicks,opens;
static bool read_byte(uint32_t a,uint8_t *out){
    assert(a<sizeof ram);
    *out=ram[a/4]>>(8*(a%4));
    return true;
}
static void key(int row,int col,bool down){
    assert(row==0 && col==6); // F6 only, no launch or save.
    if(down)opens++;
}
static bool button(unsigned code,bool down){
    assert(code==112);
    if(down)clicks++;
    return true;
}
static uint32_t fail_read(uint32_t id,uint32_t epoch,void *dst,uint32_t bytes){
    assert(0);return A3000_FILE_IO_ERROR;
}
static uint32_t fail_write(uint32_t id,uint32_t epoch,uint32_t seq,
                           const void *src,uint32_t bytes,uint32_t *ticket){
    assert(0);return A3000_FILE_IO_ERROR;
}
static uint32_t fail_commit(uint32_t epoch,uint32_t ticket,uint32_t *seq){
    assert(0);return A3000_FILE_IO_ERROR;
}
static const struct a3000_local_files_v1 fs={
    .size=sizeof fs,.version=1,.caps=A3000_PILOTLOG_V1,.mount_epoch=7,
    .ReadLocalFile=fail_read,.WriteLocalFile=fail_write,.CommitLocalFiles=fail_commit
};
static Arc io={
    .size=sizeof io,.read_byte=read_byte,.writable=1,.button=button,.local_files=&fs,
    .base={.model=MACHINE_MODEL_A3000,.version=MACHINE_HOOK_VERSION,.key=key,
           .ram=(uint8_t*)ram,.ram_size=sizeof ram}
};
static void select_star(unsigned id,unsigned distance){
    ram[0x6526c/4]=4*systems[id].x;
    ram[0x65270/4]=2*systems[id].y;
    ram[0x65288/4]=distance;
}
static void setup(unsigned here,unsigned distance){
    hw=&io;
    memcpy(&ram[0x5a698/4],"Jameson",8);
    ram[0x65274/4]=4*systems[here].x;
    ram[0x65278/4]=2*systems[here].y;
    plg.system=here;plg_epoch=7;plg.seq=plg_confirmed=2357;
    plg.points=score=banked=9914;
    active_role=requested_role=EXPLORER;current_chart=1;
    instruments=plg_enabled=true;io.writable=1;
    plg_pending=invalid=manual=window_open=false;
    held=saving_step=opens=clicks=chart_retries=0;
    open_chart();assert(held==6 && release());
    io.x=160+4*(systems[LEGEES].x-systems[here].x);
    io.y=94+2*(systems[LEGEES].y-systems[here].y);
    select_chart(here,LEGEES,70);
    assert(state==VERIFY && held==112 && clicks==1 && opens==1 && release());
    assert(chart_from==here && chart_to==LEGEES && !chart_miss);
    select_star(LAEDEN,distance);
}
static void recover(unsigned here,unsigned first,unsigned corrected,int x,int y){
    setup(here,first);
    assert(!confirmed_course(here,LEGEES,LAEDEN,70));
    assert(retry_chart(here,LEGEES,LAEDEN,70));
    assert(state==CHART && held==6 && chart_retries==1 && release());
    assert(io.x==x && io.y==y+2);
    io.y=y;
    select_chart(here,LEGEES,70);
    assert(state==VERIFY && held==112 && clicks==2 && opens==2 && release());
    assert(!retry_chart(here,LEGEES,LAEDEN,70));  // never a third click
    assert(!confirmed_course(here,LEGEES,LAEDEN,70));
    select_star(LEGEES,first);
    assert(!confirmed_course(here,LEGEES,LEGEES,70)); // stale guest distance
    select_star(LEGEES,corrected);
    assert(confirmed_course(here,LEGEES,LEGEES,70));
    plg_pending=true;
    assert(!confirmed_course(here,LEGEES,LEGEES,70));
    plg_pending=false;
    assert(!confirmed_course(here,LAEDEN,LAEDEN,70));
    assert(!confirmed_course(here,LEGEES,LEGEES,69));
    assert(plg_confirmed==2357 && banked==9914);
    open_chart();assert(!chart_miss && !chart_to && !chart_from && release());
}
int main(void){
    recover(LARAIS,69,68,100,126);
    recover(LAEDEN,0,2,160,90);
    recover(TEAATIS,32,30,160,122);
    setup(LARAIS,69);
    assert(!retry_chart(LARAIS,LEGEES,LAEDEN,69));
    assert(!retry_chart(LARAIS,LEGEES,0,70));
    assert(!retry_chart(LARAIS,LAEDEN,LEGEES,70));
    assert(!retry_chart(TEAATIS,LEGEES,LAEDEN,70));
    select_star(TEAATIS,60);
    assert(!retry_chart(LARAIS,LEGEES,TEAATIS,70));
    select_star(LEGEES,68);
    assert(confirmed_course(LARAIS,LEGEES,LEGEES,70));
    assert(!retry_chart(LARAIS,LEGEES,LEGEES,70));
#define REJECT(condition) do { \
    setup(LARAIS,69);condition; \
    assert(!retry_chart(LARAIS,LEGEES,LAEDEN,70)); \
    assert(clicks==1 && opens==1 && !chart_miss && !chart_retries); \
} while(0)
    REJECT(manual=true);
    REJECT(invalid=true);
    REJECT(held=112);
    REJECT(window_open=true);
    REJECT(saving_step=1);
    REJECT(plg_pending=true);
    REJECT(plg_enabled=false);
    REJECT(plg_epoch++);
    REJECT(plg_confirmed--);
    REJECT(plg.system=TEAATIS);
    REJECT(plg.points--);
    REJECT(score++);
    REJECT(io.writable=0);
    REJECT(instruments=false);
    REJECT(active_role=CLASSIC);
    REJECT(current_chart=2);
    REJECT(ram[0x5a698/4]=0);
    REJECT(ram[0x65274/4]++);
    REJECT(ram[0x65270/4]--);
    REJECT(ram[0x65288/4]=0);
    REJECT(ram[0x65288/4]=68);
    REJECT(ram[0x65288/4]=71);
    puts("PASS chart correction from three origins, one retry, stale data, log and save guards");
}
