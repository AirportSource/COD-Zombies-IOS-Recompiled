#pragma once
#include <math.h>
#include <stdint.h>

// Keep sub-unit movement in world space. The original signed shifts round
// both axes down every frame, which adds a sideways bias at small speeds.
typedef struct {
    uint32_t player;
    double right,forward,rem_x,rem_z;
    unsigned ms;
} AimMotion;

static inline void aim_motion_input(AimMotion *a,uint32_t player,double right,double forward,
                                double walk_speed,unsigned ms){
    if(!player||(!right&&!forward)||ms>200){*a=(AimMotion){0};return;}
    if(a->player!=player)*a=(AimMotion){.player=player};
    double step=.50*walk_speed*ms/1000./fmax(1.,hypot(right,forward));
    a->right=right*step;
    a->forward=forward*step;
    a->ms=ms;
}

// Same carry for any local velocity, given in world units per second
// along the player's right and forward axes.
static inline void aim_motion_velocity(AimMotion *a,uint32_t player,double right,double forward,
                                       unsigned ms){
    if(!player||(!right&&!forward)||ms>200){*a=(AimMotion){0};return;}
    if(a->player!=player)*a=(AimMotion){.player=player};
    a->right=right*ms/1000.;
    a->forward=forward*ms/1000.;
    a->ms=ms;
}

// The engine applies the step one frame after the input. When frame times
// vary, as with an uncapped frame rate, scale it to the frame applying it.
static inline void aim_motion_retime(AimMotion *a,unsigned ms){
    if(!a->ms||!ms||ms>200||ms==a->ms)return;
    double k=(double)ms/a->ms;
    a->right*=k;a->forward*=k;a->ms=ms;
}

static inline int aim_motion_step(AimMotion *a,uint32_t player,int cos_yaw,int sin_yaw,int *x,int *z){
    if(!player||player!=a->player)return 0;
    double norm=hypot(cos_yaw,sin_yaw);
    if(!norm)return 0;
    a->rem_x+=(a->forward*sin_yaw-a->right*cos_yaw)/norm;
    a->rem_z+=(a->forward*cos_yaw+a->right*sin_yaw)/norm;
    *x=(int)lround(a->rem_x);*z=(int)lround(a->rem_z);
    a->rem_x-=*x;a->rem_z-=*z;
    return 1;
}
