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
enum Case {SOLO,HOST,GUEST,INJURED,NEAR_PLAYER,NEAR_BOARD,PURSUIT,NO_MOTION,MOVING,CROWD};
static void test(enum Case kind,unsigned fps){
    walker_recovery(0,0);
    memset(arena,0,sizeof arena);
    sent=0;
    word(0xa1a5bc)=WORLD;word(WORLD)=0x2b4a2c;word(WORLD+16)=LIST;word(WORLD+20)=1;word(LIST)=WALKER;
    word(0xa1a54c)=LEVEL;word(LEVEL+8)=ME;word(ME)=word(OTHER)=word(WALKER)=word(GOAL)=0x2b46dc;
    word(ME+0x98)=CTRL;word(CTRL)=0x2a4c98;word(CTRL+0x118)=ME;
    word(ME+28)=MYROOT;word(OTHER+28)=ROOT2;word(WALKER+28)=ROOT;word(GOAL+28)=DEST;
    word(MYROOT)=word(ROOT2)=word(ROOT)=word(DEST)=0x2a2954;
    if(kind==HOST||kind==GUEST){
        word(0xa1513c)=NET;word(NET)=0x2b27e0;word(NET+0x104)=PEERS;word(NET+0x108)=2;
        word(PEERS)=P1;word(PEERS+4)=P2;word(P1)=word(P2)=0x2aca90;
        word(P1+0xe4)=ME;word(P2+0xe4)=OTHER;
        word(P1+0xe0)=kind==HOST?0x300:0x100;word(P2+0xe0)=kind==HOST?0:0x200;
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
    unsigned t=0;
    for(unsigned frame=1;t<5400;frame++){
        unsigned next=frame*1000/fps;
        word(AI+64)=30000-next;
        if(kind==MOVING)word(ROOT+56)=word(COL+40)=10000+next;
        walker_recovery(CTRL,next-t);
        t=next;
    }
    if(kind==SOLO)assert(word(AI+124)==11050&&word(AI+132)==12000&&word(AI+136)==900);
    else assert(!word(AI+136));
    assert(sent==(kind==HOST));
    assert(word(HP+20)==(kind==INJURED?50:100));
    assert(word(ROOT+56)==(kind==MOVING?10000+t:10000)&&word(ROOT+64)==12000);
}
int main(){
    unsigned fps[]={30,60,90,120,165};
    for(unsigned i=0;i<5;i++)for(int k=0;k<=CROWD;k++)test(k,fps[i]);
    printf("PASS %zu-bit: 50 isolated steering cases incl. original host command, guest, injury, proximity, movement and crowd exclusions\n",sizeof(void*)*8);
}
