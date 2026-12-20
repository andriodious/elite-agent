// Host replay only, for the A3000 release with the score at 0x5a960.
// Observe executed stores, before committing them. Never change guest state.
void combat_store(unsigned pc,unsigned addr,unsigned old,unsigned value,unsigned fp){
    if(state!=APPROACH)return;
    bool prior=invalid;
    if(pc==0xab20 && addr>=0x6a074 && addr<=0x7ff74 && old<=10000)
        fprintf(stderr,"DAMAGE %u %u %u %u %u %u\n",frames,shots,addr-116,old,old-value,contact);
    if(pc==0xaa18 && addr==0x5a960 && value==old+1){
        unsigned caller=get(fp-4)&0x3fffffc;
        // Return addresses after the laser damage and owner-checked
        // type-54 missile branches into the award routine at 0xa840.
        const char *cause=invalid?"unknown":caller==0xab38?"laser":caller==0x9b14?"missile":"unknown";
        fprintf(stderr,"FINISH %u %s %u %u %u\n",elapsed,cause,old,value,deaths);
    }
    // Collision dispatch at 0xa060. Count only live-to-dead transitions.
    // Keep the object type and behaviour so debris can be excluded.
    if((pc==0xae50 || pc==0xb0ec) && addr>=0x6a074 && addr<=0x7ff74 &&
       old<=10000 && value==~0u){
        if(turn==2)fprintf(stderr,"CRASH %u %u %x\n",frames,addr-116,pc);
        unsigned ship=addr-116,type=get(ship+108),role=get(ship+196);
        if(!invalid)fprintf(stderr,"CONTACT_DEATH %u %u %u %u %x\n",elapsed,type,role,deaths,pc);
    }
    invalid=prior;
}
