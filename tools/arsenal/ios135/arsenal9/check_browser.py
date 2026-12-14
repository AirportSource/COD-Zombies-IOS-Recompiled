"""Exercise the exact generated room parser and selection on a synthetic page."""
from runner import base,pc
import subprocess as sp,tempfile
from pathlib import Path
harness=r'''
#include <assert.h>
static void field(unsigned char *row,int offset,unsigned v){memcpy(row+offset,&v,4);}
static void make(unsigned char *r,int id,unsigned map,unsigned flags,int players){
    field(r,4,id);
    field(r,0x114,4);field(r,0x120,players);
    field(r,0x158,map);field(r,0x11c,map);field(r,0x15c,flags);
    memcpy(r+0x130,"A player",9);
}
int main(void){
    unsigned char rows[12][MATCH_SIZE]={{0}};
    unsigned stock[]={268200787u,3540139707u,3692239767u,911915992u};
    PublicRoom r;
    for(int i=0;i<4;i++){
        make(rows[i],i+1,stock[i],9,1);
        assert(public_parse(&r,rows[i])==STOCK);
    }
    make(rows[4],10,AR_ONLINE_MAP,9,1);
    assert(public_parse(&r,rows[4])==!STOCK);
    if(STOCK)return 0;
    make(rows[5],11,AR_ONLINE_MAP,9,4);
    make(rows[6],12,AR_ONLINE_MAP,25,1);
    make(rows[7],13,AR_ONLINE_MAP^1,9,1);
    make(rows[8],14,AR_ONLINE_MAP,9,2);
    memcpy(rows[9],rows[8],MATCH_SIZE);
    public_open(0);
    assert(!public_collect(rows[0],10)&&pub.n==2&&pub.rows[1].map==3);
    pub.phase=PUB_IDLE;
    public_select(1,pub.revision-1);assert(!pub.joining);
    public_select(1,pub.revision);assert(pub.joining);
    pub.phase=PUB_QUERY;
    assert(!public_collect(rows[0],8)&&pub.phase==PUB_BACK&&pub.error==1);
    public_open(0);assert(!public_collect(rows[0],10));
    pub.phase=PUB_IDLE;public_select(1,pub.revision);pub.phase=PUB_QUERY;
    assert(public_collect(rows[0],10)==1&&pub.phase==PUB_HANDOFF);
    assert(public_word(rows[0]+4)==14&&public_word(rows[0]+0x158)==911915992u);
    assert(public_word(rows[0]+0x11c)==911915992u);
    public_open(0);assert(!public_collect(NULL,0)&&!pub.n);
    assert(!public_collect(NULL,1)&&pub.error==3);
    return 0;
}
'''
def test():
    source=(base/'run.c').read_text(encoding='utf-8')
    start=source.index('#define AR_ONLINE_MAP ')
    header=source[start:source.index('#define CODZ_PUBLIC',start)]
    with tempfile.TemporaryDirectory() as tmp:
        for stock,hdr in enumerate((header,header.splitlines()[0]+'\n'+(pc/'community.h').read_text().replace('#pragma once',''))):
            (Path(tmp)/'room.c').write_text('#define STOCK '+str(stock)+'\n'+hdr+harness)
            sp.run(['C:/Program Files/LLVM/bin/clang.exe','-std=c17','-O2','-D_CRT_SECURE_NO_WARNINGS','room.c','-o','room.exe'],cwd=tmp,check=True)
            sp.run([Path(tmp)/'room.exe'],cwd=tmp,check=True)
    print('Arsenal & stock filters, occupancy, private, duplicate, stale, refreshed and selected rooms passed')
if __name__=='__main__':test()
