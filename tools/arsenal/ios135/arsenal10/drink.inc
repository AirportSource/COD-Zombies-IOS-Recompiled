// The four engine perk entries stay native. Dispatch the original Speed Cola
// bottle event with scratch slots, then put the exact four slots back before
// the game simulates its next frame. The fifth perk has independent state.
static int mk_perks(void){
    u32 mgr=rd(0xa1a544);int n=0;
    if(rd(mgr)==0x2a4c88)for(int j=1;j<=4;j++)n+=rd(mgr+j*4)<4;
    return n;
}
static void mk_drink(void){
    u32 mgr=rd(0xa1a544);
    if(rd(mgr)!=0x2a4c88||!layout_ptr(mgr,20)||!rd(0xa274ac))return;
    u32 saved[4];
    for(int j=0;j<4;j++)saved[j]=rd(mgr+4+j*4);
    invoke(0x12f634,mgr,2,0,0);
    for(int j=0;j<4;j++)word(mgr+4+j*4)=saved[j];
}
