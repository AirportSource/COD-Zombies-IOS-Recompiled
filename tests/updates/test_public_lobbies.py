"""Exercise each packaged room parser, not a second implementation."""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

cases = r'''
#include <assert.h>
static void put(unsigned char *p,int off,unsigned n){memcpy(p+off,&n,4);}
int main(void){
    for(int pick=0;pick<5;pick++){
        unsigned char rooms[9][MATCH_SIZE]={0};
        for(int i=0;i<5;i++){
            ar_scene=i;
            put(rooms[i],4,i+1);put(rooms[i],0x128,555);
            put(rooms[i],0x158,ar_wire());put(rooms[i],0x11c,ar_wire());
            put(rooms[i],0x15c,9);put(rooms[i],0x114,4);put(rooms[i],0x120,2);
            strcpy((char*)rooms[i]+0x130,"SameName");
        }
        for(int i=5;i<9;i++)memcpy(rooms[i],rooms[2],MATCH_SIZE);
        put(rooms[5],4,25);put(rooms[5],0x120,4);  // full
        put(rooms[6],4,26);put(rooms[6],0x15c,1); // different protocol
        put(rooms[7],4,27);put(rooms[7],0x158,0); // unknown map
        // last row duplicates the third
        ar_scene=(pick+1)%5;
        public_open(1);public_collect(rooms[0],9);
        assert(pub.n==5);
        for(int i=0;i<5;i++)assert(pub.rows[i].map==i);
        pub.phase=PUB_IDLE;
        public_select(pick,pub.revision-1);assert(!pub.joining);
        public_select(pick,pub.revision);assert(pub.joining);
        ar_scene=pub.target.map;
        assert(ar_scene==pick&&ar_slot()==(pick==4?3:pick));
        pub.phase=PUB_QUERY;
        assert(public_collect(rooms[0],9)==1&&pub.phase==PUB_HANDOFF);
        assert(public_word(rooms[0]+4)==pick+1);
        assert(public_word(rooms[0]+0x158)==ar_native());
        assert(public_word(rooms[0]+0x11c)==ar_native());
        pub.phase=PUB_QUERY;
        assert(!public_collect(rooms[0],0)&&pub.phase==PUB_BACK);
    }
}
'''

def test(windows, android):
    scene = (android/'src/coop/scene.h').read_text(encoding='utf8')
    preamble = '#include <stdint.h>\nint ar_scene;\n#define AR_ONLINE_MAP ar_wire()\n'
    preamble += '\n'.join(line for line in scene.splitlines() if line.startswith('static inline') and any(
        name in line for name in ('ar_slot(void)','ar_native(void)','ar_wire(void)')))
    pc = (windows/'host.c').read_text(encoding='utf8')
    assert 'custom_catalog[row->map].name' in pc and 'ar_scene=choice.map;' in pc
    for target in ['windows','arm32/native','arm64']:
        if target=='windows':
            part = pc[pc.index('/* 1.5.0 Quick Game search.'):pc.index('#define CODZ_PUBLIC')]
        else:
            folder=android/'src/android'/target
            part=(folder/'community.h').read_text(encoding='utf8').replace('#pragma once','')
            assert 'ar_scene=pub.target.map;' in (folder/'public_flow.inc').read_text(encoding='utf8')
        with tempfile.TemporaryDirectory() as tmp:
            src=Path(tmp)/'rooms.c'
            src.write_text(preamble+'\n'+part+cases,encoding='utf8')
            exe=src.with_suffix('.exe')
            subprocess.run([os.environ.get('CC','clang'),'-std=c17',str(src),'-o',str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
            print('PASS',target,'all maps, room identity, join, exclusions and stale selections')
if __name__=='__main__':
    test(*(Path(p) for p in sys.argv[1:]))
