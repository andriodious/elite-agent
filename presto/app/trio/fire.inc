// World-space direction points from the hostile towards its target.
// Use Elite's per-axis range gates. Score only live, armed hostiles.
// Compare squared cosine against 0.95^2, with bounded inputs.
static unsigned aimed,behind,steady;
static void firing_risk(unsigned p,const struct Bearing *s,int z){
    int d=0,r2=0,dot=0;
    for(int i=0;i<3;i++){
        int r=s->relative[i],a=(int)get(p+68+16*i);
        if(a< -34000||a>34000||mag(r)>=4000)return;
        if(mag(r)>d)d=mag(r);
        r2+=r*r;dot-=a*r;
    }
    if(d<800||dot<=0||!(get(p+176)&255)||invalid)return;
    // 32768^2 * 0.95^2, rounded.
    if((long long)dot*dot < 969051996LL*r2)return;
    aimed++;
    if(z<0)behind++;
    if(!get(p)&&!get(p+4))steady++;
}
