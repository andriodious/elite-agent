// SPDX-License-Identifier: GPL-3.0-only
// The ship axes stay fixed when the cockpit camera changes. Never use
// the forward laser sight until both guest view selectors are back at 0.
static unsigned run_since,run_end,last_run,runs,rear_checks,side_checks;
static unsigned glance,look_start,look_end,look_retry,last_look;
static int run_sign;
// One outcome per flight, even if repeated low energy triggers several runs.
static bool escaped_leg;
static unsigned run_saved,run_lost,lost_points;
static void resolve_run(bool saved){
    if(!saved && score>banked)lost_points+=score-banked;
    if(!escaped_leg)return;
    if(saved)run_saved++;else run_lost++;
    escaped_leg=false;
}
static void reset_scene(void);
static void clear_run(void){
    reset_scene();
    run_since=run_end=last_run=glance=last_look=0;
}
static void camera_key(unsigned key){
    unsigned old=delay_frames;
    tap(key,5,0);
    delay_frames=old;
}
#include "flourish.inc"
static bool withdrawing(void){
    if(!master_flight || !classic || front!=13 || witch || turn || braked ||
       invalid || !bank || !age || lane_side || retreat || rejoining)return false;
    // One short lateral break. Leave emergency withdrawal available immediately.
    static unsigned next_break79;
    if(!run_since && (!next_break79 || (int)(elapsed-next_break79)>=0) &&
       !held && !glance && (fore || aft) && danger79() && !locked53() && !invalid){
        next_break79=elapsed+60;
        anticipations79++;
        int sign=fore<aft?-1:1;
        hw->mouse(sign*42,sign*52);
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"EARLY79 %u %u %u %u\n",frames,bank,fore,aft);
#endif
        return true;
    }
    if(!run_since && bank<=60 && (fore<10 || aft<10) && elapsed-last_damage<36 &&
       (contact || fore==0 || aft==0) && (!last_run || elapsed-last_run>=100)){
        run_since=elapsed;run_end=elapsed+150;runs++;escaped_leg=true;
        run_sign=fore<aft?-1:1;
        tail_ship=tail_pending=tracking=0;
        end69("Withdrawing");
    }
    if(!run_since)return false;
    unsigned dt=elapsed-run_since;
    if((int)(elapsed-run_end)>=0 || (dt>=45 && bank>=68 && elapsed-last_damage>32)){
        run_since=0;last_run=elapsed;contact=tracking=0;
        intercept_sample.ship=0;
        return false;
    }
    if(boost)boost(false);
    if(held==112 || held==113){if(!release())return true;delay_frames=0;}
    if(!held && brake_frames)restore_throttle();
    if(!held && dt<2){tap(114,24,0);delay_frames=0;}
    // A short jink across fire, then extend. Do not loop back into the pack.
    if(!(dt%3)){
        unsigned slice=dt%50;
        if(slice<9)hw->mouse(run_sign*42,run_sign*52);
        else if(slice<18)hw->mouse(-run_sign*32,0);
        else if(slice==30 && elapsed-last_damage<=12)run_sign=-run_sign;
    }
    return true;
}
// With displays enabled, reserve the last eighth of the energy bank for
// a forward escape if both shields are gone. Never change escape steering.
static bool emergency_forward(void){
    // At a quarter bank or below, also keep the nose in view for half
    // a second after a hit. Both shields must be empty in either case.
    return flourishes && !fore && !aft &&
        (bank<=13 || (bank<=26 && elapsed-last_damage<25));
}
static bool check_flank(bool running){
    if(glance){
        bool passing=sight_ship!=0;
        unsigned actual=get(0x5a910),other=get(0x645d8);
        if(invalid)return true;
        if(!look_retry && actual==glance && other==glance && !look_end){
            // Keep tactical timing. A quiet cruise look may use twelve more ticks.
            look_end=elapsed+(passing?30:18);
            if(passing){
                if(glance==3)aft_views++;else ship_views++;
#ifdef TRACE_ELITE_STORES
                fprintf(stderr,"VIEW80 %u %u %u %u\n",frames,actual,other,delay_frames);
#endif
            }else if(glance==3)rear_checks++;
            else side_checks++;
        }
        if(!look_retry && passing && !running && (!look_end || elapsed<look_end) && watch80()){
            if(delay_frames)delay_frames--;
            return true;
        }
        if(!look_retry && !passing && running && !emergency_forward() && elapsed-look_start<32 && (!look_end || elapsed<look_end))return true;
        if(!held && !actual && !other && look_retry){
            if(passing){
#ifdef TRACE_ELITE_STORES
                fprintf(stderr,"FORWARD80 %u %u %u %u %u\n",frames,actual,other,elapsed-look_start,delay_frames);
#endif
                sight_ship=0;
            }else last_look=elapsed;
            glance=0;return false;
        }
        if(!held && (!look_retry || elapsed-look_retry>=12)){
            if(elapsed-look_start>100){stop("Check forward view");return true;}
            camera_key(1);look_retry=elapsed;
        }
        if(passing && delay_frames)delay_frames--;
        return true;
    }
    if(!running || emergency_forward() || held || invalid || (last_look && elapsed-last_look<95) ||
       elapsed-run_since>105 || elapsed%4 || get(0x5a910) || get(0x645d8) || invalid)return false;
    unsigned ship=get(0x695f4);
    int v[3];
    if(!position(ship,v) || !get(ship+116) || !(get(ship+176)&255) || invalid)return false;
    unsigned type=get(ship+108);
    if(!type || type>=49 || type==44 || type==47 || invalid)return false;
    int x=mag(v[0]),y=mag(v[1]),z=mag(v[2]);
    if(x+y+z>6500 || x+y+z<350)return false;
    if(v[2]<0 && z>x && z>y)glance=3;
    else if(x>z && x>y)glance=v[0]<0?1:2;
    if(!glance)return false;
    look_start=elapsed;look_retry=look_end=0;
    camera_key(glance==3?2:glance+2);
    return true;
}
