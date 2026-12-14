// Values are per selector item. The two attachment modes share the
// primary animation controller but must not inherit burst or spin state.
typedef struct {
    u32 hash; int burst,spin,interval,move,enter,exit,single,cycle;
} ArProfile;
#include "profiles.h"
static const ArProfile *ar_current(void){
    if(ar_index<0||ar_index>=AR_TOTAL)return NULL;
    const ArProfile *p=ar_profiles+ar_index;
    return p->hash&&p->hash==ar_list[ar_index].hash?p:NULL;
}
static float ar_move(void){
    const ArProfile *p=ar_current();
    return p?p->move*.001f:1.f;
}
static float ar_aim_ms(int aiming){
    const ArProfile *p=ar_current();
    return p?(float)(aiming?p->enter:p->exit):145.f;
}
typedef struct {u32 item,loaded;int remaining,wait,spin,running,finish;} ArTrigger;
static ArTrigger ar_trigger;
// An input edge requests a new animation. Releasing the button or switching
// slots cancels queued input, but cannot reset an item's recovery clock.
static uint64_t ar_now,ar_ready[AR_TOTAL],ar_reload_due;
static void ar_cancel(void){ar_trigger=(ArTrigger){0};}
static void ar_recover(const ArProfile *p,int observed){
    unsigned gap=p->interval;
    if(p->burst){
        // The PC table only describes the interval within a burst.
        // Allow a separate recovery after round three, even on a short tap.
        gap+=175+(observed?0:(p->burst-1)*p->interval);
    }
    uint64_t until=ar_now+gap;
    if(until>ar_ready[ar_index])ar_ready[ar_index]=until;
}
static void ar_observe(u32 item,u32 previous,unsigned dt){
    ar_now+=dt;
    const ArProfile *p=ar_current();
    if(!p||item!=ar_last_item||!item||previous!=ar_loaded+1)return;
    if(p->single)ar_trigger.wait=0;
    if(!p->burst||ar_trigger.remaining<=1)ar_recover(p,1);
}
// The non-looping action cannot accept reload until the exit transition.
static int ar_reload_input(int requested,int interrupt){
    const ArProfile *p=ar_current();
    if(!p||!p->cycle||interrupt||!ar_loaded){ar_reload_due=0;return requested;}
    if(requested&&ar_ready[ar_index]>ar_now)
        ar_reload_due=ar_ready[ar_index]+70;
    if(!ar_reload_due)return requested;
    if(ar_now<ar_reload_due)return 0;
    ar_reload_due=0;
    return 1;
}
static int ar_fire_input(int downNow,int wasDown,unsigned dt,int interrupt){
    const ArProfile *p=ar_current();
    if(!p){ar_cancel();return downNow?(wasDown?4:3):0;}
    if(interrupt||dt>250||!ar_loaded){ar_cancel();return 0;}
    ArTrigger *a=&ar_trigger;
    if(a->item!=p->hash){
        ar_cancel();
        a->item=p->hash;
    }
    if(a->remaining){
        if(ar_loaded>a->loaded){ar_cancel();return 0;}
        if(ar_loaded<a->loaded){
            a->remaining-=(int)(a->loaded-ar_loaded);
            a->loaded=ar_loaded;
            a->wait=0;
            if(ar_loaded==1&&a->remaining==1)a->finish=1;
        }
        a->wait+=dt;
        if(a->remaining<=0||a->wait>p->interval+260){ar_cancel();return 0;}
        // WaW can enter its empty transition early on a held repeat
        // with one round left. Time the final edge from the previous
        // confirmed round, including the controller's input delay.
        if(a->finish){
            if(a->finish==2||a->wait+2*(int)dt<p->interval)return 0;
            a->finish=2;return 3;
        }
        return 4;
    }
    if(!downNow){ar_cancel();return 0;}
    if(p->spin){
        a->spin+=dt;
        if(a->spin<p->spin)return 0;
    }
    // Let the native controller schedule a held automatic. Gate fresh
    // edges independently, including taps during the recoil animation.
    if(a->running&&wasDown&&p->interval<900)return 4;
    if(p->burst&&wasDown)return 0;
    if(p->single&&wasDown){
        // A short hold across ADS exit can outlast the first rejected
        // request. Stop retrying at the first spend or button release.
        if(a->wait<=(int)dt||a->loaded!=ar_loaded){a->wait=0;return 0;}
        a->wait-=dt;
    }
    if(ar_now<ar_ready[ar_index])return 0;
    if(p->burst){
        a->loaded=ar_loaded;
        a->remaining=ar_loaded<(u32)p->burst?(int)ar_loaded:p->burst;
        a->wait=0;
    }else if(p->single){
        if(!wasDown){a->wait=220;a->loaded=ar_loaded;}
    }else a->running=1;
    // A fresh request can be rejected during a transition. Reserve a
    // short input window only. Real recovery starts on the ammo event.
    if(p->burst)ar_recover(p,0);
    else ar_ready[ar_index]=ar_now+min((unsigned)p->interval,max(40u,3*dt));
    return 3;
}
