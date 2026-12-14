from base10 import *
import tempfile
build=x/'mobile'/sys.argv[1]/'src/android'
preamble=r'''
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdatomic.h>
typedef unsigned u32;
static int page,step,cmd,online,ntap,lastx,lasty,called;
static uint64_t next;
static atomic_int ar_account,ar_start;
typedef struct {int x,y,w,h;} MenuItem;
static int profile_page(void){return page;}
static int codz_game_width(void){return 710;}
static int layout_ptr(u32 p,int len){return 1;}
static u32 rd(u32 p){return 1;}
#define ACCESS(t,p) ((p)==1+0x2f7?online:0)
static void codz_room_status(int kind,const char *label,const char *name,int flag){cmd=kind;}
static void tap_menu(int frame,int x,int y){lastx=x;lasty=y;ntap++;}
static int challenge_mode=12,ar_guests,ar_waiting=1,focused=1,taps[256],pressedPad;
enum {ON_PUBLIC=14,XINPUT_GAMEPAD_A=1,VK_RETURN=13};
static struct {int players,action;uint64_t ready_since;}online_run;
static struct {unsigned guests;}hub_feed;
'''
tests=r'''
static void visit(int p,int n,int expect,int y){
    MenuItem a[10]={{0,272,120,40},{590,272,120,40},{0,80,462,40},{0,140,462,40}};
    if(p==16&&n==1)a[0]=a[1];
    page=p;lasty=-1;ar_profile_tick(100,a,n,101,&next,&step);
    assert(step==expect&&lasty==y);
}
int main(void){
    for(int act=1;act<=2;act++){
        step=0;ntap=0;cmd=0;online=act==2;
        visit(1,5,1,-1);assert(cmd==37);visit(1,5,1,-1);
        ar_account=act;
        visit(1,5,2,158);visit(17,6,3,78);visit(15,4,4,158);
        visit(16,3,4,-1);
        if(act==1){visit(16,4,5,100);visit(16,4,6,160);}
        else visit(16,4,6,-1);
        visit(16,7,7,295);visit(16,1,8,295);
        online=1;cmd=0;visit(16,4,9,295);visit(15,4,10,-1);assert(cmd==37);
        visit(15,4,11,295);visit(17,6,12,295);visit(1,5,1,-1);
        assert(ntap==(act==1?10:8));
    }
    step=4;ar_account=3;visit(16,4,99,-1);assert(cmd==31);
    ar_account=0;step=8;online=0;visit(16,4,99,-1);assert(cmd==3);
    for(int size=0;size<=4;size++){
        if(size==1)continue;
        called=0;online_run.players=size;online_run.ready_since=0;online_run.action=ON_PUBLIC;
        for(int i=0;i<5;i++)lobby(size?size-2:1,1000+i*2000);
        assert(!called);
        taps[13]=ar_start=1;
        lobby(size?size-1:1,11000);assert(!called);
        taps[13]=ar_start=0;
        lobby(size?size-1:1,12600);assert(!called);
        lobby(size?size-1:1,12700);assert(called==1);
    }
    puts("PASS profile snapshots, reconnect, cancel, denial and simulated waiting rooms (manual, 2, 3, 4)");
}
'''
for target in ['PC','arm32/native','arm64']:
    s=read(x/'run.c') if target=='PC' else read(build/target/'online_play.inc')
    pos=s.index('case ON_WAIT:')
    body=s[s.index('if(online_run.action==ON_PUBLIC&&back&&start',pos):s.index('if(now-online_run.ready_since<1700)return;',pos)+len('if(now-online_run.ready_since<1700)return;')]
    prog=preamble+read(x/'profile11.inc')+'\nstatic void lobby(int guests,uint64_t now){int back=1,start=1,n=guests+2;\n'+body+'\ncalled++;}\n'+tests
    with tempfile.TemporaryDirectory(dir=x) as tmp:
        save(Path(tmp)/'test.c',prog)
        sp.run(['C:/Program Files/LLVM/bin/clang.exe','-O1','-std=c17','test.c','-o','test.exe'],cwd=tmp,check=True)
        print(target,flush=True)
        sp.run([Path(tmp)/'test.exe'],cwd=tmp,timeout=5,check=True)
