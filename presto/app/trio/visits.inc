static char *number(char *,unsigned);
// Last 20 completed hyperspace destinations, newest first. Repeats
// age older entries out. No ADF writes or changes to route selection.
enum { VISIT_LIMIT=20, DATA_FRAMES=10*50 };
static unsigned short visits[VISIT_LIMIT];
// B70 can currently navigate only chart one. Other charts are log-only.
static unsigned current_chart=1;
static unsigned char visit_charts[VISIT_LIMIT];
static unsigned visit_count,preview_dest;
static bool recent_destination(unsigned dest){
    for(unsigned i=0;i<visit_count;i++)if(visit_charts[i]==current_chart&&visits[i]==dest)return true;
    return false;
}
static void record_destination(unsigned id){
    if(!id || id>=sizeof systems/sizeof *systems)return;
    if(visit_count<VISIT_LIMIT)visit_count++;
    for(unsigned i=visit_count-1;i;i--){visits[i]=visits[i-1];visit_charts[i]=visit_charts[i-1];}
    visit_charts[0]=current_chart;
    visits[0]=(unsigned short)id;
}
static char *visit_fields(char *p){
    if(!visit_count)return p;
    p=append(p,"\"],[\"Recent destinations (newest first)\",\"");
    for(unsigned i=0;i<visit_count;i++){
        if(i)p=append(p," / ");
        if(visit_charts[i]==1)p=append(p,systems[visits[i]].name);
        else {p=number(append(p,"G"),visit_charts[i]);p=number(append(p," #"),visits[i]);}
    }
    return p;
}
