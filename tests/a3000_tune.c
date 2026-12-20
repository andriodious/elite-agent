#include <stdio.h>
#include <assert.h>
#include <string.h>
#include "../presto/app/trio/pilot.c"
static void note_stub(unsigned v,unsigned hz,unsigned ms,unsigned gain){}
int main(void){
    static Arc io;
    hw=&io;result=waiting;
    char reply[8];
    assert(!strstr(status(),"Docking Tune:"));
    io.size=sizeof io;io.note=note_stub;
    assert(strstr(status(),"Docking Mode: Standard approach\",\"cmd\":\"standard\""));
    assert(cmd("standard",reply,sizeof reply) && !fast_approach);
    assert(strstr(status(),"Docking Mode: Fast approach\",\"cmd\":\"quick\""));
    assert(cmd("quick",reply,sizeof reply) && fast_approach);
    assert(strstr(status(),"Docking Mode: Standard approach"));
    for(int i=0;i<4;i++){
        puts(status());
        assert(cmd("tune",reply,sizeof reply));
    }
}
