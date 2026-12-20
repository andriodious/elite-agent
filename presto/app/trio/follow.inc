// Nearest inbound hull in ship-list coordinates. A decreasing absolute z
// belongs to station_dodge. Here compare separation, even at minimum speed.
static unsigned lead_id,lead_tick,lead_type,waiting_lane,lane_brakes;
static int lead_gap;
static bool follow_lane(void){
    if(elapsed%5 || !master_flight || dodging || head_on || lane_side || invalid)return false;
    if(!lane_ship || lane_kind>=49){
        lead_id=0;
        if(waiting_lane && elapsed-waiting_lane>=15)waiting_lane=0;
        return false;
    }
    int z=(int)get(0x646fc)/4;
    if(invalid||z<54000||z>=64400)return false;
    int gap=(int)lane_z-z;
    bool same=lead_id==lane_ship && lead_type==lane_kind && elapsed-lead_tick<=10;
    int closure=same?lead_gap-gap:0;
    lead_id=lane_ship;lead_type=lane_kind;lead_tick=elapsed;lead_gap=gap;
    if(gap<=0 || gap>820 || (gap>550 && (!same || closure<4)))return false;
    if(braked==2){
        if(held && (held!=114 || !release()))return false;
        tap(113,26,1);
        if(held!=113)return false;
        braked=3;waiting_lane=elapsed;lane_brakes++;yields++;
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"FOLLOW %u %u %u %d %d %d\n",frames,lane_ship,lane_kind,z,gap,closure);
#endif
        return true;
    }
    // Minimum forward motion is about two units/frame. If even that
    // closes the gap, pitch clear before the traffic reaches the nose.
    if(!held && same && gap<470 && closure>0 && z<64100){
        if(!waiting_lane)yields++;
        waiting_lane=0;head_on=true;lane_side=1;lane_until=elapsed+18;
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"BLOCKED %u %u %d %d\n",frames,lane_ship,z,gap);
#endif
        return station_dodge();
    }
    return false;
}
