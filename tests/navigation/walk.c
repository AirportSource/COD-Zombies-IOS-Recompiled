/* Offline fixtures for the identical navigation block in the three clients. */
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
typedef uint32_t u32;
static uint8_t arena[0xa30000];
static int layout_ptr(u32 x,u32 n){return x>=0x1000 && x<sizeof arena && n<=sizeof arena-x;}
static void *ptr(u32 x){
    if(x<sizeof arena)return arena+x;
#if defined(__arm__)
    return (void*)(uintptr_t)x; // the original 32-bit host uses stack storage
#else
    abort();
#endif
}
#define ACCESS(t,x) (*(t*)ptr((x)))
#define word(x) ACCESS(u32,x)
static u32 rd(u32 x){return layout_ptr(x,4)?word(x):0;}
static struct {int active;} room;
static u32 bytes(unsigned n){assert(n==40);return 0x58000;}
static int sent;
static void invoke(u32 cmd,u32 msg,u32 a,u32 b,u32 c){
    assert(!a&&!b&&!c);
    if(cmd==0x1b89d4){word(msg)=0x37;return;}
    assert(cmd==0x18a8d0&&word(msg)==0x37&&word(msg+20)==65537&&word(msg+24)==1);
    assert(word(msg+28)==11050&&word(msg+32)==0&&word(msg+36)==12000);
    ++sent;
}
#include "walker.inc"
enum {WORLD=0x1000,LIST=0x1400,ME=0x1800,CTRL=0x1c00,LEVEL=0x2000,MYROOT=0x2400,NET=0x2800,
      PEERS=0x2c00,P1=0x3000,P2=0x3400,OTHER=0x3800,ROOT2=0x3c00,
      WALKER=0x4000,AI=0x4400,HP=0x4800,COL=0x4c00,NAV=0x5000,MOTION=0x5400,
      ROOT=0x5800,GOAL=0x5c00,BOARD=0x6000,DEST=0x6400};
enum Case {SOLO,HOST,GUEST,INJURED,NEAR_PLAYER,NEAR_BOARD,PURSUIT,NO_MOTION,MOVING,CROWD,
    WINDOW,ATTACK,SPAWN,VAULT,DISABLED,CLOSE_PLAYER,WINDOW_WOUNDED,TRAIN,CHASE,
    STUCK_LAST,STUCK_PAIR,NATIVE_RESET,RESUMED,REUSED,ONLINE,NEIGHBOUR,BAD_CONTACT,PAUSED,SWITCH,WITH_PLAYER,WINDOW_HOST,CHASE_LAST,HOST_LOST,GUEST_LAST,HOST_NEAR,HOST_CHASE,HOST_TRAIN,LATE_PAIR,LATE_PLAYER,REPLANS,REPLAN_MOVES,REPLAN_PAUSES,CASES};
static void test(enum Case kind,unsigned fps){
    walker_recovery(0,0,0);
    memset(arena,0,sizeof arena);
    sent=0;
    word(0xa1a5bc)=WORLD;word(WORLD)=0x2b4a2c;word(WORLD+16)=LIST;word(WORLD+20)=1;word(LIST)=WALKER;
    word(LEVEL)=0x2a6a68;word(0xa1a54c)=LEVEL;word(LEVEL+8)=ME;word(ME)=word(OTHER)=word(WALKER)=word(GOAL)=0x2b46dc;
    word(ME+0x98)=CTRL;word(CTRL)=0x2a4c98;word(CTRL+0x118)=ME;
    word(ME+28)=MYROOT;word(OTHER+28)=ROOT2;word(WALKER+28)=ROOT;word(GOAL+28)=DEST;
    word(MYROOT)=word(ROOT2)=word(ROOT)=word(DEST)=0x2a2954;
    int coop=kind==HOST||kind==GUEST||kind==WINDOW_HOST||(kind>=HOST_LOST&&kind<=HOST_TRAIN);
    if(coop){
        word(0xa1513c)=NET;word(NET)=0x2b27e0;word(NET+0x104)=PEERS;word(NET+0x108)=2;
        word(ROOT2+56)=-8000;word(PEERS)=P1;word(PEERS+4)=P2;word(P1)=word(P2)=0x2aca90;
        word(P1+0xe4)=ME;word(P2+0xe4)=OTHER;
        word(P1+0xe0)=(kind==GUEST||kind==GUEST_LAST)?0x100:0x300;word(P2+0xe0)=(kind==GUEST||kind==GUEST_LAST)?0x200:0;
    }
    word(WALKER+4)=65537;word(WALKER+16)=0xa1ccd7;word(WALKER+0x90)=AI;word(AI)=0x2a4fb8;
    word(AI+24)=WALKER;word(AI+28)=GOAL;word(AI+52)=2;word(AI+120)=1;
    word(WALKER+0x68)=HP;word(HP)=0x2b4b4c;word(HP+20)=kind==INJURED?50:100;word(HP+24)=100;
    word(WALKER+0x30)=COL;word(COL)=0x2a3490;word(WALKER+0x5c)=NAV;word(NAV)=0x2a8f1c;
    word(NAV+28)=WALKER;word(NAV+88)=1;word(NAV+48)=1;word(WALKER+0x4c)=MOTION;word(MOTION)=0x2b49b4;
    word(MOTION+28)=1;word(MOTION+72)=kind==NO_MOTION?0:1;
    word(GOAL+0x6c)=BOARD;word(BOARD)=0x2a24a0;word(BOARD+20)=GOAL;
    word(ROOT+56)=word(COL+40)=10000;word(ROOT+64)=word(COL+48)=12000;
    word(DEST+56)=10000;word(DEST+64)=kind==NEAR_BOARD?12200:16000;
    if(kind==PURSUIT)word(GOAL+0x98)=CTRL;
    if(kind==NEAR_PLAYER){word(MYROOT+56)=10100;word(MYROOT+64)=12000;}
    if(kind==CROWD){
        word(WORLD+20)=2;word(LIST+4)=OTHER;word(OTHER+0x90)=AI;
        word(ROOT2+56)=10100;word(ROOT2+64)=12000;
    }
    word(HP+60)=word(MOTION+20)=WALKER;word(COL+36)=0x16000;
    if(kind>=WINDOW&&kind!=TRAIN&&kind!=CHASE&&kind!=CHASE_LAST){
        word(MOTION+32)=2;word(MOTION+28)=word(NAV+48)=0;
        word(ROOT+56)=word(COL+40)=2346;word(ROOT+60)=word(COL+44)=28;
        word(ROOT+64)=word(COL+48)=-249;
        word(DEST+56)=2482;word(DEST+64)=-441;
        word(MYROOT+56)=-10134;word(MYROOT+64)=-2843;
        if(kind==ATTACK)word(AI+36)=1;
        if(kind==SPAWN)word(MOTION+32)=0;
        if(kind==VAULT)word(WALKER+16)|=0x4000000;
        if(kind==DISABLED)word(COL+36)=0;
        if(kind==BAD_CONTACT)word(COL+40)+=512;
        if(kind==CLOSE_PLAYER){word(MYROOT+56)=2330;word(MYROOT+64)=-850;}
        if(kind==WINDOW_WOUNDED)word(HP+20)=30;
        if(kind==STUCK_PAIR||kind==NEIGHBOUR){
            word(WORLD+20)=2;word(LIST+4)=OTHER;word(OTHER+0x90)=AI;
            word(ROOT2+56)=kind==NEIGHBOUR?2200:9900;word(ROOT2+64)=-200;
        }
    }
    if(kind==HOST_NEAR){word(ROOT2+56)=2346;word(ROOT2+64)=1000;}
    if(kind==HOST_CHASE||kind==HOST_TRAIN){
        word(AI+28)=OTHER;word(OTHER+0x98)=CTRL;word(AI+36)=0x100;
        word(MOTION+28)=word(NAV+48)=1;word(ROOT2+56)=-10134;
    }
    if(kind==CHASE||kind==TRAIN||kind==CHASE_LAST){
        word(MOTION+32)=2;word(AI+28)=ME;word(AI+36)=0x100;
        word(MYROOT+56)=-10134;word(MYROOT+64)=-2843;
    }
    unsigned t=0,approaches=0,expire=0;
    unsigned detours=0;
    unsigned until=kind>=REPLANS?55000:kind==CHASE_LAST?29900:kind>=WINDOW?22000:5400;
    u32 initialMask=word(COL+36),health=word(HP+20),flags=word(WALKER+16);
    for(unsigned frame=1;t<until;frame++){
        unsigned next=frame*1000/fps;
        word(AI+64)=30000-next;
        if(kind==MOVING)word(ROOT+56)=word(COL+40)=10000+next;
        if(kind==CHASE)word(MOTION+28)=word(NAV+48)=(next%1000<860);
        if(kind==CHASE_LAST){
            if(next>=10500)word(AI+64)=30000-(next-10500);
            if(word(AI+136)>next-t)word(AI+136)-=next-t;
            else {word(AI+136)=0;ACCESS(uint8_t,AI+121)=0;}
        }
        if(kind==LATE_PAIR&&next<8000){word(WORLD+20)=2;word(LIST+4)=OTHER;word(OTHER+0x90)=AI;}
        if(kind==LATE_PAIR&&next>=8000)word(WORLD+20)=1;
        if(kind==LATE_PLAYER&&next<8000){word(MYROOT+56)=2346;word(MYROOT+64)=1800;}
        if(kind==LATE_PLAYER&&next>=8000)word(MYROOT+56)=-10134;
        if(kind==HOST_LOST&&next>=14000)word(P1+0xe0)=0x100;
        if(kind==HOST_TRAIN)word(ROOT2+56)=-10134+next%5000;
        if(kind==TRAIN)word(ROOT+56)=word(COL+40)=10000+((next/2000)%2?2000-next%2000:next%2000);
        if(kind==RESUMED&&next>=9000)word(ROOT+56)=word(COL+40)=2590;
        if(kind==REUSED&&next>=9000)word(WALKER+4)=65538;
        if(kind==PAUSED&&next>=9000&&t<9000)walker_recovery(0,0,0);
        if(kind==SWITCH&&next>=8500)word(AI+28)=ME;
        if(kind==WITH_PLAYER&&next>=8100)word(MYROOT+56)=2480,word(MYROOT+64)=-720;
        if(kind==REPLAN_MOVES)word(ROOT+56)=word(COL+40)=2346+next/350;
        if(kind==REPLAN_PAUSES&&next>=30000&&t<30000)walker_recovery(0,0,0);
        if(kind==NATIVE_RESET||kind>=REPLANS)word(AI+64)=30000-next%2700;
        if(word(AI+60)){
            if(word(AI+60)>next-t)word(AI+60)-=next-t;
            else {word(AI+60)=0;word(AI+36)=0;}
        }
        u32 flagsBefore=word(AI+36),waypoint=word(AI+136);
        u32 timer=word(AI+64),x=word(ROOT+56),z=word(ROOT+64);
        walker_recovery(CTRL,next-t,kind==ONLINE||coop);
        assert(word(ROOT+56)==x&&word(ROOT+64)==z&&word(COL+36)==initialMask);
        assert(word(HP+20)==health&&word(WALKER+16)==flags);
        if(word(AI+36)!=flagsBefore){
            assert(!flagsBefore&&word(AI+36)==256&&word(AI+60)==1350&&next>=3000);
            approaches++;
            if(kind==WINDOW){word(AI+36)=1;word(AI+60)=0;} /* engine accepts and starts interacting */
        }
        if(!waypoint&&word(AI+136))detours++;
        if(word(AI+64)!=timer){
            assert(word(AI+64)==1);
            if(kind==REPLANS)assert(next>=45000);
            else if(kind==CHASE_LAST)assert(detours==2&&next>=28500);
            else if(kind==WINDOW_HOST||kind==HOST_CHASE)assert(next>=18000&&!approaches);
            else assert(kind==STUCK_LAST&&next>=18000&&approaches==2);
            expire++;break;
        }
        t=next;
    }
    if(kind>=WINDOW){
        if(kind==WINDOW)assert(approaches==1);
        else if(kind==STUCK_LAST||kind==STUCK_PAIR||kind==LATE_PAIR||kind==LATE_PLAYER)assert(approaches==2);
        else if(kind==REUSED||kind==RESUMED||kind==PAUSED||kind==SWITCH||kind==WITH_PLAYER)assert(approaches>=1);
        else assert(!approaches);
        assert(expire==(kind==STUCK_LAST||kind==CHASE_LAST||kind==WINDOW_HOST||kind==HOST_CHASE||kind==REPLANS));
        assert(!sent);
        if(kind==CHASE)assert(word(AI+136)==900);
        else assert(!word(AI+136));
        return;
    }
    if(kind==SOLO)assert(word(AI+124)==11050&&word(AI+132)==12000&&word(AI+136)==900);
    else assert(!word(AI+136));
    assert(sent==(kind==HOST));
    assert(word(HP+20)==(kind==INJURED?50:100));
    assert(word(ROOT+56)==(kind==MOVING?10000+t:10000)&&word(ROOT+64)==12000);
}
int main(void){
    unsigned fps[]={30,60,90,120,165,180,240,360};
    unsigned n=sizeof fps/sizeof fps[0];
    for(unsigned i=0;i<n;i++)for(int k=0;k<CASES;k++)test(k,fps[i]);
    printf("PASS %zu-bit: %u navigation cases covering windows, chase, native timeout, exclusions and co-op\n",sizeof(void*)*8,n*CASES);
}
