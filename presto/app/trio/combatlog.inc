// SPDX-License-Identifier: GPL-3.0-only
// Optional chart-one combat record within PLG2 spare bytes 0..79.
// Header CPR1, galaxy, pending endpoint, pilot, count, starting score,
// elapsed frames. Four keyed rows: endpoint, lifetime trips, weighted
// points and weighted seconds. All integers little-endian, outer PLG2 CRC.
_Static_assert(NROUTES==4 && sizeof plg.spare>=80,"combat record");
static unsigned combat_read(const U8 *p){
    return p[0]|(unsigned)p[1]<<8|(unsigned)p[2]<<16|(unsigned)p[3]<<24;
}
static void combat_write(U8 *p,unsigned v){
    for(unsigned i=0;i<4;i++)p[i]=(U8)(v>>(8*i));
}
static bool combat_header(const U8 *p){
    return p[0]=='C'&&p[1]=='P'&&p[2]=='R'&&p[3]=='1'&&p[4]==1&&p[7]==NROUTES;
}
static void combat_load(const Log *l){
    const U8 *p=l->spare;
    if(l->magic[3]!='2'||chart(l)!=1||!combat_header(p))return;
    bool partial=false;
    for(unsigned i=0;i<NROUTES;i++){
        const U8 *q=p+16+16*i;
        if(combat_read(q)!=routes[i].id || combat_read(q+4)>10000000 ||
           combat_read(q+8)>9800 || combat_read(q+12)>8640000)return;
        if(p[5]==routes[i].id)partial=true;
    }
    for(unsigned i=0;i<NROUTES;i++){
        const U8 *q=p+16+16*i;
        routes[i].visits=combat_read(q+4);
        routes[i].points=combat_read(q+8);
        routes[i].seconds=combat_read(q+12);
    }
    if(partial && l->system==p[5] && p[6]==l->role &&
       (l->role==CLASSIC||l->role==MERCENARY) &&
       combat_read(p+8)<=l->points && combat_read(p+12)<=432000000){
        route=p[5];round_score=combat_read(p+8);
        round_start=frames-combat_read(p+12); // unsigned elapsed time
        active_role=requested_role;
    }
}
static void combat_stage(Log *l){
    U8 *p=l->spare;
    if(current_chart!=1)return;
    // Leave an unknown future extension untouched.
    if(!combat_header(p))for(unsigned i=0;i<80;i++)if(p[i])return;
    p[0]='C';p[1]='P';p[2]='R';p[3]='1';p[4]=1;
    p[5]=route && saved_system==route && active_role==requested_role?route:0;
    p[6]=active_role;p[7]=NROUTES;
    combat_write(p+8,p[5]?round_score:0);
    combat_write(p+12,p[5]?frames-round_start:0);
    for(unsigned i=0;i<NROUTES;i++){
        U8 *q=p+16+16*i;
        struct Route r=routes[i];
        if(route==r.id && saved_system==4)credit_return(&r,saved_score,frames);
        combat_write(q,r.id);combat_write(q+4,r.visits);
        combat_write(q+8,r.points);combat_write(q+12,r.seconds);
    }
}
