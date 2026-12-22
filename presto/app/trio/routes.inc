// SPDX-License-Identifier: GPL-3.0-only
// One observation covers Riedquat -> endpoint -> Riedquat, including
// reloads. Only credit a return after the Filer has acknowledged the save.
enum Strategy {EFFICIENT,CURIOUS,FIXED,RAID,SCOUT};
static enum Strategy strategy;
static int patrol=1,route;
static unsigned frames,banked,initial_score,deaths,reloads,round_start,round_score;
static bool started;
static struct Route {int id;unsigned prior,visits,points,seconds;} routes[]={
    {1,968},{7,793},{5,551},{6,700}
};
#define NROUTES (sizeof routes/sizeof *routes)
static unsigned rate100(unsigned points,unsigned ticks){
    // One hour is 180000 frames. Divide first and carry the remainder
    // through the decimal places to keep the freestanding build 32-bit.
    if(!ticks)return 0;
    unsigned n=(points>9800?9800:points)*180000u;
    unsigned rate=n/ticks,rem=n%ticks;
    for(int i=0;i<2;i++){
        unsigned next=0;rate*=10;
        for(int j=0;j<10;j++){
            if(next>=ticks-rem){next-=ticks-rem;rate++;}
            else next+=rem;
        }
        rem=next;
    }
    return rate+(rem>=ticks-ticks/2);
}
static unsigned expected(struct Route *r){
    // B61.2, 12 matched four-leg patrols per endpoint. Give the
    // measured return 30 minutes' weight to limit lucky first trips.
    if(master_flight && strategy==EFFICIENT && r->id!=6){
        unsigned rate=r->id==1?1440:r->id==7?1259:1119;
        return (rate*1800u+r->points*360000u)/(1800u+r->seconds);
    }
    return (r->prior*600u+r->points*360000u)/(600u+r->seconds);
}
static int choose(void){
    if(strategy==RAID)return 6;
    if(strategy==FIXED)return patrol;
    struct Route *best=routes;
    // Only Scout includes ordinary dock-to-dock Diso runs. Sample each
    // endpoint once before ranking them by banked points per hour.
    unsigned count=strategy==SCOUT?NROUTES:NROUTES-1;
    for(unsigned i=1;i<count;i++){
        struct Route *r=routes+i;
        if(strategy==SCOUT&&(!best->visits||!r->visits)){
            if(best->visits)best=r;
            continue;
        }
        if(strategy==CURIOUS?r->visits<best->visits:expected(r)>expected(best))best=r;
    }
    return best->id;
}
static unsigned checkpoint_frame;
static void credit_return(struct Route *r,unsigned points,unsigned end){
        r->visits++;
        // Fade older observations once the route has an hour of data.
        if(master_flight && strategy==EFFICIENT && r->seconds>=3600){
            r->points=(r->points+1)/2;
            r->seconds/=2;
        }
        if(points>=round_score&&points<=9800)r->points+=points-round_score;
        r->seconds+=(end-round_start)/50;
 }
static void bank_return(int here,unsigned points){
    banked=points;
    if(!route||here!=4)return;
    for(unsigned i=0;i<NROUTES;i++)if(routes[i].id==route){
        credit_return(routes+i,points,window_open?checkpoint_frame:frames);
    }
    route=0;
}
