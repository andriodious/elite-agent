// SPDX-License-Identifier: GPL-3.0-only
// Optional cruise manoeuvres. Use guest keys and relative mouse controls only.
// Ordinary defence, steering, throttle and jump schedules always take priority.
#ifndef SHOW80
#define SHOW80 0
#endif
static unsigned flourishes=SHOW80,ship_views,victory_rolls;
static unsigned last_win,win_score,traffic_ship,traffic_range,traffic_tick,clear_tick;
static unsigned sight_ship,sight_type,roll_start,quadrant,coast;
static int axes80[9],prior_c,prior_s;
static unsigned bad_angle;
static bool pass_used,roll_used,clean_finish;
static unsigned traffic_type,traffic_view,aft_views;
static void clear_awards(void){
    last_win=win_score=traffic_ship=traffic_tick=clear_tick=0;
    clean_finish=false;
}
static void reset_scene(void){
    clear_awards();
    sight_ship=roll_start=0;
    pass_used=roll_used=false;
}
// Keep a productive run safe. Never start a display after an emergency exit.
// This gate applies only to optional moves. Escape views remain independent.
static bool low_stakes(void){
    return !escaped_leg && !retries && score>=banked && score-banked<=2;
}
static void win80(void){
    if(!flourishes || pass_used || roll_used || !low_stakes() || state!=APPROACH ||
       turn || witch || !fight.id || !fight.locks || !fight.bursts ||
       fight.points<banked || score<=fight.points || invalid)return;
    // A quick, accurate finish earns a roll even against a lone opponent.
    // One sight acquisition, one or two bursts, no second pass, at most 3 s.
    clean_finish=fight.locks==1 && fight.bursts<=2 && !fight.passes &&
                 elapsed-fight.start<=150;
    last_win=elapsed;
    win_score=score;
#ifdef TRACE_ELITE_STORES
    fprintf(stderr,"WIN80 %u %u %u %u %u %u\n",frames,fight.id,fight.points,score,clean_finish,score-banked);
#endif
}
static int dot80(const int *a,const int *b){
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
static bool basis80(int *a){
    for(int i=0;i<9;i++)a[i]=(int)get(0x6959c+(i/3)*16+(i%3)*4);
    if(invalid || !flight_basis(a))return false;
    for(int i=0;i<9;i++)a[i]/=64;
    return true;
}
struct Scene80 { unsigned ship,type,view,range; unsigned nearby; };
// Reject ambiguous object lists. For a glance, project neutral traffic into
// the ship's physical axes, never into the selected camera's axes.
static bool survey80(struct Scene80 *s,int *basis){
    unsigned node=get(0x5adcc);
    for(int i=0;node && i<32;i++){
        if(node<0x6a000 || node>0x7fff4 || (node&3) || invalid)return false;
        unsigned p=get(node+8);
        node=get(node);
        if(p<0x6a000 || p>0x7ff00 || (p&3))return false;
        unsigned type=get(p+108);
        if(!type || type>54 || p==0x69560)continue;
        unsigned target=get(p+144),hp=get(p+116),mode=get(p+112);
        if(type==54 && target==0x69560)return false;
        if(hp>10000)return false;
        if(!hp)continue;
        if(target==0x69560 && mode==1)return false;
        int d[3];bool far=false;
        for(int j=0;j<3;j++){
            int v=(int)(get(p+72+16*j)-get(0x69560+72+16*j));
            if(v< -8500 || v>8500){far=true;break;}
            d[j]=v;
        }
        if(far)continue;
        int r=dot80(d,d);
        // Reserve extra room ahead of the Cobra for a full turn.
        if(r<8400*8400)s->nearby++;
        if(r<850*850)return false;
        // Only acquire in the inner region. An identified, departing
        // ship can stay in view out to the edge of the clear area.
        if((sight_ship?r>=8400*8400:r>7000*7000) || type>=49 || type==44 || type==47 || mode!=0 ||
           target==0x69560 || (sight_ship && (p!=sight_ship || type!=sight_type)))continue;
        int x=dot80(d,basis),y=mag(dot80(d,basis+3)),z=dot80(d,basis+6);
        int scale=sight_ship?2:3;
        // Require a real target in the rear field of view. A small angular
        // margin on entry stops a passing ship flickering across the edge.
        if(-z*2<=scale*mag(x) || -z*2<=scale*y)continue;
        if(!s->ship || (unsigned)r<s->range){
            s->type=type;s->view=3;s->ship=p;s->range=r;
        }
    }
    return !node && !invalid;
}
static bool quiet80(void){
    return state==APPROACH && !manual && !saving_step && low_stakes() && !turn &&
        !braked && !witch && !contact && !brake_frames && !run_since &&
        !tail_ship && !retreat && !rejoining && !dodging && !lane_ship && !lane_side &&
        !rear_ship && !conserving && !invalid && bank>=104 && fore>=26 && aft>=26 &&
        elapsed-last_damage>=200 && age>=250 && age<38000;
}
static void finish80(bool done){
    if(done)victory_rolls++;
#ifdef TRACE_ELITE_STORES
    fprintf(stderr,"ROLLEND80 %u %u %u %u\n",frames,elapsed-roll_start,quadrant,done);
#endif
    roll_start=0;
}
static void yield_to_guide(void){
    if(roll_start)finish80(false);
}
static void roll80(const int *m){
    int cs=dot80(axes80,m)+dot80(axes80+3,m+3);
    int sn=dot80(axes80+3,m)-dot80(axes80,m+3);
    int forward=dot80(axes80+6,m+6);
    unsigned dt=elapsed-roll_start;
    // Bound heading drift, not just the roll angle. All vector components Q9.
    int err=0;
    for(int i=6;i<9;i++){int a=axes80[i]-m[i];err+=a*a;}
    if(err>38*38 || dt>=125 || (held && held!=66)){finish80(false);return;}
    // A guest graphics update can transiently reuse the roll axes.
    // Ignore a step beyond 30 degrees and coast. Two bad samples abort.
    int c=cs/2048,s=sn/2048;
    if(c*prior_c+s*prior_s<=0 || mag(c*prior_s-s*prior_c)*7>4*(c*prior_c+s*prior_s)){
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"GLITCH80 %u %u %d %d\n",frames,dt,cs,sn);
#endif
        if(++bad_angle>=2)finish80(false);
        return;
    }
    prior_c=c;prior_s=s;bad_angle=0;
    if(!quadrant && sn>0 && cs<=0)quadrant=1;
    if(quadrant==1 && sn<=0 && cs<0)quadrant=2;
    if(quadrant==2 && cs>=0 && sn<0)quadrant=3;
    int dx=58;
    if(quadrant==3 && cs>0 && sn*2>-cs)dx=14;
    if(quadrant==3 && cs>0 && sn*14>=-cs)dx=0;
    if(!dx){
        if(++coast>=8){finish80(mag(sn)*10<cs);return;}
    }else if(!(dt%2)){
        coast=0;
        if(!hw->mouse(dx,0)){finish80(false);return;}
    }
#ifdef TRACE_ELITE_STORES
    fprintf(stderr,"ROLL80 %u %u %d %d %d %d %d\n",frames,dt,cs,sn,forward,err,dx);
#else
    (void)forward;
#endif
}
// The first traffic scan and the roll cannot be active together.
// Compare actual attitude across scans, including roll about the nose.
// Sum the three Q9 axis differences. A 1.5 degree turn is about 360.
static bool steady_view80(const int *m){
    int change=0;
    for(int i=0;i<9;i++){
        int a=axes80[i]-m[i];
        change+=a*a;
    }
    return change<=360;
}
// Called before the existing emergency logic. The camera's forward-return
// interlock is shared with escape views. Never suspend the pilot for a roll.
static void scene80(void){
    if(!roll_start && (!flourishes || pass_used || retries || roll_used))return;
    if(!quiet80() || glance || (held && held!=66)){
        clear_tick=traffic_tick=0;
        if(roll_start)finish80(false);
        return;
    }
    // The final scoring engagement must still account for the live score.
    // Wait at most 24 seconds for a safe opening and make one move per leg.
    unsigned since=elapsed-last_win;
    bool recent=last_win && score==win_score && score>banked && since<1200;
    // After a second point, give the scanner ten seconds before
    // considering a roll. The original 24-second expiry still applies.
    unsigned settle=score-banked==2?500:200;
    // If the shot drew return fire, require a fresh ten seconds of
    // peace before testing alignment again. Keep the original expiry.
    bool ready=(flourishes&2) && clean_finish && recent && since>=settle &&
               (elapsed-last_damage>since || elapsed-last_damage>=500);
    // Check passing traffic only with no outstanding score.
    // Banked points have priority. A good shot keeps its roll opportunity.
    bool look=(flourishes&1) && score==banked && age>=600;
    if(!roll_start && !look && !ready)return;
    // Sample at J release and one guest motion update later. An odd
    // delay keeps the next guidance update between roll inputs.
    if(!roll_start && (held || (delay_frames!=49 && delay_frames!=44 &&
       !(ready && delay_frames==47))))return;
    int m[9];
    struct Scene80 scan={0};
    if(get(0x5a910) || get(0x645d8) || !basis80(m) || !survey80(&scan,m)){
        if(roll_start)finish80(false);
        return;
    }
    if(roll_start){
        if(!(flourishes&2) || scan.nearby)finish80(false);
        else roll80(m);
        return;
    }
    // Confirm a settled mouse, clear air and forward cockpit twice, using
    // two ticks apart. Never stall the navigator.
    bool settled=ready && aligned_jump && !scan.nearby && !get(0x5a8ec) && !get(0x5a8e4) &&
                 (get(0x5a8f0)&255)==1 && !invalid;
#ifdef TRACE_ELITE_STORES
    if(ready)fprintf(stderr,"QA95 %u %u %u %u %u %u %u\n",frames,delay_frames,aligned_jump,scan.nearby,settled,clear_tick,score-banked);
#endif
    if(delay_frames==49)clear_tick=settled?elapsed:0;
    if(settled && delay_frames==47 && clear_tick && elapsed-clear_tick==2){
        if(boost)boost(false);
        prior_c=256;prior_s=0;bad_angle=0;
        roll_start=elapsed;roll_used=true;quadrant=coast=0;
        for(int i=0;i<9;i++)axes80[i]=m[i];
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"START80 %u %u %u %u %u %u %u\n",frames,age,elapsed-last_win,score-banked,bank,fore,aft);
#endif
        roll80(m);
    }else if(look && delay_frames!=47 && !invalid){
        // Check one receding neutral ship twice. A second ship cancels the look.
        // Keep looking ahead until the departing ship has cleared the
        // inner half of the traffic buffer on both observations.
        if(scan.nearby!=1 || !scan.ship || scan.view!=3 || scan.range<4200*4200){
            traffic_tick=0;
            return;
        }
        if(delay_frames==49){
            for(int i=0;i<9;i++)axes80[i]=m[i];
            traffic_ship=scan.ship;traffic_type=scan.type;traffic_view=scan.view;
            traffic_range=scan.range;traffic_tick=elapsed;
            return;
        }
        if(!traffic_tick || elapsed-traffic_tick!=5 || traffic_ship!=scan.ship || traffic_type!=scan.type ||
           traffic_view!=scan.view || scan.range<=traffic_range || !steady_view80(m))return;
        traffic_range=scan.range;
        pass_used=true;sight_ship=scan.ship;sight_type=scan.type;
        glance=3;look_start=elapsed;look_retry=look_end=0;
        if(boost)boost(false);
        camera_key(2);
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"LOOK80 %u %u %u %u %u %u\n",frames,glance,sight_ship,sight_type,delay_frames,scan.range);
#endif
    }
}
static bool watch80(void){
    if(held && held!=(glance==3?2:glance+2))return false;
    if(!(flourishes&1) || !quiet80() || delay_frames<9 || elapsed-look_start>=37)return false;
    struct Scene80 s={0};int m[9];
    if(!basis80(m) || !survey80(&s,m))return false;
    if(score!=banked || !steady_view80(m))return false;
    if(s.nearby!=1 || !s.ship || s.view!=glance || s.range<traffic_range)return false;
    traffic_range=s.range;
    return true;
}
