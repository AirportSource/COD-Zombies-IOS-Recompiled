/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. https://mozilla.org/MPL/2.0/.
 * 1.5.0, game thread only. No changes to player state, world transforms,
 * collision, movement packets or local camera. */
#pragma once
#include "motion.h"
#include "../../coop/interpolation.h"
#include <string.h>

typedef struct {
    u32 entity, player, peer, stamp, heard, start;
    int air,low,blend,sprint,lean,stamped,present;
    u32 lastStride,anim,carry;
    int striding;
    CoopTrack track;
    CoopReceipt receipt;
    int offsetX,offsetZ;
} RemotePose;
static struct {
    RemotePose slot[3];
    u32 me,now,next,until,arms,armCarry;
    int sprinting;
    int sent,visible,hosting;
} remote;

static RemotePose *pose_slot(u32 peer,u32 e,u32 p){
    RemotePose *free_slot=NULL;
    for(int i=0;i<3;i++){
        RemotePose *r=remote.slot+i;
        if(r->peer==peer&&r->entity==e&&r->player==p)return r;
        if(!r->peer)free_slot=r;
    }
    if(free_slot)*free_slot=(RemotePose){.peer=peer,.entity=e,.player=p};
    return free_slot;
}
/* FlagPlayerRender is a one-byte boolean. Original senders only use 0/1.
 * To a stock peer every extension means "still visible". Updated receivers
 * consume the extension here, without touching visibility or play state.
 * D0 = release, D1 = crouch, D2..DF = jump age in 50 ms steps, E1 = sprint. */
static int pose_remote_player(u32 entity){
    if(rd(entity)!=0x2b46dc)return 0;
    u32 p=rd(entity+0x98);
    return rd(p)==0x2acae8&&rd(p+0x118)==entity&&rd(rd(entity+0x20))==0x2adf14;
}
static int hub_peer_mark(u32 peer,unsigned code);
int codz_pose_receive(u32 cmd){
    u32 code=word(cmd+16)&65535;
    u32 peer=word(cmd+12);
    if(hub_peer_mark(peer,code))return 1;
    if((code&~15u)!=0xd0&&code!=0xe1){
        if(!code)for(int i=0;i<3;i++)if(remote.slot[i].peer==peer)remote.slot[i]=(RemotePose){0};
        return 0;
    }
    u32 e=rd(peer+0xe4);
    if(!remote.me||!pose_remote_player(e))return 1;
    u32 player=rd(e+0x98),stamp=word(cmd+8);
    RemotePose *r=pose_slot(peer,e,player);
    if(!r)return 1;
    if(r->stamped&&remote.now-r->heard<2000&&(int32_t)(stamp-r->stamp)<0)return 1;
    r->stamped=1;
    r->sprint=code==0xe1;
    r->stamp=stamp;
    r->heard=remote.now;
    r->low=code==0xd1;
    if(code>=0xd2&&code<=0xdf){
        u32 age=(code-0xd2)*50;
        if(!r->air||remote.now-r->start>age+360){
            r->start=remote.now-age;
            r->air=1;
        }
    }
    return 1;
}

/* Peer identity includes the controller and entity. Never reuse a previous
 * player's presentation history when a roster slot changes hands. */
static void pose_track(unsigned dt){
    u32 net=rd(0xa1513c),n=rd(net+0x108),list=rd(net+0x104);
    remote.visible=remote.hosting=0;
    for(int i=0;i<3;i++)remote.slot[i].present=0;
    if(!net||n<2||n>4||!layout_ptr(list,4*n)){
        if(remote.slot[0].peer||remote.slot[1].peer||remote.slot[2].peer)
            memset(remote.slot,0,sizeof remote.slot);
        return;
    }
    for(u32 j=0;j<n;j++){
        u32 peer=rd(list+4*j),e=rd(peer+0xe4);
        if((rd(peer+0xe0)&0x300u)==0x300u)remote.hosting=1;
        if(!pose_remote_player(e))continue;
        u32 p=rd(e+0x98);
        RemotePose *r=pose_slot(peer,e,p);
        if(!r)continue;
        r->present=1;r->anim=rd(e+0x20);
        if(rd(p+0xe4)&255){
            *r=(RemotePose){0};continue;
        }
        if(remote.now-r->heard>1050)r->low=0;
        if(remote.now-r->heard>500)r->sprint=0;
        if(r->air&&remote.now-r->start>=POSE_AIR+POSE_LAND)r->air=0;
        r->blend+=r->low?(int)dt:-(int)dt;
        if(r->blend<0)r->blend=0;
        if(r->blend>POSE_BLEND)r->blend=POSE_BLEND;
        r->lean+=r->sprint&&!r->low&&!r->air?(int)dt:-(int)dt;
        if(r->lean<0)r->lean=0;
        if(r->lean>POSE_LEAN)r->lean=POSE_LEAN;
        remote.visible=1;
    }
    /* Sample guests once per game tick even if the native prediction
     * temporarily moves their body outside the host's view. */
    for(int i=0;i<3;i++){
        RemotePose *r=remote.slot+i;
        if(!r->present){*r=(RemotePose){0};continue;}
        if(!remote.hosting)continue;
        u32 root=rd(r->entity+0x1c),p=r->player;
        if(!layout_ptr(root,0x44)||!layout_ptr(p,0x1cc))continue;
        /* 1.5.0 stores the packet here before projecting the destination. */
        coop_step_host(&r->track,&r->receipt,remote.now,
            (int32_t)rd(root+0x38),(int32_t)rd(root+0x40),
            (int32_t)rd(p+0x180),(int32_t)rd(p+0x188),
            (int32_t)rd(p+0x1b8),(int32_t)rd(p+0x1c0),rd(p+0x1c4),
            rd(rd(0xa15088)+0x20),(rd(p+0x1c8)&255)==1);
    }
}
/* CPlayerMultiplayer tests the residual packet distance twice. The first
 * call switches clips, the second is part of position reconciliation.
 * Keep the stride across short packet gaps only for the clip test. */
int codz_pose_at_rest(u32 player,int idle){
    if(!remote.me||!player)return idle;
    for(int i=0;i<3;i++){
        RemotePose *r=remote.slot+i;
        if(!r->present||r->player!=player)continue;
        if(!idle){r->lastStride=remote.now;r->striding=1;}
        else if(r->striding){
            u32 hold=105;
            if(r->track.count)hold+=(u32)r->track.delay-COOP_MIN_DELAY;
            if(remote.now-r->lastStride<hold)return 0;
            r->striding=0;
        }
        break;
    }
    return idle;
}
/* Adjust only the active view's sprint or a remote character's stride.
 * Keep the rest of the animation, physics, and network clocks independent.
 * Carry fractional time across frames so the rate is stable at high FPS. */
static u32 pose_clip_time(u32 tick,int percent,u32 *carry){
    u32 t=tick*percent+*carry;
    *carry=t%100;
    return t/100;
}
u32 codz_pose_time(u32 animator,u32 tick){
    if(!remote.me||!tick||tick>4096)return tick;
    if(remote.sprinting&&remote.arms==animator&&rd(animator)==0x2a7548){
        return pose_clip_time(tick,POSE_SPRINT_CLIP,&remote.armCarry);
    }
    if(!remote.visible)return tick;
    for(int i=0;i<3;i++){
        RemotePose *r=remote.slot+i;
        if(!r->present||!r->striding||r->anim!=animator||r->air)continue;
        int rate=POSE_WALK_CLIP+(POSE_SPRINT_CLIP-POSE_WALK_CLIP)*r->lean/POSE_LEAN;
        return pose_clip_time(tick,rate,&r->carry);
    }
    return tick;
}
static void pose_smooth(RemotePose *r,u32 root){
    /* Only the draw matrix changes. Keep guest presentation unchanged. */
    float x=(int32_t)rd(root+0x38),z=(int32_t)rd(root+0x40);
    if(remote.hosting&&r->track.count&&r->track.last==remote.now){
        coop_offset(&r->track,x,z,&r->offsetX,&r->offsetZ);
    }else{
        float tx=(int32_t)rd(r->player+0x180),tz=(int32_t)rd(r->player+0x188);
        coop_render(&r->track,remote.now,x,z,tx,tz,&r->offsetX,&r->offsetZ);
    }
}
static void pose_publish(u32 code){
#ifdef CODZ_NATIVE_POINTERS
    _Alignas(8) u32 storage[6]={0};
    u32 msg=(uintptr_t)storage;
#else
    static u32 msg;
    if(!msg)msg=bytes(24);
#endif
    invoke(0x1e8908,msg,code,0,0);
    invoke(0x18a714,msg,0,0,0); /* standard peer fanout, no local echo */
}
static void pose_sync(const SoloMotion *local,unsigned elapsed){
    if(remote.me!=local->player)memset(&remote,0,sizeof remote);
    remote.me=local->player;
    if(!remote.me)return;
    remote.sprinting=rd(local->player+0xf0)==1;
    remote.arms=remote.sprinting?rd(rd(local->player+0x16c)+0x20):0;
    unsigned dt=elapsed>1000?0:elapsed;
    remote.now+=dt;
    pose_track(dt);
    if(!remote.visible){remote.sent=0;remote.until=remote.now;return;}
    int mode=local->flight?2:local->low?1:remote.sprinting?3:0;
    if(!mode&&!remote.sent&&(int32_t)(remote.until-remote.now)<=0)return;
    if(mode==remote.sent&&(int32_t)(remote.next-remote.now)>0)return;
    int changed=mode!=remote.sent;
    remote.sent=mode;
    remote.next=remote.now+(mode==1&&!changed?260:mode==3&&!changed?160:100);
    if(changed&&!mode)remote.until=remote.now+280;
    if(rd(local->player+0xe4)&255)return;
#ifdef CODZ_NATIVE_POINTERS
    if(!((int(*)(void))0x1263d8)())return;
#else
    if(!invoke(0x1263d8,0,0,0,0))return;
#endif
    u32 code=mode==3?0xe1:0xd0+mode;
    if(mode==2)code+=(local->flight-1)/50;
    pose_publish(code);
}

/* CIwAnimBone uses row vectors, Q12 rotation and four model units per
 * world unit. Bend each two-link leg towards the model's forward axis.
 * Keep the original foot orientation and the moving animation's stride. */
typedef struct {float x,y,z;} PoseVec;
static inline PoseVec pv_add(PoseVec a,PoseVec b){return (PoseVec){a.x+b.x,a.y+b.y,a.z+b.z};}
static inline PoseVec pv_mul(PoseVec a,float k){return (PoseVec){a.x*k,a.y*k,a.z*k};}
static inline PoseVec pv_sub(PoseVec a,PoseVec b){return pv_add(a,pv_mul(b,-1));}
static inline float pv_dot(PoseVec a,PoseVec b){return a.x*b.x+a.y*b.y+a.z*b.z;}
static inline PoseVec pv_cross(PoseVec a,PoseVec b){
    return (PoseVec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
static inline float pv_len(PoseVec a){return sqrtf(pv_dot(a,a));}
static inline PoseVec pv_unit(PoseVec a){return pv_mul(a,1.f/fmaxf(1.f,pv_len(a)));}
static inline PoseVec pv_get(const int32_t *p){return (PoseVec){p[0],p[1],p[2]};}
static inline void pv_set(int32_t *p,PoseVec a){
    p[0]=lroundf(a.x);p[1]=lroundf(a.y);p[2]=lroundf(a.z);
}
static void pv_turn(int32_t *m,PoseVec from,PoseVec to){
    PoseVec a=pv_unit(from),b=pv_unit(to),v=pv_cross(a,b);
    float d=1+pv_dot(a,b);
    if(d<.001f)return;
    for(int i=0;i<9;i+=3){
        PoseVec row=pv_get(m+i),cross=pv_cross(v,row);
        pv_set(m+i,pv_add(row,pv_add(cross,pv_mul(pv_cross(v,cross),1.f/d))));
    }
}
typedef struct {u32 addr[8];int32_t saved[8][12];int count;} PoseLegs;
static int pose_bend(PoseLegs *legs,u32 anim,float lift,float back,float run){
    static const u32 hashes[]={0xf6447ed,0x70617e88,0x7c8e3148,0x29c636d3,
                               0x34ad0d80,0x3b85c35b,0xac3b107b,0xc456ad26};
    u32 sk=rd(anim+0x1f00),tab=rd(sk+16);
    if(rd(sk)!=0x2a3368||rd(sk+20)<9||!layout_ptr(tab,36))return 0;
    for(int i=0;i<8;i++){
        u32 bone=rd(tab+4*(i+1));
        if(rd(bone)!=0x2a3328||rd(bone+4)!=hashes[i]||!layout_ptr(bone,0x54))return 0;
        legs->addr[i]=bone+0x24;
        memcpy(legs->saved[i],span(bone+0x24,48),48);
    }
    legs->count=8;
    for(int i=0;i<8;i+=4){
        PoseVec h=pv_get(legs->saved[i]+9),k=pv_get(legs->saved[i+1]+9);
        PoseVec f=pv_get(legs->saved[i+2]+9),toe=pv_get(legs->saved[i+3]+9);
        PoseVec a=pv_sub(k,h),b=pv_sub(f,k);
        float thigh=pv_len(a),shin=pv_len(b);
        float drive=run*fminf(1.f,fmaxf(0.f,(f.y-180.f)/240.f));
        float bendLift=lift+drive*225.f;
        PoseVec goal=pv_add(f,(PoseVec){0,bendLift,back-drive*90.f});
        PoseVec axis=pv_sub(goal,h);
        float dist=pv_len(axis);
        if(dist<50||thigh<100||shin<100)continue;
        axis=pv_unit(axis);
        PoseVec forward={(i?-.28f:.28f),0,1};
        PoseVec bend=pv_sub(forward,pv_mul(axis,pv_dot(axis,forward)));
        /* Blend the bend direction from the original leg to avoid a snap. */
        PoseVec old=pv_sub(a,pv_mul(axis,pv_dot(axis,a)));
        float weight=fminf(1,bendLift/320);
        bend=pv_unit(pv_add(pv_mul(old,1-weight),pv_mul(bend,weight*450)));
        float along=(thigh*thigh-shin*shin+dist*dist)/(2*dist);
        float across=sqrtf(fmaxf(0,thigh*thigh-along*along));
        PoseVec knee=pv_add(h,pv_add(pv_mul(axis,along),pv_mul(bend,across)));
        int32_t *upper=span(legs->addr[i],48),*lower=span(legs->addr[i+1],48);
        pv_turn(upper,a,pv_sub(knee,h));pv_turn(lower,b,pv_sub(goal,knee));
        pv_set(lower+9,knee);
        pv_set(span(legs->addr[i+2]+36,12),goal);
        pv_set(span(legs->addr[i+3]+36,12),pv_add(toe,pv_sub(goal,f)));
    }
    return 1;
}

/* Lean into a sprint and lift the trailing leg, layered on top of the
 * moving clip. Transform attachments around the same point as the body. */
static void pose_run(int32_t *m,u32 root,float lean){
    float angle=.176f*lean,s=sinf(angle),c=cosf(angle);
    float x=(int32_t)rd(root+0x60)/4096.f,z=(int32_t)rd(root+0x68)/4096.f;
    float q=hypotf(x,z);if(q<.8f||q>1.2f)return;
    x/=q;z/=q;
    for(int i=0;i<12;i+=3){
        PoseVec pivot=i==9?(PoseVec){(int32_t)rd(root+56),(int32_t)rd(root+60)+85,(int32_t)rd(root+64)}:(PoseVec){0};
        PoseVec v=pv_sub(pv_get(m+i),pivot);
        float forward=x*v.x+z*v.z,shift=forward*(c-1)+s*v.y;
        pv_set(m+i,pv_add(pivot,(PoseVec){v.x+x*shift,c*v.y-s*forward,v.z+z*shift}));
    }
}
/* A draw is synchronous. Save only the draw palette, restore it before
 * the next model, and leave the original entity and contact shadow alone. */
static struct {
    int active;
    u32 original,adjusted;
    PoseLegs legs;
} pose_draw;
int codz_pose_begin(u32 entity){
    if(!remote.visible||pose_draw.active||word(entity)!=0x2b46dc)return 0;
    RemotePose *r=NULL;
    int body=0;
    for(int i=0;i<3;i++){
        RemotePose *s=&remote.slot[i];
        if(!s->present)continue;
        body=entity==s->entity;
        if(!body&&(rd(rd(entity+0x2c)+0x14)!=s->entity||
            rd(rd(entity+0x1c)+0x78)!=rd(s->entity+0x1c)))continue;
        if(!pose_remote_player(s->entity)||rd(s->entity+0x98)!=s->player||
            (rd(s->player+0xe4)&255))continue;
        r=s;break;
    }
    if(!r)return 0;
    u32 root=rd(r->entity+0x1c);
    if(!layout_ptr(root,0x6c)||!layout_ptr(r->player,0x18c))return 0;
    pose_smooth(r,root);
    if(!r->offsetX&&!r->offsetZ&&!r->air&&!r->lean&&!r->blend)return 0;
    u32 matrix=rd(0xa17c8c)+16;
    if(!layout_ptr(matrix,48))return 0;
#ifdef CODZ_NATIVE_POINTERS
    static _Alignas(8) int32_t buffers[24];
    pose_draw.original=(uintptr_t)buffers;
#else
    if(!pose_draw.original)pose_draw.original=bytes(96);
#endif
    pose_draw.adjusted=pose_draw.original+48;
    memcpy(span(pose_draw.original,48),span(matrix,48),48);
    int32_t *m=span(pose_draw.adjusted,48);
    memcpy(m,span(matrix,48),48);
    float crouch=pose_ease((float)r->blend/POSE_BLEND),jump=0,land=0;
    if(r->air){
        int age=(int)(remote.now-r->start);
        if(age<POSE_AIR){
            float u=(float)age/POSE_AIR;
            jump=4*u*(1-u);
        }else{
            float u=(float)(age-POSE_AIR)/POSE_LAND;
            land=280*u*(1-u)*(1-u);
        }
    }
    float down=148*crouch+land,back=42*crouch+land*.25f;
    float lift=down+50*jump*jump;
    float run=pose_ease((float)r->lean/POSE_LEAN);
    if(body&&(lift>.25f||run>0)&&!pose_bend(&pose_draw.legs,rd(entity+0x20),4*lift,4*back,run)){
        /* Unknown skeleton. Keep feet planted even on a different rig. */
        m[4]=lroundf(m[4]*(1-down/625));
        down=0;
    }
    if(run>0)pose_run(m,root,run);
    m[9]+=r->offsetX;m[11]+=r->offsetZ;
    m[9]-=lroundf(back*(int32_t)rd(root+0x60)/4096.f);
    m[10]+=lroundf(205*jump-down);
    m[11]-=lroundf(back*(int32_t)rd(root+0x68)/4096.f);
#ifdef POSE_DRAW_TRACE
    if(body)POSE_DRAW_TRACE(entity,(int)m[10]-(int)rd(matrix+40),pose_draw.legs.count);
#endif
    pose_draw.active=1;
    invoke(0xc03ac,pose_draw.adjusted,0,0,0);
    return 1;
}
void codz_pose_end(void){
    for(int i=0;i<pose_draw.legs.count;i++)
        memcpy(span(pose_draw.legs.addr[i],48),pose_draw.legs.saved[i],48);
    pose_draw.legs.count=0;
    invoke(0xc03ac,pose_draw.original,0,0,0);
    pose_draw.active=0;
}
