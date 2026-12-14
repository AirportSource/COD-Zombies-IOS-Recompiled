#pragma once
#include <math.h>
#include <stdint.h>

// Keep sub-unit movement in world space. The original signed shifts round
// both axes down every frame, which adds a sideways bias at small speeds.
typedef struct {
    uint32_t player;
    double right,forward,rem_x,rem_z;
} AimMotion;

static inline void aim_motion_input(AimMotion *a,uint32_t player,double right,double forward,
                                double walk_speed,unsigned ms){
    if(!player||(!right&&!forward)||ms>200){*a=(AimMotion){0};return;}
    if(a->player!=player)*a=(AimMotion){.player=player};
    double step=.50*walk_speed*ms/1000./fmax(1.,hypot(right,forward));
    a->right=right*step;
    a->forward=forward*step;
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
