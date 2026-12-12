/* Single game-thread producer. The worker sees only public room facts,
 * never game pointers, profile strings, peer endpoints or login data. */
#pragma once
#include <stdatomic.h>
#include <stdint.h>
enum { HUB_WAITING=1,HUB_PLAYING,HUB_FINISHED,HUB_ABANDONED };
typedef struct {
    unsigned generation,map,state,players;
    uint64_t created;
} HubUpdate;
static struct {
    atomic_uint enabled,write,read;
    HubUpdate queue[32],current;
    uint64_t seen,lobby;
    unsigned serial,guests;
} hub_feed;

static int hub_take(HubUpdate *out,uint64_t now){
    unsigned i=atomic_load(&hub_feed.read);
    while(i!=atomic_load(&hub_feed.write)){
        *out=hub_feed.queue[i];
        i=(i+1)%32;
        atomic_store(&hub_feed.read,i);
        if(now>=out->created&&now-out->created<30000)return 1;
    }
    return 0;
}
static void hub_emit(unsigned state,unsigned players,uint64_t now){
    HubUpdate *u=&hub_feed.current;
    if(state==u->state&&players==u->players&&now-u->created<15000)return;
    unsigned write=atomic_load(&hub_feed.write),next=(write+1)%32;
    if(next==atomic_load(&hub_feed.read))return;
    u->state=state;u->players=players;u->created=now;
    hub_feed.queue[write]=*u;
    atomic_store(&hub_feed.write,next);
    if(state>=HUB_FINISHED)u->state=0;
}
static void hub_depart(uint64_t now){
    HubUpdate *u=&hub_feed.current;
    if(u->state)hub_emit(HUB_ABANDONED,u->players,now);
    u->state=0;
}
static void hub_registered(unsigned map,uint64_t now){
    if(!atomic_load(&hub_feed.enabled)||map>3)return;
    hub_depart(now);
    hub_feed.current=(HubUpdate){.generation=++hub_feed.serial,.map=map};
    hub_feed.seen=hub_feed.lobby=now;hub_feed.guests=0;
    hub_emit(HUB_WAITING,1,now);
}
static unsigned hub_phase(void){
    u32 g=rd(0xa15080);
    if(rd(g)!=0x2b4784||rd(g+32)!=2)return UINT32_MAX;
    u32 list=rd(g+64),n=rd(g+68);
    if(n>32||!layout_ptr(list,n*8))return UINT32_MAX;
    for(u32 i=0;i<n;i++)if(rd(list+i*8)==2){
        u32 state=rd(rd(list+i*8+4)+4);
        return rd(state)==0x2a9754?rd(state+16):UINT32_MAX;
    }
    return UINT32_MAX;
}
static unsigned hub_roster(void){
    u32 net=rd(0xa1513c),n=rd(net+0x108),list=rd(net+0x104);
    if(rd(net)!=0x2b27e0||n<2||n>4||!layout_ptr(list,4*n))return 0;
    unsigned owners=0;
    for(u32 j=0;j<n;j++){
        u32 p=rd(list+4*j);
        if(rd(p)!=0x2aca90)return 0;
        unsigned flags=rd(p+0xe0)&0x300u;
        if(flags==0x300)owners++;
        else if(flags)return 0;
    }
    return owners==1?n:0;
}
static void hub_game_frame(int active,uint64_t now){
    HubUpdate *u=&hub_feed.current;
    if(!u->state)return;
    if(!atomic_load(&hub_feed.enabled)){u->state=0;return;}
    /* Discard an expired registration before inspecting a later match. */
    if(now-hub_feed.seen>(u->state==HUB_WAITING?12000u:5000u)){
        hub_depart(now);return;
    }
    unsigned phase=hub_phase();
    if(u->state==HUB_PLAYING&&phase==2){
        hub_emit(HUB_FINISHED,u->players,now);return;
    }
    if(active&&phase==0){
        unsigned n=hub_roster();
        if(n){
            hub_feed.seen=now;
            hub_emit(HUB_PLAYING,n,now);
            return;
        }
    }
    if(u->state==HUB_WAITING&&now-hub_feed.lobby<1500){
        hub_feed.seen=now;
        if(hub_feed.guests<4)hub_emit(HUB_WAITING,1+hub_feed.guests,now);
        return;
    }
}
