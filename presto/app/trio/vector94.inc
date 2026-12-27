// SPDX-License-Identifier: GPL-3.0-only
// Damp the residual pitch and roll of the Cobra while following an armed
// ship. Compute two corrections in the same mouse packet. Leave the laser,
// throttle, emergency controls and target selection to the standard pilot.
static int clamp94(int x){return x>60?60:x< -60?-60:x;}
static bool vector94(int a,int b,int c,bool locked){
    if(arm80 || !master_flight || !classic || front!=13 || !energy || guard || turn || witch ||
       retreat || braked || rejoining || dodging || breaking_off() || run_since ||
       glance || invalid || state!=APPROACH || !contact || fight.id!=contact ||
       !fight.hp || !bank || c<350 || c>4800 || mag(a)+mag(b)>c ||
       get(0x5a910) || get(0x645d8) || !(get(contact+56)&255) ||
       !(get(contact+176)&255) || (get(0x5a8f0)&255)!=1 || invalid)return false;
    int r=(int)get(0x5a8e4),p=(int)get(0x5a8ec),speed=(int)get(contact+24);
    if(invalid || r< -250 || r>250 || p< -250 || p>250 || speed<0 || speed>48)return false;
    int u[3],v[2];
    for(int i=0;i<3;i++){
        int axis=(int)get(contact+68+16*i);
        if(invalid || axis< -36044 || axis>36044)return false;
        u[i]=(axis*speed)>>14;
    }
    for(int i=0;i<2;i++){
        int q=0;
        for(int j=0;j<3;j++){
            int m=(int)get(0x69560+60+16*i+4*j);
            if(invalid || m< -34000 || m>34000)return false;
            q+=m*u[j];
        }
        v[i]=q/32768;
    }
    // Use a longer horizon to set the plane of the turn than to close
    // the pitch error. Keep pitch authority for the crossing itself.
    int h=a+5*v[0],k=b+5*v[1];
    int roll=mag(h)<=2 ? 0 : (k<0?-1:1)*145*h/(mag(k)+10);
    int pitch=235*(b+2*v[1])/c;
    if(mag(h)>mag(k)/3+12 && mag(a)>c/50+8)pitch/=4;
    int dx=clamp94(r*3/16-roll),dy=clamp94(pitch-p*3/16);
    if(dx||dy)hw->mouse(dx,dy);
#ifdef TRACE_ELITE_STORES
    fprintf(stderr,"VECTOR94 %u %u %d %d %d\n",frames,contact,dx,dy,locked);
#endif
    delay_frames=1;
    return true;
}
