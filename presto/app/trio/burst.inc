// SPDX-License-Identifier: GPL-3.0-only
// Single transfer on the first shield failure while under fire.
// Preserve Classic fire control on a rear contact. End on a firing opportunity,
// first damage to the target, target switch, recovery or emergency withdrawal.
static unsigned pass80,arm80,assigned80,target80,starting80,hp80,type80;
static bool lease80(int a,int b,int c,bool lock,bool steer_only){
    unsigned attempt=legs+deaths+1;
    if(pass80!=attempt){
        assigned80=arm80=0;
        pass80=attempt;
    }
    bool shot=lock || held==112 || (c>0 && mag(a)+mag(b)<c/12+24);
    if(shot || fight.range<350 || fight.range>5000 || last_run || bank<=60 ||
       (!fore && !aft) || (fore>=10 && aft>=10)){
        arm80=0;
        return false;
    }
    if(arm80 && (elapsed-starting80>=60 || contact!=target80 || fight.kind!=type80 ||
                 fight.hp<hp80 || bank>92))arm80=0;
    if(!assigned80 && !steer_only && bank<=80 && (!fore || !aft) && damage79<=35){
        assigned80=1;
        if(protect81()){
            return false;
        }
        arm80=c>0?1:2;
        starting80=elapsed;target80=contact;type80=fight.kind;hp80=fight.hp;
    }
    return arm80 && (arm80==2)==steer_only;
}
