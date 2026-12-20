// Last 20 completed hyperspace destinations, newest first. Repeats
// age older entries out. No ADF writes or changes to route selection.
enum { VISIT_LIMIT=20, DATA_FRAMES=10*50 };
static unsigned char visits[VISIT_LIMIT];
static unsigned visit_count,preview_dest;
static bool recent_destination(unsigned dest){
    for(unsigned i=0;i<visit_count;i++)if(visits[i]==dest)return true;
    return false;
}
static void record_destination(unsigned id){
    if(!id || id>=sizeof systems/sizeof *systems)return;
    if(visit_count<VISIT_LIMIT)visit_count++;
    for(unsigned i=visit_count-1;i;i--)visits[i]=visits[i-1];
    visits[0]=(unsigned char)id;
}
static char *visit_fields(char *p){
    if(!visit_count)return p;
    p=append(p,"\"],[\"Recent destinations (newest first)\",\"");
    for(unsigned i=0;i<visit_count;i++){
        if(i)p=append(p," / ");
        p=append(p,systems[visits[i]].name);
    }
    return p;
}
