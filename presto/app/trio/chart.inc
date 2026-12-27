// SPDX-License-Identifier: GPL-3.0-only
// The game can resolve a local-chart click to an adjacent system. In
// particular, LEGEES and LAEDEN are only two screen pixels apart.
// Latch the intended hop. Never promote the observed selection to a plan.
static unsigned chart_from,chart_to,chart_miss,chart_retries;
static bool chart_log_matches(unsigned here);

static void open_chart(void){
    chart_from=chart_to=chart_miss=0;
    phase(CHART,0);tap(6,5,23);
}

static bool retry_context(unsigned here,unsigned to,unsigned fuel){
    return !manual && !invalid && !held && !saving_step && !window_open &&
           hw->writable && instruments && banked==score && jameson() &&
           active_role==EXPLORER && current_chart==1 && fuel==70 &&
           here==chart_from && to==chart_to && here && to && here!=to &&
           here<=CHART_SIZE && to<=CHART_SIZE &&
           hop_distance2(here,to)<=fuel*fuel && chart_log_matches(here);
}

// The guest truncates the Euclidean distance to tenths of a light year.
// Do not accept a stale distance from the other star during correction.
static bool chart_distance(unsigned here,unsigned dest,unsigned fuel){
    unsigned d=get(0x65288),d2=hop_distance2(here,dest);
    return !invalid && d<=fuel && d*d<=d2 && d2<(d+1)*(d+1);
}

static bool confirmed_course(unsigned here,unsigned to,unsigned dest,unsigned fuel){
    if(here!=chart_from || to!=chart_to || dest!=to || !chart_ok(here,dest))return false;
    if(chart_miss)return retry_context(here,to,fuel) && chart_distance(here,dest,fuel);
    return get(0x65288)<=fuel && !invalid;
}

// Only a coherent near miss justifies another click. A click that resolves
// to the origin has distance zero and is never itself a valid jump.
static bool retry_chart(unsigned here,unsigned to,unsigned dest,unsigned fuel){
    if(chart_miss || !dest || dest>CHART_SIZE || dest==to || !retry_context(here,to,fuel))return false;
    unsigned separation=hop_distance2(to,dest);
    if(!separation || separation>16 || !chart_coordinates(here,dest))return false;
    if(!chart_distance(here,dest,fuel))return false;
    chart_miss=dest;
    chart_retries++;
    phase(CHART,0);tap(6,5,23);
    return true;
}

static int correction(int delta){return delta<0?-2:delta>0?2:0;}

static void select_chart(unsigned here,unsigned to,unsigned fuel){
    if(!to || to>CHART_SIZE){stop("Local chart boundary");return;}
    int x=160+4*(systems[to].x-systems[here].x);
    int y=94+2*(systems[to].y-systems[here].y);
    if(chart_miss){
        if(!retry_context(here,to,fuel)){stop("Check chart selection");return;}
        // Move away from the neighbour, then require the original target,
        // both sets of coordinates and fuel at VERIFY and again at LAUNCH.
        x+=correction(systems[to].x-systems[chart_miss].x);
        y+=correction(systems[to].y-systems[chart_miss].y);
    }
    if(at(x,y)){
        chart_from=here;chart_to=to;
        phase(VERIFY,0);tap(112,5,excursion(here)==to?125:23);
    }
}
