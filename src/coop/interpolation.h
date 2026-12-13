/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. https://mozilla.org/MPL/2.0/.
 * Per-peer, draw-only interpolation in game milliseconds and world units.
 * No wall clock, shared cursor, allocation or dependency on ping probes. */
#pragma once
#include <math.h>
#include <stdint.h>

enum { COOP_SAMPLES=32, COOP_MIN_DELAY=32, COOP_MAX_DELAY=80 };
typedef struct { uint32_t t; float x,z; } CoopSample;
typedef struct {
    CoopSample samples[COOP_SAMPLES];
    unsigned next,count;
    uint32_t last;
    float x,z,vx,vz,delay,budget;
} CoopTrack;

static inline void coop_push(CoopTrack *s,uint32_t now,float x,float z){
    s->samples[s->next]=(CoopSample){now,x,z};
    s->next=(s->next+1)%COOP_SAMPLES;
    if(s->count<COOP_SAMPLES)++s->count;
}
static inline void coop_seed(CoopTrack *s,uint32_t now,float x,float z){
    s->next=s->count=0;
    s->last=now;s->x=x;s->z=z;s->vx=s->vz=0;
    s->delay=s->budget=COOP_MIN_DELAY;
    coop_push(s,now,x,z);
}
static inline CoopSample coop_at(const CoopTrack *s,uint32_t now,float age){
    /* Compare ages, not absolute timestamps, across uint32_t wrap. */
    unsigned i=(s->next+COOP_SAMPLES-1)%COOP_SAMPLES;
    CoopSample b=s->samples[i];
    for(unsigned n=1;n<s->count && now-b.t<age;n++){
        i=(i+COOP_SAMPLES-1)%COOP_SAMPLES;
        CoopSample a=s->samples[i];
        if(now-a.t>=age){
            float f=((float)(now-a.t)-age)/(float)(b.t-a.t);
            b.x=a.x+(b.x-a.x)*f;
            b.z=a.z+(b.z-a.z)*f;
            break;
        }
        b=a;
    }
    return b; /* No extrapolation through cover during a lost update. */
}
static inline void coop_step(CoopTrack *s,uint32_t now,float x,float z){
    uint32_t dt=now-s->last;
    if(!s->count||dt>200){coop_seed(s,now,x,z);return;}
    if(!dt)return; /* Same body and attachments can draw multiple times. */
    s->last=now;
    CoopSample *prev=&s->samples[(s->next+COOP_SAMPLES-1)%COOP_SAMPLES];
    float dx=x-prev->x,dz=z-prev->z,d2=dx*dx+dz*dz;
    s->budget=fmaxf(COOP_MIN_DELAY,s->budget-.035f*dt);
    if(d2>0){
        uint32_t gap=now-prev->t;
        /* A sprint covers about four units/ms. Allow catch-up across a
         * burst, but discard the trail on a real discontinuity. */
        float warp=fminf(2400.f,1200.f+4.f*gap);
        if(d2>warp*warp){coop_seed(s,now,x,z);return;}
        /* A long idle period has no known start-of-motion timestamp.
         * Never spread a new step over the whole stationary interval. */
        /* Starting from rest at 30 FPS can deliver two 25 ms sprint
         * samples together. Don't treat this as a network stall. */
        int idle=gap>85 && d2<210.f*210.f;
        if(gap>240 || idle){
            s->count=1;
            prev->t=now-(idle?COOP_MIN_DELAY:COOP_MAX_DELAY);
        }
        /* Only distinct position changes are evidence of delivery cadence.
         * A stable high RTT in itself does not justify extra delay. */
        if(!idle && d2>=100.f*100.f){
            float burst=fmaxf((float)gap,sqrtf(d2)*.25f);
            s->budget=fmaxf(s->budget,fminf(COOP_MAX_DELAY,burst-24.f));
        }
        coop_push(s,now,x,z);
    }
    /* A sudden increase in buffer depth must not move playback backwards. */
    s->delay+=fminf(.30f*dt,fmaxf(-.055f*dt,s->budget-s->delay));
    /* Sample symmetrically in time so a group of closely spaced updates
     * cannot dominate the output. All three samples are in the past. */
    CoopSample before=coop_at(s,now,s->delay+27),mid=coop_at(s,now,s->delay);
    CoopSample after=coop_at(s,now,s->delay-27);
    dx=(before.x+mid.x+after.x)/3-s->x;
    dz=(before.z+mid.z+after.z)/3-s->z;
    /* Critically damp the residual without depending on display rate. */
    float k=1.f/(18.f+.15f*(s->delay-COOP_MIN_DELAY)),a=expf(-k*dt);
    float ux=s->vx-k*dx,uz=s->vz-k*dz;
    float sx=dx+(ux*dt-dx)*a,sz=dz+(uz*dt-dz)*a;
    s->vx=(s->vx-k*dt*ux)*a;s->vz=(s->vz-k*dt*uz)*a;
    /* Bound the length of the displayed step, not the remaining distance.
     * Clamping the latter forces an instant jump on packet bursts. */
    float step2=sx*sx+sz*sz;
    float maxStep=dt*(4.4f+fminf(1.6f,(dx*dx+dz*dz)/300000.f));
    if(step2>maxStep*maxStep){
        float factor=maxStep/sqrtf(step2);
        sx*=factor;sz*=factor;
        s->vx=sx/dt;s->vz=sz/dt;
    }
    s->x+=sx;s->z+=sz;
}
static inline void coop_target(CoopTrack *s,uint32_t now,float x,float z,float tx,float tz){
    /* Ignore an uninitialized network target or a stale target after a warp. */
    float d2=(x-tx)*(x-tx)+(z-tz)*(z-tz);
    if(d2>1800.f*1800.f||(!tx&&!tz&&d2>256.f*256.f)){
        tx=x;tz=z;
    }
    coop_step(s,now,tx,tz);
}
static inline void coop_offset(const CoopTrack *s,float x,float z,int *ox,int *oz){
    *ox=(int)lroundf(s->x-x);*oz=(int)lroundf(s->z-z);
}
static inline void coop_render(CoopTrack *s,uint32_t now,float x,float z,
                               float tx,float tz,int *ox,int *oz){
    coop_target(s,now,x,z,tx,tz);
    coop_offset(s,x,z,ox,oz);
}

/* The host can receive multiple guest updates almost simultaneously.
 * In 1.5.0 the native reconciliation target then includes a large velocity
 * prediction. The receive cache holds the unprojected world position and
 * the engine time when it changed. Keep this state separate for each peer. */
typedef struct {
    uint32_t stamp;
    float tx,tz;
    int seen,received;
} CoopReceipt;

static inline void coop_step_host(CoopTrack *s,CoopReceipt *r,uint32_t now,
                                    float x,float z,float tx,float tz,
                                    float rx,float rz,uint32_t stamp,uint32_t clock,
                                    int valid){
    if(!valid){
        r->seen=r->received=0;
    }else{
        if(!r->seen||stamp!=r->stamp){
            /* On first sight a cached sample may predate a relocation. */
            float dx=rx-x,dz=rz-z;
            r->received=clock-stamp<=200 || dx*dx+dz*dz<=1200.f*1200.f;
        }else if((tx!=r->tx||tz!=r->tz)&&(tx!=rx||tz!=rz)){
            /* A direct correction or respawn bypasses the receive cache.
             * Do not keep pulling the player back to an old position. */
            r->received=0;
        }
        r->seen=1;r->stamp=stamp;r->tx=tx;r->tz=tz;
    }
    if(!r->received){
        coop_target(s,now,x,z,tx,tz);
        return;
    }
    /* The native root is itself being pulled toward the prediction.
     * Judge discontinuities between received samples, never against that
     * root. Subtract the current root anew for every attachment draw. */
    coop_step(s,now,rx,rz);
}
