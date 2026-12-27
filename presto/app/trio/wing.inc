// SPDX-License-Identifier: GPL-3.0-only
// Link the shared Interceptor controller from cplayer separately.
#include "../../../cplayer/wsp_pilot.h"
#include <math.h>
extern int g_wsp_net;
static bool scan_threats(bool acquire);
enum WingMode { WING_OFF, WING_CAMERA, WING_INTERCEPT, WING_CURIOUS, WING_STEER, WING_CAM_STEER };
static int wing_mode(void){return WING_INTERCEPT;}
static int wing_limit(int d,int m){return d>m?m:d< -m?-m:d;}
// Master rates are ~1/256 rad. Each Arc step is ~0.25 degrees. Match
// angle per update, factoring in the angular impulse left by mouse damping.
// Measured per motion update, 2*new - old = +/-4*mouse unless clipped
// or the packet missed the guest polling window.
// A positive roll input on the mouse subtracts from the guest accumulator.
static int wing_mouse(float rate,int residual){
    int steps=(int)lround(rate*(180.0*4/(256*M_PI)));
    int centre=steps*8+(steps?4:0);
    return wing_limit((int)lround((centre-residual)/4.0),60);
}
static int arc_pitch(void){return 4;}
static unsigned wing_tick;
static void wing_throttle(unsigned demand,int speed){
    // Arc uses the same mouse for throttle and trigger. Limit each tap to
    // six frames. Keep at least 17/54 forward speed and track unpaid brake
    // frames so restore_throttle() can resume full speed after the fight.
    if(held || elapsed-wing_tick<10)return;
    int goal=(int)demand;
    if(goal<17)goal=17;
    int delta=2*speed-goal;
    if(mag(delta)<4)return;
    unsigned key=delta>0?113:114;
    unsigned n=mag(delta)>6?6:mag(delta);
    unsigned room=delta>0?(brake_frames<37?37-brake_frames:0):brake_frames;
    if(n>room)n=room;
    if(!n)return;
    tap(key,n,0);
    if(held==key){
        if(delta>0){brake_frames+=n;brake_count++;}else brake_frames-=n;
        wing_tick=elapsed;
    }
}
#include "burst.inc"
static bool wing_control(int a,int b,int c,bool locked,bool steer_only){
    int mode=wing_mode();
    if(!mode || !master_flight || !classic ||
       guard || front!=13 || !energy || turn || witch || retreat || braked ||
       rejoining || dodging || breaking_off() || run_since || glance || invalid ||
       state!=APPROACH || !contact || fight.id!=contact || !fight.hp ||
       !bank || get(0x5a910) || get(0x645d8) || !(get(contact+56)&255) ||
       !(get(contact+176)&255) || (get(0x5a8f0)&255)!=1 || invalid)return false;

    int speed=(int)get(contact+24),own=(int)get(0x5a8f4);
    int roll_acc=(int)get(0x5a8e4),pitch_acc=(int)get(0x5a8ec);
    if(invalid || speed<0 || speed>48 || own<0 || own>27 ||
       roll_acc< -250 || roll_acc>250 || pitch_acc< -250 || pitch_acc>250)return false;
    if(!lease80(a,b,c,locked,steer_only))return false;
    // Target axis, in world units per Arc motion update, transformed
    // into the same three player axes as project_ship(). No own subtraction
    // here, because wsp_features() subtracts our forward velocity itself.
    int v[3];double u[3]={0};
    for(int i=0;i<3;i++){
        int axis=(int)get(contact+68+16*i);
        if(invalid || axis< -36044 || axis>36044)return false;
        v[i]=(axis*speed)>>14;
    }
    for(int i=0;i<3;i++)for(int j=0;j<3;j++){
        int q=(int)get(0x69560+60+i*16+j*4);
        if(invalid || q< -34000 || q>34000)return false;
        u[i]+=(q*v[j])/32768.0;
    }
    // Arc's laser sight has no BBC blueprint area. Use a proxy from
    // observed Arc lock offsets, then separately insist on Arc's fire gate.
    // Sticks reflect the measured residual velocity, not the last request.
    static wsp_in_t in;in=(wsp_in_t){a,b,c,u[0],u[1],u[2],2*own,42,
                 0,(int)(bank>104?255:bank*255/104),0,
                 128-wing_limit(roll_acc,127),128-wing_limit((4/arc_pitch())*pitch_acc,127),
                 1,0,0,0};
    g_wsp_net=(mode==WING_CAMERA || mode==WING_CAM_STEER)?1:2;
    // show.c show_danger() for a military laser in normal space.
    // The Arc ECM scan with acquire=false does not retarget the pilot.
    if(mode==WING_CURIOUS){
        bool danger=in.energy<128 || (!ecm && scan_threats(false));
        if(invalid)return false;
        g_wsp_net=danger?2:1;
    }
    wsp_out_t out=wsp_pilot(&in);
    int off=mag(a)+mag(b);
    if(!steer_only){
        bool cone=c>0 && (locked || (c<4000 && off<c/32+14));
        if(!held && out.fire && cone){
            unsigned burst=burst_frames(true);
            tap(112,burst,0);
            if(held==112){
                shots++;fight.bursts++;
            }
        }
        if(!locked && !cone)wing_throttle(out.speed,own);
    }
    int dx=-wing_mouse(-out.alpha,roll_acc),dy=wing_mouse(out.beta*arc_pitch(),pitch_acc);
    bool accepted=(!dx && !dy) || hw->mouse(dx,dy);
    (void)accepted;
    delay_frames=1;
    return true;
}
