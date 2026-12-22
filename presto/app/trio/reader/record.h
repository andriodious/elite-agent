// PilotLog v2 lab format, chart one IDs use the B70 system table.
// Little endian. Each log lives in $.PilotLog under its commander's leaf.
typedef unsigned char U8;
typedef unsigned int U32;
typedef struct {
    char magic[4],name[12];
    U32 commander_crc,seq,points,cash;
    U8 visited[256];
    unsigned short recent[20],profit[257];
    U8 count,gap;
    U32 returns,system;
    U8 preferences,role,fast,tune,volume,boost,quick;
    U8 galaxy,charts[20],spare[140];
    U32 crc;
} Log;
_Static_assert(sizeof(Log)==1024,"layout");
static U32 digest32(const void *data,U32 n){
    U32 c=~0u;const U8 *p=data;
    while(n--){c^=*p++;for(int k=0;k<8;k++)c=(c>>1)^((0u-(c&1))&0xedb88320u);}
    return ~c;
}
static unsigned recent_at(const Log *l,int i){const volatile U8 *p=(const volatile U8 *)l->recent+2*i;return p[0]+256*p[1];}
static unsigned chart(const Log *l){return l->magic[3]=='1'?1:l->galaxy;}
static unsigned visit_chart(const Log *l,int i){return l->magic[3]=='1'?1:l->charts[i];}
static unsigned visit_bit(unsigned g,unsigned id){return (g-1)*256+id-1;}
static int valid(const Log *l){
    if(l->preferences!=1||l->role>3||l->fast>1||l->quick>1||l->tune>2||l->volume>100||l->boost>1)return 0;
    const volatile char *tag=l->magic; if(tag[0]!='P'||tag[1]!='L'||tag[2]!='G'||(l->magic[3]!='1'&&l->magic[3]!='2')||!chart(l)||chart(l)>8  || !l->name[0] || l->name[10] || l->count>20 ||
       l->system>256 || l->gap>8 || digest32(l,1020)!=l->crc)return 0;
    for(unsigned i=0;i<l->count;i++)if(!visit_chart(l,i)||visit_chart(l,i)>8||!recent_at(l,i)||recent_at(l,i)>256)return 0;
    return 1;
}
