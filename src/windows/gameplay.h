/* The 1.5.0 player divides a fixed distance by one frame's
 * input, then treats the result as milliseconds. At high refresh
 * rates the player's own timer can exceed the full sprint duration.
 * Drive that timer only. The game still selects the surface, handles
 * the audio channel and alternates the original samples. */
static void local_steps(const SoloMotion *local,unsigned dt){
    static struct {u32 player,root,index;int x,z;float phase;unsigned idle;int due;} foot;
    u32 player=local->player;
    if(!player){foot.player=0;return;}
    u32 e=rd(player+0x118),root=rd(e+0x1c);
    if(rd(player)!=0x2a4c98||rd(e)!=0x2b46dc||e!=rd(rd(0xa1a54c)+8)||
       rd(e+0x98)!=player||rd(root)!=0x2a2954){foot.player=0;return;}
    int x=(int)rd(root+0x38),z=(int)rd(root+0x40);
    u32 index=rd(player+0x11c);
    float dx=(float)x-foot.x,dz=(float)z-foot.z;
    int reset=foot.player!=player||foot.root!=root||dt>200;
    foot.player=player;foot.root=root;foot.x=x;foot.z=z;
    if(reset){foot.phase=.72f;foot.idle=foot.due=0;}
    else if(foot.due&&foot.index!=index){
        foot.phase=fmaxf(0.f,foot.phase-1.f);foot.due=0;
    }
    foot.index=index;
    float distance=sqrtf(dx*dx+dz*dz);
    int running=rd(player+0xf0)==1;
    /* The landing cue covers contact and recovery. Let normal walking
     * resume after the camera settles, without a second step at impact. */
    int air=local->flight!=0;
    if(!reset&&dt&&distance>.16f*dt&&distance<7.f*dt+16&&!air){
        foot.idle=0;
        float period=local->low?570.f:running?292.f:425.f;
        float speed=local->low?POSE_WALK*.55f:running?POSE_RUN:POSE_WALK;
        foot.phase=fminf(1.15f,foot.phase+fminf((float)dt,distance*1000.f/speed)/period);
        foot.due=foot.phase>=1.f;
    }else if(reset||air||(foot.idle+=dt)>100){
        foot.phase=.72f;foot.due=0;
    }
    word(player+0xd0)=foot.due?0:1000;
}

/* iOS 1.5.0. At small time steps a walker can keep correcting against
 * the same wall while the path follower still requests a forward step.
 * Only the authority may shorten the native timeout of a continuously
 * isolated last walker. The engine owns death, replication and waves. */
#include "round_recovery.h"
typedef struct {int x,y,z;} WalkPoint;
typedef struct {
    u32 entity,id,ai,target,seen,timer;
    WalkPoint goal,anchor,previous,retry;
    unsigned age,intent,changes,attempts;
    RoundRecoveryState recovery;
    WalkPoint stall;
    unsigned stalled,approaches,mode,gap;
} WalkWatch;

static WalkPoint walk_point(u32 transform){
    return (WalkPoint){(int)rd(transform+56),(int)rd(transform+60),(int)rd(transform+64)};
}
static int walk_close(WalkPoint a,WalkPoint b,int radius,int height){
    return llabs((int64_t)a.x-b.x)<=radius&&llabs((int64_t)a.z-b.z)<=radius&&
           llabs((int64_t)a.y-b.y)<=height;
}
static void walk_detour(u32 e,u32 ai,WalkPoint pt,int coop){
    if(coop){
#if defined(__ANDROID__) && defined(__arm__)
        _Alignas(8) u32 storage[10]={0};
        u32 msg=(uintptr_t)storage;
#else
        static u32 msg;
        if(!msg)msg=bytes(40);
        if(!msg)return;
#endif
        invoke(0x1b89d4,msg,0,0,0); /* original command 0x37 */
        word(msg+20)=rd(e+4);word(msg+24)=1;
        word(msg+28)=pt.x;word(msg+32)=pt.y;word(msg+36)=pt.z;
        invoke(0x18a8d0,msg,0,0,0); /* includes local delivery */
    }else{
        word(ai+124)=pt.x;word(ai+128)=pt.y;word(ai+132)=pt.z;
        word(ai+136)=900;ACCESS(uint8_t,ai+121)=1;
    }
}

static void walker_recovery(u32 player,unsigned dt,int online){
    static WalkWatch slots[48];
    static u32 epoch,lastPlayer,lastWorld;
    static unsigned elapsed;
    if(!player||dt>200||player!=lastPlayer){
        if(lastPlayer)memset(slots,0,sizeof slots);
        lastPlayer=player;elapsed=0;lastWorld=0;
        return;
    }
    if(!dt||(elapsed+=dt)<100)return;
    unsigned ms=elapsed;elapsed=0;
    ++epoch;
    u32 world=rd(0xa1a5bc),list=rd(world+16),n=rd(world+20);
    u32 me=rd(player+0x118),net=rd(0xa1513c),count=net?rd(net+0x108):0;
    if(rd(world)!=0x2b4a2c||!n||n>4096||!layout_ptr(list,n*4)||
       rd(player)!=0x2a4c98||rd(me)!=0x2b46dc||rd(me+0x98)!=player||
       rd(rd(0xa1a54c)+8)!=me||(net&&rd(net)!=0x2b27e0)||count>4)return;
    if(world!=lastWorld){lastWorld=world;memset(slots,0,sizeof slots);}
    WalkPoint players[4];u32 playerActors[4]={me};
    int solo=!online&&!count&&!room.active&&rd(rd(0xa1a54c))==0x2a6a68;
    if(!count&&!solo)return;
    if(count){
        u32 peers=rd(net+0x104);
        if(count<2||!layout_ptr(peers,count*4))return;
        int owner=0;
        for(unsigned i=0;i<count;i++){
            u32 peer=rd(peers+4*i),actor=rd(peer+0xe4),root=rd(actor+28);
            if(rd(peer)!=0x2aca90||rd(actor)!=0x2b46dc||rd(root)!=0x2a2954)return;
            if(actor==me&&(rd(peer+0xe0)&0x300)==0x300)owner=1;
            playerActors[i]=actor;players[i]=walk_point(root);
        }
        if(!owner)return;
    }else{
        if(room.active||rd(rd(me+28))!=0x2a2954)return;
        players[0]=walk_point(rd(me+28));
    }
    for(unsigned i=0;i<(count?count:1);i++)
        if(!walk_close(players[i],(WalkPoint){0},1000000,1000000))return;
    /* Keep queues intact. Even a damaged or non-walking neighbour counts
     * as an obstruction. If the local census overflows, skip this sample. */
    u32 actors[64];WalkPoint positions[64];unsigned total=0;
    for(u32 j=0;j<n;j++){
        u32 e=rd(list+4*j);
        if(rd(e)!=0x2b46dc||rd(rd(e+0x90))!=0x2a4fb8)continue;
        if(rd(rd(e+28))!=0x2a2954)return;
        if(total>=64)return;
        actors[total]=e;positions[total++]=walk_point(rd(e+28));
    }
    for(unsigned j=0;j<total;j++){
        u32 e=actors[j],ai=rd(e+0x90),id=rd(e+4),target=rd(ai+28);
        u32 hp=rd(e+0x68),col=rd(e+0x30),nav=rd(e+0x5c),motion=rd(e+0x4c);
        u32 board=rd(target+0x6c),root=rd(target+28),timer=rd(ai+64);
        /* Attacking and vaulting are legitimate stationary states. Only
         * track intact walkers, never a damaged actor or a crawler. */
        int chase=0;
        for(unsigned i=0;i<(count?count:1);i++)
            if(target==playerActors[i]&&rd(target+0x98))chase=1;
        unsigned action=rd(ai+36)&65535;
        if(!id||rd(ai+24)!=e||!layout_ptr(ai,140)||(rd(e+16)&~0x20u)!=0xa1ccd7||
           rd(hp)!=0x2b4b4c||!rd(hp+20)||rd(hp+20)!=rd(hp+24)||
           rd(col)!=0x2a3490||rd(nav)!=0x2a8f1c||rd(nav+28)!=e||!(rd(nav+88)&255)||
           rd(motion)!=0x2b49b4||rd(motion+84)||rd(ai+52)<1||rd(ai+52)>8||
           !(rd(ai+120)&255)||(action&&(action!=0x100||(!solo&&!chase)))||!timer||timer>30000||
           rd(target)!=0x2b46dc||rd(root)!=0x2a2954||
           (!chase&&(rd(board)!=0x2a24a0||rd(board+20)!=target||rd(target+0x98))))continue;
        if(rd(col+36)!=0x16000||rd(motion+20)!=e||rd(hp+60)!=e)continue;
        WalkPoint here=positions[j],goal=walk_point(root);
        WalkPoint contact={(int)rd(col+40),(int)rd(col+44),(int)rd(col+48)};
        if(!walk_close(here,contact,40,40)||!walk_close(here,(WalkPoint){0},1000000,1000000)||
           !walk_close(goal,(WalkPoint){0},1000000,1000000))continue;
        int nearBoard=!chase&&walk_close(here,goal,900,1000000);
        /* motion state 2 with an exhausted route, while the native stall
         * clock still ticks. State 0 includes scripted spawn waits. */
        int approach=nearBoard&&walk_close(here,goal,540,360)&&
            !rd(nav+48)&&!rd(motion+28)&&rd(motion+32)==2;
        /* Replanning temporarily empties the route about once a second.
         * Count a short gap toward observation only, never as intent. */
        int planning=!nearBoard&&!rd(nav+48)&&!rd(motion+28)&&rd(motion+32)==2;
        if(!approach&&!planning&&(nearBoard||!rd(nav+48)))continue;
        if(chase&&(rd(motion+32)!=2||walk_close(here,goal,2400,1000000)))continue;
        unsigned mode=(approach?1:chase?2:0)+4*count;
        unsigned blocked=0;
        for(unsigned i=0;i<(count?count:1);i++)blocked|=walk_close(here,players[i],1550,1300);
        for(unsigned i=0;i<total;i++)if(i!=j)blocked|=walk_close(here,positions[i],420,480);
        if(blocked)continue;
        WalkWatch *s=NULL;
        for(unsigned i=0;i<48;i++){
            if(slots[i].entity==e&&slots[i].ai==ai){s=&slots[i];break;}
            if(!slots[i].entity||epoch-slots[i].seen>1)s=&slots[i];
        }
        if(!s)continue;
        if(s->entity!=e||s->id!=id||s->ai!=ai||s->target!=target||s->mode!=mode||
           epoch-s->seen!=1||
           !walk_close(goal,s->goal,chase?240:0,chase?100:0)||!walk_close(here,s->retry,650,300)){
            *s=(WalkWatch){.entity=e,.id=id,.ai=ai,.target=target,.goal=goal,.retry=here,.mode=mode,.stall=here};
        }
        int pursuing=rd(motion+28)==1&&(rd(motion+72)||rd(motion+80));
        s->gap=planning?s->gap+ms:0;
        /* Require continuous independent evidence. A crowd, a pause, an
         * interaction, a different target or real movement breaks proof. */
        if(!solo||epoch-s->seen!=1||!s->timer||timer>=s->timer||
           !walk_close(here,s->stall,78,52)||(!approach&&!pursuing&&!planning)||s->gap>250){
            s->stalled=0;s->stall=here;s->approaches=0;
        }else{
            s->stalled+=ms;
        }
        if(epoch-s->seen!=1||!s->timer||timer>=s->timer||
           s->gap>250||!walk_close(here,s->anchor,44,36)||(rd(ai+120)&0xff00)){
            s->age=s->intent=s->changes=0;s->anchor=here;
        }else{
            s->age+=ms;
            if(pursuing)s->intent+=ms;
            if(!walk_close(here,s->previous,0,40))s->changes++;
        }
        s->seen=epoch;s->timer=timer;s->previous=here;
        /* Measure the whole interval with one actor, clear of every
         * player. Brief path rebuilds may bridge observations, but only
         * active pursuit or an exhausted approach can trigger expiry. */
        int isolated=total==1;
        for(unsigned i=0;i<(count?count:1);i++)
            if(walk_close(here,players[i],2400,1000000))isolated=0;
        int eligible=isolated&&(pursuing||approach||(planning&&s->gap<=250));
        int ready=round_recovery_update(&s->recovery,(RoundRecoverySample){
            .epoch=epoch,.ms=ms,.timer=timer,.x=here.x,.y=here.y,.z=here.z,
            .eligible=eligible,
            .defer=planning||timer<=1000||(rd(ai+120)&0xff00)||rd(ai+60)});
        if(ready){
            word(ai+64)=1;
            continue;
        }
        if(planning||(!solo&&(approach||chase)))continue;
        if(approach){
            /* The normal barrier approach offsets the goal by the actor
             * radius. At small time steps that point may be unreachable.
             * Request the alternate approach for one bounded interval.
             * Leave the attack flag, path nodes and actual target alone. */
            if(!action&&!rd(ai+60)&&s->approaches<2&&s->age>=3000&&
               s->stalled>=3000&&timer<=27000&&timer>=3000){
                ACCESS(uint8_t,ai+37)=1;
                word(ai+60)=1350;
                s->approaches++;s->age=0;
            }
            continue;
        }
        if(s->attempts>=2||timer>28000||timer<3000||s->age<2200||
           (chase&&(s->stalled<3400||s->age<3400))||
           s->intent<1500||(s->changes<3&&s->intent<4200))continue;
        int dx=goal.x-here.x,dz=goal.z-here.z;
        int side=s->attempts?-1050:1050;
        WalkPoint pt=here;
        if(abs(dx)<abs(dz))pt.x+=dx>=0?side:-side;
        else pt.z+=dz>=0?side:-side;
        s->retry=here;s->attempts++;s->age=s->changes=s->intent=0;
        walk_detour(e,ai,pt,count!=0);
    }
}

/* Only the solo game thread can perform a test action. Never carry
 * requests or invulnerability between levels, or into a network lobby. */
static struct {u32 level,entity;int god;} sandbox_game;
static int solo_available(u32 player,int networked){
    u32 level=rd(0xa1a54c),net=rd(0xa1513c),e=rd(level+8);
    if(!player||networked||room.active||rd(level)!=0x2a6a68||rd(e)!=0x2b46dc||
       rd(e+0x98)!=player||rd(player)!=0x2a4c98||rd(player+0x118)!=e||
       rd(rd(e+0x68)+0x14)==0||rd(rd(e+0x68))!=0x2b4b4c)return 0;
    return !net||(rd(net)==0x2b27e0&&!rd(net+0x108));
}
static void solo_tools(u32 player,int networked,int in_level,int flags){
    u32 level=rd(0xa1a54c),e=rd(level+8);
    if(!in_level||networked||room.active||sandbox_game.level!=level||sandbox_game.entity!=e||
       (player&&!solo_available(player,networked))){
        if(sandbox_game.god&&level==sandbox_game.level&&rd(level)==0x2a6a68)
            ACCESS(uint8_t,level+0x22)=0;
        sandbox_game.god=0;sandbox_game.level=level;sandbox_game.entity=e;
    }
    if(!flags||!in_level||!solo_available(player,networked))return;
    if(flags&1){
        sandbox_game.god=!sandbox_game.god;
        ACCESS(uint8_t,level+0x22)=sandbox_game.god;
    }
    if(flags&2){
        /* Add spendable points only. Leave the lifetime score unchanged. */
        u32 score=rd(e+0x9c);
        if(rd(score)==0x2a4da0&&rd(score+24)==e&&rd(score+28)<=99989999)
            word(score+28)+=10000;
    }
    unsigned choice=(unsigned)flags>>2;
    if(choice){
        static const u32 items[4]={0,0x18ea84db,0xda10dd7d,0x7c9ab826};
        u32 item=choice<4?items[choice]:0;
#ifdef SOLO_BO_ITEM
        if(choice>=4)item=SOLO_BO_ITEM(choice-4);
#endif
        if(!item)return;
        u32 inventory=rd(e+0xac);
        if(rd(inventory)==0x2a268c&&rd(inventory+0x84)==e&&!(rd(player+0xe4)&255))
            invoke(0xfdd34,inventory,item,UINT32_MAX,0);
    }
}
