// SPDX-License-Identifier: GPL-3.0-only
// Explorer's session notebook. Cash is measured in tenths of a credit,
// from a refuelled departure to the next confirmed refuelled save.
enum { MIN_NET=20, INTERVAL=8 };
static unsigned short profit[sizeof systems/sizeof *systems];
static unsigned gap,return_count,departure_cash,return_from;
static int pending_stop,last_return;
static bool planned_return;
static unsigned eligible_profit(int id){
    if(gap<INTERVAL-1 || last_visit(id)<2 || profit[id]<MIN_NET)return 0;
    return profit[id];
}
static void note_stop(int id,unsigned balance,bool clean){
    if(!pending_stop)return;
    if(pending_stop==id){
        unsigned gain=clean && balance>departure_cash?balance-departure_cash:0;
        if(gain>65535)gain=65535;
        if(planned_return){
            gap=0;return_count++;last_return=id;
#ifdef TRACE_ELITE_STORES
            fprintf(stderr,"REVISIT %s from %s prior=%u gain=%u clean=%u\n",systems[id].name,systems[return_from].name,profit[id],gain,clean);
#endif
        }else if(gap<INTERVAL)gap++;
        // A loss or unprofitable return retires the recommendation.
        profit[id]=gain && profit[id]?(gain+profit[id])/2:gain;
    }
    pending_stop=0;planned_return=false;
}
