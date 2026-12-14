// Solo arsenal 1.5.0. Keep native collision, hit reactions, score and round
// bookkeeping. Filter the cone's candidates and adapt only its damage result.
int ar_pressure(u32 component,u32 hit);
static Block ar_original_hit,ar_original_power;
static void ar_hit(Arm32Ctx *c){
    if(ar_pressure(c->r[0],c->r[1])==0){
        c->r[0]=0;
        c->r[15]=c->r[14];
        return;
    }
    ar_original_hit(c);
}
static void ar_power(Arm32Ctx *c){
    int value=ar_pressure(c->r[5],c->r[4]);
    if(value>0)c->r[0]=(u32)value;
    ar_original_power(c);
}
static int ar_install_wind(void){
    ar_original_hit=lookup[0x20d694];
    ar_original_power=lookup[0x20d704];
    if(!ar_original_hit||!ar_original_power)return 0;
    lookup[0x20d694]=ar_hit;
    lookup[0x20d704]=ar_power;
    return 1;
}
