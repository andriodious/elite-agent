// Exact floor(miss * 10240 / (r2+1)) for miss <= r2/10.
// Generate the ten fractional bits without a runtime 64-bit divide.
static unsigned cone_fraction(unsigned miss,unsigned r2){
    unsigned rem=miss*10,den=r2+1,q=0;
    for(int bit=0;bit<10;bit++){
        rem<<=1;q<<=1;
        if(rem>=den){rem-=den;q++;}
    }
    return q;
}
