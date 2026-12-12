/* Native reporter test, no IPA, game client or online account required. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
typedef uint32_t u32;
static u32 mem[0x4000/4];
static int layout_ptr(u32 p,u32 n){return p>=0x1000&&p<sizeof mem&&n<=sizeof mem-p&&p%4==0;}
static u32 rd(u32 p){
    if(p==0xa15080)return 0x1000;
    if(p==0xa1513c)return 0x2000;
    return layout_ptr(p,4)?mem[p/4]:0;
}
#include "../../src/hub/events.h"
#define cell(a) mem[(a)/4]
static HubUpdate event(uint64_t t,unsigned state,unsigned players){
    HubUpdate u={0};
    assert(hub_take(&u,t));
    assert(u.state==state&&u.players==players&&u.map==2);
    return u;
}
int main(void){
    HubUpdate u;
    cell(0x1000)=0x2b4784;cell(0x1020)=2;
    cell(0x1040)=0x1100;cell(0x1044)=1;
    cell(0x1100)=2;cell(0x1104)=0x1200;
    cell(0x1204)=0x1300;cell(0x1300)=0x2a9754;cell(0x1310)=0;
    cell(0x2000)=0x2b27e0;cell(0x2108)=2;cell(0x2104)=0x2200;
    cell(0x2200)=0x2300;cell(0x2204)=0x2400;
    cell(0x2300)=cell(0x2400)=0x2aca90;
    cell(0x23e0)=0x300;
    hub_registered(2,100);
    atomic_store(&hub_feed.enabled,1);
    hub_registered(4,110);hub_game_frame(1,120);
    assert(!hub_take(&u,121));
    hub_registered(2,200);
    unsigned generation=event(200,HUB_WAITING,1).generation;
    hub_feed.guests=3;hub_game_frame(0,250);event(250,HUB_WAITING,4);
    hub_feed.guests=1;hub_game_frame(0,260);event(260,HUB_WAITING,2);
    cell(0x23e0)=0x100;cell(0x24e0)=0x200; /* host is remote */
    hub_game_frame(1,300);
    assert(!hub_take(&u,301));
    cell(0x23e0)=0x300;cell(0x24e0)=0;
    hub_game_frame(1,400);
    assert(event(400,HUB_PLAYING,2).generation==generation);
    for(unsigned i=401;i<15400;i+=100)hub_game_frame(1,i);
    assert(!hub_take(&u,15399));
    hub_game_frame(1,15400);event(15400,HUB_PLAYING,2);
    cell(0x1310)=2;hub_game_frame(0,15500);event(15500,HUB_FINISHED,2);
    hub_game_frame(0,15600);assert(!hub_take(&u,15600));
    cell(0x1310)=0;
    hub_registered(2,16000);event(16000,HUB_WAITING,1);
    hub_depart(16200);event(16200,HUB_ABANDONED,1);
    hub_game_frame(1,16300);assert(!hub_take(&u,16300));
    hub_registered(2,17000);event(17000,HUB_WAITING,1);
    hub_game_frame(1,30000);event(30000,HUB_ABANDONED,1);
    hub_registered(2,31000);event(31000,HUB_WAITING,1);
    hub_game_frame(1,32000);event(32000,HUB_PLAYING,2);
    cell(0x2108)=99;hub_game_frame(1,37001);event(37001,HUB_ABANDONED,2);
    hub_registered(2,38000);assert(!hub_take(&u,68000));
    atomic_store(&hub_feed.enabled,0);
    hub_game_frame(1,68000);assert(!hub_take(&u,68000));
    puts("PASS opt-in, lobby, seats, host role, heartbeat, results, exit and expiry");
}
