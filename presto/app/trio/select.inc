// SPDX-License-Identifier: GPL-3.0-only
// Keep the B81H settings. The two experimental switches stay off.
static unsigned tune81(void){return 0;}
static bool protect81(void){
    return (tune81()&2) && score>=banked && score-banked>=4;
}
static bool clear_shot81(int c,bool lock){
    if(!(tune81()&1) || held || !lock || !classic || front!=13 || !energy ||
       turn || witch || guard || retreat || braked || rejoining || run_since ||
       glance || dodging || breaking_off() || invalid || state!=APPROACH ||
       bank<=60 || c<650 || c>=4000 || !contact || contact!=fight.id || !fight.hp)
        return false;
    return !get(0x5a910) && !get(0x645d8) && (get(contact+56)&255) &&
           (get(contact+176)&255) && (get(0x5a8f0)&255)==1 && !invalid;
}
