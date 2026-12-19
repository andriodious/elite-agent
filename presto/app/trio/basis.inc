// Local Q9 polar iteration, only for bounded drift in a corroborated matrix.
// M' = (3I-MM^T) M / 2. Reject a reflection via the original basis check.
static bool iterate_basis(int *m,int passes){
    int a[9],next[9],gram[9];
    for(int i=0;i<9;i++){
        int bound=passes==4?40960:36044;
        if(m[i]<-bound || m[i]>bound)return false;
        a[i]=m[i]/64;
    }
    for(int pass=0;pass<=passes;pass++){
        for(int j=0;j<3;j++)for(int k=0;k<3;k++){
            int dot=0;
            for(int i=0;i<3;i++)dot+=a[j*3+i]*a[k*3+i];
            int err=dot-(j==k?512*512:0);
            // Retry only for short axes. Require at least 75% nominal length,
            // retain the original component, shear and final residual limits.
            int limit=j==k?74000:42000;
            if(passes==3 && pass==0 && j==k && err<0)limit=114688;
            // Cruise only. Length 0.75 to 1.25, shear at most 1/4 in Q18.
            if(passes==4 && !pass)limit=j!=k?65536:(err<0?114688:147456);
            if(mag(err)>(pass==passes?4096:limit))return false;
            gram[j*3+k]=err;
        }
        if(pass==passes)break;
        for(int j=0;j<3;j++)for(int k=0;k<3;k++){
            int delta=0;
            for(int i=0;i<3;i++)delta+=gram[j*3+i]*a[i*3+k];
            next[j*3+k]=a[j*3+k]-delta/524288;
            if(mag(next[j*3+k])>563)return false;
        }
        for(int i=0;i<9;i++)a[i]=next[i];
    }
    for(int i=0;i<9;i++)next[i]=a[i]*64;
    if(!flight_basis(next))return false;
    if(passes==4){
        // Each corrected direction must stay within about 12 degrees
        // of its observation. Products use Q9 and fit in signed 64 bits.
        for(int j=0;j<9;j+=3){
            int dot=0,n=0,r=0;
            for(int i=j;i<j+3;i++){
                int v=m[i]/64;
                dot+=v*a[i];n+=v*v;r+=a[i]*a[i];
            }
            if(dot<=0 || 100LL*dot*dot<96LL*n*r)return false;
        }
    }
    for(int i=0;i<9;i++)m[i]=next[i];
    return true;
}
static bool correct_basis(int *m){return iterate_basis(m,2);}
static unsigned nav_repairs,nav_rechecks,nav_misses,nav_peak,nav_stage;
static const char *nav_reason,*nav_attempt;
static bool navigation_basis(int *m){
    nav_attempt="Phase";
    bool cruise=master_flight && (front==13 || (front==5 && ecm && energy)) && !braked && turn<2;
    if(flight_basis(m))return true;
    // On the outer approach require independent confirmation before
    // applying the same bounded correction used on the two later turns.
    if(turn!=1 && turn!=2 && (turn!=0 || (!cruise && (int)get(0x646fc)<=235000) || invalid))return false;
    nav_attempt="Mirror";
    for(int j=0;j<3;j++)for(int k=0;k<3;k++)
        if((int)get(0x6959c+j*16+k*4)!=m[j*3+k]||invalid)return false;
    nav_attempt="Drift";
    if(!correct_basis(m) && (!cruise || (!iterate_basis(m,3) && !iterate_basis(m,4))))return false;
    nav_repairs++;
#ifdef TRACE_ELITE_STORES
    fprintf(stderr,"REPAIR %u %u\n",frames,turn);
#endif
    return true;
}

// Retry only while clear of braking and docking. Never steer from a
// failed read. Halt on the fourth failed observation even in cruise.
static bool wait_for_basis(const int *basis){
    nav_stage=turn;nav_peak=0;
    nav_reason=invalid?"Read":nav_attempt;
    for(int i=0;i<9;i++){
        unsigned n=basis[i]<0?0u-(unsigned)basis[i]:(unsigned)basis[i];
        if(n>nav_peak)nav_peak=n;
    }
    if(!master_flight || turn>=2 || braked || ++nav_misses>=4)return false;
    nav_rechecks++;
    return true;
}
