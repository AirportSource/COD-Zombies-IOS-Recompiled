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

int main(void){
    const int rates[]={30,60,90,120,144,240};
    for(unsigned i=0;i<sizeof rates/sizeof rates[0];++i){
        transport(rates[i],0);transport(rates[i],1);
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
    puts("PASS independent peers, wrap, bursts, loss, stops, reversal, repeated draw and warp");
}
