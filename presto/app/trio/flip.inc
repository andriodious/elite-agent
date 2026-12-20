#define FLIP_BRAKE 32
// A new aft hit can be actionable well before the old three-hit threshold.
// Require a live armed hostile behind us. Prefer the guest's last attacker.
static unsigned tail_ship,tail_start,tail_pending,tail_kind;
static int tail_sign;
static unsigned inbound_until;
static bool inbound_room(void){
    if(turn!=1 || braked || retreat || rejoining || dodging || lane_ship || rear_ship)return false;
    int x=(int)get(0x646f4),y=(int)get(0x646f8),z=(int)get(0x646fc);
    if(invalid||x< -4000000||x>4000000||y< -4000000||y>4000000||z< -4000000||z>4000000)return false;
    return mag(x)+mag(y)+mag(225000-z)>35000;
}
static bool inbound_fight(void){
    return turn==1 && !braked && (int)(inbound_until-elapsed)>0 && inbound_room();
}
static bool aft_ship(unsigned p,int v[3]){
    if(!p || !position(p,v) || invalid || v[2]>=0 || v[2]<-5200)return false;
    unsigned type=get(p+108);
    return type && type<49 && type!=44 && type!=47 && (get(p+176)&255) && !invalid;
}
static unsigned find_tail(void){
    int v[3];unsigned p=get(0x695f4);
    if(aft_ship(p,v))return p;
    unsigned best=0,near=5200,node=get(0x5adcc);
    for(unsigned i=0;i<32 && node && !invalid;i++){
        if(node<0x6a000 || node>0x7fff4 || (node&3))break;
        p=get(node+8);node=get(node);
        if(!aft_ship(p,v))continue;
        unsigned d=mag(v[0])+mag(v[1])+mag(v[2]);
        if(d<near){near=d;best=p;}
    }
    return invalid?0:best;
}
static bool reverse_turn(bool hit){
    if((turn && !inbound_room()) || witch || !energy || !ecm || front!=13 || invalid){
        tail_ship=tail_pending=0;return false;
    }
    if(!tail_ship && hit && elapsed-tail_start>=70){
        tail_ship=find_tail();
        if(tail_ship){
            tail_start=elapsed;tail_kind=get(tail_ship+108);tail_sign=0;
            rear_start=elapsed;rear_returned=true;rear_count++;
            contact=tail_ship;
            if(turn==1)inbound_until=elapsed+220;
            if(!held)delay_frames=0;
        }
    }
    if(!tail_ship)return false;
    unsigned dt=elapsed-tail_start;
    int v[3];
    if(dt>=84 || !position(tail_ship,v) || get(tail_ship+108)!=tail_kind || invalid){
        tail_ship=0;return false;
    }
    contact=tail_ship;
#ifdef TRACE_ELITE_STORES
    fprintf(stderr,"FLIP %u %u %u %d %d %d %u %u\n",frames,tail_ship,dt,v[0],v[1],v[2],brake_frames,held);
    if(!dt && turn)fprintf(stderr,"INBOUND %u %u\n",frames,tail_ship);
#endif
    if(v[2]>0){
        tail_ship=0;returns_to_target++;
        if(!held || held==113 || held==112 || held==114)delay_frames=0;
        return false;
    }
    if(dt<14 && !held && brake_frames<FLIP_BRAKE){
        tap(113,FLIP_BRAKE-brake_frames,0);
        if(held==113){brake_frames=FLIP_BRAKE;brake_count++;delay_frames=0;}
    }
    if(!tail_sign)tail_sign=v[1]<0?-1:1;
    if(!(dt&1)){
        int roll=mag(v[0])>mag(v[1])/3?(v[0]>0?-1:1)*tail_sign*40:0;
        hw->mouse(roll,tail_sign*62);
    }
    return true;
}
