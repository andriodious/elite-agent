// SPDX-License-Identifier: GPL-3.0-only
// Break a run of four identical patrols. Ignore adjacent duplicate
// arrivals after a reload. Use the saved history, never a UI call count.
static int classic_patrol(int best){
    unsigned loops=0,previous=0;
    for(unsigned i=0;i<visit_count && loops<4;i++){
        if(visit_charts[i]!=1)break;
        unsigned id=visits[i];
        if(id==previous)continue;
        if(id==best && previous==4)loops++;
        else if(id!=4)break;
        previous=id;
    }
    if(loops<4)return best;
    // Rotate through known dock-to-dock alternatives. Break ties by
    // banked combat yield. Keep Diso's raid behaviour out of Classic.
    struct Route *pick=0;
    for(unsigned i=0;i<NROUTES;i++){
        struct Route *r=routes+i;
        if(r->id==best || r->id==6)continue;
        unsigned age=last_visit(r->id);
        if(!pick || age>last_visit(pick->id) ||
           (age==last_visit(pick->id) && expected(r)>expected(pick)))pick=r;
    }
    return pick?pick->id:best;
}
