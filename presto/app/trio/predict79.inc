// SPDX-License-Identifier: GPL-3.0-only
#include "model79.inc"
#ifndef LIMIT79
#define LIMIT79 0
#endif
static bool risk79(const int *v){
    const short *p=weights79;
    int h[5];
    for(int i=0;i<5;i++){
        int a=0;
        for(int j=0;j<7;j++)a+=v[j]*(*p++);
        a=(a+32*(*p++))/128;
        h[i]=a<0?0:a>64?64:a;
    }
    int raw=32*p[5];
    for(int i=0;i<5;i++)raw+=h[i]*p[i];
    int limit=LIMIT79+(active_role==MERCENARY?3072:defensive_role()?-1536:0);
    return raw>=limit;
}
