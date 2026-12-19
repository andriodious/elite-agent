
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define mag abs
static bool invalid;
static int turn=1,mirror[9];
static int z;
static bool master_flight=true,braked;
static unsigned front=5,ecm,energy;
static unsigned get(unsigned p){
 if(p==0x646fc)return z;
 unsigned off=p-0x6959c;
 assert(off<=40 && off%4==0 && off%16<12);
 return mirror[off/16*3+(off%16)/4];
}
static bool flight_basis(const int *m){
    int v[9];
    for(int i=0;i<9;i++){
        if(m[i]<-36044||m[i]>36044)return false;
        v[i]=m[i]/64;
    }
    for(int j=0;j<3;j++){
        const int *a=v+j*3,*b=v+((j+1)%3)*3;
        int length=a[0]*a[0]+a[1]*a[1]+a[2]*a[2];
        int dot=a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
        if(length<460*460||length>564*564||mag(dot)>45056)return false;
    }
    return v[0]*(v[4]*v[8]-v[5]*v[7])+v[1]*(v[5]*v[6]-v[3]*v[8])+
           v[2]*(v[3]*v[7]-v[4]*v[6])>0;
}

#include "../presto/app/trio/basis.inc"
int main(void){
 int m[9],sample[]={2166,12979,26074,34198,-2520,-2238,440,27903,-18447};
 memcpy(m,sample,sizeof m);memcpy(mirror,sample,sizeof m);
 assert(!flight_basis(m));
 mirror[8]++;assert(!navigation_basis(m));mirror[8]--;
 invalid=true;assert(!navigation_basis(m));invalid=false;
 turn=0;assert(!navigation_basis(m));turn=1;
 assert(navigation_basis(m)&&flight_basis(m));assert(!memcmp(sample,mirror,sizeof m));
 int reflection[]={32768,0,0,0,32768,0,0,0,-32768};
 int zero[9]={0};
 int broken[]={32768,0,0,0,32768,0,0,0,36045};
 int skew[]={32768,0,0,0,32768,0,0,6000,34001};
 assert(!correct_basis(reflection)&&!correct_basis(zero)&&!correct_basis(broken)&&!correct_basis(skew));
 int drift[]={24901,15153,-563,-18616,28197,-404,-979,-170,34039};
 turn=0;
 memcpy(m,drift,sizeof m);memcpy(mirror,drift,sizeof m);
 assert(!flight_basis(m));
 z=235000;assert(!navigation_basis(m));
 z=1433246;invalid=true;assert(!navigation_basis(m));invalid=false;
 for(int i=0;i<9;i++){
   mirror[i]++;assert(!navigation_basis(m));mirror[i]--;
   assert(!memcmp(m,drift,sizeof m));
 }
 turn=3;assert(!navigation_basis(m));turn=0;
 assert(navigation_basis(m)&&flight_basis(m));assert(!memcmp(mirror,drift,sizeof m));
 memcpy(mirror,reflection,sizeof m);assert(!navigation_basis(reflection));
 memcpy(mirror,broken,sizeof m);assert(!navigation_basis(broken));
 memcpy(mirror,zero,sizeof m);assert(!navigation_basis(zero));
 int short_axis[]={27638,-18356,3314,-11816,-23694,1570,3175,-1744,-34197};
 memcpy(m,short_axis,sizeof m);memcpy(mirror,m,sizeof m);
 turn=1;assert(!navigation_basis(m));front=13;braked=true;assert(!navigation_basis(m));
 braked=false;turn=2;assert(!navigation_basis(m));turn=1;
 master_flight=false;assert(!navigation_basis(m));master_flight=true;
 mirror[2]++;assert(!navigation_basis(m));mirror[2]--;
 assert(navigation_basis(m)&&flight_basis(m));assert(!memcmp(short_axis,mirror,sizeof m));
 int under[]={24511,0,0,0,32768,0,0,0,34001};
 assert(!iterate_basis(under,3));assert(!iterate_basis(reflection,3));
 assert(!iterate_basis(zero,3)&&!iterate_basis(broken,3)&&!iterate_basis(skew,3));
 int leesti[]={6240,28482,3631,33064,-6509,-3598,-4442,3702,-34109};
 turn=0;z=-152956;braked=false;front=5;ecm=energy=1;
 memcpy(mirror,leesti,sizeof m);memcpy(m,leesti,sizeof m);
 assert(!flight_basis(m));
 unsigned before=nav_repairs;
 assert(navigation_basis(m)&&flight_basis(m)&&nav_repairs==before+1);
 assert(!memcmp(mirror,leesti,sizeof m));
 for(int i=0;i<9;i++){
   memcpy(m,leesti,sizeof m);mirror[i]++;assert(!navigation_basis(m));mirror[i]--;
   assert(!memcmp(m,leesti,sizeof m));
 }
 assert(wait_for_basis(m));assert(nav_misses==1&&nav_peak==34109);
 assert(wait_for_basis(m));assert(wait_for_basis(m));assert(!wait_for_basis(m));
 nav_misses=0;turn=2;assert(!wait_for_basis(m));turn=0;braked=1;assert(!wait_for_basis(m));braked=0;
 invalid=true;assert(wait_for_basis(m));assert(!strcmp(nav_reason,"Read"));invalid=false;
 int huge[]={-2147483647-1,0,0,0,32768,0,0,0,32768};
 assert(!iterate_basis(huge,4));assert(wait_for_basis(huge)&&nav_peak==2147483648u);
 assert(!iterate_basis(reflection,4)&&!iterate_basis(zero,4));
 unsigned seed=57;
 for(int t=0;t<100000;t++){
  for(int i=0;i<9;i++){seed=seed*1664525u+1013904223u;m[i]=(int)(seed%8001)-4000+(i%4==0?32768:0);}
  if(correct_basis(m))assert(flight_basis(m));
  for(int i=0;i<9;i++){seed=seed*1664525u+1013904223u;m[i]=(int)(seed%11001)-5500+(i%4==0?27700:0);}
  if(iterate_basis(m,3)||iterate_basis(m,4))assert(flight_basis(m));
 }
 puts("Attitude checks passed");
}
