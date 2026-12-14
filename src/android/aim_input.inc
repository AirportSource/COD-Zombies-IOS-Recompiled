// Shared by the two Android input backends. Both the touch stick and the
// controller dispatch 1.5.0 movement events before the engine rotates them.
#include "../coop/aim_motion.h"
static AimMotion aim_motion;
static uint32_t stick_camera;

int codz_stick_camera(uint32_t pad){
    return pad&&pad==stick_camera;
}

void codz_aim_event(uint32_t pad,int right,int forward){
    Player p=player();
    if(!p.local||p.controller!=pad)return;
    int aimed=p.playing&&AIM_READ(p.local+0xf0)==2;
    aim_motion_input(&aim_motion,aimed?p.local:0,right/4096.,forward/4096.,
                     POSE_WALK*pose.speed*ar_speed(),AIM_READ(AIM_READ(0xa15088)+28));
}

void codz_aim_delta(uint32_t owner,uint32_t transform,int32_t *delta){
    if(!owner||owner!=aim_motion.player||AIM_READ(owner+0xf0)!=2)return;
    int x,z;
    if(aim_motion_step(&aim_motion,owner,(int)AIM_READ(transform+20),
                       (int)AIM_READ(transform+44),&x,&z)){
        delta[0]=x;
        delta[2]=z;
    }
}
