// A3000: the normal flight step rotates the ship, then translates along
// its new forward column by (component * speed) ASR 14 (0x15958).
// Work in ship-list units per motion update, roughly two guest frames.
static unsigned match_tick,match_ship;
static bool pace(unsigned ship,int a,int b,int c,bool locked,int lead[2]){
    if(!master_flight || !classic || (front!=13 && front!=5) || !ecm || !energy ||
       turn || witch || invalid || breaking_off() || state!=APPROACH)return false;
    int off=mag(a)+mag(b);
    if(c<300 || c>4600 || off>c*2 || !((get(ship+56))&255))return false;
    unsigned speed=get(ship+24),kind=get(ship+108);
    if(invalid || speed<1 || speed>48 || !kind || kind>=49 || kind==44 || kind==47)return false;
    int velocity[3],view[3];
    for(int i=0;i<3;i++){
        int axis=(int)get(ship+68+16*i);
        if(invalid || axis< -36044 || axis>36044)return false;
        velocity[i]=(axis*(int)speed)>>14;
    }
    for(int i=0;i<3;i++){
        int dot=0;
        for(int j=0;j<3;j++){
            int q=(int)get(0x69560+60+i*16+j*4);
            if(invalid || q< -34000 || q>34000)return false;
            dot+=q*velocity[j];
        }
        view[i]=dot/32768;
    }
    if(view[2]<=0)return false; // keep established head-on and crossing policy
    int cap=c/14+4;
    if(!locked)for(int i=0;i<2;i++){
        // Add one motion update of steering lead near centre only.
        // The actual trigger still uses the present sight picture.
        int ahead=view[i]*(off>c/5?2:3);
        lead[i]=ahead>cap?cap:ahead< -cap?-cap:ahead;
    }
    // Keep the trigger free when the real sight is close. Never alter
    // steering waits, override a held control or brake on a stale sample.
    if(locked || held || off<c/20+23 || invalid)return true;
    if(match_ship!=ship){match_ship=ship;match_tick=elapsed;return false;}
    if(elapsed-match_tick<10)return true;
    // Measured cruise displacement ~54 units/update. Each button
    // frame changes that by about one. Aim to close gently at distance.
    int want=54-view[2]-(c-1150)/110;
    if(off>c/3)want+=4;
    if(want<0)want=0;
    if(want>22)want=22;
    int diff=want-(int)brake_frames;
    if(mag(diff)<4)return true;
    unsigned key=diff>0?113:114;
    unsigned n=mag(diff)>6?6:mag(diff);
    tap(key,n,0);
    if(held==key){
        match_tick=elapsed;
        if(diff>0){brake_frames+=n;brake_count++;}else brake_frames-=n;
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"PACE %u %u %d %d %u %u %u\n",elapsed,speed,view[2],c,key,n,brake_frames);
#endif
    }
    return true;
}
