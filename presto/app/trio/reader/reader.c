// Local RISC OS 3 reader. No writes. Build as a 26-bit absolute application.
#include "record.h"
#define SWI(n) __asm__ volatile("swi " #n : "+r"(a),"+r"(b),"+r"(c),"+r"(d) :: "memory","cc","r12","lr")
#define REGS register int a asm("r0"),b asm("r1"),c asm("r2"),d asm("r3"); a=b=c=d=0
static Log data;
static int win[22+8*(16+4*20)],ev[64];
static char rows[88][100];
static char *add(char *p,const char *s){while(*s)*p++=*s++;*p=0;return p;}
static char *num(char *p,unsigned n){
 unsigned v=1000000000;int seen=0;
 while(v){char k='0';while(n>=v)n-=v,k++;if(seen||k!='0'||v==1)*p++=k,seen=1;
 unsigned tmp=0;for(unsigned left=v;left>=10;){unsigned part=10,bits=1;while(part<=left/2)part*=2,bits*=2;left-=part;tmp+=bits;}v=tmp;}
 *p=0;return p;
}
static char *money(char *p,unsigned n){if(n<10)p=add(p,"0");p=num(p,n);char k=p[-1];p[-1]='.';*p++=k;return add(p," CR");}
static int load(const char *path){
 REGS;register unsigned len asm("r4")=0;
 a=5;b=(int)path;
 asm volatile("swi 0x20008\nmovvs r0,#0": "+r"(a),"+r"(b),"+r"(c),"+r"(d),"+r"(len)::"memory","cc","lr","r5","r6","r7","r8");
 if(a!=1||len!=1024)return 0;
 a=16;b=(int)path;c=(int)&data;d=0;
 asm volatile("swi 0x20008\nmovvs r0,#0": "+r"(a),"+r"(b),"+r"(c),"+r"(d),"+r"(len)::"memory","cc","lr","r5","r6","r7","r8");
 if(a!=1)return 0;
 int blank=data.magic[0]=='N'&&data.magic[1]=='E'&&data.magic[2]=='W'&&data.magic[3]=='1';
 if(blank){
    const unsigned char *raw=(const unsigned char *)&data;
    for(int k=16;k<1024;k++)if(raw[k])return 0;
 }else if(!valid(&data))return 0;
 const char *leaf=path;
 for(;*path>32;path++)if(*path=='.')leaf=path+1;
 for(int j=0;j<11;j++){
    if(!data.name[j])return (j&&leaf[j]<=32)?(blank?2:1):0;
    if(leaf[j]<=32||((leaf[j]^data.name[j])&~32))return 0;
 }
 return 0;
}
static void cell(int x,int y,int width,int fg,int bg,const char *s){
 int *ic=win+22+8*win[21]++;
 ic[0]=x;ic[1]=-y-52;ic[2]=x+width;ic[3]=-y;
 ic[4]=0x131u|((unsigned)fg<<24)|((unsigned)bg<<28);
 ic[5]=(int)s;ic[6]=-1;ic[7]=100;
}
static void pair(int x,int y,const char *key,const char *value,int bg){
 cell(x,y,224,7,bg,key);
 cell(x+228,y,316,7,bg,value);
}
static const char *systemname(unsigned g,unsigned n,int i){
 if(g!=1){num(add(rows[66+i],"System "),n);return rows[66+i];}
#include "names.h"
 return n && n<=256?names[n]:"-";
}
static __attribute__((noinline)) void destination(unsigned i){
  unsigned id=recent_at(&data,i),g=visit_chart(&data,i);
  const volatile U8 *p=(const volatile U8*)data.profit+2*id;
  unsigned net=p[0]+256*p[1],y=428+56*i,bg=i&1;
  num(add(rows[5+i]," "),i+1);
  add(add(rows[25+i]," "),systemname(g,id,i));
  if(net && g==chart(&data))money(add(rows[45+i]," "),net);else add(rows[45+i]," -");
  cell(16,y,96,7,bg,rows[5+i]);
  num(add(rows[66+i]," "),g);
  cell(116,y,144,7,bg,rows[66+i]);
  cell(264,y,400,7,bg,rows[25+i]);
  cell(668,y,452,7,bg,rows[45+i]);
}
static void table(int ok){
 static const char *const role[]={"Classic","Explorer","Trader","Mercenary"};
 static const char *const tune[]={"No Time for Caution","Blue Danube","Station Lights"};
 if(!ok){cell(16,16,1104,11,0," Missing, damaged or mismatched log.");return;}
 add(add(rows[0]," COMMANDER    "),data.name);
 cell(16,16,544,0,8,rows[0]);
 cell(576,16,544,0,8," PILOT SETTINGS");
 if(ok==2){
  cell(16,72,1104,7,0," No journeys saved yet. Settings appear after the first save.");
  return;
 }
 money(rows[1],data.cash);num(rows[2],data.points);num(rows[3],data.seq);
 char *here=num(add(rows[87],"G"),chart(&data));
 add(add(here," / "),systemname(chart(&data),data.system,20));
 pair(16,72," Location",rows[87],0);
 pair(16,128," Balance",rows[1],1);
 pair(16,184," Combat pts",rows[2],0);
 pair(16,240," Save number",rows[3],1);
 pair(576,72," Pilot style",role[data.role],0);
 pair(576,128," Docking",data.fast?"Fast":"Standard",1);
 pair(576,184," Tune",tune[data.tune],0);
 add(num(rows[4],data.volume),"%");
 add(num(rows[65],data.count)," of 20");
 pair(16,296," Log entries",rows[65],0);
 pair(576,296," Auto turbo",data.boost?"On":"Off",0);
 pair(576,240," Volume",rows[4],1);
 cell(16,372,96,0,8," No.");
 cell(116,372,144,0,8," Galaxy");
 cell(264,372,400,0,8," System (newest first)");
 cell(668,372,452,0,8," Estimated net gain");
 if(!data.count)cell(16,428,1104,7,0," No destinations logged.");
 for(unsigned i=0;i<data.count;i++)destination(i);
}
static int zero;
void run(void){
 REGS;
 SWI(0x10);
 const char *p=(const char*)a;
 while(*p>32)p++;
 while(*p==32)p++;
 if(*p<32)p="<PilotLog$Dir>.^.Jameson";
 int ok=load(p);
 a=310;b=0x4b534154;c=(int)"PilotLog";d=(int)&zero;SWI(0x400c0);
 int task=b;
 int width=1136;
 int extent=ok==1?444+56*(data.count?data.count:1):156;
 int height=extent>780?780:extent;
 int left=extent>height?52:72,top=height>700?884:782;
 win[0]=left;win[1]=top-height;win[2]=left+width;win[3]=top;win[6]=-1;
 win[7]=extent>height?0x97000012:0x87000012;win[8]=0x01020207;win[9]=0x000c0103;
 win[11]=extent>height?-extent:-height;win[12]=width;win[14]=0x3d;win[16]=1;
 add((char*)(win+18),"PilotLog");
 table(ok);
 b=(int)win;SWI(0x400c1);ev[0]=a;for(int i=0;i<7;i++)ev[i+1]=win[i];
 b=(int)ev;SWI(0x400c5);
 for(;;){
    a=1;b=(int)ev;c=d=0;SWI(0x400c7);
    if(a==3||((a==17||a==18)&&ev[4]==0))break;
    if(a==2){b=(int)ev;SWI(0x400c5);}
    else if(a==1){b=(int)ev;SWI(0x400c8);while(a){b=(int)ev;SWI(0x400ca);}}
 }
 a=task;b=0x4b534154;SWI(0x400dd);SWI(0x11);
}
