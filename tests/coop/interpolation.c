/* Offline regression for the shared presentation filter. C17, link libm on Unix. */
#include <assert.h>
#include <stdio.h>
#include "../../src/coop/interpolation.h"

static void transport(int fps,int rough){
    /* 300 ms RTT. Omit every tenth update, plus one consecutive loss burst.
     * Each received group is coalesced to the last available position. */
    const uint32_t origin=UINT32_MAX-2000;
    CoopTrack s={0};
    int sent=0,previous=0,wait=0;
    float raw=0,peak=0,deepest=0;
    for(int f=0;f<=fps*7;++f){
        int ms=f*1000/fps;
        while(sent<=5000){
            int index=sent/25;
            int extra=rough?(index%7)*7:0;
            if(ms<sent+150+extra)break;
            if(!rough || (index%10!=7 && (index<96 || index>104))){
                raw=sent<=3000 ? 3.9f*sent : 11700-1.4f*(sent-3000);
            }
            sent+=25;
        }
        float old=s.x;
        coop_step(&s,origin+ms,raw,0);
        if(f){
            float v=fabsf(s.x-old)/(ms-previous);
            peak=fmaxf(v,peak);
            assert(isfinite(s.x)&&v<=6.01f);
        }
        assert(s.z==0&&s.count<=COOP_SAMPLES&&s.delay>=COOP_MIN_DELAY&&s.delay<=COOP_MAX_DELAY);
        deepest=fmaxf(deepest,s.delay);
        if(!rough && ms>=900 && ms<3000){
            float behind=(ms-150)-s.x/3.9f;
            assert(behind>=0 && behind<105);
        }
        if(ms>=1000&&ms<=3000&&fabsf(old-s.x)<.1f)++wait;
        previous=ms;
    }
    /* Depth ramps toward the budget as the burst decays. */
    assert(rough?deepest>70:deepest==COOP_MIN_DELAY);
    assert(fabsf(s.x-8900)<.1f&&s.delay==COOP_MIN_DELAY);
    if(!rough)assert(!wait);
    printf("%3d FPS %s peak %.2f units/ms, buffer %.0f ms\n",fps,rough?"bursts":"steady",peak,deepest);
}

/* Guest sprint captured by the host in a two-client Nacht run. The last
 * column is the native prediction. At 7416 ms it overshoots the packet by
 * 3054 units. The last prediction persists for 714 ms after the stop. */
static void host_view(int fps){
    static const struct { unsigned ms; int packet,target; } path[]={
        {6982,-2886,-3369},{7005,-2946,-3813},{7082,-3007,-3297},
        {7249,-2923,-2751},{7294,-2755,-2755},{7316,-2671,-1362},
        {7338,-2583,-1212},{7371,-2499,-1598},{7382,-2415,204},
        {7406,-2331,-1124},{7416,-2239,815},{7427,-2159,175},
        {7483,-2075,-1543},{7505,-1991,-636},{7527,-1907,-556},
        {7549,-1819,-404},{7582,-1647,-1647},{7605,-1567,-371},
        {7627,-1395,-1395},{7705,-1311,-906},{7716,-1227,1567}
    };
    CoopTrack s={0},reference={0};
    CoopReceipt r={0};
    unsigned i=0;
    uint32_t origin=UINT32_MAX-7400;
    int previous=0,root=-2886;
    for(int f=0;f<fps*2;f++){
        int ms=6982+f*1000/fps;
        while(i+1<sizeof path/sizeof path[0]&&path[i+1].ms<=(unsigned)ms)++i;
        int target=ms<8430?path[i].target:path[i].packet;
        root+=(target-root)/2;
        uint32_t now=origin+ms;
        float last=s.z;
        coop_step_host(&s,&r,now,-9371,root,-9371,target,-9371,path[i].packet,
                       origin+path[i].ms,now,1);
        coop_step(&reference,now,-9371,path[i].packet);
        assert(r.received&&s.x==reference.x&&s.z==reference.z);
        if(f)assert(fabsf(s.z-last)<=(ms-previous)*6.01f);
        previous=ms;
        /* An invisible guest still advances. Rendering the body and its
         * attachments against different roots cannot add another step. */
        if(ms>7560&&ms<7900)continue;
        for(int j=0;j<2;j++){
            int ox,oz;
            coop_offset(&s,-9371,root+j*32,&ox,&oz);
            assert(ox==0&&root+j*32+oz==lroundf(s.z));
        }
        if(ms>8130)assert(fabsf(s.z+1227)<.1f);
    }
}
static void direct_correction(void){
    CoopReceipt r={0};
    CoopTrack s={0};
    coop_step_host(&s,&r,10,1000,2000,0,0,0,0,0,10,0);
    assert(!r.received&&s.x==1000&&s.z==2000);
    coop_step_host(&s,&r,20,1000,2000,1010,2010,1010,2010,20,20,1);
    assert(r.received);
    /* The engine can relocate directly without updating its prediction cache. */
    coop_step_host(&s,&r,30,8100,9100,8100,9100,1010,2010,20,30,1);
    assert(!r.received&&s.x==8100&&s.z==9100);
    coop_step_host(&s,&r,40,8100,9100,8100,9100,1010,2010,20,40,1);
    assert(!r.received&&s.x==8100&&s.z==9100);
    coop_step_host(&s,&r,50,8100,9100,8100,9100,8130,9130,50,50,1);
    assert(r.received);
    coop_step_host(&s,&r,60,-8100,-9100,-8100,-9100,-8100,-9100,60,60,1);
    assert(r.received&&s.x==-8100&&s.z==-9100);
    r=(CoopReceipt){0};s=(CoopTrack){0};
    coop_step_host(&s,&r,800,8100,9100,8100,9100,1010,2010,20,800,1);
    assert(!r.received&&s.x==8100&&s.z==9100);
}

int main(void){
    direct_correction();
    const int rates[]={30,60,90,120,144,240};
    for(unsigned i=0;i<sizeof rates/sizeof rates[0];++i){
        transport(rates[i],0);transport(rates[i],1);host_view(rates[i]);
    }
    CoopTrack a={0},b={0},c={0};
    int ox,oz;
    coop_render(&a,100,10000,5000,0,0,&ox,&oz);
    assert(!ox&&!oz); /* target not initialized */
    for(uint32_t t=110;t<=400;t+=10){
        coop_step(&a,t,10000,5000);
        coop_step(&b,t,-500,-350);
        coop_step(&c,t,-7000,1600);
    }
    /* A large catch-up step is neither a respawn nor permission to snap. */
    coop_render(&a,410,10600,5600,10600,5600,&ox,&oz);
    assert(hypotf(ox,oz)>750);
    unsigned count=a.count;
    coop_step(&a,410,10700,5700);
    assert(a.count==count);
    for(uint32_t t=420;t<1280;t+=10){
        float x=a.x,z=a.z;
        coop_step(&a,t,10600,5600);
        assert(hypotf(a.x-x,a.z-z)<=60.01f);
    }
    assert(fabsf(a.x-10600)<.1f&&fabsf(a.z-5600)<.1f);
    assert(b.x==-500&&b.z==-350&&c.x==-7000&&c.z==1600);
    coop_render(&a,1280,-10000,20,10600,5600,&ox,&oz);
    assert(!ox&&!oz&&a.count==1); /* old destination after warp */
    coop_step(&a,1600,-9600,100);
    assert(a.x==-9600&&a.z==100&&a.count==1); /* returning to view */
    puts("PASS independent peers, host prediction bursts, wrap, loss, stops, reversal, repeated draw and warp");
}
