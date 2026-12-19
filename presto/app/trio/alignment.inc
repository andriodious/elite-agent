// Test direction independently of Q15 vector length. At nominal length
// the old Z threshold was cos(theta)>32500/32768. A 1:8 slope is
// slightly stricter. Keep room for roll and do not accept a bad read.
static bool aligned_rejoin(int x,int y,int z){
    if(mag(x)>=100 || mag(y)>=100)return false;
    int f=(int)get(0x64634);
    if(invalid||f<27853||f>36044)return false;
    if(f>32500)return true;
    if(z<253000||z>=254000||approach_hit||lane_side||lane_ship||rear_ship)return false;
    int a=(int)get(0x64614),b=(int)get(0x64624);
    if(invalid||a< -4506||a>4506||b< -4506||b>4506)return false;
    return a*a+b*b < f*f/64;
}
