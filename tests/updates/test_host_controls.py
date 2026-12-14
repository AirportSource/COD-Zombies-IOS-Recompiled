"""Replay a host lobby changing size in the actual generated clients."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile

head = r'''
#include <stdint.h>
#include <stdatomic.h>
#include <assert.h>
enum {ON_PUBLIC=14};
static struct {unsigned guests;} hub_feed;
static struct {int players,action;uint64_t ready_since;} online_run;
static int challenge_mode,ar_seats,ar_guests,ar_waiting=1,ar_travel,focused=1;
static int live_options,touch_when,touch_count,menu_drag,controls,visible,started;
static atomic_int ar_start;
static void menu_controls(int frame,unsigned phase){++controls;}
static void codz_room_status(int kind,const char *label,const char *detail,int count){
    if(kind==36&&count>0)visible=count;
}
static void advance(int guests,uint64_t now){
    int back=1,start=guests>0,n=guests+1+start,frame=100;
'''
tail = r'''
    ++started;
}
int main(void){
    for(int slots=2;slots<=4;slots++){
        challenge_mode=slots+4;online_run.players=ar_seats=slots;
        online_run.action=ON_PUBLIC;online_run.ready_since=started=0;
        advance(0,100);advance(slots-1,200);
        assert(hub_feed.guests==slots-1);
        assert(visible==slots||controls>0);
        advance(slots-1,6150);assert(!started);
        advance(slots-2,6170);assert(!started&&!online_run.ready_since);
        assert(hub_feed.guests==slots-2);
        advance(slots-1,6500);advance(slots-1,12499);assert(!started);
        advance(slots-1,12500);assert(started==1);
    }
    started=0;challenge_mode=12;online_run.players=ar_seats=0;
    advance(0,100);advance(1,400);advance(3,180000);
    assert(!started&&hub_feed.guests==3);
    advance(0,180500);
    assert(!started&&!hub_feed.guests);
}
'''

def check(windows,android):
    for platform in ('windows','arm32/native','arm64'):
        desktop=platform=='windows'
        src=(windows/'host.c' if desktop else android/'src/android'/platform/'online_play.inc').read_text(encoding='utf8')
        wait=src.split('case ON_WAIT:',1)[1]
        logic=wait[wait.index('if(online_run.action==ON_PUBLIC&&back&&'):wait.index('x=game_width-80' if desktop else 'x=codz_game_width()-80')]
        if desktop:
            assert 'if(!ar_waiting)online_stop("manual click")' in src
            assert 'if(ar_waiting&&!custom_started&&!ar_travel)return;' in src
        else:
            ui=(android/'src/android/java/NativeGameActivity.java').read_text(encoding='utf8')
            assert 'surfaceRoot.removeView(challengeCover)' in ui.split('if(kind==36',1)[1].split('if(kind==37',1)[0]
        with tempfile.TemporaryDirectory() as tmp:
            c=Path(tmp)/'host.c'
            c.write_text(head+logic+tail,encoding='utf8')
            subprocess.run([os.environ.get('CC','clang'),'-std=c17',str(c),'-o',str(c.with_suffix('.exe'))],check=True)
            subprocess.run([str(c.with_suffix('.exe'))],check=True)
            print('PASS',platform,'roster, guest departure/rejoin, manual and 2/3/4-player starts')
if __name__=='__main__':
    check(*(Path(p) for p in sys.argv[1:]))
