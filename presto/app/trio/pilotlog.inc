// SPDX-License-Identifier: GPL-3.0-only
// Optional, core-0 frame only. The firmware selects the file, validates
// the native commander and binds its final CRC. No disc access here.
#include "reader/record.h"
_Static_assert(sizeof profit==sizeof ((Log*)0)->profit,"profit range");
_Static_assert(sizeof visits==sizeof ((Log*)0)->recent,"recent range");
_Static_assert(offsetof(Log,commander_crc)==16 && offsetof(Log,crc)==1020,"CRC fields");
_Static_assert(offsetof(Log,galaxy)==859 && offsetof(Log,charts)==860,"galaxy fields");
static Log plg;                         // PSRAM. Never put this on the stack.
#include "combatlog.inc"
static uint32_t plg_epoch,plg_ticket,plg_confirmed;
static bool plg_read,plg_enabled,plg_pending;
static const char *plg_status="Waiting";

// CPR1 occupies bytes 0..79. EXP1 means the one-time switch has already
// happened. A later pilot style selected by the user survives a restart.
enum { EXP_OFFSET=80 };
_Static_assert(sizeof plg.spare>=EXP_OFFSET+4,"exploration marker");
static bool explored_before(const Log *l){
    const U8 *p=l->spare+EXP_OFFSET;
    return p[0]=='E' && p[1]=='X' && p[2]=='P' && p[3]=='1';
}
static void stage_exploration(Log *l){
    if(l->points<ELITE_POINTS || current_chart!=1)return;
    if(!elite_handled)l->role=EXPLORER;
    U8 *p=l->spare+EXP_OFFSET;
    if(!p[0] && !p[1] && !p[2] && !p[3]){
        p[0]='E';p[1]='X';p[2]='P';p[3]='1';
    }
}
static void plg_disable(const char *why){
    plg_enabled=plg_pending=false;
    plg_status=why;
}
static void plg_cancel(void){
    if(plg_pending)plg_disable("Cancelled");
}
static bool plg_identity(const Log *l){
    const char *name="Jameson";
    for(unsigned i=0;i<8;i++)if(l->name[i]!=name[i])return false;
    return true;
}

// Called only after Elite loaded Jameson and entered a recognised session.
// Leave web choices and in-memory route planning alone on any failure.
// Game-over reloads stay in the same session and retain live choices.
static void plg_load(unsigned here,unsigned credits,unsigned points){
    if(plg_read)return;
    plg_read=true;
    const struct a3000_local_files_v1 *fs=a3000_local_files(hw);
    if(!fs || !hw->writable || !hw->jameson_file || !hw->jameson_reads){
        plg_disable("Unavailable");return;
    }
    plg_epoch=fs->mount_epoch;
    uint32_t r=fs->ReadLocalFile(A3000_FILE_PILOTLOG,plg_epoch,&plg,sizeof plg);
    if(r==A3000_FILE_SKIPPED){
        // Only the exact, preallocated NEW1 sentinel has this read status.
        // A missing file, corrupt log or unknown layout must never seed one.
        for(unsigned i=0;i<sizeof plg;i++)((uint8_t*)&plg)[i]=0;
        plg_enabled=true;plg_status="New";return;
    }
    if(r!=A3000_FILE_OK || !valid(&plg) || !plg_identity(&plg) ||
       plg.system!=here || plg.cash!=credits || plg.points!=points ||
       chart(&plg)!=current_chart || !here){
        plg_disable("Unavailable");return;
    }
    // Route selection is chart-one only. Earlier visits to other galaxies
    // remain displayable and do not count as returns on this chart.
    requested_role=(enum Personality)plg.role;
    fast_approach=plg.fast;quick=plg.quick;dock_tune=plg.tune;
    music_volume=plg.volume;auto_turbo=plg.boost && boost;
    visit_count=plg.count;gap=plg.gap;return_count=plg.returns;
    for(unsigned i=0;i<visit_count;i++){
        visit_charts[i]=visit_chart(&plg,i);visits[i]=recent_at(&plg,i);
    }
    for(unsigned i=0;i<sizeof profit/sizeof *profit;i++)profit[i]=plg.profit[i];
    combat_load(&plg);
    for(unsigned id=1;id<=CHART_SIZE;id++)
        if(plg.visited[(id-1)/8] & (1u<<((id-1)%8)))remember_stop(id);
    if(points>=ELITE_POINTS && explored_before(&plg)){
        elite_handled=true;
        apply_role();
    }
    confirmed_stop(here,points);
    plg_confirmed=plg.seq;plg_enabled=true;plg_status="Loaded";
}

// The return to Elite is gated exclusively by the existing native sequence.
// A ticket never extends that wait. Only the firmware may acknowledge a join.
static uint32_t plg_result_seq;
static void plg_commit(void){
    if(!plg_pending)return;
    const struct a3000_local_files_v1 *fs=a3000_local_files(hw);
    if(!fs || fs->mount_epoch!=plg_epoch){plg_disable("Stale");return;}
    plg_result_seq=sequence;
    uint32_t r=fs->CommitLocalFiles(plg_epoch,plg_ticket,&plg_result_seq);
    if(r==A3000_FILE_PENDING){plg_status="Pending";return;}
    if(r!=A3000_FILE_COMMITTED || plg_result_seq==sequence || plg_result_seq!=hw->save_seq){
        plg_disable(r==A3000_FILE_IO_ERROR?"SD error":r==A3000_FILE_STALE?"Stale":"Skipped");
        return;
    }
    plg_pending=false;plg_status="Committed";plg_confirmed=plg.seq;
}
static void plg_stage(void){
    if(!plg_enabled)return;
    const struct a3000_local_files_v1 *fs=a3000_local_files(hw);
    if(!fs || fs->mount_epoch!=plg_epoch || !hw->writable || hw->save_seq!=sequence){
        plg_disable("Stale");return;
    }
    if(saved_system<1 || saved_system>256 || current_chart<1 || current_chart>8 ||
       visit_count>VISIT_LIMIT || plg.seq==UINT32_MAX){
        plg_disable("Skipped");return;
    }
    Log *l=&plg;
    for(unsigned i=0;i<4;i++)l->magic[i]="PLG2"[i];
    for(unsigned i=0;i<sizeof l->name;i++)l->name[i]=i<7?"Jameson"[i]:0;
    l->commander_crc=0;l->seq++;
    l->points=saved_score;l->cash=saved_cash;l->system=saved_system;
    l->galaxy=current_chart;l->count=visit_count;
    for(unsigned i=0;i<VISIT_LIMIT;i++){
        l->charts[i]=i<visit_count?visit_charts[i]:0;
        l->recent[i]=i<visit_count?visits[i]:0;
    }
    unsigned bit=visit_bit(current_chart,saved_system);
    l->visited[bit/8]|=1u<<(bit%8);
    for(unsigned i=0;i<sizeof profit/sizeof *profit;i++)l->profit[i]=profit[i];
    l->gap=gap;l->returns=return_count;
    // Predict note_stop's post-save values without mutating live state.
    if(pending_stop==saved_system){
        unsigned gain=clean_arrival&&saved_cash>departure_cash?saved_cash-departure_cash:0;
        if(gain>65535)gain=65535;
        unsigned was=profit[saved_system];
        l->profit[saved_system]=gain&&was?(gain+was)/2:gain;
        if(planned_return){l->gap=0;l->returns++;}
        else if(l->gap<INTERVAL)l->gap++;
    }
    l->preferences=1;l->role=requested_role;l->fast=fast_approach;l->quick=quick;
    l->tune=dock_tune;l->volume=music_volume;l->boost=auto_turbo;
    stage_exploration(l);
    combat_stage(l);
    l->crc=digest32(l,offsetof(Log,crc));
    if(!valid(l) || fs->WriteLocalFile(A3000_FILE_PILOTLOG,plg_epoch,sequence,
                                      l,sizeof *l,&plg_ticket)!=A3000_FILE_OK){
        plg_disable("Skipped");return;
    }
    plg_pending=true;
    plg_commit();
}
