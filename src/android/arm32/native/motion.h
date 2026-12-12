/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. https://mozilla.org/MPL/2.0/.
 * Local first-person motion. One unit of time is a millisecond of game time.
 * This never changes the collision capsule or writes to a saved profile. */
#pragma once
#include <stdint.h>
#include <math.h>
typedef struct {
    uint32_t player;
    int low,blend,flight,height;
    float speed;
} SoloMotion;
enum {POSE_BLEND=185, POSE_AIR=490, POSE_LAND=175, POSE_LEAN=215};
enum {POSE_WALK=2659, POSE_RUN=(POSE_WALK*3+1)/2,
      POSE_WALK_CLIP=78, POSE_SPRINT_CLIP=85};
/* The pad stores displacement computed on the preceding simulation step.
 * Compare against that step even when the frame time changes abruptly. */
static inline unsigned pose_input_step(uintptr_t property,unsigned dt){
    static uintptr_t lastProperty;
    static unsigned previous;
    unsigned step=property==lastProperty&&previous&&previous<=200?previous:dt;
    lastProperty=property;
    previous=dt;
    return step;
}
static inline float pose_ease(float x){return x*x*(3.f-2.f*x);}
static inline void pose_tick(SoloMotion *p,uint32_t player,unsigned ms,int jump,int duck,int sprint){
    if(!player||player!=p->player){
        *p=(SoloMotion){.player=player,.speed=1.f};
        return;
    }
    if(ms>1000)ms=0;
    if(p->flight){
        p->flight+=(int)ms;
        if(p->flight>POSE_AIR+POSE_LAND)p->flight=0;
    }
    if(duck&&!p->flight)p->low=!p->low;
    if(sprint&&!duck)p->low=0;
    if(jump&&!p->flight){p->flight=1;p->low=0;}
    p->blend+=p->low?(int)ms:-(int)ms;
    if(p->blend<0)p->blend=0;
    if(p->blend>POSE_BLEND)p->blend=POSE_BLEND;
    float k=pose_ease((float)p->blend/POSE_BLEND);
    p->speed=1.f-.45f*k;
    float y=-190.f*k;
    if(p->flight){
        int age=p->flight-1;
        if(age<POSE_AIR){
            float u=(float)age/POSE_AIR;
            y+=205.f*4.f*u*(1.f-u);
        }else{
            float u=(float)(age-POSE_AIR)/POSE_LAND;
            y-=280.f*u*(1.f-u)*(1.f-u);
        }
    }
    p->height=(int)lroundf(y);
}
