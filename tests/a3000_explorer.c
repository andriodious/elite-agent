// SPDX-License-Identifier: GPL-3.0-only
// Promote only after native save completion. Exercise a synthetic PilotLog
// through the same load callback used when reopening a saved commander.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../presto/app/trio/pilot.c"

static Log stored;
static uint32_t load_record(uint32_t id,uint32_t epoch,void *dst,uint32_t bytes){
    assert(id==A3000_FILE_PILOTLOG && epoch==7 && bytes==sizeof stored);
    memcpy(dst,&stored,bytes);
    return A3000_FILE_OK;
}
static uint32_t no_write(uint32_t id,uint32_t epoch,uint32_t seq,
                          const void *src,uint32_t bytes,uint32_t *ticket){
    assert(0 && "unexpected write");
    return A3000_FILE_IO_ERROR;
}
static uint32_t no_commit(uint32_t epoch,uint32_t ticket,uint32_t *seq){
    assert(0 && "unexpected commit");
    return A3000_FILE_IO_ERROR;
}
static void close_window(bool open){assert(!open);}
static uint8_t ram[1];
static const struct a3000_local_files_v1 fs={
    .size=sizeof fs,.version=1,.caps=A3000_PILOTLOG_V1,.mount_epoch=7,
    .ReadLocalFile=load_record,.WriteLocalFile=no_write,.CommitLocalFiles=no_commit
};
static Arc plugin_io={
    .size=sizeof plugin_io,.writable=1,.jameson_file=1,.jameson_reads=1,
    .base={.version=MACHINE_HOOK_VERSION,.model=MACHINE_MODEL_A3000,.ram=ram,.ram_size=sizeof ram},
    .local_files=&fs,.save_window=close_window
};

static void reset_coverage(void){
    memset(explored,0,sizeof explored);
    explored_count=planned_from=planned_hop=0;
    elite_handled=false;
    requested_role=active_role=CLASSIC;
    current_chart=1;
}
static void test_promotion(unsigned points,bool manual_request){
    reset_coverage();
    plugin_io.disc_crc=0x156d7bd6;
    plugin_io.mode13=0;
    plugin_io.save_seq=sequence=41;
    state=BUY;result=json;manual=invalid=false;reason=NULL;
    saving_step=7;saving_ticks=delay_frames=held=0;
    manual_save=manual_request;
    route=5;saved_system=167;saved_cash=5000;
    saved_score=score=points;banked=9799;
    // Live Elite, but still waiting for the desktop save.
    save_tick();
    assert(saving_step==7 && !elite_handled && active_role==CLASSIC && banked==9799);
    plugin_io.save_seq++;
    save_tick();
    assert(saving_step==8 && !elite_handled && active_role==CLASSIC && banked==9799);
    // Return through the desktop icon has already been clicked.
    plugin_io.mode13=1;saving_step=9;result=waiting;
    save_tick();
    assert(saving_step==9 && !elite_handled && banked==9799);
    result=json;save_tick();
    assert(banked==points && saving_step==0);
    assert(explored_count==1 && explored_at(167));
    if(manual_request)assert(state==HALT && manual && same(reason,"Saved"));
    else assert(state==READY && !manual && !reason);
    if(points<9800)assert(!elite_handled && active_role==CLASSIC && route==5);
    else {
        assert(elite_handled && active_role==EXPLORER && requested_role==EXPLORER && route==0);
        instruments=true;front=13;strcpy(json,"[]");
        assert(strstr(status(),"\"Systems visited\",\"1 / 256\"") && !strstr(status(),"Patrol from Riedquat"));
        assert(strstr(status(),"\"max\":9800,\"value\":9800"));
        char response[8];
        assert(cmd("trader",response,sizeof response));
        apply_role();
        confirmed_stop(2,points+1);
        assert(active_role==TRADER && requested_role==TRADER);
        assert(cmd("stop",response,sizeof response) && state==HALT && same(reason,"Manual"));
    }
}
static void test_routes(void){
    unsigned low=9999,high=0,total=0;
    for(unsigned origin=1;origin<=256;origin++){
        reset_coverage();
        unsigned here=origin,n=0;
        confirmed_stop(here,9800);
        while(explored_count<256){
            unsigned next=explore_hop(here);
            assert(next && next<=256 && next!=here && next==explore_hop(here));
            int x=(systems[next].x-systems[here].x)*4;
            int y=(systems[next].y-systems[here].y)*2;
            assert((x||y) && x*x+y*y<=4900 && home70[next]);
            assert(++n<1000);
            here=next;confirmed_stop(here,9800+n);
        }
        assert(!explore_hop(here) && active_role==EXPLORER);
        for(unsigned i=1;i<=256;i++)assert(explored_at(i));
        if(n<low)low=n;
        if(n>high)high=n;
        total+=n;
    }
    printf("PASS all 256 origins, 256 destinations per origin, %u to %u jumps, %u total, all in range\n",low,high,total);
}
static void restart(unsigned points){
    reset_coverage();
    plg_read=plg_enabled=false;
    plg_confirmed=0;
    stored.crc=digest32(&stored,offsetof(Log,crc));
    assert(valid(&stored));
    plg_load(stored.system,stored.cash,points);
}
static void test_restore(void){
    stored=(Log){.magic="PLG2",.name="Jameson",.preferences=1,.role=CLASSIC,
                 .galaxy=1,.seq=45,.cash=5000,.points=9800,.system=12};
    // An existing Elite log from before EXP1 must promote on first load.
    restart(9800);
    assert(plg_enabled && plg_confirmed==45 && same(plg_status,"Loaded"));
    assert(held==0 && elite_handled && active_role==EXPLORER && explored_at(12));
    // Once the marker is present, preserve subsequent user choices.
    stored.role=TRADER;
    stage_exploration(&stored);
    assert(explored_before(&stored));
    restart(9800);
    assert(plg_enabled && elite_handled && active_role==TRADER);
    restart(9799);
    assert(!plg_enabled && !plg_confirmed && !elite_handled);
}
int main(void){
    hw=&plugin_io;
    test_restore();
    test_promotion(9799,false);
    test_promotion(9800,false);
    test_promotion(9803,false);
    test_promotion(9800,true);
    reset_coverage();
    plugin_io.mode13=0;
    saving_step=7;saving_ticks=1400;manual=false;reason=NULL;
    banked=9799;score=saved_score=9801;
    save_tick();
    assert(!elite_handled && state==HALT && same(reason,"Save interrupted") && banked==9799);
    Log l={.points=9799,.role=CLASSIC};
    stage_exploration(&l);
    assert(!explored_before(&l) && l.role==CLASSIC);
    l.points=9800;
    stage_exploration(&l);
    assert(explored_before(&l) && l.role==EXPLORER && active_role==CLASSIC && !elite_handled);
    confirmed_stop(167,9800);l.role=TRADER;
    stage_exploration(&l);
    assert(explored_before(&l) && l.role==TRADER);
    reset_coverage();
    memcpy(&l.spare[80],"FUTR",4);
    stage_exploration(&l);
    assert(!memcmp(&l.spare[80],"FUTR",4));
    current_chart=2;
    confirmed_stop(1,9800);
    assert(!elite_handled && !explored_count && !explore_hop(1));
    puts("PASS Explorer load, 9799/9800/9803, live/pending/interrupted, manual save and stop, style override and marker");
    test_routes();
}
