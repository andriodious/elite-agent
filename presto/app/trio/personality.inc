// SPDX-License-Identifier: GPL-3.0-only
// Select a mission at the dock. Every mission flies the Classic controller.
enum Personality { CLASSIC, EXPLORER, TRADER, MERCENARY, PERSONALITIES };
static enum Personality active_role,requested_role;
static const char *const role_names[]={"Classic","Explorer","Trader","Mercenary"};
static const char *const role_commands[]={"classic","explorer","trader","mercenary"};
static bool defensive_role(void){return active_role==TRADER || active_role==EXPLORER;}
static void apply_role(void){
    if(active_role==requested_role)return;
    active_role=requested_role;
    // A change of objective ends a partial patrol without training the
    // Efficient route estimator on a detour or on a trading trip.
    route=0;
}
static unsigned last_visit(unsigned id){
    for(unsigned i=0;i<visit_count;i++)if(visit_charts[i]==current_chart&&visits[i]==id)return i;
    return VISIT_LIMIT;
}
static bool patrol_ready;
#include "classic.inc"
static int patrol_choice(void){
    if(active_role==CLASSIC && strategy==EFFICIENT && current_chart==1 && patrol_ready)
        return classic_patrol(choose());
    if(active_role==TRADER)return 1;
    if(active_role!=EXPLORER)return choose();
    int best=routes[0].id;
    for(unsigned i=1;i<NROUTES;i++){
        int id=routes[i].id;
        if(last_visit(id)>last_visit(best))best=id;
    }
    return best;
}
