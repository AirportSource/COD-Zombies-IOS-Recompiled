#include <mmsystem.h>
#pragma comment(lib,"winmm.lib")

static int pacer;
static double wall(void){
    LARGE_INTEGER n,f;QueryPerformanceCounter(&n);QueryPerformanceFrequency(&f);
    return (double)n.QuadPart/f.QuadPart;
}
static void reset_timer(void){if(pacer)timeEndPeriod(1);}
static double elapsed_origin;
/* Behind another window, often on a second screen, an uncapped game would
 * keep the GPU busy and slow the whole desktop. */
enum {BACKGROUND_FPS=60};
static u32 paced_rate(void){
    return preview&&!focused&&(!rate||rate>BACKGROUND_FPS)?BACKGROUND_FPS:rate;
}
static uint64_t game_origin;
static int realtime(void){return preview||getenv("CODZ_PACED")!=NULL||!rate;}
static void sync_time(void){
    if(!elapsed_origin)return;
    double delta=wall()-elapsed_origin;
    uint64_t actual=game_origin+(uint64_t)(delta*1000.);
    if(actual>tick)tick=actual;
}
static void step_clock(void){
    static double deadline,checkpoint;
    static u32 phase,prev,lastRate=UINT32_MAX;
    if(frames<116){tick+=17;return;}
    u32 clock=rd(rd(0xa15088))==0x2a476c?rd(0xa15088):0;
    if(clock)word(clock+16)=realtime()?1:1000/rate;
    if(lastRate!=rate||(!elapsed_origin&&realtime())){
        lastRate=rate;phase=0;prev=0;deadline=0;
        if(realtime()){elapsed_origin=wall();game_origin=tick;}
    }
    double now=wall();
    if(realtime()){
        if(!pacer){pacer=timeBeginPeriod(1)==TIMERR_NOERROR;atexit(reset_timer);}
        u32 pace=paced_rate();
        if(pace){
            if(!deadline||now-deadline>.06)deadline=now;
            if(now<deadline){
                double left=deadline-now;
                if(left>.0015)Sleep((DWORD)(left*1000-.7));
                while((now=wall())<deadline)SwitchToThread();
            }
            deadline+=1./pace;
        }
        sync_time();
    }else{
        static uint64_t target;
        if(!target||tick>target+100)target=tick;
        phase+=1000;target+=phase/rate;phase%=rate;
        if(target>tick)tick=target;
    }
    if(!prev||frames-prev>=180){
        if(prev)fprintf(stderr,"RATE %u measured %.1f FPS at %u\n",rate,(frames-prev)/(now-checkpoint),frames);
        prev=frames;checkpoint=now;
    }
}
