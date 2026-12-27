// SPDX-License-Identifier: GPL-3.0-only
// Chart one. Only a loaded commander or a completed save can add a stop.
// Keep this separate from the staged PilotLog, which may not make it to SD.
enum { ELITE_POINTS=9800, CHART_SIZE=256 };
_Static_assert(sizeof systems/sizeof *systems==CHART_SIZE+1,"chart size");
static bool elite_handled,loaded_from_disc;
static unsigned char explored[CHART_SIZE/8];
static unsigned explored_count,planned_from,planned_hop;

static bool explored_at(unsigned id){
    return (explored[(id-1)/8] >> ((id-1)%8)) & 1;
}
static void remember_stop(unsigned id){
    if(current_chart!=1 || !id || id>CHART_SIZE || explored_at(id))return;
    explored[(id-1)/8]|=1u<<((id-1)%8);
    explored_count++;
    planned_from=0;
}
static void confirmed_stop(unsigned id,unsigned points){
    remember_stop(id);
    if(elite_handled || points<ELITE_POINTS || current_chart!=1)return;
    elite_handled=true;
    requested_role=EXPLORER;
    apply_role();
    route=0;
}

static unsigned hop_distance2(unsigned from,unsigned to){
    int x=(systems[to].x-systems[from].x)*4,y=(systems[to].y-systems[from].y)*2;
    return x*x+y*y;
}
// Breadth first, retaining the first jump to each reachable system.
// Prefer the usual Explorer merit among equally close new destinations.
// A route stays fixed through chart selection, F7 preview and launch.
static unsigned explore_hop(unsigned here){
    if(!elite_handled || current_chart!=1 || !here || here>CHART_SIZE ||
       explored_count==CHART_SIZE)return 0;
    if(planned_from==here)return planned_hop;
    static unsigned short queue[CHART_SIZE],first[CHART_SIZE+1];
    for(unsigned i=1;i<=CHART_SIZE;i++)first[i]=0;
    unsigned head=0,tail=1,best=0;
    queue[0]=here;first[here]=here;
    planned_from=here;planned_hop=0;
    while(head<tail && !planned_hop){
        unsigned end=tail;
        while(head<end){
            unsigned from=queue[head++];
            for(unsigned to=1;to<=CHART_SIZE;to++){
                if(first[to] || !home70[to])continue;
                unsigned d=hop_distance2(from,to);
                if(!d || d>70*70)continue;
                first[to]=from==here?to:first[from];
                queue[tail++]=to;
                unsigned merit=d+gov[to]*650;
                if(merit>best && !explored_at(to)){
                    best=merit;planned_hop=first[to];
                }
            }
        }
    }
    // With no new destination the regular Explorer planner takes over.
    return planned_hop;
}
