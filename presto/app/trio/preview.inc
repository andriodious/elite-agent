// Elite mode 13 uses either of two 80 KiB banks at the top of logical RAM. Check the white
// "DATA ON" heading, which shifts with the length of the system name.
// A missing screen mapping must never invalidate the flight instruments.
static unsigned preview_ticks,preview_tries,preview_retries,preview_seen,preview_misses;
static bool bank_heading(unsigned base){
    unsigned v;
    for(unsigned x=80;x<=128;x+=4){
        unsigned a=base+7*320+x;
        if(word(hw,a+4,&v)&&v==0xff &&
           word(hw,a,&v)&&v==0xffffffffu &&
           word(hw,a+640+4,&v)&&v==0xffff00 &&
           word(hw,a+960+8,&v)&&v==0xffffffffu &&
           word(hw,a+40,&v)&&v==0xffffff00 &&
           word(hw,a+960+48,&v)&&v==0xff00ffff)return true;
    }
    return false;
}
static bool data_heading(void){
    // The other bank can retain an old page. Require the guest to leave
    // its chart state too. Only sample during the docked preview.
    unsigned marker;
    return word(hw,0x654b8,&marker) && marker==0x69d98 &&
           (bank_heading(0x1fec000) || bank_heading(0x1fd8000));
}
static void request_page(void){
    preview_tries++;
#ifdef PREVIEW_TEST
    if(getenv("DROP_ALL") || (getenv("DROP_FIRST") && preview_tries==1))return;
#endif
    tap(7,preview_tries==1?5:10,0);
}
