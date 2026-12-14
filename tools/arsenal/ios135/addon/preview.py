"""Build the local offline demo from this workspace. Never publishes files."""
from pathlib import Path
import os,hashlib,json,subprocess as sp,shutil,sys
from archives import EXPECTED,sha
here=Path(__file__).resolve().parent
ws=here.parents[2]
pc=ws/'zedbridge/repository/src/windows'
q=here
dest=ws.parent/'outputs/Galil-One-Window'
exe=dest/'Galil-One-Window.exe'
def change(s,old,new):
    assert s.count(old)==1,old
    return s.replace(old,new)
def make():
    ref=ws/'ow-coop/w2'
    assert sha((ref/'session.dll').read_bytes())=='dbf532bab82f975e04fdcf97f8cf3ebf26b375977200e67eeaa423c47708fcc5'
    assert sha((q/'data/kiwi.decoded').read_bytes())==sha((ref/'data/kiwi.decoded').read_bytes())
    src=(pc/'host.c').read_text(encoding='utf-8')
    controls=(pc/'controls.inc').read_text(encoding='utf-8')
    # Optional shortcuts in the isolated solo build. No automatic grant.
    grant=r'''
    if(!preview&&getenv("CODZ_TEST_GALIL")){
        if(frame==301||frame==600||frame==800)SendMessageA(wnd,WM_KEYDOWN,frame==301?VK_F8:frame==600?VK_F11:VK_F12,0);
        if(frame==302||frame==601||frame==801)SendMessageA(wnd,WM_KEYUP,frame==302?VK_F8:frame==601?VK_F11:VK_F12,0);
    }
    if(solo_enabled&&!network_match&&!room.active&&custom_started&&!live_options&&!paused){
        if(taps[VK_F12])solo_tools(loc.player,0,1,2);
        if((taps[VK_F8]||taps[VK_F11])&&!(rd(loc.player+0xe4)&255)){
            u32 e=rd(rd(0xa1a54c)+8),inv=rd(e+0xac);
            if(rd(inv)==0x2a268c&&rd(inv+0x84)==e){
                u32 item=taps[VK_F8]?0x0f7de62e:0xda10dd7d;
                invoke(0xfdd34,inv,item,UINT32_MAX,0);
                fprintf(stderr,"SOLO pickup %08x frame=%u\n",item,frame);
            }
        }
    }'''
    a='    solo_request=0;solo_god=sandbox_game.god;'
    controls=change(controls,a,a+grant)
    src=change(src,'#include "controls.inc"',controls)
    src=change(src,'    prepare_options();','    show_ping=0;custom_map=custom_catalog;')
    src=change(src,'    if(preview&&!launcher_start())exit(0);','    if(desktop_rooms||joining_on_start)exit(4);')
    src=change(src,'return should_restart&&preview;','return 0;')
    src=change(src,'network_ready=room.active||(!custom_map&&(preview||getenv("CODZ_ONLINE")||getenv("CODZ_LOOP")));','network_ready=0;')
    graphics=(pc/'graphics.inc').read_text(encoding='utf-8').replace("COD Zombies | Windows x64","Galil - One Window | Offline preview")
    src=change(src,'#include "graphics.inc"',graphics)
    (q/'demo.c').write_text(src,encoding='utf8')
    manifest=json.loads((here/'conversion.json').read_text())
    assert all(pool.count('galil')==pool.count('thompson')==1 and len(pool)>20 for pool in manifest['pools'].values())
    expected=dict(EXPECTED)
    expected['_main.dz']=manifest['replacement_archive']['sha256']
    for name,digest in expected.items():
        assert sha((q/'data'/name).read_bytes())==digest
    (dest/'data').mkdir(exist_ok=True,parents=True)
    for name in [*expected,'kiwi.decoded']:
        shutil.copyfile(q/'data'/name,dest/'data'/name)
    shutil.copyfile(ref/'session.dll',dest/'session.dll')
    sp.run(['C:/Program Files/LLVM/bin/clang.exe','-std=c17','-fms-extensions','-D_CRT_SECURE_NO_WARNINGS','-fno-strict-aliasing','-I',q,'-I',pc,'-O2','-Wl,/subsystem:windows,/entry:mainCRTStartup','demo.c',pc/'main.c',pc/'third_party/lzma/LzmaDec.c','pvrtc.obj','night.res','-o',exe],cwd=q,check=True)
def check(tag,nframes,size,mode):
    log=here/(tag+'.log')
    env={k:v for k,v in os.environ.items() if not k.startswith('CODZ_')}
    env.update(CODZ_TEST_CLOCK='1',CODZ_TEST_SIZE=size,CODZ_FPS='90',CODZ_FOV='110',CODZ_FRAMES=str(nframes),CODZ_TRIAL=mode,CODZ_TEST_GALIL="1",CODZ_CAPTURE=str(here/(tag+'.bmp')))
    with log.open('wb') as out:
        c=sp.run([exe],cwd=here,env=env,creationflags=sp.CREATE_NO_WINDOW,stdout=out,stderr=out,timeout=90)
    s=log.read_text(errors='replace')
    print(tag,c.returncode,[x for x in s.splitlines() if x.startswith(('SOLO pickup','CUSTOM','STOP'))],flush=True)
    assert c.returncode==0 and s.count("SOLO pickup")==2 and "CUSTOM playing one-window" in s and "GL 0000" in s
if __name__=='__main__':
    if 'build' in sys.argv:make()
    if 'test' in sys.argv:
        check('solo-view',960,'1280x720','idle')
