// SPDX-License-Identifier: GPL-3.0-only
// Only sampled from a verified military target. One opportunity per
// acquisition of the game's sight, not one per frame of a held lock.
struct Run69 {
    unsigned id,kind,speed,range,start,progress,hp,points,locks,bursts,passes,until;
    bool lock;
    int pitch;
};
static struct Run69 fight;
static unsigned attacks69,failed69;
static struct Run69 last69;
static const char *exit69;
static char *number(char *,unsigned);
static void (*log_chase)(const char *);
static unsigned distance69(unsigned n){
    unsigned r=0;
    for(unsigned b=1u<<30;b;b>>=2){
        if(n>=r+b){n-=r+b;r=(r>>1)+b;}else r>>=1;
    }
    return r;
}
static void win80(void);
static void end69(const char *why){
    if(!fight.id)return;
    win80();
    unsigned duration=elapsed-fight.start;
    if(score==fight.points && duration>=50){
        failed69++;
        if(log_chase){
            // Eight entries in the firmware ring, at most 95 characters each.
            static char line[128];
            char *p=number(append(line,"T"),fight.kind);
            p=number(append(p," v"),fight.speed);
            p=number(append(p," r"),fight.range);
            p=number(append(p," s"),duration/50);
            p=number(append(p," locks "),fight.locks);
            p=number(append(p," bursts "),fight.bursts);
            p=number(append(p," passes "),fight.passes);
            *append(append(p," "),why)=0;
            log_chase(line);
        }
        last69=fight;last69.start=duration;exit69=why;
    }
#ifdef TRACE_ELITE_STORES
    fprintf(stderr,"END69 %u %u %u %u %u %u %u %u %u %s\n",fight.kind,fight.speed,fight.range,duration,fight.locks,fight.bursts,fight.passes,fight.points,score,why);
#endif
    fight.id=0;
}
static bool manoeuvre69(int a,int b,int c,bool lock){
    unsigned kind=get(contact+108),hp=get(contact+116),speed=get(contact+24);
    if(invalid||!kind||kind>=49||kind==44||kind==47||hp>10000){
        end69("Contact lost");return false;
    }
    if(fight.id!=contact||fight.kind!=kind){
        end69("Target changed");
        fight.id=contact;fight.kind=kind;fight.hp=hp;fight.points=score;
        fight.start=fight.progress=fight.until=elapsed;
        fight.locks=fight.bursts=fight.passes=0;fight.lock=false;fight.pitch=0;
    }
    if(lock&&!fight.lock)fight.locks++;
    fight.lock=lock;
    fight.speed=speed;
    unsigned d2=(unsigned)a*a+(unsigned)b*b+(unsigned)c*c;
    fight.range=distance69(d2);
    if(hp<fight.hp||lock){fight.until=elapsed;if(hp<fight.hp)fight.progress=elapsed;}
    fight.hp=hp;
    // Do not disturb a firing opportunity, a collision turn, an inbound
    // approach or a close pass. Re-establish separation before another run.
    if(turn||witch||retreat||braked||breaking_off()||bank<64||!fore||!aft||
       lock||fight.range<650||fight.range>3600||c<300||mag(a)+mag(b)<c/12+24){
        fight.until=elapsed;return false;
    }
    if(!held && elapsed-fight.progress>=400 && fight.passes<2){
        fight.progress=elapsed;fight.passes++;attacks69++;
        fight.pitch=b>=0?-48:48;
        fight.until=elapsed+12;
        if(brake_frames<32){
            tap(113,32-brake_frames,0);
            if(held==113){brake_frames=32;brake_count++;delay_frames=0;}
        }
    }
    if((int)(fight.until-elapsed)<=0)return false;
    hw->mouse(0,fight.pitch);delay_frames=1;return true;
}
