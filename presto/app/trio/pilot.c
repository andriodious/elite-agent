// SPDX-License-Identifier: GPL-3.0-only
#define PILOT 1
#ifndef HOLD
#define HOLD 420
#endif
#include "elite.c"
enum Phase {IDLE,TITLE,READY,MARKET,SELL,EQUIP,FUEL,UPGRADE,BUY,CHART,VERIFY,DATA_VIEW,LAUNCH,
            HYPER,RETURN_CHART,RETURN_CHECK,TRANSIT,APPROACH,HALT};
static const char *const task[]={"Waiting","Countdown","Starting","Market","Selling",
 "Equipment","Refuelling","Upgrading","Buying","Chart","Checking course","System data","Launching","Hyperspace",
 "Plotting return","Checking return","In transit","Approach","Stopped"};
static const Arc *hw;
static void (*boost)(bool);
static bool (*boosting)(void);
static bool auto_turbo;
static enum Phase state;
static unsigned retries,braked,selected,variation,retry_delay;
#ifdef PATROL_LAB
static unsigned return_delay;
#endif
static unsigned age,delay_frames,held,release_in,legs,side,turn,elapsed,arrived;
static unsigned unstable,saving_step,sequence,saving_ticks;
static bool manual,invalid,resumed_pilot;
static const char *reason;
// Fixed field text, validated monitor JSON (320 bytes), bounded system names
// and at most ten decimal digits per counter. Stress tested by guard_tests.
static char report[4160];
static bool window_open;
static void plg_cancel(void);
static void plg_stage(void);
static void plg_commit(void);
static void plg_load(unsigned here,unsigned credits,unsigned points);
static unsigned get(unsigned addr){
    unsigned v=0;
    if(!word(hw,addr,&v))invalid=true;
    return v;
}
static int mag(int n){return n<0?-n:n;}
static bool master_flight,change_angle;
#include "traffic.inc"
static void phase(enum Phase next,unsigned delay){traffic_reset();state=next;age=0;delay_frames=delay;}
static bool release(void){
    if(held>=112){if(!hw->button(held,false))return false;}
    else if(held)hw->base.key(held>>4,held&15,false);
    held=release_in=0;
    return true;
}
static void end69(const char *why);
static void stop(const char *s){
    end69(s);
    if(boost)boost(false);
    if(a3000_has_audio_mute(hw))hw->audio_mute_ms(0);
    if(saving_step){hw->save_window(false);plg_cancel();window_open=false;}
    saving_step=0;release();manual=true;reason=s;phase(HALT,0);
}
static void tap(unsigned k,unsigned frames,unsigned pause){
    if(invalid||held)return;
    if(k>=112){if(!hw->button(k,true))return;}
    else {
        // Only the pilot's J presses in verified Elite flight request silence.
        if(k==66 && hw->mode13 && (hw->elite_build==0x156d7bd6 || hw->disc_crc==0x156d7bd6)
           && a3000_has_audio_mute(hw))hw->audio_mute_ms(1000);
        hw->base.key(k>>4,k&15,true);
    }
    held=k;release_in=frames;delay_frames=frames+pause;
}
#include "preview.inc"
static bool at(int x,int y){
    int dx=x-hw->x,dy=hw->y-y;
    if(!dx&&!dy)return true;
    if(hw->mouse(dx>60?60:dx< -60?-60:dx,dy>60?60:dy< -60?-60:dy))delay_frames=4;
    return false;
}
// F4 equipment rows at Leesti and Zaonce. Check the installed
// component and the actual net charge before spending again.
struct Upgrade { unsigned row,slot,value,cost; };
static const struct Upgrade upgrades[]={
    {68,0,5,7200}, {52,13,1,6000}, {100,8,1,15000},{132,0,13,53000}
};
static unsigned order,quote,upgrade_retries,repairs69;
static unsigned gear(unsigned slot){return get(0x65310+4*slot);}
// Quotes use tenths of a credit. A replacement ECM on an otherwise
// equipped ship may use some of the trade reserve after refuelling.
enum { REFIT83_CASH=2000, TRADE83_CASH=200 };
static bool allow_ecm83(unsigned cash,int here,const struct Upgrade *u){
    if(here!=2 || u->slot!=13 || cash<u->cost+REFIT83_CASH ||
       gear(0)!=13 || gear(8)!=1 || invalid)return false;
    unsigned price=get(0x6551c+28),stock=get(0x65560+28);
    return !invalid && price && price<=10000 && stock && price<=cash-u->cost-TRADE83_CASH;
}
static bool trade83(int here,unsigned cash,unsigned price){
    if(cash<price)return false;
    if(here!=2 || cash>=4000 || gear(0)!=13 || gear(8)!=1 || gear(13)!=1)return !invalid;
    return !invalid && cash-price>=TRADE83_CASH;
}
static bool plan_upgrade(unsigned cash,int here){
    if(here!=2&&here!=3)return false;
    for(unsigned i=0;i<sizeof upgrades/sizeof *upgrades;i++){
        const struct Upgrade *u=&upgrades[i];
        if((here==3)!=(u->value==13))continue;
        unsigned v=gear(u->slot);
        if(invalid)return false;
        if(v==u->value||(!u->slot && v==13))continue;
        if(v!=(u->slot?0:here==3?5:4))return false;
        if(cash<u->cost+4000){
            if(!allow_ecm83(cash,here,u))return false;
#ifdef TRACE_ELITE_STORES
            fprintf(stderr,"REFIT83 %u %d %u %u %u\n",legs,here,cash,u->slot,u->cost);
#endif
        }
        order=i;quote=cash;upgrade_retries=selected=0;phase(UPGRADE,0);tap(4,5,55);
        return true;
    }
    return false;
}
// Only retry refused button presses or a selection that stayed on Fuel.
// Once a confirmation was sent the only safe action is to verify it.
static void retry_upgrade(const char *why){
    if(upgrade_retries>=2){stop(why);return;}
    upgrade_retries++;
    delay_frames=10;
}
static void buy_upgrade(unsigned cash){
    const struct Upgrade *u=&upgrades[order];
    if(selected==2){
        if(gear(u->slot)!=u->value||cash!=quote-u->cost||invalid){stop("Check equipment");return;}
        if(u->slot&&gear(0)==13)repairs69++;
        selected=0;phase(BUY,0);tap(3,5,55);return;
    }
    if(cash!=quote){stop("Quote changed");return;}

    // For the fingerprinted ADF, Equip Ship is page 3. During a redraw
    // the highlighted row can change before the item details catch up.
    // Check again on the final frame at the confirmation coordinates.
    unsigned page=get(0x6b070),shown=get(0x6b074);
    unsigned row=get(0x6b018),item=get(0x6b02c),last=get(0x6b020);
    unsigned target=(u->row-28)/8;
    if(invalid || page!=3 || shown!=3 || last!=(order==3?13u:12u)){
        stop("Check equipment screen");return;
    }
    if(selected && (row!=target || item!=target)){
        // A missed click leaves both fields at Fuel. Never buy another row.
        if(!row && !item)selected=0;
        retry_upgrade("Check equipment selection");return;
    }
    if(!selected){
        if(!at(70,u->row))return;
        tap(112,5,30);
        if(held==112)selected=1;
        else retry_upgrade("Equipment input busy");
    }else if(at(65,164)){
        tap(114,5,42);
        if(held==114)selected=2;
        else retry_upgrade("Equipment input busy");
    }
}
static const struct System {const char *name;int x,y;} systems[]={
    {"",0,0},{"LAVE",20,173},{"LEESTI",13,186},{"ZAONCE",33,185},
    {"RIEDQUAT",3,181},{"USZAA",3,153},{"DISO",11,174},{"ORERVE",12,203},
    {"TIBEDIED",2,90},
    {"QUBE",152,205},
    {"LELEER",77,243},
    {"BIARGE",83,208},
    {"XEQUERIN",180,131},
    {"TIRAOR",172,176},
    {"RABEDIRA",69,249},
    {"ZAATXE",236,0},
    {"DIUSREZA",216,98},
    {"TEAATIS",4,238},
    {"RIINUS",93,49},
    {"ESBIZA",244,40},
    {"ONTIMAXE",84,164},
    {"CEBETELA",194,11},
    {"CEEDRA",245,220},
    {"RIZALA",178,84},
    {"ATRISO",55,245},
    {"TEANREBI",214,7},
    {"AZAQU",6,110},
    {"RETILA",175,218},
    {"SOTIQU",123,149},
    {"INLEUS",186,26},
    {"ONRIRA",22,232},
    {"CEINZALA",18,20},
    {"BIISZA",245,132},
    {"LEGEES",4,253},
    {"QUATOR",14,137},
    {"AREXE",164,89},
    {"ATRABIIN",96,130},
    {"USANAT",108,230},
    {"XEESLE",53,209},
    {"ORESEREN",206,1},
    {"INERA",82,16},
    {"INUS",204,143},
    {"ISENCE",52,128},
    {"REESDICE",149,101},
    {"TEREA",69,109},
    {"ORGETIBE",26,47},
    {"REORTE",19,151},
    {"QUQUOR",164,220},
    {"GEINONA",143,153},
    {"ANARLAQU",111,127},
    {"ORESRI",58,85},
    {"ESESLA",65,190},
    {"SOCELAGE",104,85},
    {"GEREGE",113,58},
    {"USLE",85,99},
    {"MALAMA",234,32},
    {"AESBION",45,139},
    {"ALAZA",223,6},
    {"XEAQU",104,36},
    {"RAOROR",11,58},
    {"ORORQU",102,57},
    {"GEISGEZA",162,87},
    {"ZAINLABI",164,163},
    {"USCELA",70,117},
    {"ISVEVE",227,149},
    {"TIORANIN",202,86},
    {"LEARORCE",108,27},
    {"ESUSTI",133,121},
    {"USUSOR",168,23},
    {"MAREGEIS",73,121},
    {"AATE",253,35},
    {"SORI",251,252},
    {"CEMAVE",6,0},
    {"ARUSQUDI",39,22},
    {"EREDVE",205,250},
    {"REGEATGE",159,54},
    {"EDINSO",3,81},
    {"RA",12,135},
    {"ARONAR",53,160},
    {"ARRAESSO",138,223},
    {"CEVEGE",7,73},
    {"ORTEVE",63,35},
    {"GEERRA",108,214},
    {"SOINUSTE",244,48},
    {"ERLAGE",220,104},
    {"XEAAN",169,67},
    {"VEIS",140,27},
    {"ENSOREUS",52,224},
    {"RIVEIS",168,110},
    {"BIVEA",210,61},
    {"ERMASO",139,175},
    {"VELETE",195,39},
    {"ENGEMA",244,92},
    {"ATRIENXE",226,107},
    {"BEUSRIOR",66,146},
    {"ONTIAT",57,190},
    {"ATARZA",168,113},
    {"ARAZAES",160,36},
    {"XEERANRE",105,132},
    {"QUZADI",78,219},
    {"ISTI",12,45},
    {"DIGEBITI",117,192},
    {"LEONED",151,6},
    {"ENZAER",217,56},
    {"TERAED",199,80},
    {"VETITICE",105,152},
    {"LAENIN",69,87},
    {"BERAANXE",212,12},
    {"ATAGE",226,219},
    {"VEISTI",35,3},
    {"ZAERLA",203,119},
    {"ESREDICE",85,16},
    {"BEOR",197,13},
    {"ORSO",237,89},
    {"USATQURA",97,39},
    {"ERBITI",148,122},
    {"REINEN",55,102},
    {"ININBI",173,242},
    {"ERLAZA",30,230},
    {"CELABILE",235,4},
    {"RIBISO",97,166},
    {"QUDIRA",236,39},
    {"ISDIBI",251,244},
    {"GEQURE",208,230},
    {"RARERE",203,206},
    {"AERATER",209,78},
    {"ATBEVETE",208,81},
    {"BIORIS",220,214},
    {"RAALE",93,29},
    {"TIONISLA",38,193},
    {"ENCERESO",85,189},
    {"ANERBE",199,14},
    {"GELAED",95,19},
    {"ONUSORLE",81,216},
    {"DIQUER",104,69},
    {"ZADIES",120,112},
    {"ENTIZADI",91,233},
    {"ESANBE",173,132},
    {"USRALAAT",184,179},
    {"ANLERE",177,53},
    {"TEVERI",235,78},
    {"SOTIERA",81,30},
    {"EDEDLEEN",207,16},
    {"INONRI",114,161},
    {"ESBEUS",75,94},
    {"LERELACE",69,72},
    {"ESZARAXE",229,149},
    {"ANBEEN",130,52},
    {"BIORLE",97,114},
    {"ANISOR",160,129},
    {"USRAREMA",81,249},
    {"RIRAES",182,224},
    {"ORRIRA",92,9},
    {"XEER",141,116},
    {"CEESXE",147,16},
    {"ISATRE",113,2},
    {"AONA",78,224},
    {"ISINOR",47,191},
    {"AANBIAT",91,47},
    {"BEMAERA",49,198},
    {"ININES",239,16},
    {"EDZAON",162,201},
    {"LERITEAN",221,191},
    {"VEALE",155,60},
    {"EDLE",167,33},
    {"ANLAMA",25,96},
    {"RIBILEBI",252,11},
    {"RELAES",6,129},
    {"DIZAONER",77,41},
    {"RAZAAR",112,95},
    {"ENONLA",99,106},
    {"ISANLEQU",200,149},
    {"TIBECEA",250,225},
    {"SOTERA",15,5},
    {"ESVEOR",88,52},
    {"ESTEONBI",25,57},
    {"XEESENRI",230,127},
    {"ORESLE",190,210},
    {"ERVEIN",196,193},
    {"LARAIS",19,236},
    {"ANXEBIZA",104,189},
    {"DIEDAR",164,134},
    {"ENINRE",47,106},
    {"BIBE",172,238},
    {"DIQUXE",249,211},
    {"SORACE",74,34},
    {"ANXEONIS",193,133},
    {"RIANTIAT",189,63},
    {"ZARECE",49,119},
    {"MAESIN",152,229},
    {"TIBIONIS",65,108},
    {"GELEGEUS",253,159},
    {"DIORA",200,227},
    {"RIGETI",213,79},
    {"BEGEABI",24,119},
    {"ORRERE",6,143},
    {"BETI",150,206},
    {"GERETE",171,32},
    {"QUCERERE",78,252},
    {"XEONER",78,78},
    {"XEZAOR",146,112},
    {"RITILA",32,89},
    {"EDORTE",139,85},
    {"ZAALELA",46,220},
    {"BIISORTE",213,129},
    {"BEESOR",156,57},
    {"ORESQU",22,217},
    {"XEQUQUTI",221,250},
    {"MAISES",151,58},
    {"BIERLE",233,64},
    {"ARZASO",216,225},
    {"TEEN",117,39},
    {"RIREDI",47,82},
    {"TEORGE",45,46},
    {"VEBEGE",89,195},
    {"XEENLE",236,163},
    {"ARXEZA",22,1},
    {"EDREOR",241,4},
    {"ESGEREAN",193,217},
    {"DITIZA",27,110},
    {"ANLE",228,0},
    {"ONISQU",29,1},
    {"ALEUSQU",215,122},
    {"ZASOCEAT",186,72},
    {"RILACE",81,133},
    {"BEENRI",249,165},
    {"LAEDEN",4,254},
    {"MARIAR",96,178},
    {"RIISER",52,74},
    {"QUTIRI",44,176},
    {"BIRAMABI",80,190},
    {"SOORBI",134,235},
    {"SOLAGEON",135,134},
    {"TIQUAT",191,35},
    {"REXEBE",98,17},
    {"QUBEEN",132,243},
    {"CETIISQU",96,242},
    {"REBIA",26,61},
    {"ORDIMA",132,79},
    {"ARUSZATI",146,139},
    {"ZALERIZA",247,196},
    {"ZASOER",4,126},
    {"RALEEN",156,208},
    {"QURAVE",199,50},
    {"ATREBIBI",166,182},
    {"TEESDI",166,166},
    {"ARARUS",51,237},
    {"ARA",28,40},
    {"TIANVE",227,0},
    {"QUORTE",136,182},
    {"SOLADIES",112,252},
    {"MAXEEDSO",105,109},
    {"XEXEDI",71,88},
    {"XEXETI",146,237},
    {"TIINLEBI",29,87},
    {"RATEEDAR",102,193},
    {"ONLEMA",138,248}
};
// Chart one. The original seven identifiers remain stable for saved patrols.
static const unsigned short chart_id[256]={
    8,9,10,11,12,13,14,1,15,16,17,18,19,20,21,22,
    23,24,25,26,27,28,29,30,31,32,33,34,35,36,37,38,
    39,40,41,42,43,44,45,46,47,48,49,50,51,52,4,53,
    54,55,56,57,58,59,60,2,61,62,63,64,65,66,67,68,
    69,70,71,72,73,74,75,76,77,78,79,80,81,82,83,84,
    85,86,87,88,89,90,91,92,93,94,95,96,97,98,99,100,
    101,102,103,104,105,106,107,108,109,110,111,112,113,114,115,116,
    117,118,119,120,121,122,123,124,125,126,127,128,129,130,131,132,
    133,3,134,135,136,137,138,139,140,141,142,143,144,145,146,147,
    148,149,150,6,151,152,153,154,155,156,157,5,158,159,160,161,
    162,163,164,165,166,167,168,169,170,171,172,173,174,175,176,177,
    178,179,180,181,182,183,184,185,186,187,188,189,190,191,192,193,
    194,195,196,197,198,199,200,201,202,203,204,205,206,207,208,209,
    210,211,212,213,214,215,216,217,218,219,220,221,222,223,224,225,
    226,227,228,229,230,231,232,233,234,235,236,237,238,239,240,241,
    242,243,244,245,246,247,248,249,250,251,252,253,254,255,256,7,
};
static int system_id(unsigned p){
    unsigned n=get(p==0x65258?0x6527c:0x65284);
    if(n>255||invalid)return 0;
    int id=chart_id[n];
    char name[12];
    if(!label(hw,p,name,sizeof name))return 0;
    const char *s=systems[id].name;
    unsigned j=0;
    while(name[j]&&name[j]==s[j])j++;
    return !name[j]&&!s[j]?id:0;
}
// Require matching chart coordinates for both ends while docked.
// 0x6526c/70 selects the cursor. 0x65274/78 is the docked system.
static bool chart_coordinates(int here,int dest){
    if(!here||!dest)return false;
    return get(0x65274)==4*systems[here].x && get(0x65278)==2*systems[here].y &&
           get(0x6526c)==4*systems[dest].x && get(0x65270)==2*systems[dest].y && !invalid;
}
static bool chart_ok(int here,int dest){
    return here!=dest && chart_coordinates(here,dest) && get(0x65288)>0 && !invalid;
}
// Patrol between Riedquat and one of the three tested destinations.
// Fall back to trading before the fuel reserve runs out.
#include "routes.inc"
#include "visits.inc"
#include "personality.inc"
static bool trading;
// Plan only while docked. Use the existing verified shop flow and
// trade until the net price plus the normal cash reserve is affordable.
static bool need_shop(void){
    return gear(0)==13 && (!gear(13)||!gear(8));
}
// Local route experiment. Never override equipment, trading or fuel reserves.
static const unsigned short home70[]={0,2,2,1,2,4,2,2,26,161,14,230,181,62,24,57,110,179,168,209,230,29,240,35,203,112,195,161,49,197,206,45,176,179,46,43,224,136,129,21,168,186,78,115,116,175,1,161,232,36,182,159,148,52,63,57,78,142,18,76,174,43,149,94,204,187,128,28,97,94,160,22,31,247,192,61,26,46,157,9,8,168,255,140,204,35,147,157,149,65,48,187,113,204,78,157,149,102,36,230,175,255,86,89,187,227,116,112,127,73,186,168,29,93,174,67,42,27,206,57,20,209,22,124,177,65,65,124,168,3,230,29,18,230,52,49,11,149,13,23,93,168,91,120,190,50,64,53,54,115,14,177,40,67,86,234,230,3,168,3,57,13,127,35,97,194,15,46,145,170,54,186,240,31,199,201,204,138,138,206,214,115,201,27,240,168,12,23,42,161,42,215,177,65,46,6,161,97,14,106,67,194,153,129,41,61,7,123,97,103,124,60,201,247,230,64,31,220,177,194,25,31,41,23,94,215,179,230,182,3,51,79,28,139,18,79,150,201,147,67,225,5,244,187,62,181,38,175,25,48,236,36,116,9,194,130,189};
static const unsigned char hops70[]={0,1,0,2,1,2,1,1,4,16,7,6,13,14,6,19,16,4,9,20,6,17,21,14,5,18,3,16,9,16,3,7,18,4,3,13,7,8,4,18,9,15,5,12,7,6,2,16,11,8,6,4,9,10,7,19,5,18,10,5,10,13,13,6,17,16,10,10,15,6,20,22,8,7,18,14,4,3,4,17,5,9,8,19,17,14,12,4,13,17,12,16,19,17,5,4,13,14,8,6,6,8,13,18,16,7,7,18,19,8,15,9,17,18,10,11,6,17,3,19,7,20,22,18,17,17,17,18,9,3,6,17,10,6,10,9,7,13,15,15,18,9,17,8,7,7,18,11,8,12,7,17,10,11,13,11,6,3,9,3,19,15,19,14,15,4,20,3,8,9,8,15,21,8,9,5,17,16,16,3,7,12,5,17,21,9,14,15,6,16,6,19,17,17,3,2,16,15,7,8,11,4,12,4,16,14,2,19,15,19,18,11,5,7,6,18,8,20,17,4,19,8,16,15,6,19,4,6,6,3,5,18,10,16,10,18,8,5,12,11,20,3,15,16,14,13,5,6,19,12,9,8,7,17,4,7,17};
#include "revisit.inc"
static const unsigned char gov[]={0,3,7,7,0,0,6,1,1,7,3,2,4,4,2,7,1,1,4,2,6,0,5,5,3,7,6,0,0,6,7,3,5,5,0,6,2,4,1,1,7,3,2,4,4,2,3,7,1,1,4,2,6,5,5,3,7,6,0,0,6,3,5,5,0,6,2,4,1,1,7,3,2,4,4,2,3,7,1,1,4,2,6,0,5,5,3,7,6,0,0,6,7,3,5,5,0,6,2,4,1,1,7,3,2,4,4,2,3,7,1,1,4,2,6,0,5,5,3,7,6,0,0,6,7,3,5,5,0,6,2,4,1,1,3,2,4,4,2,3,7,1,1,4,2,6,0,5,5,3,7,0,0,6,7,3,5,5,6,2,4,1,1,7,3,2,4,4,2,3,7,1,1,4,2,6,0,5,5,3,7,6,0,0,6,7,3,5,5,0,6,2,4,1,1,7,3,2,4,4,2,3,7,1,1,4,2,6,0,5,5,3,7,6,0,0,6,7,3,5,5,0,6,2,4,1,1,7,3,2,4,4,2,3,7,1,1,4,2,6,0,5,5,3,7,6,0,0,6,7,3,5,5,0,6,2,4};
#include "explore.inc"
static int roam70(int here){
    if(active_role!=EXPLORER||!here||gear(0)!=13||need_shop()||trading||get(0x6534c)<1600+100*(hops70[here]+2))return 0;

    unsigned step=explore_hop(here);
    if(step)return step;
    int best=0,merit=-1;
    unsigned top=0;int favourite=0;
    for(int i=1;i<sizeof systems/sizeof *systems;i++){
        int d=hop_distance2(here,i);
        if(!home70[i]||!d||d>4900)continue;
        unsigned gain=eligible_profit(i);
        if(gain>top){top=gain;favourite=i;}
        int rank=10000*last_visit(i)+d+gov[i]*650;
        if(rank>merit){merit=rank;best=i;}
    }
    return favourite?favourite:best;
}
// A chart-one excursion with a known, short route back to the patrol.
// Use saved arrivals, not a volatile counter or a random chart click.
static int excursion(int here){
    if(active_role!=CLASSIC || strategy!=EFFICIENT || current_chart!=1 ||
       !patrol_ready || trading || retries || visit_count<8 || get(0x6534c)<2600 || invalid)return 0;
    // Extend a familiar excursion across the chart, returning via Uszaa.
    // Read the last committed arrivals. Never advance the itinerary on a retry.
    int next=0;
    if(visit_charts[1]==1 && visits[0]==here && visit_charts[0]==1){
        if(here==46 && visits[1]==1 && last_visit(34)>=8)next=34; // Reorte to Quator
        if(here==34 && (visits[1]==46 || visits[1]==5) && last_visit(167)>=8) next=167; // Relaes
        if(here==167 && visits[1]==34)next=5; // Uszaa
        if(here==241 && visits[1]==5 && last_visit(167)>=8)next=167;
        if(here==167 && visits[1]==241)next=34;
        if(here==34 && visits[1]==167)next=46;
    }
    if(!next){
        for(unsigned i=0;i<8;i++)if(visit_charts[i]!=1 || visits[i]>7)return 0;
        if(here==1 && last_visit(46)>=14)next=46; // Reorte
        if(here==5)next=last_visit(241)>=last_visit(34)?241:34; // Zasoer or Quator
        if(here==7)next=1; // Break the Orerve–Oresqu sequence via Lave.
    }
    if(!next || !home70[next] || hops70[next]>3)return 0;
    int dx=4*(systems[next].x-systems[here].x),dy=2*(systems[next].y-systems[here].y);
    return dx*dx+dy*dy<=4900?next:0;
}
static int target(int here){
    int next=roam70(here);
    if(next)return next;
    if(need_shop()){
        if(here==4)return 2; // Leesti is directly in range from Riedquat.
        if(here==1)return 2;
    }
    int extra=excursion(here);if(extra)return extra;
    if(here>7){
        // Return via the shortest known route to the original patrol area.
        return home70[here];
    }
    if(here==3)return 1;
    // Alternate excursions via Uszaa or Orerve instead of repeating Reorte.
    if(here==4 && !route && active_role==CLASSIC && strategy==EFFICIENT &&
       current_chart==1 && patrol_ready && !retries && visit_count>=8 &&
       last_visit(46)>=8 && last_visit(46)<14 && last_visit(241)>=8 &&
       last_visit(34)>=8 && last_visit(206)>=8 && get(0x6534c)>=2800 && !invalid)
        return last_visit(5)>=last_visit(7)?5:7;
    if(here==4)return get(0x6534c)<1600?1:route?route:patrol_choice();
    if(here==5||here==6||here==7)return 4;
    if(here==2)return 1;
    if(gear(0)==13)return trading||active_role==TRADER?2:4;
    if(gear(0)==5&&gear(13)&&gear(8)&&get(0x6534c)>=57100)return 3;
    return 2;
}
// Project station waypoint into the ship basis. The initial offset takes
// the Cobra around the planet before turning towards the orbital station.
// Docking Mode: Fast approach is latched on arrival, never changed during braking.
static unsigned front,ecm,energy;
static bool quick,fast_approach=true,fast_final,short_course;
static unsigned returns;
static bool return_course(int here,int dest,unsigned fuel,unsigned distance){
    return here==4&&dest==6&&fuel==36&&distance==34;
}
// Extended combat can leave a Q15 axis beyond 34000 even on final
// approach. Check all nine components before using an outlier. Bound
// component drift to 10%, reject skew or reflection, and scale to Q9
// before the products. The waypoint sum is bounded by
// 3 * 4260000 * 36044 / 256, below INT_MAX.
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
#include "basis.inc"
// A torn station angle can span two VSYNC samples. Never steer using
// an invalid sample. Allow three frames before declaring a persistent fault.
static unsigned angle_wait;
static bool angle_ready(int angle){
    if(angle>=-1440&&angle<=1440){angle_wait=0;return true;}
    if(++angle_wait>3)stop("Bad alignment");
    return false;
}
static bool retreat,approach_hit,retry_final;
static unsigned aborts,last_damage,abort_base;
static unsigned exit_ticks,exit_turns;
// Last healthy flight sample, never read the wreck as the last live ship.
static unsigned seen_phase,seen_bank,seen_fore,seen_aft,seen_flags,seen_frame;
static const char *loss_phase;
static unsigned loss_bank,loss_fore,loss_aft,loss_flags,loss_age;
static unsigned roll_stall,roll_breaks;
static int best_roll_error;
// During a retreat roll should move the waypoint onto the pitch axis.
// Require meaningful progress, allowing for jitter and direction reversals.
static bool break_roll(int a,int b,int c,bool rolling){
    if(!rolling || !retreat || turn!=1 || dodging || head_on){
        roll_stall=0;
        return false;
    }
    int error=mag(a)*128/(mag(a)+mag(b)+1);
    if(!roll_stall || error+5<best_roll_error){
        best_roll_error=error;
        roll_stall=1;
        return false;
    }
    if(++roll_stall<16)return false;
    roll_stall=0;
    // Never pitch blindly towards a forward waypoint directly abeam.
    if(c>=0 && mag(b)<=c/70)return false;
    roll_breaks++;
    return true;
}
static void abort_run(void){
    roll_stall=0;
    traffic_reset();
    retreat=true;rejoining=approach_hit=false;
    turn=1;braked=3;delay_frames=0;angle_wait=0;aborts++;
}
// A roll towards an offset waypoint is too slow at docking speed. Pitch
// out of the lane first, then brake and reacquire the entrance.
static bool station_dodge(void){
    if(!dodging && !head_on)return false;
    int x=(int)get(0x69560+72),y=(int)get(0x69560+88),z=(int)get(0x69560+104);
    if(invalid || x< -1600 || x>1600 || y< -1600 || y>1600)return false;
    if(!dodging){
        if(z>=64100 || !lane_ship)return false;
        int up=0;
        for(unsigned i=0;i<2;i++){
            int a=(int)get(0x69560+76+4*i),b=(int)get(lane_ship+72+16*i);
            if(invalid || a< -34000 || a>34000 || b< -1550 || b>1550)return false;
            up+=a*(b-(i?y:x));
        }
        dodge_pitch=up>0?-60:60;
        dodge_start=elapsed;dodge_hold=0;
        dodging=true;dodge_fast=braked==2;
    }
    unsigned dt=elapsed-dodge_start;
    if(!dodge_hold && dt<110 && x*x+y*y<500*500){
        int forward=(int)get(0x69560+100);
        if(!invalid && forward>3500 && !(dt%3))hw->mouse(0,dodge_pitch);
        if(!held && !dodge_fast && dt>=8 && forward<30000 && !invalid){
            tap(114,16,0);
            if(held==114)dodge_fast=true;
        }
        return true;
    }
    if(held)return true;
    if(!dodge_hold){
        if(dodge_fast){
            tap(113,26,0);
            if(held!=113)return true;
            braked=3;
        }
        dodge_hold=elapsed+40;
        return true;
    }
    if((int)(dodge_hold-elapsed)>0)return true;
    // A late dodge consumes the room needed to line up and match roll.
    if(approach_hit || z>=62250){abort_run();return true;}
    dodging=head_on=false;lane_side=0;delay_frames=0;rejoining=true;
    return false;
}
#include "alignment.inc"
#include "follow.inc"
static bool aligned_jump;
static void yield_to_guide(void);
static void guide(void){
    int x=(int)get(0x646f4),y=(int)get(0x646f8),z=(int)get(0x646fc);
    if(invalid||x< -4000000||x>4000000||y< -4000000||y>4000000||z< -4000000||z>4000000){
        stop("Position unavailable");return;
    }
    if(turn==0 && z>235000 && mag(x)>150000)turn=1;
    // Intercept takes a tighter path around the planet. Do not change
    // its waypoint in mid-flight when the dashboard selection changes.
    int offset=short_course?220000:340000;
    int dx=((turn?0:(side?offset:-offset))-x),dy=-y,dz=(turn==2?260000:retreat?238000:225000)-z;
    // A fight can leave us behind the station. The straight line to the
    // inbound waypoint then passes through the hull. In cockpit units the
    // centre is z=262144. Keep a lateral offset until clear on the slot side.
    if(master_flight && active_role==CLASSIC && front==13 && turn==1 && !braked &&
       !retreat && !rejoining && z>257000 && z<=284000 &&
       mag(x)<7000 && mag(y)<7000){
        // Project the line to the approach waypoint onto the station plane.
        // 4200 cockpit units = 1050 ship units. Hold that clearance to the slot side.
        int radius=z>262144 ? (z-225000)*4200/37144 : 4200;
        if(x*x+y*y<radius*radius){
            if(mag(x)>=mag(y))dx+=(x<0?-22000:22000);
            else dy+=(y<0?-22000:22000);
        }
    }
    if(!turn && mag(dx)+mag(dy)+mag(dz)<42000){turn=1;return;}
    int dist=mag(dx)+mag(dy)+mag(dz);
    if(turn==1&&dist<2900&&braked){
        roll_stall=0;
        if(retreat){
            // Rescan before committing to a slow approach.
            if(elapsed%5)return;
            traffic();
            if(invalid || lane_ship || rear_ship || lane_side)return;
            retreat=false;retry_final=rejoining=true;
        }
        turn=2;return;
    }
    // Brake twice. Accelerate only on the aligned inbound run. Leave
    // the final 13,144 units for slowing down and matching station roll.
    // This ADF dispatches possible station launches at flight tick 499 mod 500.
    // At minimum speed Jameson advances about 3.75 ship units per tick.
    // Cross before that opportunity only when already centred and clear.
    if(turn==2 && master_flight && fast_final && braked==3 && !rejoining && !lane_side &&
       !lane_ship && !rear_ship && !approach_hit && z>=251200 && z<257600 &&
       mag(x)<360 && mag(y)<360 && (int)get(0x64634)>32600 && !invalid){
        unsigned until=499-get(0x5a904)%500;
        int projected=z/4+15*until/4;
        // For late clearance allow ten ticks for acceleration, then
        // require enough time to cross the threshold before dispatch.
        bool late=z>=254400;
        unsigned needed=late?10+(64800-z/4)/11:140;
        int vz=(int)get(0x646e4);
        if(!invalid && until>=needed && projected>=63600 && projected<=65050 && vz>=14 && vz<=16){
            tap(114,late?22:12,0);
            if(held==114){
                braked=4;
#ifdef TRACE_ELITE_STORES
                fprintf(stderr,"CROSS %u %d %u %d\n",frames,z/4,until,projected);
#endif
            }
            return;
        }
    }
    if(turn==2&&z>262144){stop("Missed entrance");return;}
    if(turn==2 && fast_final && braked==1 && z>225000 && z<240000 &&
       !lane_side && !lane_ship && !rear_ship && mag(x)<2400 && mag(y)<2400 &&
       (int)get(0x64634)>=32400 && !invalid){
        tap(114,20,1);if(held==114)braked=2;return;
    }
    if(turn==2&&braked==2&&z>249000){
        tap(113,26,1);if(held==113)braked=3;return;
    }
    if(turn==1&&dist<(front==13&&fast_final?7000:28000) && !braked){
        tap(113,62,3);if(held==113)braked=1;return;
    }
    // Aim short of the slot after yielding. Level out before switching to roll.
    if(turn==2 && rejoining){
        if(aligned_rejoin(x,y,z)){
#ifdef TRACE_ELITE_STORES
            if((int)get(0x64634)<=32500)fprintf(stderr,"ALIGN %u %d %d %d %d\n",frames,x,y,z,get(0x64634));
#endif
            rejoining=false;
        }
        else if(z>=254000 || approach_hit){abort_run();return;}
        // Aim for the alignment checkpoint on repeated go-arounds.
        // Entry still requires the same centring, angle and traffic checks.
        else {
            unsigned retries=aborts-abort_base;
            dz=(retries>=3?254100:retries>=2?254400:256000)-z;
        }
    }
    if(turn==2&&!rejoining&&z>252000&&((get(0x646dc)==0&&get(0x646e0)==0)||z>257000)){
        int angle=(int)get(0x6475c);
        int right=(int)get(0x6460c),up=(int)get(0x6461c);
        if(invalid||right< -35000||right>35000||up< -35000||up>35000){stop("Bad alignment");return;}
        if(!angle_ready(angle))return;
        int rot=mag(up)*360/(mag(up)+mag(right)+1);
        if((right<0)!=(up<0))rot=-rot;
        int diff=(angle+rot+2160+16)%720-360;
        if(diff>0)diff-=360;else diff+=360;
        int mouse=-diff*76/100;
        if(mouse)hw->mouse(mouse>48?48:mouse< -48?-48:mouse,0);
        delay_frames=2;return;
    }
    if(turn==2){
        // Stay on the chosen side until the departing ship has passed.
        int error=(lane_side && z<252000 ? lane_side*(master_flight?3000:1500) : 0)-x;
        dx=dz/32+(mag(error)>50?2*error:0);
        dy=dz/32+(mag(y)>50?-2*y:0);
    }
    int axis[3],basis[9];
    bool outside=false;
    for(int i=0;i<9;i++){
        int q=(int)get(0x6460c+(i/3)*4+(i%3)*16);
        basis[i]=q;
        if(q< -34000||q>34000)outside=true;
    }
    if(invalid || (outside && !navigation_basis(basis))){
        if(wait_for_basis(basis)){
            if(boost)boost(false);
            return;
        }
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"NAVFAIL %u turn=%u age=%u",frames,turn,age);
        for(int i=0;i<9;i++)fprintf(stderr," %d",basis[i]);
        fprintf(stderr,"\n");
#endif
        stop("Attitude unavailable");return;
    }
    nav_misses=0;
    for(int j=0;j<3;j++){
        int sum=0;
        for(int k=0;k<3;k++){
            int q=basis[3*j+k];
            int delta=k==0?dx:k==1?dy:dz;
            sum+=turn==2?(int)(((int64_t)delta*q)>>8):(delta/256)*q;
        }
        axis[j]=sum/128;
    }
    int a=axis[0],b=axis[1],c=axis[2];
    bool rolling=mag(a)>c/(turn==2?220:50) && mag(a)>mag(b)/12;
    if(turn || rolling || mag(b)>c/70)yield_to_guide();
    if(break_roll(a,b,c,rolling)){
        int pitch=c<0?32:mag(b)*165/(c+1)+1;
        hw->mouse(0,(b>=0?1:-1)*(pitch>32?32:pitch));
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"ROLLBREAK %u %d %d %d\n",frames,a,b,c);
#endif
    }else if(rolling){
        int d=mag(a)>mag(b)?55:mag(a)*155/(mag(b)+1)+1;
        hw->mouse((a>0?-1:1)*(b<0?-1:1)*(d>55?55:d),0);
    }else if(mag(b)>c/(turn==2?300:70)){
        int d=mag(b)>c/3?42:mag(b)*165/(mag(c)+1)+1;
        hw->mouse(0,(b>0?1:-1)*(d>42?42:d));
    }else if(dist>(short_course?175000:235000) && age>60 && !turn){
        aligned_jump=c>0 && mag(a)<=c/70 && mag(b)<=c/70;
        tap(66,10,49);
    }
    if(!delay_frames)delay_frames=turn==2?4:11;
}
// Check the last attacker against its current target and health. Cached view coordinates can freeze when a
// ship flies behind us. Project relative world coordinates into our axes.
static unsigned score;
static unsigned bank,fore,aft;
static bool witch;
static unsigned contact,shots;
struct Bearing { int relative[3], axes[2][3]; unsigned hp; };
static bool project_ship(unsigned p,int *view,struct Bearing *sample){
    const unsigned player=0x69560;
    if(p<0x6a000||p>0x7ff00||(p&3)||get(p+144)!=player||
       (get(p+112)!=1&&!(witch&&get(p+108)==30&&get(p+112)==0))||invalid)return false;
    unsigned hp=get(p+116);
    if(invalid||hp>10000)return false;
    if(sample)sample->hp=hp;
    int delta[3];
    for(unsigned i=0;i<3;i++){
        delta[i]=(int)(get(p+72+16*i)-get(player+72+16*i));
        if(invalid||delta[i]< -16000||delta[i]>16000)return false;
        if(sample)sample->relative[i]=delta[i];
    }
    for(unsigned j=0;j<3;j++){
        int sum=0;
        for(unsigned i=0;i<3;i++){
            int basis=(int)get(player+60+j*16+i*4);
            if(invalid||basis< -34000||basis>34000)return false;
            if(sample && j<2)sample->axes[j][i]=basis;
            sum+=delta[i]*basis;
        }
        view[j]=sum/32768;
    }
    return true;
}
static bool position(unsigned p,int *view){return project_ship(p,view,0);}
static bool beam_trial(void);
#include "pursuit.inc"
#include "flip.inc"
#include "departure.inc"
// Keep a verified attacker through turns, using live world coordinates.
// Fire and relative throttle use the buttons. Steering uses independent
// mouse deltas, so neither a burst nor braking should freeze the sight.
static bool tracking_pulse(void){
    return master_flight && !retries && !turn && !witch;
}
static bool track_attacker(void){
    int v[3];
    struct Bearing sample;
    if(!contact || !project_ship(contact,v,&sample)){
        contact=get(0x695f4);
        if(!project_ship(contact,v,&sample))return false;
    }
    int a=v[0],b=v[1],c=v[2],off=mag(a)+mag(b);
    int range=off+mag(c);
    if(invalid||range<5)return false;
    unsigned node=get(0x5add4);
    bool lock=node>=0x6a000 && node<=0x7fff4 && !(node&3) && get(node+8)==contact;
    if(invalid)return false;
    unsigned d2=(unsigned)a*a+(unsigned)b*b+(unsigned)c*c;
    if(!pursue_pulse(contact,d2,lock,fore==26 && aft==26,c,off,range))return false;
    if(change_angle && change_pass(contact,sample.hp,lock,b,d2)){
        hw->mouse(0,pass_pitch);
        delay_frames=2;return true;
    }
    if(!held && c>0 && (lock||off<c/22+12)){
        tap(112,5,0);shots++;
    }
    // Anticipate movement only when steering. Fire, throttle and safety
    // decisions above always use the observed target.
    intercept_aim(&sample,contact,elapsed,lock,c,&a,&b);
    off=mag(a)+mag(b);
    if(c>0 && off<c/100+3){delay_frames=1;return true;}
    if(mag(a)>mag(b)/6 && mag(a)>c/110){
        int dx=mag(a)>mag(b)/2?60:mag(a)*120/(mag(b)+1);
        hw->mouse((a>0?-1:1)*(b<0?-1:1)*dx,0);
    }else{
        int dy=c<1||mag(b)>c/3?62:mag(b)*135/(c+1)+1;
        hw->mouse(0,b>0?dy:-dy);
    }
    delay_frames=1;return true;
}
static bool pulse_defence(void){
    if(tracking_pulse())return track_attacker();
    unsigned p=get(0x695f4);
    if(p<0x6a000||p>0x7ff00||(p&3)||get(p+144)!=0x69560||invalid)return false;
    int a=(int)get(p+152),b=(int)get(p+156),c=(int)get(p+160);
    if(invalid||a< -20000||a>20000||b< -20000||b>20000||c< -20000||c>20000)return false;
    if(mag(a)+mag(b)+mag(c)<5)return false;
    contact=p;
    int x=0,y=0;
    if(c>0 && mag(a)+mag(b)<c/18+12){
        if(!held){tap(112,5,0);shots++;}
    }else if(mag(a)>mag(b)/5 && mag(a)>c/40){
        x=(a>0?-1:1)*(b<0?-1:1)*(mag(a)>mag(b)/2?60:mag(a)*120/(mag(b)+1));
    }else{
        int d=c<1||mag(b)>c/3?62:mag(b)*160/(c+1)+2;
        y=b>0?d:-d;
    }
    if(x||y)hw->mouse(x,y);
    delay_frames=3;
    return true;
}
#include "policy.inc"
#ifdef WITCH_REPLAY
#include "encounter.inc"
#define FIRST_PASS(normal,early) (retries?(normal):(early))
#else
#define FIRST_PASS(normal,early) (normal)
#endif
static bool guard,breaking,adaptive,intercept,marksman;
enum PursuitMode {NO_PURSUIT,PURSUIT,HUNTER,WIDE,LEAD,LEAD1,FOCUS};
static enum PursuitMode pursuit;
// Shorten the settling period after arrival only on a military ship.
// Preserve the standard controls when the commander has less equipment.
static bool intercept_ready(void){
    return intercept&&front==13&&energy;
}
// Follow a verified attacker through the approach, but hand back
// control permanently at the first braking point for this docking.
static bool following(void){
    return pursuit!=NO_PURSUIT&&intercept_ready();
}
// Three quiet seconds at 50 Hz, with energy reserves and both shields up.
static bool recovery_clear(void){
    return elapsed-last_damage>=150 && bank>=64 && fore && aft && turn<2 && !braked;
}
// Rear defence stays available after upgrades and on retries until braking.
static bool rear_evasion_allowed(bool flight){
    return master_flight && state==APPROACH && flight && !witch &&
           (!turn || (turn==1 && !braked));
}
static bool combat_window(void){
    return !turn||(turn==1&&!braked&&following());
}
static int fire_divisor(void){
    // Focus keeps Lead steering but waits for a narrower firing angle.
    // An actual lock still takes precedence over this estimate.
    return !following()?20:pursuit==FOCUS?16:pursuit==PURSUIT?15:12;
}
static unsigned burst_frames(bool sustained){
    if(pursuit==HUNTER&&intercept_ready()&&bank<48)return 3;
    return sustained?9:10;
}
static unsigned settle_frames(void){return intercept_ready()?36:110;}
static int pitch_gain(bool sustained){
    // Marksman corrects small pitch errors faster. The maximum input,
    // target checks, roll gain and military burst length remain unchanged.
    if(intercept_ready())return marksman?165:130;
    return sustained?88:95;
}
// Separate estimates for each destination. A failed attempt costs its
// full flight and reload time but earns no credit for unbanked kills.
static struct Tactic {unsigned points,seconds;} tactics[sizeof systems/sizeof *systems][2];
static int learning;
static unsigned attempt_start,attempt_score;
static unsigned merit(struct Tactic *t){
    // Neutral prior of one point in six minutes.
    return (t->points+1)*360000u/(t->seconds+360);
}
static void select_tactic(int dest,unsigned points,bool retry){
    if(!adaptive||front!=13||dest<=0||dest>=(int)(sizeof systems/sizeof *systems))return;
    struct Tactic *pair=tactics[dest];
    guard=retry?!guard:merit(pair+1)>=merit(pair);
    learning=dest;attempt_start=frames;attempt_score=points;
}
static void finish_tactic(unsigned points,bool saved){
    if(!learning)return;
    struct Tactic *t=&tactics[learning][guard];
    t->seconds+=(frames-attempt_start)/50;
    if(saved&&points>=attempt_score&&points<=9800)t->points+=points-attempt_score;
    learning=0;
}
static unsigned exposed_at;
static void reset_break(void){breaking=false;exposed_at=0;}
// A healthy opposite shield can hide a fatal hit on the exposed side.
// Recheck for 45 frames after the last low reading. Never request J
// during a witchspace encounter or while approaching the docking slot.
static bool break_away(int b,int c,bool locked){
    unsigned reserve=bank+(fore<aft?fore:aft);
    if(reserve<65){breaking=true;exposed_at=elapsed;}
    if(elapsed-exposed_at>=45||reserve>=89)breaking=false;
    if(!breaking||(locked&&bank>=32))return false;
    low_frames++;
    if(held==112&&!release())return true;
    if(c>0)hw->mouse(0,b>0?-60:60);
    else if(!held&&elapsed%12<4){tap(66,6,2);return true;}
    delay_frames=3;return true;
}
// Project an unlocked target one or two frames ahead. Store raw observations
// so the correction cannot accumulate or carry across a target change.
static void lead_target(int *v,bool locked,int *pitch){
    unsigned dt=elapsed-previous_frame;
    int c=v[2];
    int ahead=pursuit==LEAD1?1:2;
    bool fresh=tracking==contact&&dt&&dt<=6&&c>0&&!locked;
    for(int k=0;k<2;k++){
        int raw=v[k];
        if(fresh){
            int cap=c/20+6;
            v[k]+=clip((raw-previous_view[k])*ahead/(int)dt,-cap,cap);
        }
        previous_view[k]=raw;
    }
    previous_view[2]=c;tracking=contact;previous_frame=elapsed;
    if(c>0&&mag(v[0])+mag(v[1])<c/4)*pitch=220;
}
// Beam pilot, disengage after earning a point until threatened again.
#define BEAM_TRIAL 1
#ifdef BEAM_TRIAL
static unsigned crowd,escape_until,evade_start;
// B56C route experiment. Distances in ship coordinates, time in guest frames.
static struct PursuitSample history53[12];

static unsigned cursor53,route_count,near_count;
static bool close_aim;
static int costs[3],route_sign;
static bool locked53(void){
    unsigned node=get(0x5add4);
    return contact && node>=0x6a000 && node<=0x7fff4 && !(node&3) && get(node+8)==contact;
}
#include "fraction.inc"
static void forecast53(unsigned p,unsigned type,struct Bearing *s){
    unsigned id=p|(type<<20);
    struct PursuitSample *old=0;
    for(int i=0;i<12;i++)if(history53[i].ship==id){old=history53+i;break;}
    if(!old)old=&history53[cursor53++%12];
    unsigned dt=elapsed-old->tick;
    bool fresh=old->ship==id && dt==5;
    int vel[3],axis[3];
    for(int i=0;i<3;i++){
        int diff=s->relative[i]-old->r[i];
        if(mag(diff)>600)fresh=false;
        vel[i]=diff/5;
        old->r[i]=s->relative[i];
        axis[i]=(int)get(p+68+i*16);
        if(axis[i]<-34000 || axis[i]>34000)fresh=false;
    }
    old->tick=elapsed;old->ship=id;
    if(!fresh || invalid)return;
    near_count++;
    bool danger=false;
    for(int t=10;t<=20;t+=10){
        for(int k=0;k<3;k++){
            // Approximate displacement after pitching above or below course.
            int step=(k-1)*(t==10?46:157),r2=0,along=0;
            for(int i=0;i<3;i++){
                int r=s->relative[i]+vel[i]*t-step*s->axes[1][i]/32768;
                r2+=r*r;along-=r*axis[i];
            }
            along/=32768;
            long long square=(long long)along*along;
            int miss=square>=r2?0:r2-(int)square;
            if(r2<350*350)costs[k]+=4000+(350*350-r2)/32;
            // 18-degree outer cone, higher cost near the centre.
            if(along<=0 || miss>r2/10)continue;
            if(k==1)danger=true;
            costs[k]+=(1024-(int)cone_fraction(miss,r2))*2048/(along+500);
        }
    }
    if(danger)route_count++;
}
#include "fire.inc"
static void observe_group(void){
    if(age<6){
        for(int i=0;i<12;i++)history53[i].ship=0;
        crowd=escape_until=evade_start=0;
    }
    if(elapsed%5)return;
    aimed=behind=steady=0;close_aim=false;costs[0]=costs[1]=costs[2]=0;route_count=near_count=0;
    unsigned node=get(0x5adcc),first=0,n=0;
    for(int i=0;i<32&&node&&!invalid;i++){
        if(node<0x6a000||node>0x7fff4||(node&3))break;
        unsigned p=get(node+8);node=get(node);
        int v[3];struct Bearing sample;
        if(!project_ship(p,v,&sample)||p==first)continue;
        unsigned kind=get(p+108);
        if(!kind||kind>=49||kind==44||kind==47||!get(p+116))continue;
        if(mag(v[0])+mag(v[1])+mag(v[2])>7500)continue;
        if(!first)first=p;
        if(n<2)n++;
        if(p==contact && v[2]>0 && mag(v[0])+mag(v[1])<v[2]/5+24)close_aim=true;
        firing_risk(p,&sample,v[2]);forecast53(p,kind,&sample);
    }
    if(invalid || node){crowd=0;escape_until=elapsed;return;}
#ifdef TRACE_ELITE_STORES
    if(n>=2&&crowd<2)fprintf(stderr,"GROUP %u %u %u %u %u %u\n",frames,deaths,fore,aft,bank,score);
#endif
    crowd=n;
}
static bool retreating(void){return score>banked;}
static bool beam_trial(void){
    return master_flight && classic && front==5 && ecm && !energy && !witch && !turn;
}
#endif
// Allow a military patrol to continue up to six unbanked points while
// energy is strong. Keep the existing low-shield and age cutoffs.
static bool homeward(void){
    return master_flight && classic && (front==13 || (front==5 && ecm)) && energy &&
           state==APPROACH && !turn && !witch && (age>=16000 || (defensive_role() && score>banked) || (score>banked && (score-banked >= (front==13 && bank>=88 ? (active_role==MERCENARY ? 8u : 6u) : 2u) || bank<80 || (front==13 && (aft<10 || fore<10)))));
}
// Keep the escape steering. Fire only through the game's live sight
// at an armed ship confirmed to be attacking us. Never change throttle.
static void counter_fire(void){
    if(!beam_trial() || held || invalid)return;
    unsigned node=get(0x5add4);
    if(invalid || node<0x6a000 || node>0x7fff4 || (node&3))return;
    unsigned p=get(node+8);
    int v[3];
    if(invalid || breaking_off() || !position(p,v) || v[2]<=0 || !get(p+116))return;
    unsigned type=get(p+108);
    if(!type || type>=49 || type==44 || type==47 || !(get(p+176)&255) || invalid)return;
    unsigned wait=delay_frames;
    tap(112,4,0);
    delay_frames=wait;
    if(held==112){
        shots++;
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"COUNTER %u %u %u %d\n",elapsed,p,type,v[2]);
#endif
    }
}
#include "chase.inc"
#include "engagement.inc"
#define MODEL79 1
#define LIMIT79 1024
#include "predict79.inc"
#include "risk.inc"
#include "withdraw.inc"
#include "select.inc"
#include "wing.inc"
#include "vector94.inc"
static bool defend(void){
#ifdef WITCH_REPLAY
    if(!deaths)return legacy();
#endif
    if(gear(0)==4)return pulse_defence();
#ifdef BEAM_TRIAL
    struct Bearing sample,*bearing=beam_trial()?&sample:0;
#else
    struct Bearing *bearing=0;
#endif
    int v[3];
    if(!contact||!project_ship(contact,v,bearing)){
        contact=get(0x695f4);
        if(!project_ship(contact,v,bearing))return false;
    }
    int a=v[0],b=v[1],c=v[2];
    if(mag(a)+mag(b)+mag(c)<5)return false;
    int x=0,y=0;
    // A fitted energy unit supports longer bursts. Steer during fire.
    bool sustained=energy&&(front==5||front==13);
    unsigned node=get(0x5add4);
    bool locked=node>=0x6a000&&node<=0x7fff4&&!(node&3)&&get(node+8)==contact;
    int lead[2]={0};
    if(front==13 && master_flight && classic && !witch && manoeuvre69(a,b,c,locked))return true;
    if(wing_control(a,b,c,locked,false))return true;
    bool matched=pace(contact,a,b,c,locked,lead);
#ifdef TRACE_ELITE_STORES
    if(!invalid && (!turn || inbound_fight()) && !witch && c>0 && c<5500){
        bool saved=invalid;
        fprintf(stderr,"AIM %u %u %d %d %d %d %d %d %u %u %u %u %u %u\n",frames,contact,a,b,c,locked,lead[0],lead[1],held,brake_frames,get(0x69578),get(0x69560+72),get(0x69560+88),get(0x69560+104));
        fprintf(stderr,"SHIP %u %u %u %u %d %d %d %d %d %d %u %u %u\n",frames,contact,get(contact+108),get(contact+24),(int)get(contact+68),(int)get(contact+84),(int)get(contact+100),(int)get(contact),(int)get(contact+4),(int)get(contact+8),get(contact+116),get(contact+176),get(contact+56));
        invalid=saved;
    }
#endif
    if(master_flight && (!turn || inbound_fight()) && !witch && !matched){
        int off=mag(a)+mag(b);
        unsigned range2=(unsigned)a*a+(unsigned)b*b+(unsigned)c*c;
        if(clear_shot81(c,locked)){
            (void)requested_brake(contact,range2,c,off,locked);
        }else combat_throttle(contact,range2,c,off,locked);
    }
    int pitch=pitch_gain(sustained),roll=120;
    unsigned burst=burst_frames(sustained);
#ifdef BEAM_TRIAL
    if(bearing){
        if(c>1200)pitch=165;
        intercept_aim(&sample,contact,elapsed,locked,c,&a,&b);
    }
#endif
    if(!classic){
        predict(v,locked,&pitch,&roll,&burst);a=v[0];b=v[1];
    }else if((pursuit==LEAD||pursuit==LEAD1||pursuit==FOCUS)&&following()&&!witch){
        lead_target(v,locked,&pitch);a=v[0];b=v[1];
    }
    if(guard&&!witch&&front==13){
        if(break_away(b,c,locked))return true;
    }else if(!classic&&conserving){
        low_frames++;
        if(held==112)release();
        hw->mouse(42,c>0?-50:24);delay_frames=3;return true;
    }
    bool selective=master_flight && classic && sustained && !turn && !witch && c>750;
    int gate=matched?c/48+9:c/fire_divisor()+23;
    if(selective && gate>c/32+14)gate=c/32+14;
    // At long range only fire with the game's current sight confirmation.
    if(master_flight && classic && front==13 && energy && !witch &&
       (!turn || inbound_fight()) && c>=4000)gate=0;
    if(c>0 && (locked||mag(a)+mag(b)<gate) && !held){
        tap(112,burst,0);shots++;if(fight.id==contact && held==112)fight.bursts++;
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"TRIGGER %u %u %u %d %d %d %d %u\n",frames,shots,contact,c,mag(a)+mag(b),locked,matched,burst);
#endif
    }
    if(vector94(v[0],v[1],v[2],locked))return true;
    // Avoid steering past a centred target while waiting for lock.
    if(locked||(following()&&c>0&&mag(a)+mag(b)<c/100+4)){
        delay_frames=1;return true;
    }
    if(wing_control(v[0],v[1],v[2],locked,true))return true;
    // Lasers fire on the present line of sight. Lead only the mouse.
    if(matched){
        if(c<1700 && a*lead[0]+b*lead[1]>0)pitch=150;
        a+=lead[0];b+=lead[1];
    }
    if(mag(a)>mag(b)/6 && mag(a)>c/130){
        x=(a>0?-1:1)*(b<0?-1:1)*(mag(a)>mag(b)/2?60:mag(a)*roll/(mag(b)+1));
    }else if(c<1||mag(b)>c/150){
        int d=c<1||mag(b)>c/3?62:mag(b)*pitch/(c+1)+1;
        y=b>0?d:-d;
    }
    if(x||y)hw->mouse(x,y);
    delay_frames=sustained?1:2;
    return true;
}
// Elite's F12 desktop, icon-bar Save submenu and drag to the open root.
// Coordinates are RISC OS units for the verified 3.11 desktop configuration.

static bool desktop_at(int x,int y){
    int dx=x-hw->x,dy=y-hw->y;
    if(!dx&&!dy)return true;
    if(hw->mouse(dx>48?48:dx< -48?-48:dx,dy>48?48:dy< -48?-48:dy))delay_frames=2;
    return false;
}
static bool manual_save;
// Type 47 mission word. The guest sets -999 when the ship is
// destroyed and grants equipment slot 10 on the subsequent docking.
static unsigned mission47,autolock;
static const char *mission_stage(unsigned v){
    switch(v){
    case 0:return "Waiting";
    case 1:return "Briefed";
    case 3:return "Active";
    case (unsigned)-999:return "Dock for reward";
    case 99999:return "Complete";
    default:return "Unknown";
    }
}
static unsigned saved_score,saved_weapon,saved_ecm,saved_energy,saved_lock,saved_mission;
static void remember_gear(void){
    saved_score=get(0x5a960);saved_weapon=gear(0);
    saved_ecm=gear(13);saved_energy=gear(8);
    saved_lock=gear(10);saved_mission=get(0x5ae18);
}
static int saved_system;
static unsigned saved_cash;
static bool clean_arrival;
static void open_checkpoint(void){
    if(window_open)return;
    hw->save_window(true);
    window_open=true;
    checkpoint_frame=frames;
    plg_stage();
}
static void save_tick(void){
    if((hw->disc_crc!=0x156d7bd6&&hw->elite_build!=0x156d7bd6)||++saving_ticks>1400){stop("Save interrupted");return;}
    if(delay_frames){delay_frames--;return;}
    if(saving_step==1){
        if(hw->mode13)return;
        saving_step++;
    }
    if(saving_step<9 && hw->mode13){stop("Desktop changed");return;}
    switch(saving_step){
    case 2:if(desktop_at(1016,72)){tap(113,8,18);saving_step++;}break;
    case 3:if(desktop_at(1016,156))saving_step++;break;
    case 4:if(desktop_at(1180,156)){delay_frames=24;saving_step++;}break;
    case 5:
        // Elite remembers the pathname after a successful Save As or load.
        // Return submits that name. Never retry a slow SD commit by dragging.
        if(hw->save_seq || (resumed_pilot && hw->jameson_file && hw->jameson_reads)){
            if(held)return;
            open_checkpoint();
            tap(71,6,12); // RISC OS Return
            saving_step=7;
            break;
        }
        if(desktop_at(1140,124)){
            open_checkpoint();
            if(hw->button(112,true)){held=112;release_in=400;delay_frames=20;saving_step++;}
        }break;
    case 6:if(desktop_at(564,892)&&release()){delay_frames=60;saving_step++;}break;
    case 7:if(hw->save_seq!=sequence){plg_commit();saving_step++;}break;
    case 8:if(desktop_at(1016,72)){tap(112,5,18);saving_step++;}break;
    case 9:if(hw->mode13 && result!=waiting){
        plg_commit();plg_cancel();
        saving_step=0;
        finish_tactic(saved_score,true);
        bank_return(saved_system,saved_score);resolve_run(true);
        window_open=false;
        note_stop(saved_system,saved_cash,clean_arrival);
        confirmed_stop(saved_system,banked);
        if(manual_save){manual_save=false;stop("Saved");}
        else phase(READY,30);
    }break;
    }
}
static unsigned last_save;
static bool fuel_retry;
static bool can_retry_fuel(unsigned cargo,unsigned food,unsigned computers){
    // The market quantities have already been checked against hold capacity.
    return !fuel_retry&&cargo<=1&&cargo==food+computers;
}
static bool autosave=true;
static bool jameson(void){
    return get(0x5a698)==0x656d614a && get(0x5a69c)==0x006e6f73 && !invalid;
}
static void begin_save(void){
    remember_gear();
    if(invalid){stop("Commander unreadable");return;}
    window_open=false;manual=false;reason=0;saving_step=1;saving_ticks=0;sequence=hw->save_seq;
    tap(12,8,100);
}
// On death, let the title reappear, then load the saved commander via Filer.
static bool short_reload(void){return quick&&saved_weapon==13&&strategy!=RAID;}
// A death can leave the title visible after F12. Retry once, only
// while the verified game remains in mode 13. Keep the original deadline.
static bool instruments;
#include "jameson_icon.inc"
static unsigned file_x,file_y;
static bool desktop_retry,loading_jameson;
static unsigned launch_reads,launch_disc;
static bool cmd(const char *,char *,uint32_t);
static void recover_tick(void){
    if((hw->disc_crc!=0x156d7bd6&&hw->elite_build!=0x156d7bd6)||++saving_ticks>1900){stop("Recovery timeout");return;}
    if(delay_frames){delay_frames--;return;}
    if(loading_jameson && (!hw->writable||!hw->jameson_file||hw->disc_crc!=launch_disc)){
        stop("Check commander disc");return;
    }
    switch(saving_step){
    case 10:
        desktop_retry=false;file_x=0;
        if(!hw->mode13||!recognised(hw)){stop("Session lost");return;}
        if(get(0x651d8)==640 && get(0x653a0)!=6){tap(12,6,24);saving_step++;}
        break;
    case 11:
        if(!desktop_retry&&saving_ticks>580&&hw->mode13&&recognised(hw)&&
           get(0x651d8)==640&&get(0x653a0)!=6&&!invalid){
            desktop_retry=true;tap(12,10,65);break;
        }
        if(hw->mode13)break;
        if(!jameson_at(hw->base.ram,file_x,file_y)){
            file_x=0;
            if(!find_jameson(hw->base.ram,&file_x,&file_y)){
                file_x=0;
                if(saving_ticks>1100)stop("Show Jameson and load manually");
                else delay_frames=20;
                break;
            }
        }
        if(desktop_at(file_x*2,1024-file_y*4)){
            if(!find_jameson(hw->base.ram,&file_x,&file_y) ||
               hw->x!=(int)file_x*2 || hw->y!=1024-(int)file_y*4){
                file_x=0;break;
            }
            launch_reads=hw->jameson_reads;
            tap(112,2,1);saving_step++;
        }
        break;
    case 12:tap(112,2,24);saving_step++;break;
    case 13:
        if(hw->jameson_reads==launch_reads){
            if(saving_ticks>1100)stop("Load Jameson manually");
            return;
        }
        if(!hw->mode13 && desktop_at(1016,72)){tap(112,5,28);saving_step++;}
        break;
    case 14:
        if(hw->mode13 && recognised(hw)){tap(112,5,24);saving_step++;}
        break;
    case 15:
        if(loading_jameson){
            if(result==waiting||!instruments||held)return;
            loading_jameson=false;saving_step=0;phase(IDLE,0);
            char reply[4];
            if(get(0x6534c)==1000 && system_id(0x65258)==1 && score==0 &&
               !a3000_pilotlog_fresh(hw))
                stop("Confirm Jameson with Start");
            else if(!cmd("start",reply,sizeof reply))stop("Check loaded Jameson");
            else loaded_from_disc=true;
            return;
        }
        if(result!=waiting && !get(0x65910) && get(0x6534c)==saved_cash && system_id(0x65258)==saved_system &&
           get(0x5a960)==saved_score && gear(0)==saved_weapon && gear(13)==saved_ecm &&
           gear(8)==saved_energy && gear(10)==saved_lock && get(0x5ae18)==saved_mission &&
           jameson() && !invalid){
            saving_step=0;contact=tracking=0;turn=0;invalid=false;reloads++;conserving=false;reset_break();
            finish_tactic(0,false);
            variation=(retries*67)%300;retry_delay=(retries*123)%600;
            phase(READY,30);
        }
        break;
    }
}
// Derived from the ARM status routine at &1c1bc. Each limit is inclusive.
static const struct Grade {unsigned minimum;const char *name;} grades[]={
    {0,"Harmless"},{50,"Mostly Harmless"},{400,"Poor"},{1000,"Average"},
    {1500,"Above Average"},{2500,"Competent"},{4500,"Dangerous"},
    {6000,"Deadly"},{8000,"Very Deadly"},{ELITE_POINTS,"Elite"}
};
static unsigned grade(unsigned score){
    unsigned n=0;
    while(n+1<sizeof grades/sizeof *grades && score>=grades[n+1].minimum)n++;
    return n;
}
static void observe(void){
    instruments=false;
    if(result==waiting)return;
    invalid=false;
    score=get(0x5a960);front=gear(0);ecm=gear(13);energy=gear(8);
    mission47=get(0x5ae18);autolock=gear(10);
    instruments=!invalid && score<=0x7fffffff;
}
// Walk at most 32 live object nodes. Type 54 is the missile tested by
// the game's ECM handler. Ignore missiles heading towards other ships.
static bool scan_threats(bool acquire){
    unsigned best=0,nearest=16000;
    unsigned choice=0,cost=~0u,tier=~0u;
    unsigned node=get(0x5adcc);
    for(unsigned i=0;i<32&&node;i++){
        if(node<0x6a000||node>0x7fff4||(node&3)||invalid)return false;
        unsigned p=get(node+8);
        if(p>=0x6a000&&p<=0x7ff00&&!(p&3)&&get(p+108)==54&&
           get(p+144)==0x69560&&get(p+116)<=10000&&!invalid)return true;
        if(acquire){
            int v[3];
            if(position(p,v)){
                unsigned range=mag(v[0])+mag(v[1])+mag(v[2]);
                unsigned distance=range;
#ifdef BEAM_TRIAL
                // Keep scanning for missiles even when a ship is outside the cone.
                if(beam_trial() && (v[2]<=0 || mag(v[0])+mag(v[1])>v[2]))range=16000;
#endif
                // Prefer a short firing solution when acquiring a new contact.
                if(master_flight && classic && front==13 && energy && !turn && !witch && range<10000){
                    if(v[2]<0)range+=1400;
                    else if(mag(v[0])+mag(v[1])<v[2]/3)range=range*2/3;
                }
                if(distance<10000 && range<16000 && active_role==CLASSIC && master_flight && classic &&
                   front==13 && energy && !turn && !witch && bank>=60){
                    unsigned hp=get(p+116),type=get(p+108);
                    if(hp && type && type<49 && type!=44 && type!=47 && (get(p+176)&255) && !invalid){
                        // Rank only new contacts. Approximate turn, closure and
                        // three-damage military laser hits in frame equivalents.
                        unsigned lateral=mag(v[0])+mag(v[1]);
                        unsigned angle=lateral*48/(lateral+mag(v[2])+1);
                        unsigned align=v[2]<0?96-angle:angle;
                        unsigned close=distance>2500?(distance-2500)/50:0;
                        unsigned ticks=align+close+9*((hp+2)/3);
                        // Recent incoming fire outranks proximity. Use physical
                        // distance before the front/rear acquisition bias.
                        unsigned priority=1+distance/750;
                        if(age>36 && elapsed-last_damage<36 && p==get(0x695f4))priority=0;
                        if(priority<tier || (priority==tier && ticks<cost)){
                            tier=priority;choice=p;cost=ticks;
                        }
                    }
                }
                if(range<nearest){nearest=range;best=p;}
            }
        }
        node=get(node);
    }
    if(!invalid && choice && choice!=best && nearest>=600){
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"THREAT77 %u %u %u %u %u\n",frames,best,choice,cost,tier);
#endif
        best=choice;
    }
    if(!invalid&&best)contact=best;
    return false;
}
static unsigned last_ecm,ecm_uses;
static unsigned diversions,witch_start,witch_gain,last_alien;
// The diversion routine at &19780 creates type 30 ships with type 13
// escorts. Only engage live objects targeting the player.
static void hunt(unsigned dest,unsigned fuel){
    if(!witch){
        witch=true;diversions++;witch_start=score;last_alien=elapsed;
        contact=tracking=0;
    }
    if(age>3600||dest!=arrived||get(0x65288)>fuel||invalid){stop("Check escape course");return;}
    if(held&&held!=112)return;
    bool countdown=get(0x653a0)==3;
    if(!countdown&&(front!=13||bank<72||age>=1450||score>witch_start)){
        if(held&&!release())return;
        tap(65,6,1);return;
    }
    if(front==13){
        int v[3];
        if(!contact||!position(contact,v)){contact=0;scan_threats(true);}
        if(contact&&defend()){last_alien=elapsed;return;}
        if(countdown||elapsed-last_alien<80)return;
    }
    if(held&&!release())return;
    tap(65,8,25);
}
// Budget for crossing the final corridor after a go-around. Capped
// per approach, never renewed by further traffic. No extra combat time.
// An outgoing ship can force a retreat on the same update that the
// game docks us. Only accept that transition at the expected station.
static bool arrived_during_retreat(unsigned here){
    if(turn!=1 || !retreat || !braked || here!=arrived || aborts==abort_base || invalid)return false;
    int x=(int)get(0x646f4),y=(int)get(0x646f8),z=(int)get(0x646fc);
    return !invalid && x>=-500 && x<=500 && y>=-500 && y<=500 &&
           z>=258000 && z<=262144 && jameson() && !invalid;
}
static bool final_grace(unsigned flight,int here){
    if(state!=APPROACH || here!=arrived || invalid || !braked || !turn || turn>2)return false;
    if(age>(abort_base!=aborts?54000u:41000u))return false;
    if(!flight)return turn==2 || arrived_during_retreat(here);
    int x=(int)get(0x646f4),y=(int)get(0x646f8),z=(int)get(0x646fc);
    if(invalid || z>262144)return false;
    if(age>52000)
        return turn==2 && !retreat && !dodging && z>=252000 &&
               x>=-500 && x<=500 && y>=-500 && y<=500;
    if(abort_base!=aborts)
        return x>=-12000 && x<=12000 && y>=-12000 && y<=12000 && z>=210000;
    return turn==2 && !retreat && !rejoining && !dodging && !approach_hit &&
           x>=-500 && x<=500 && y>=-500 && y<=500 && z>=252000;
}
#include "chart.inc"
static void fly(const struct machine_hook_io *io){
    if(held && (!release_in||!--release_in) && !release())return;
    monitor(io);observe();
    if(manual)return;
    if(started)frames++;
    else if(instruments&&state>=READY){started=true;initial_score=banked=score;}
    if(saving_step){
        invalid=false;
        unsigned before=saving_step;
        if(before>=10)recover_tick();else save_tick();
        // Drag timing follows guest frames and the observed desktop pointer.
        // Both Return and mouse release end turbo until the SD commit is acknowledged.
        // Step 10 also waits for Game Over to finish. Only the cold load
        // may accelerate this step. Step 11 starts when we request the Filer.
        if(auto_turbo && boost && !invalid && !manual &&
           (((saving_step>=11 || (saving_step==10 && loading_jameson)) && saving_step<=15) || (saving_step>=1 && saving_step<=6) ||
            ((saving_step==8 || saving_step==9) && hw->save_seq!=sequence)))
            boost(true);
        return;
    }
    if(!compatible(io)||!hw->mode13||!recognised(hw)){
        if(state>TITLE)stop("Session lost");
        else phase(IDLE,0);
        return;
    }
    invalid=false;
    // F7 reuses live instrument fields. Only monitor the screen during
    // the docked preview, then verify the full course again from F8.
    if(state==DATA_VIEW){
        unsigned screen=get(0x65910);
        if(invalid || (screen!=0 && screen!=4)){
            if(screen==10 || ++unstable>60)stop("Check system data");
            return;
        }
        unstable=0;
        elapsed++;
        // Start the ten seconds only once Elite has drawn the page.
        if(!age){
            preview_ticks++;
            if(preview_ticks%5)return;
            if(data_heading()){preview_seen++;age=1;return;}
            if(preview_ticks<150){
                if(preview_ticks%50==0 && !held && get(0x654b8)==21 && !invalid){
                    preview_retries++;request_page();
                }
                return;
            }
            // Cosmetic failure: skip the wait, still require the full F8 check.
            preview_misses++;
        }else if(age++<DATA_FRAMES)return;
        if(held){stop("Check system data");return;}
        phase(LAUNCH,0);tap(8,5,23);return;
    }
    unsigned session=get(0x654b8),flight=get(0x65910),cash=get(0x6534c),fuel=get(0x65394);
    // Cache eligibility here so a web status read never touches guest RAM.
    patrol_ready=!trading && front==13 && ecm && energy && cash>=2000;
    int here=system_id(0x65258),dest=system_id(0x6524c);
    if(invalid||!here||fuel>70||(flight!=0&&flight!=10)){
        if(state>TITLE){if(++unstable>60)stop("Unknown state");}
        else phase(IDLE,0);
        return;
    }
    if(state==IDLE){
        if(hw->disc_crc!=0x156d7bd6 && hw->elite_build==0x156d7bd6 && hw->jameson_file &&
           hw->writable && !session && !flight && get(0x651d8)==640 && !invalid){
            launch_disc=hw->disc_crc;launch_reads=hw->jameson_reads;
            phase(TITLE,0);return;
        }
        if(hw->disc_crc==0x156d7bd6 && !hw->save_seq && hw->writable&&here==1&&!flight&&session==0&&get(0x651d8)==640&&cash==1000&&!invalid)phase(TITLE,0);
        return;
    }
    age++;elapsed++;
    if(state==TITLE){
        // Only accelerate the initial title wait for a verified commander disc.
        if(auto_turbo && boost && hw->disc_crc!=0x156d7bd6 && hw->disc_crc==launch_disc &&
           hw->jameson_file && hw->writable && !flight && !session)boost(true);
        if(session==21){stop("Use Start when docked");return;}
        if(age>=HOLD && hw->disc_crc!=0x156d7bd6){
            loading_jameson=true;saving_step=10;saving_ticks=delay_frames=0;return;
        }
        if(age>=HOLD){phase(READY,0);tap(112,5,36);}
        return;
    }
    if(state==READY && !session && age<160)return;
    if(state==READY && resumed_pilot && session==21 && !flight && instruments){
        plg_load(here,cash,score);
        // The native load also works on discs without the optional log.
        if(loaded_from_disc){loaded_from_disc=false;confirmed_stop(here,score);}
    }
    if(get(0x653a0)==6){
#ifdef TRACE_ELITE_STORES
        fprintf(stderr,"LOSS %u %u %u\n",frames,crowd,bank);
#endif
        loss_phase=seen_phase?task[seen_phase]:"Unknown";
        loss_bank=seen_bank;loss_fore=seen_fore;loss_aft=seen_aft;
        loss_flags=seen_flags;loss_age=elapsed-seen_frame;
        seen_phase=0;
        if(pending_stop)profit[pending_stop]=0;
        end69("Game over");resolve_run(false);deaths++;witch=false;
        if(boost)boost(false);
        if(a3000_has_audio_mute(hw))hw->audio_mute_ms(0);
        if(!autosave||(!hw->save_seq&&!resumed_pilot)||!saved_cash||retries>=12){stop("Game over");return;}
        clear_run();release();retries++;saving_step=10;saving_ticks=0;delay_frames=short_reload()?110:230;return;
    }
    if(session!=21 || result==waiting){if(++unstable>60)stop("Session changed");return;}
    unstable=0;
    if((age>40000 && !final_grace(flight,here)) || (state<TRANSIT && age>1800)){stop("Action timeout");return;}
    // Check before the launch delay and held-key returns. Continue during
    // countdown, but never treat the destination or witchspace as an exit.
    if(departing && (state==HYPER || state==TRANSIT) && flight && here!=arrived){
        if(departure_guard(get(0x653a0)))return;
    }else if(state!=HYPER)departing=yielding_exit=false;
    // Leave the busy departure axis only after clearing the guarded
    // corridor, during countdown, when military repairs are needed.
    if(state==TRANSIT && flight && here!=arrived && !witch && !departing && !yielding_exit &&
       front==13 && (!ecm||!energy) && exit_ticks<90 && get(0x653a0)==3 && !invalid){
        int z=(int)get(0x69560+104);
        if(z>38500 && z<44000 && !invalid){
            if(!exit_ticks++)exit_turns++;
            if(!(elapsed%3))hw->mouse(42,55);
        }
    }
    bool diverted=state==TRANSIT&&flight&&(get(0x653a0)==4||(witch&&get(0x653a0)==3));
    if(witch&&!diverted){
        if(score>witch_start)witch_gain+=score-witch_start;
        witch=false;contact=tracking=0;age=0;if(held==112)release();
    }
    bool rear_hit=false;
    bool allow_evasion=rear_evasion_allowed(flight);
    if((state==APPROACH||diverted)&&flight){
        unsigned old_fore=fore,old_aft=aft,old_bank=bank;
        bank=get(0x5a93c);fore=get(0x5a934);aft=get(0x5a938);
        if(invalid||bank>255||fore>255||aft>255){stop("Check shields");return;}
        if(fore<old_fore || aft<old_aft || bank<old_bank){
            last_damage=elapsed;
            if(turn==2 && (lane_side || dodging || rejoining || retry_final))approach_hit=true;
        }
        damage_tick79(old_bank,old_fore,old_aft);
        bool aft_damage=allow_evasion && rear_seen && old_fore<=fore &&
            ((old_aft>aft && old_aft-aft<=12) || (!aft && fore && old_bank>bank && old_bank-bank<=12));
#ifdef TRACE_ELITE_STORES
        if(aft_damage)fprintf(stderr,"AFT %u %u %u %u %u %u %u\n",frames,old_aft,aft,bank,turn,held,contact);
#endif
        if(allow_evasion)rear_hit=rear_pressure(old_fore,old_aft,old_bank);
        if(aft_damage && (!turn || (turn==1 && !braked)))tail_pending=elapsed;
        // Re-engage if fresh damage makes the abandoned target relevant again.
        if(ignored && (fore<old_fore || aft<old_aft || bank<old_bank))ignored=0;
        conserving=bank<(conserving?42:24);
    }
    if(flight && (state==APPROACH || state==TRANSIT || state==HYPER) && !invalid){
        unsigned b=bank,f=fore,a=aft;
        if(state!=APPROACH&&!diverted){
            b=get(0x5a93c);f=get(0x5a934);a=get(0x5a938);
        }
        if(!invalid && b && b<=255 && f<=255 && a<=255){
            seen_bank=b;seen_fore=f;seen_aft=a;seen_frame=elapsed;seen_phase=state;
            seen_flags=(ecm?1:0)|(yielding_exit||lane_side||rear_ship||lane_ship?2:0)|(contact?4:0)|(witch?8:0);
        }
    }
    if(state==APPROACH && flight && beam_trial() && !invalid){
        observe_group();
    }else crowd=escape_until=0;
    bool proactive=!run_since && energy && !defensive_role() && !homeward();
#ifdef BEAM_TRIAL
    proactive=proactive||(beam_trial()&&!retreating());
#endif
    if((state==APPROACH||diverted)&&flight&&ecm&&(!held||held==112)&&!(elapsed%FIRST_PASS(5,4))&&
       scan_threats(proactive&&combat_window()&&!contact&&age>((intercept_ready() || (active_role==MERCENARY && front==13 && bank>=88))?35:FIRST_PASS(100,80)))&&elapsed-last_ecm>FIRST_PASS(50,40)){
        if(held&&!release())return;
        tap(41,8,2);last_ecm=elapsed;ecm_uses++;return;
    }
    // Keep collision prediction independent of weapon and retry count.
    if(master_flight && state==APPROACH && flight && (!turn || inbound_fight()) && !witch && !invalid &&
       (contact||fore<26||aft<26||breaking_off()) && collision_turn()){if(!glance && !run_since)counter_fire();return;}
    if(state==APPROACH && flight && !invalid){
        scene80();
        bool running=withdrawing();
        if(check_flank(running) || running)return;
    }
    if(state==APPROACH && flight && beam_trial() && !invalid){
        bool lock=locked53() || held==112 || close_aim;
        if(lock)escape_until=elapsed;
        if(!lock && crowd>=2 && near_count>=2 && route_count>=1 && aimed>=2 && steady &&
           !(elapsed%5) && elapsed-evade_start>=125 && elapsed-last_damage<36 &&
           (fore<18 || aft<18 || ((fore<26 || aft<26) && route_count>=2)) && !invalid){
            int k=costs[0]<costs[2]?0:2;
            // Commit only if the current route is dangerous and the alternate
            // removes at least two thirds of the predicted exposure.
            if(costs[1]>=1024 && costs[k]<550 && costs[k]*3<=costs[1]){
                route_sign=k-1;evade_start=elapsed;escape_until=elapsed+9;
#ifdef TRACE_ELITE_STORES
                fprintf(stderr,"PREDICT %u %u %d %d %d\n",frames,route_count,costs[0],costs[1],costs[2]);
#endif
            }
        }
        if((int)(escape_until-elapsed)>0 && !invalid){
            counter_fire();
            if(boost)boost(false);
            if((elapsed-evade_start)%3==0){
                hw->mouse(0,route_sign*55);
            }
            return;
        }
    }
    // Keep aft defence on retries and on the inbound leg until braking.
    if(allow_evasion && !invalid && reverse_turn(tail_pending && elapsed-tail_pending<=12))return;
    if(allow_evasion && !invalid && rear_turn(rear_hit)){counter_fire();return;}
#ifdef TRACE_ELITE_STORES
    if(rear_hit)fprintf(stderr,"REAR %u %u %u\n",frames,rear_count,contact);
#endif
    if(state==APPROACH && flight && turn==2 && !invalid){
        traffic();
        if(!invalid && station_dodge())return;
        if(!invalid && follow_lane())return;
        if(!invalid && approach_hit && !held && (int)get(0x646fc)<256000 && !invalid){
            abort_run();return;
        }
    }
    // Cruise includes time spent mass locked. Never accelerate final alignment,
    // known hostiles, recent hits, an invalid read or a save transition.
    if(auto_turbo && boost && !roll_start && !lane_side && !retreat && !rejoining && !lane_ship && !rear_ship && state==APPROACH && flight && here==arrived &&
       !witch && !contact && (!tracking || elapsed-previous_frame>50) && !conserving && (turn<2 || (int)get(0x646fc)<250000) &&
       ((fore>=26 && aft>=26) || recovery_clear()) && !invalid && (!held||held==66||held==113||held==114))boost(true);
    if(delay_frames){delay_frames--;return;}
    if(diverted){hunt(dest,fuel);return;}
    bool steering=state==APPROACH && (front==4 ?
        contact && tracking_pulse() && held>=112 : held==112 || ((contact && brake_frames && held==113) || (contact && !turn && !witch && master_flight && classic && front==13 && energy && held==114)));
    if(held && !steering)return;
    if(state>=READY && state<=LAUNCH && flight){stop("Unexpected launch");return;}
    unsigned cargo=get(0x6539c),food=get(0x65350),computers=get(0x6536c);
    if(invalid||cargo>20||food>20||computers>20){stop("Cargo unavailable");return;}
    if(state==BUY && !flight && !cargo && fuel==70 && !selected && !saving_step)apply_role();
    if(state==BUY && !cargo && fuel==70 && !selected && jameson() && plan_upgrade(cash,here))return;
    if(state==BUY && autosave && legs>last_save && !cargo && fuel==70){
        if(!hw->writable||!jameson()){stop("Check commander");return;}
        clean_arrival=!retries;manual_save=false;last_save=legs;saved_cash=cash;saved_system=here;retries=0;begin_save();return;
    }
    switch(state){
    case READY:
        if(flight){stop("Start docked");break;}
        fuel_retry=false;selected=0;phase(MARKET,0);tap(3,5,(legs||resumed_pilot)?55:23);break;
    case MARKET: case SELL:
        if(food||computers){
            if(at(food?210:45,food?36:92)){state=SELL;if(!selected){selected=1;tap(112,4,14);}else tap(113,4,9);}
        }else if(fuel<70){phase(EQUIP,0);tap(4,5,22);}
        else phase(BUY,0);
        break;
    case EQUIP:
        if(at(210,36)){phase(FUEL,0);tap(114,5,28);}
        break;
    case FUEL:
        if(fuel<70){
            // If the market consumed the fuel click, clear only recognised
            // trade cargo through the usual sell path and retry once.
            if(flight||invalid||!can_retry_fuel(cargo,food,computers)){stop("Refuel failed");break;}
            fuel_retry=true;selected=0;phase(MARKET,0);tap(3,8,100);break;
        }
        selected=0;phase(BUY,0);tap(3,5,48);break;
    case UPGRADE:buy_upgrade(cash);break;
    case BUY:{
        if(!cargo&&!selected&&here==1&&front==13){
            if(cash<1600)trading=true;
            else if(cash>=4000)trading=false;
        }
        // Carry cheap food to Lave and computers back to Riedquat on
        // existing Classic patrols. Retain patrol eligibility, including
        // across retries, with a 200 CR cash floor. No extra jump.
        if(legs && current_chart==1 && active_role==CLASSIC && strategy==EFFICIENT &&
           front==13 && energy==1 && ecm==1 && !trading && !invalid &&
           cash<8300 && cash>=2000 && ((here==4 && target(here)==1) ||
           (here==1 && target(here)==4))){
            unsigned unit=here==4?0:28;
            unsigned price=get(0x6551c+unit), stock=get(0x65560+unit);
            if(invalid || !price || price>10000){stop("Bad quote");break;}
            if(cargo<20 && stock && price<=(here==4?24u:912u) && cash>=2000+price){
#ifdef TRACE_ELITE_STORES
                static unsigned last_trade94;
                if(!cargo && last_trade94!=legs){
                    last_trade94=legs;
                    fprintf(stderr,"TRADE94 %u 0 %u\n",frames,here==4?1u:8u);
                }
#endif
                if(at(45,here==4?36:92)){
                    if(!selected){selected=1;tap(112,4,14);}
                    else tap(114,4,9);
                }
                break;
            }
            open_chart();break;
        }
        // Leave enough credits for the equipment and fuel. Use the normal
        // trade loop only when the commander still needs to raise funds.
        if(roam70(here)||target(here)>2||here>2||(here==1 && need_shop() &&
           cash>=((!gear(13)?upgrades[1].cost:0u)+(!gear(8)?upgrades[2].cost:0u)+4100u))){
            open_chart();break;
        }
        unsigned price=get(0x6551c+(here==1?0:28)),stock=get(0x65560+(here==1?0:28));
        if(invalid||!price||price>10000){stop("Bad quote");break;}
        if(cargo<20&&stock&&trade83(here,cash,price)){
            if(at(here==1&&!legs&&!resumed_pilot?210:45,here==1?36:92)){if((here==2||legs||resumed_pilot)&&!selected){selected=1;tap(112,4,14);}else tap(114,4,9);}
        }else if(!cargo)stop("Insufficient trading funds");
        else {open_chart();}
        break;}
    case CHART:
        select_chart(here,target(here),fuel);
        break;
    case VERIFY:{
        unsigned to=target(here);
        if(flight || !confirmed_course(here,to,dest,fuel)){
            // A selection can span several guest frames. Never accept a mismatch.
            if(age<78)break;
            if(!flight && retry_chart(here,to,dest,fuel))break;
            stop("Check chart selection");break;
        }
        if(here==4 && need_shop())route=0;
        if(here==4&&!route&&!need_shop()&&front==13&&strategy!=RAID&&(active_role==CLASSIC||active_role==MERCENARY)){
            route=dest;round_start=frames;round_score=score;
        }
        // A multi-hop excursion is not a timed two-leg patrol.
        if(excursion(here)==dest)route=0;
        select_tactic(dest,score,retries!=0);
        arrived=dest;
        // The chart has selected a reachable destination. Show F7 only
        // while docked. Never delay a raid's in-flight return leg.
        if(!recent_destination(dest)){
            preview_dest=dest;
            phase(DATA_VIEW,0);
            preview_ticks=preview_tries=0;request_page();
            break;
        }
        phase(LAUNCH,0);tap(8,5,23);break;
    }
    case LAUNCH:
        if(flight || dest!=arrived || !confirmed_course(here,target(here),dest,fuel)){
            if(age<78)break;
            stop("Check course");break;
        }
#ifdef PATROL_LAB
        // Optional second launch offset for paired cold-start comparisons.
        // Keep the normal recovery timing after a death.
        if(legs==1&&!retries)retry_delay=return_delay;
#endif
        int roaming=roam70(here);
        pending_stop=roaming==dest?dest:0;
        planned_return=pending_stop && eligible_profit(dest);
        departure_cash=cash;return_from=here;clean_arrival=false;
        seen_phase=exit_ticks=0;begin_departure();phase(HYPER,0);tap(1,5,168+retry_delay);retry_delay=0;break;
    // Diso to Riedquat leaves 3.6 LY. Recheck the actual chart
    // selection and fuel before using H from the forward view.
    case RETURN_CHART:
        if(!flight||here!=4||fuel!=36){stop("Return state changed");break;}
        if(at(160+4*(systems[6].x-systems[4].x),94+2*(systems[6].y-systems[4].y))){
            phase(RETURN_CHECK,0);tap(112,5,23);
        }
        break;
    case RETURN_CHECK:
        if(!flight||!return_course(here,dest,fuel,get(0x65288))||invalid){
            stop("Check Diso return");break;
        }
        arrived=6;phase(HYPER,0);tap(1,6,35);break;
    case HYPER:
        if(!flight||dest!=arrived){stop("Launch failed");break;}
        if(fuel!=70&&(!return_course(here,dest,fuel,get(0x65288))||invalid)){
            stop("Check jump fuel");break;
        }
        phase(TRANSIT,0);tap(65,5,25);break;
    case TRANSIT:
        if(here==arrived && flight){
            int x=(int)get(0x646f4);
            if(!invalid && (x || get(0x646f8))){
                if(invalid || diverted || witch)break;
                clear_run();record_destination(here);
                if(here==6&&fuel==2)returns++;
                lead_id=waiting_lane=0;nav_misses=0;inbound_until=elapsed;match_ship=tail_ship=tail_pending=0;tail_start=elapsed-70;reset_pursuit();reset_break();fast_final=fast_approach||strategy==RAID;
                short_course=front==13&&(quick||strategy==RAID)&&intercept_ready();
                retreat=retry_final=approach_hit=rejoining=false;last_damage=elapsed;side=x>0;angle_wait=turn=braked=0;abort_base=aborts;phase(APPROACH,settle_frames()+variation);
            }
        }else if(age>2700)stop("Jump failed");
        else if(age>=950 && flight && dest==arrived && (fuel==70||(fuel==36&&dest==6)))tap(65,8,470);
        break;
    case APPROACH:
        if(!flight)end69("Docked");
        if(!flight && (turn==2 || arrived_during_retreat(here))){legs++;variation=0;phase(READY,65);break;}
        if(!flight||here!=arrived){stop("Lost course");break;}
        if((beam_trial() && retreating() && (elapsed-last_damage>30 || bank<48)) ||
           (homeward() && elapsed-last_damage>45 && held!=112)){
            if(held==112)release();
            end69("Returning");contact=0;
        }else if((combat_window() || (contact && inbound_fight())) && (contact||get(0x5a938)<24||get(0x5a934)<24) && defend()){if(boost)boost(false);break;}
        end69(turn?"Docking approach":"Contact lost");
        contact=0;intercept_sample.ship=0;pass_ship=0;
        if(strategy==RAID&&front==13&&ecm&&energy&&here==4&&fuel==36&&cash>=1600&&
           !turn&&!held&&age>=1800&&bank>50){
            if(boost)boost(false);
            phase(RETURN_CHART,0);tap(6,5,30);break;
        }
        if(brake_frames && (!turn || (turn==1 && !braked)) && !held){restore_throttle();return;}
        guide();
        if(boost && (invalid || retreat || ((fore<26 || aft<26) && !recovery_clear())))boost(false);
        break;
    default:break;
    }
}
#include "docking_music.inc"
#include "pilotlog.inc"
static bool chart_log_matches(unsigned here){
    const struct a3000_local_files_v1 *fs=a3000_local_files(hw);
    return fs && fs->mount_epoch==plg_epoch && plg_enabled && !plg_pending &&
           plg_confirmed && plg_confirmed==plg.seq && plg.system==here && plg.points==banked;
}
static bool same(const char *a,const char *b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static bool cmd(const char *s,char *reply,uint32_t n){
    if(n<3)return false;
    invalid=false;
    for(unsigned i=0;i<PERSONALITIES;i++)if(same(s,role_commands[i])){
        requested_role=(enum Personality)i;
        reply[0]='O';reply[1]='K';reply[2]=0;
        return true;
    }
    if(same(s,"show")||same(s,"plain")){
        flourishes=same(s,"show")?3:0;
        if(!flourishes){
            // A pending camera must still return forward through check_flank.
            if(roll_start)finish80(false);
            clear_awards();
        }
    }else if(same(s,"tune")){
        if(!a3000_has_notes(hw))return false;
        silence_score();dock_tune=dock_tune==CAUTION?DANUBE:dock_tune==DANUBE?LIGHTS:CAUTION;
    }else if(same(s,"music") || same(s,"level")){
        if(!a3000_has_notes(hw))return false;
        silence_score();
        if(same(s,"music"))music_volume=music_volume?0:50;
        else music_volume=music_volume>=100?25:music_volume+25;
    }else if(same(s,"boost")||same(s,"pace")){
        if(!boost)return false;
        auto_turbo=same(s,"boost");
        if(!auto_turbo)boost(false);
#ifdef TRACE_ELITE_STORES
    }else if(same(s,"newpass")||same(s,"keepcourse")){
        if(!master_flight||saving_step||state==APPROACH||witch||held)return false;
        change_angle=same(s,"newpass");
        reset_pursuit();
    }else if(same(s,"masterflight")||same(s,"normalflight")){
        if(saving_step||state==APPROACH||witch||held)return false;
        master_flight=same(s,"masterflight");
        reset_pursuit();
#endif
    }else if(same(s,"quick")||same(s,"standard")){
        if(saving_step||strategy==RAID)return false;
        fast_approach=quick=same(s,"quick");
#ifdef TRACE_ELITE_STORES
    }else if(same(s,"scout")||same(s,"efficient")||same(s,"curious")||same(s,"raid")){
        if(saving_step||state==CHART||state==VERIFY||state==DATA_VIEW||state==RETURN_CHART||state==RETURN_CHECK)return false;
        if(same(s,"raid")){
            if(!instruments||front!=13||!ecm||!energy)return false;
            route=0;strategy=RAID;
        }else strategy=same(s,"scout")?SCOUT:same(s,"efficient")?EFFICIENT:CURIOUS;
    }else if(same(s,"focus")||same(s,"lead1")||same(s,"lead")||same(s,"wide")||same(s,"pursuit")||same(s,"hunter")||same(s,"marksman")||same(s,"intercept")||same(s,"adaptive")||same(s,"hybrid")||same(s,"guard")||same(s,"gunner")||same(s,"neural")||same(s,"predict")||same(s,"labclassic")){
        reset_break();tracking=0;
        adaptive=same(s,"adaptive");learning=0;
        pursuit=same(s,"focus")?FOCUS:same(s,"lead1")?LEAD1:same(s,"lead")?LEAD:same(s,"wide")?WIDE:same(s,"hunter")?HUNTER:same(s,"pursuit")?PURSUIT:NO_PURSUIT;
        marksman=pursuit!=NO_PURSUIT||same(s,"marksman");
        intercept=marksman||same(s,"intercept");
        classic=intercept||adaptive||same(s,"labclassic")||same(s,"hybrid");
        guard=adaptive||same(s,"guard")||same(s,"hybrid");
        gunner=(!classic&&guard)||same(s,"gunner");
        neural=gunner||same(s,"neural");
    }else if(same(s,"patrol")){
        if(!instruments||front!=13||saving_step||state==CHART||state==VERIFY||state==DATA_VIEW||state==RETURN_CHART||state==RETURN_CHECK)return false;
        strategy=FIXED;patrol=patrol==1?5:patrol==5?7:1;
#endif
    }else if(same(s,"save")){
        if(state==DATA_VIEW||!hw->writable||!hw->save_window||held||saving_step||!result||result==waiting||get(0x65910)||!jameson()||invalid)return false;
        manual_save=true;saved_cash=get(0x6534c);saved_system=system_id(0x65258);begin_save();
    }else if(same(s,"stop")){loading_jameson=false;stop("Manual");}
    else if(same(s,"start")){
        if(!result||result==waiting||(state!=HALT&&state!=IDLE)||held||saving_step||
           !hw->writable||get(0x65910)||!system_id(0x65258)||!jameson()||invalid)return false;
        if(!instruments)return false;
        clear_run();escaped_leg=false;loading_jameson=false;started=true;frames=0;initial_score=banked=score;route=0;learning=0;witch=false;
        tracking=contact=0;conserving=false;reset_break();
        resumed_pilot=true;last_save=legs;retries=0;saved_cash=0;unstable=0;
        if(hw->disc_crc!=0x156d7bd6 && !get(0x6539c) && get(0x65394)==70){
            saved_cash=get(0x6534c);saved_system=system_id(0x65258);remember_gear();
            if(invalid)return false;
        }
        manual=false;reason=0;phase(READY,0);
    }else return false;
    reply[0]='O';reply[1]='K';reply[2]=0;return true;
}
static char *number(char *p,unsigned v){
    char digits[10];unsigned i=0;
    do{digits[i++]='0'+v%10;v/=10;}while(v);
    while(i)*p++=digits[--i];
    return p;
}
static const char *status(void){
    char *p=append(report,"{\"title\":\"Elite Agent\",\"fields\":[[\"Pilot\",\"");
    p=append(p,loading_jameson&&saving_step?"Loading Jameson":saving_step==10?"Game over":saving_step>=11?"Reloading":saving_step?"Saving":reason?reason:witch?"Witchspace":yielding_exit?"Avoiding exit traffic":(state==APPROACH && retreat)?(roll_stall>=8?"Roll recovery":"Going around"):lane_side?"Yielding":roll_start?"Victory roll":(sight_ship && glance==3)?"Checking aft":sight_ship?"Watching traffic":task[state]);
    p=append(p,"\"],[\"Legs\",\"");
    p=number(p,legs);
    p=number(append(p,"\"],[\"Traffic yields\",\""),yields);
    if(a3000_has_notes(hw))p=append(p,dock_tune==CAUTION?"\"],[\"Tune\",\"No Time for Caution":dock_tune==LIGHTS?"\"],[\"Tune\",\"Station Lights":"\"],[\"Tune\",\"Blue Danube");
    if(a3000_has_notes(hw))p=number(append(p,"\"],[\"Docking music %\",\""),music_volume);
    if(nav_repairs || nav_rechecks || nav_peak){
        p=number(append(p,"\"],[\"Attitude repairs / retries\",\""),nav_repairs);
        p=number(append(p," / "),nav_rechecks);
    }
    if(nav_peak && nav_reason){
        p=append(append(p,"\"],[\"Last rejection / turn / peak\",\""),nav_reason);
        p=number(append(p," / "),nav_stage);
        p=number(append(p," / "),nav_peak);
    }
    if(runs){
        p=number(append(p,"\"],[\"Escapes / rear / side\",\""),runs);
        p=number(append(p," / "),rear_checks);p=number(append(p," / "),side_checks);
        p=number(append(p,"\"],[\"Escape flights saved / lost\",\""),run_saved);
        p=number(append(p," / "),run_lost);
    }
    if(lost_points){
        p=number(append(p,"\"],[\"Unbanked points lost\",\""),lost_points);
    }
    if(state==APPROACH && current_chart==1 && arrived && arrived<sizeof gov/sizeof *gov){
        static const char *const governments[]={"Anarchy","Feudal","Multi-government","Dictatorship","Communist","Confederacy","Democracy","Corporate State"};
        p=append(append(p,"\"],[\"Arrival government\",\""),governments[gov[arrived]]);
    }
    if(aborts)p=number(append(p,"\"],[\"Docking aborts\",\""),aborts);
    if(aft_views || ship_views || victory_rolls){
        p=number(append(p,"\"],[\"Cruise rear / side / rolls\",\""),aft_views);
        p=number(append(p," / "),ship_views);
        p=number(append(p," / "),victory_rolls);
    }
    if(roll_breaks)p=number(append(p,"\"],[\"Roll corrections\",\""),roll_breaks);
    if(anticipations79)p=number(append(p,"\"],[\"Predictive breaks\",\""),anticipations79);
    if(lane_brakes)p=number(append(p,"\"],[\"Following brakes\",\""),lane_brakes);
    if(exit_yields)p=number(append(p,"\"],[\"Departure yields\",\""),exit_yields);
    if(master_flight && front==4){
        p=append(p,retries?"\"],[\"Pulse flight\",\"Standard retry":"\"],[\"Pulse flight\",\"Master + lead");
        if(change_angle)p=number(append(p,"\"],[\"New attack runs\",\""),new_passes);
        p=number(append(p,"\"],[\"Chases abandoned\",\""),chase_exits);
    }
    if(master_flight){
        p=number(append(p,"\"],[\"Combat brakes / breaks\",\""),brake_count);
        p=number(append(p," / "),breakaways);
        p=number(append(p,"\"],[\"Reacquisitions\",\""),returns_to_target);
    }
    if(master_flight)p=number(append(p,"\"],[\"Rear evasions\",\""),rear_count);
    if(boost)p=append(p,auto_turbo?(boosting()?"\"],[\"Turbo\",\"Active":"\"],[\"Turbo\",\"Armed"):"\"],[\"Turbo\",\"Off");
    p=number(append(p,"\"],[\"Saves\",\""),hw->save_seq);
    p=append(append(p,"\"],[\"PilotLog\",\""),plg_status);
    if(plg_confirmed)p=number(append(p," #"),plg_confirmed);
    p=number(append(p,"\"],[\"Shots attempted\",\""),shots);
    p=append(p,"\"]");
    p=number(append(p,",[\"ECM attempts\",\""),ecm_uses);
    p=append(p,"\"]");
    if(instruments){
        if(front==13 && active_role!=TRADER && active_role!=EXPLORER){
            p=append(append(p,",[\"Patrol from Riedquat\",\""),systems[route?route:patrol_choice()].name);
            p=append(p,"\"]");
        }
        unsigned n=grade(score);
        p=append(append(p,",[\"Rating\",\""),grades[n].name);
        p=number(append(p,"\"],[\"Combat score\",\""),score);
        if(n+1<sizeof grades/sizeof *grades)
            p=number(append(p,"\"],[\"Next rank in\",\""),grades[n+1].minimum-score);
        p=append(append(p,"\"],[\"Front laser\",\""),front==4?"Pulse":front==5?"Beam":front==13?"Military":"Other");
        p=append(append(p,"\"],[\"ECM\",\""),ecm?"Fitted":"None");
        p=append(append(p,"\"],[\"Energy unit\",\""),energy?"Fitted":"None");
        p=append(append(p,"\"],[\"Mission 47\",\""),mission_stage(mission47));
        p=append(append(p,"\"],[\"Missile AutoLock\",\""),autolock==1?"Fitted":autolock?"Unknown":"None");
        p=append(p,"\"]");
    }
    if(result && result!=waiting){
        const char *s=result;while(*s&&*s!='[')s++;
        if(*s){p=append(append(p,","),s+1);p-=2;}
    }
    unsigned gain=banked>=initial_score?banked-initial_score:0;
    unsigned seconds=frames/50,rate=rate100(gain,frames);
    p=append(append(p,",[\"Personality\",\""),role_names[active_role]);
    if(active_role!=requested_role)
        p=append(append(p,"\"],[\"Next departure\",\""),role_names[requested_role]);
    p=append(append(p,"\"],[\"Strategy\",\""),active_role==EXPLORER?"Chart exploration":active_role==TRADER?"Lave / Leesti":active_role==MERCENARY?"Hunt":"Efficient");
    p=append(append(p,"\"],[\"Combat pilot\",\""),pursuit==FOCUS?"Focus":pursuit==LEAD1?"Lead1":pursuit==LEAD?"Lead":pursuit==WIDE?"Wide":pursuit==HUNTER?"Hunter":pursuit==PURSUIT?"Pursuit":marksman?"Marksman":intercept?"Intercept":adaptive?"Adaptive":classic?(guard?"Hybrid":"Classic B97-log pursuit"):guard?"Guard":gunner?"Gunner":neural?"Neural":"Predictive");
    if(adaptive)p=append(append(p,"\"],[\"Active tactic\",\""),guard?"Hybrid":"Classic B97-log pursuit");
    p=number(append(p,"\"],[\"Diso returns\",\""),returns);
    p=append(append(p,"\"],[\"Approach\",\""),(state==APPROACH?fast_final:fast_approach||strategy==RAID)?"Fast":"Standard");
    p=number(append(p,"\"],[\"Pages seen / retries / missed\",\""),preview_seen);
    p=number(append(p," / "),preview_retries);
    p=number(append(p," / "),preview_misses);
    if(state==DATA_VIEW){
        p=append(append(p,"\"],[\"Planned destination\",\""),systems[preview_dest].name);
        if(age)p=number(append(p,"\"],[\"System data seconds left\",\""),age<DATA_FRAMES?(DATA_FRAMES-age+49)/50:0);
    }
    if(chart_retries)p=number(append(p,"\"],[\"Chart retries\",\""),chart_retries);
    if(chart_to && (state==VERIFY || (state==HALT && reason && same(reason,"Check chart selection"))))
        p=append(append(p,"\"],[\"Chart target\",\""),systems[chart_to].name);
    p=visit_fields(p);
    if(active_role==EXPLORER && elite_handled){
        p=number(append(p,"\"],[\"Systems visited\",\""),explored_count);
        p=append(p," / 256");
    }
    if(active_role==EXPLORER && return_count){
        p=number(append(p,"\"],[\"Profit revisits\",\""),return_count);
        if(last_return)p=append(append(p," last "),systems[last_return].name);
    }
    if(repairs69)p=number(append(p,"\"],[\"Equipment replaced\",\""),repairs69);
    p=number(append(p,"\"],[\"New passes / no-score chases\",\""),attacks69);
    p=number(append(p," / "),failed69);
    if(exit_turns)p=number(append(p,"\"],[\"Repair departure turns\",\""),exit_turns);
    if(loss_phase){
        p=append(append(p,"\"],[\"Last loss\",\""),loss_phase);
        p=number(append(p," E"),loss_bank);p=number(append(p," F"),loss_fore);
        p=number(append(p," R"),loss_aft);p=number(append(p," age "),loss_age);
        p=append(p,(loss_flags&1)?" ECM":" no ECM");
        if(loss_flags&2)p=append(p," traffic");
        if(loss_flags&4)p=append(p," contact");
        if(loss_flags&8)p=append(p," witch");
    }
    if(exit69){
        p=append(append(p,"\"],[\"Last no-score chase\",\""),exit69);
        p=number(append(p," after "),last69.start/50);p=append(p," s");
        p=number(append(p,"\"],[\"Type / speed / range\",\""),last69.kind);
        p=number(append(p," / "),last69.speed);p=number(append(p," / "),last69.range);
        p=number(append(p,"\"],[\"Locks / bursts / new passes\",\""),last69.locks);
        p=number(append(p," / "),last69.bursts);p=number(append(p," / "),last69.passes);
    }
    p=number(append(p,"\"],[\"Banked score\",\""),banked);
    p=number(append(p,"\"],[\"Session gain\",\""),gain);
    p=number(append(p,"\"],[\"Emulated time\",\""),seconds/3600);
    *p++=':';
    if(seconds%3600<600)*p++='0';
    p=number(p,seconds/60%60);*p++=':';
    if(seconds%60<10)*p++='0';
    p=number(p,seconds%60);
    p=number(append(p,"\"],[\"Banked points/h\",\""),rate/100);
    *p++='.';if(rate%100<10)*p++='0';
    p=number(p,rate%100);
    p=number(append(p,"\"],[\"Deaths / reloads\",\""),deaths);
    p=number(append(p," / "),reloads);
    p=number(append(p,"\"],[\"Witchspace visits / points on exit\",\""),diversions);
    p=number(append(p," / "),witch_gain);
    if(instruments&&(state==APPROACH||witch)){
        p=number(append(p,"\"],[\"Energy / front / rear\",\""),bank);
        p=number(append(p," / "),fore);p=number(append(p," / "),aft);
        if(guard&&breaking&&elapsed-exposed_at<45&&contact)p=append(p," evading");
        else if(conserving&&!classic)p=append(p," conserving");
    }
    if(!classic){
        p=number(append(p,"\"],[\"Evasive actions\",\""),low_frames);
    }
    if(instruments&&front==13&&(active_role==CLASSIC||active_role==MERCENARY))for(unsigned i=0;i<NROUTES;i++){
        struct Route *r=routes+i;
        p=append(append(p,"\"],[\""),systems[r->id].name);
        p=number(append(p," round trips / points\",\""),r->visits);
        p=number(append(p," / "),r->points);
    }
    p=number(append(p,"\"]],\"progress\":{\"label\":\"Elite • banked combat points\",\"max\":9800,\"value\":"),banked>ELITE_POINTS?ELITE_POINTS:banked);
    p=append(p,"},\"actions\":[");
    for(unsigned i=0;i<PERSONALITIES;i++){
        p=append(append(p,"{\"label\":\"Pilot Style: "),role_names[i]);
        p=append(append(p,"\",\"cmd\":\""),role_commands[i]);
        p=append(p,i==requested_role?"\",\"on\":true},":"\",\"on\":false},");
    }
    p=append(p,fast_approach?"{\"label\":\"Docking Mode: Standard approach\",\"cmd\":\"standard\"},":"{\"label\":\"Docking Mode: Fast approach\",\"cmd\":\"quick\"},");
    if(a3000_has_notes(hw)){
        p=append(p,"{\"label\":\"Docking Tune: Use ");
        p=append(p,dock_tune==LIGHTS?"No Time for Caution":dock_tune==CAUTION?"Blue Danube":"Station Lights");
        p=append(p,"\",\"cmd\":\"tune\"},");
        p=append(p,music_volume?"{\"label\":\"Music off\",\"cmd\":\"music\"},":"{\"label\":\"Music on\",\"cmd\":\"music\"},");
        if(music_volume)p=append(p,"{\"label\":\"Cycle music volume\",\"cmd\":\"level\"},");
    }
    p=append(p,flourishes?"{\"label\":\"Disable flourishes\",\"cmd\":\"plain\"},":"{\"label\":\"Enable flourishes\",\"cmd\":\"show\"},");
    if(boost)p=append(p,auto_turbo?"{\"label\":\"Disable auto turbo\",\"cmd\":\"pace\"},":"{\"label\":\"Enable auto turbo\",\"cmd\":\"boost\"},");
    *append(p,"{\"label\":\"Start\",\"cmd\":\"start\"},{\"label\":\"Save\",\"cmd\":\"save\"},{\"label\":\"Stop\",\"cmd\":\"stop\"}]}")=0;
    return report;
}
static bool init(const struct app_api *api){
    if(!init_monitor(api))return false;
    log_chase=api->log;
    music_clock=api->time_us;
    boost=api->turbo_get?api->turbo_set:0;
    boosting=api->turbo_get;
#ifdef R39W_FLIGHT_TEST
    master_flight=true;
    change_angle=true;
    auto_turbo=boost!=0;
#endif
    hw=(const Arc*)api->io;
    return hw->mouse&&hw->button&&hw->base.key&&hw->save_window;
}
#ifdef ARC_SPLASH
extern const struct machine_boot_image elite_splash;
static const struct machine_boot_image *pilot_splash(void){return &elite_splash;}
#else
#define pilot_splash NULL
#endif
APP_HEADER(.boot_image=pilot_splash,.machine=MACHINE_MODEL_A3000,.name="elite-agent",.version="bbc-auto-20261215",
           .stack_size=2048,.init=init,.frame=pilot_frame,.command=cmd,.program_json=status);

// The freestanding Cortex-M33 build has no libc. GCC lowers aggregate
// initialisation of Scene80 to memset when optimising for flash space.
#if defined(__ARM_ARCH_8M_MAIN__)
#include <stddef.h>
void *memset(void *dst,int value,size_t count){
    volatile unsigned char *p=dst;
    while(count--)*p++=(unsigned char)value;
    return dst;
}
#endif
