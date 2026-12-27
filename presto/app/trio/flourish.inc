// SPDX-License-Identifier: GPL-3.0-only
// Optional cruise manoeuvres. Use guest keys and relative mouse controls only.
// Ordinary defence, steering, throttle and jump schedules always take priority.
#ifndef SHOW80
#define SHOW80 0
#endif
static unsigned flourishes=SHOW80,ship_views,victory_rolls;
static unsigned last_win,last_victim,previous_victim,win_pair,last_pack,first_win,traffic_ship,traffic_range,traffic_tick;
static unsigned sight_ship,sight_type,roll_start,quadrant,coast;
static int axes80[9],prior_c,prior_s;
static unsigned bad_angle;
static bool pass_used,roll_used;
static void reset_scene(void){
    last_win=last_victim=win_pair=last_pack=sight_ship=roll_start=0;
    first_win=previous_victim=traffic_ship=0;
    pass_used=roll_used=false;
}
// A scoring firing solution against a distinct attacker. Count each fight once,
// irrespective of the value of the award. Never carry wins across a reload.
static void win80(void){
    if(!(flourishes&2) || roll_used || state!=APPROACH || turn || witch ||
       !fight.locks || !fight.bursts || score<=fight.points || invalid)return;
    // Three separate scored engagements, with at least two simultaneous
    // attackers observed during this encounter. A single large award is insufficient.
    if(!first_win || elapsed-first_win>1200 || fight.id==last_victim || fight.id==previous_victim){
        first_win=elapsed;
        previous_victim=win_pair=0;
    }else{
        if(previous_victim && last_pack && elapsed-last_pack<=elapsed-first_win+300)win_pair=elapsed;
        previous_victim=last_victim;
    }
    last_win=elapsed;
    last_victim=fight.id;
#ifdef TRACE_ELITE_STORES
    fprintf(stderr,"WIN80 %u %u %u %u %u %u\n",frames,fight.id,fight.points,score,win_pair,last_pack);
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
struct Scene80 { unsigned ship,type,view,hostiles,range; bool close; };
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
        if(!hp || hp>10000)continue;
        if(target==0x69560 && mode==1){
            if(++s->hostiles>=2)return false;
            continue;
        }
        if(!basis)continue;
        int d[3];bool far=false;
        for(int j=0;j<3;j++){
            int v=(int)(get(p+72+16*j)-get(0x69560+72+16*j));
            if(v< -8500 || v>8500){far=true;break;}
            d[j]=v;
        }
        if(far)continue;
        int r=dot80(d,d);
        if(r<7000*7000)s->close=true;
        if(r<850*850)return false;
        if(r>5400*5400 || type>=49 || type==44 || type==47 || mode!=0 ||
           target==0x69560 || (sight_ship && (p!=sight_ship || type!=sight_type)))continue;
        int x=dot80(d,basis),y=mag(dot80(d,basis+3)),z=dot80(d,basis+6);
        int scale=sight_ship?2:3;
        unsigned cam=mag(x)*2>scale*mag(z) && mag(x)*2>scale*y ? (x<0?1:2) :
                     -z*2>scale*mag(x) && -z*2>scale*y ? 3:0;
        if(cam && (!s->ship || (unsigned)r<s->range)){
            s->type=type;s->view=cam;s->ship=p;s->range=r;
        }
    }
    return !node && !invalid && !s->hostiles;
}
static bool quiet80(void){
    return !turn && !braked && !witch && !contact && !brake_frames && !run_since &&
        !tail_ship && !retreat && !rejoining && !dodging && !lane_ship && !lane_side &&
        !rear_ship && !conserving && !invalid && bank>=100 && fore>=26 && aft>=26 &&
        elapsed-last_damage>=200 && age>=250 && age<38000;
}
static void finish80(bool done){
    if(done)victory_rolls++;
#ifdef TRACE_ELITE_STORES
    fprintf(stderr,"ROLLEND80 %u %u %u %u\n",frames,elapsed-roll_start,quadrant,done);
#endif
    roll_start=0;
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
    if(quadrant==3 && cs>0 && sn*2>-cs)dx=20;
    if(quadrant==3 && cs>0 && sn*14>=-cs)dx=0;
    if(!dx){
        if(++coast>=8){finish80(mag(sn)*10<cs);return;}
    }else if(!(dt%2)){
        coast=0;
        hw->mouse(dx,0);
    }
#ifdef TRACE_ELITE_STORES
    fprintf(stderr,"ROLL80 %u %u %d %d %d %d %d\n",frames,dt,cs,sn,forward,err,dx);
#else
    (void)forward;
#endif
}
// Called before the existing emergency logic. The camera's forward-return
// interlock is shared with escape views. Never suspend the pilot for a roll.
static void scene80(void){
    if(!roll_start && (!flourishes || pass_used || retries || roll_used))return;
    if(!quiet80()){
        if(roll_start)finish80(false);
        if((flourishes&2) && !roll_used && !turn && !invalid && contact && !(age%12)){
            struct Scene80 scan={0};
            survey80(&scan,0);
            if(!invalid && scan.hostiles>=2)last_pack=elapsed;
        }
        return;
    }
    if(glance || (held && held!=66)){
        if(roll_start)finish80(false);
        return;
    }
    // The celebration is earned on a productive leg. Preserve the
    // opening patrol and ignore fresh distractions during a firefight.
    bool ready=score>=banked+4 && win_pair && last_pack && elapsed-last_pack<2400 &&
               elapsed-last_win>=200 && elapsed-last_win<800 && !roll_used && (flourishes&2);
    bool look=(flourishes&1) && !pass_used && !roll_used &&
        (age>=1800 || (last_win && elapsed-last_win>=300)) && !retries;
    if(!roll_start && !look && !ready)return;
    if(!roll_start && (held || (delay_frames!=49 && delay_frames!=44)))return;
    int m[9];
    struct Scene80 scan={0};
    if(get(0x5a910) || get(0x645d8) || !basis80(m) || !survey80(&scan,m)){
        if(roll_start)finish80(false);
        return;
    }
    if(roll_start){
        if(!(flourishes&2) || scan.close)finish80(false);
        else roll80(m);
        return;
    }
    if(ready && !pass_used && !scan.close && !(int)get(0x5a8ec) && !(int)get(0x5a8e4) &&
       (get(0x5a8f0)&255)==1 && !invalid){
        prior_c=256;prior_s=0;bad_angle=0;
        roll_start=elapsed;roll_used=true;quadrant=coast=0;
        for(int i=0;i<9;i++)axes80[i]=m[i];
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"START80 %u %u %u %u %u %u %u\n",frames,age,elapsed-last_win,elapsed-last_pack,bank,fore,aft);
#endif
        roll80(m);
    }else if(look && scan.ship){
        // Confirm a receding ship over two samples before leaving the forward view.
        if(delay_frames==49){
            traffic_ship=scan.ship;traffic_range=scan.range;traffic_tick=elapsed;
            return;
        }
        if(traffic_ship!=scan.ship || elapsed-traffic_tick!=5 || scan.range<=traffic_range)return;
        pass_used=true;sight_ship=scan.ship;sight_type=scan.type;
        glance=scan.view;look_start=elapsed;look_retry=look_end=0;
        camera_key(glance==3?2:glance+2);
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"LOOK80 %u %u %u %u %u %u\n",frames,glance,sight_ship,sight_type,delay_frames,scan.range);
#endif
    }
}
static bool watch80(void){
    if(!(flourishes&1) || !quiet80() || delay_frames<9 || elapsed-look_start>=37)return false;
    struct Scene80 s={0};int m[9];
    return basis80(m) && survey80(&s,m) && s.ship && s.view==glance;
}
