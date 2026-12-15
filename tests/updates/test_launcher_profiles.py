"""Replay the released Android profile navigation without contacting the service."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

def check(build):
    # All entry replacements need a slot at startup, including WorldScale
    # and the six extension entries installed by the lookup loop.
    arm64 = build / 'src/android/arm64/import64'
    entry = (arm64 / 'entry.c').read_text(encoding='utf-8')
    translator = (arm64 / 'translate.inc').read_text(encoding='utf-8')
    required = entry.count('hook(0x') + 1 + 6
    capacity = int(re.search(r'ORIGIN_CAPACITY\s*=\s*(\d+)', translator)[1])
    assert capacity >= required, (capacity, required)
    assert 'origins[ORIGIN_CAPACITY]' in translator and 'origin_pc[ORIGIN_CAPACITY]' in translator
    assert 'origin_count>=ORIGIN_CAPACITY' in translator
    print(f'PASS ARM64 startup slots: {required}/{capacity}')
    source = (build / 'src/android/challenge_flow.inc').read_text(encoding='utf-8')
    start = source.index('static void ar_profile_message(')
    flow = source[start:source.index('static int challenge_frame(', start)]
    harness = r'''
#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
typedef uint32_t u32;
typedef struct { int x,y,w,h; } MenuItem;
static atomic_int ar_account;
static int page,step,status,tap;
static uint8_t online,zero;
static uint64_t clock_now=101;
static int profile_page(void){return page;}
static int codz_game_width(void){return 569;}
static int layout_ptr(u32 x,int len){return 1;}
static u32 rd(u32 x){return 1;}
#define ACCESS(t,p) (*((p)==1+0x2f7?&online:&zero))
static void codz_room_status(int kind,const char *label,const char *name,int flag){status=kind;}
static void tap_menu(int frame,int x,int y){tap=y;}
/* 0xa163d5 reads 0: the game's Online service is off, so the menus run. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void *span(u32 p,int n){return &zero;}
static u32 invoke(u32 pc,u32 a,u32 b,u32 d,u32 e){abort();}
const char *codz_read_string(const char *initial,int password){abort();}
'''
    test = r'''
static void visit(int p,int n,int expected,int y){
    uint64_t next=0;
    MenuItem a[10]={{0,272,120,48},{449,272,120,48},{0,80,370,40},{0,140,370,40}};
    if(p==27){a[2]=(MenuItem){0,100,569,40};a[3]=(MenuItem){0,160,569,40};}
    if(n==1)a[0]=a[1];
    page=p;tap=-1;ar_profile_tick(100,a,n,clock_now,&next,&step);
    assert(expected==step&&tap==y);
}
int main(void){
    for(int op=1;op<=4;op++){
        online=op==2;step=0;ar_account=0;
        visit(1,5,1,-1);assert(status==37);
        ar_account=op;
        if(op==3){visit(1,5,99,-1);assert(status==31);continue;}
        visit(1,5,2,158);visit(17,6,3,78);visit(15,3,4,op==4?198:158);
        int form=op==4?27:16;
        if(op==4)visit(16,4,4,-1);
        if(op==2)visit(16,4,6,-1);
        else{visit(form,4,5,op==4?120:100);visit(form,4,6,op==4?180:160);}
        visit(form,4,7,295);visit(form,1,8,295);
        online=1;status=0;
        visit(form,4,9,295);visit(15,3,10,-1);assert(status==37);
    }
    // A denial waits for a late confirmation, then reports and returns to the menu.
    online=0;step=8;status=0;visit(27,4,8,-1);assert(status==0);
    clock_now+=13000;visit(27,4,13,-1);assert(status==37);
}
'''
    with tempfile.TemporaryDirectory() as temp:
        path=Path(temp)/'profile.c'
        path.write_text(harness+flow+test,encoding='utf-8')
        exe=path.with_suffix('.exe')
        subprocess.run([os.environ.get('CC','clang'),'-std=c17',path,'-o',exe],check=True)
        subprocess.run([exe],check=True)
    print('PASS native sign-in, registration, reconnect, cancellation and recoverable denial routes')

if __name__=='__main__':
    check(Path(sys.argv[1]))
