// SPDX-License-Identifier: GPL-3.0-only
static unsigned pressure79,stamp79,damage79,anticipations79;
static void damage_tick79(unsigned ob,unsigned of,unsigned oa){
    if(age<=1 || stamp79+1!=elapsed)pressure79=0;
    else {
        int hit=(int)(ob+of+oa)-(int)(bank+fore+aft);
        pressure79=pressure79*31/32+(hit>0?hit*32:0);
        if(pressure79>2048)pressure79=2048;
    }
    stamp79=elapsed;
    damage79=elapsed-last_damage;
}
static bool danger79(void){
    if(bank<=60 || bank>100 || damage79>35 || (fore>=18 && aft>=18))return false;
    int v[7]={104-(int)bank,26-(int)fore,26-(int)aft,(int)(pressure79/32),
        36-(int)damage79,contact?32:0,0 /* unused in military training */};
#ifdef TRACE_ELITE_STORES
    if(!(frames%4))fprintf(stderr,"RISK79 %u %d %d %d %d %d %d %d\n",frames,v[0],v[1],v[2],v[3],v[4],v[5],v[6]);
#endif
#ifdef MODEL79
    return risk79(v);
#else
    (void)v;return false;
#endif
}
