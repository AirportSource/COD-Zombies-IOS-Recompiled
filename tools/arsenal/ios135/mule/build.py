"""Build a local One Window add-on without changing the base application or its archives."""
from pathlib import Path
import os,hashlib,sys,subprocess as sp,shutil,json
from archives import sha
base=Path(__file__).resolve().parent
prev=base.parent/'addon'
pc=base.parents[2]/'zedbridge/repository/src/windows'
ref=base.parents[2]/'ow-coop/w2'
outputs=base.parents[3]/'outputs'
dest=outputs/'Mule-Kick-One-Window'
exe=dest/'Mule-Kick.exe'
def sub(s,b,a):
    assert s.count(b)==1,b
    return s.replace(b,a)
def make():
    dest.mkdir(exist_ok=True)
    (dest/'data').mkdir(exist_ok=True)
    for src in (outputs/'Galil-One-Window/data').iterdir():
        if src.suffix not in ['.decoded','.dz']:continue
        out=dest/'data'/src.name
        if not out.exists():shutil.copyfile(src,out)
        if src.name=='_derriese.dz':assert sha(out.read_bytes()) in (base/'challenge.h').read_text()
        else:assert sha(out.read_bytes())==sha(src.read_bytes())
    for n in ['pvrtc.obj','night.res','session_config.h','session.dll']:
        out=(dest if n.endswith('.dll') else base)/n
        if not out.exists():shutil.copyfile(ref/n,out)
        assert sha(out.read_bytes())==sha((ref/n).read_bytes())
    assert sha((dest/'session.dll').read_bytes())=='dbf532bab82f975e04fdcf97f8cf3ebf26b375977200e67eeaa423c47708fcc5'
    s=(prev/'demo.c').read_text(encoding='utf8')
    def read(n):return (base/n).read_text(encoding='utf8')
    maps=(pc/'custom_maps.inc').read_text().replace('#include "../coop/one_window.h"','#include "challenge.h"')
    s=sub(s,'#include "custom_maps.inc"',maps)
    s=s.replace('Galil - One Window | Offline preview','Mule Kick + Galil  /  One Window  /  Solo')
    s=sub(s,'static u32 graphics(u32 t,u32 *r){',read("draw.inc")+'\nstatic u32 graphics(u32 t,u32 *r){')
    s=sub(s,'widescreen();draw_fps();','widescreen();draw_fps();mk_hud();')
    s=sub(s,'static void play_frame(u32 frame){',read('perk.inc')+'\nstatic void play_frame(u32 frame){')
    start=s.index('    if(!preview&&getenv("CODZ_TEST_GALIL"))')
    end=s.index('    if(solo_enabled&&!network_match',start)
    s=s[:start]+('    if(!preview&&getenv("MULE_TEST")&&solo_enabled){\n'+read('qa.inc')+'\n    }\n' if 'lab' in sys.argv else '')+'    mk_update(loc.player,active,solo_enabled,frame);\n'+s[end:]
    s=sub(s,"        if(interact!=use){","        interact=mk_buy(loc.player,interact);\n        if(interact!=use){")
    s=sub(s,'if(taps[VK_F12])solo_tools(loc.player,0,1,2);','if(taps[VK_F12]&&mule.visible&&rd(mule.score+28)<99970000)invoke(0x131b44,mule.score,10000,0,0);')
    snd=(pc/'sound.inc').read_text(encoding='utf8')
    snd=sub(snd,'acc=acc*(int)master/256;', 'acc=(acc+mk_chime())*(int)master/256;')
    s=sub(s,'#include "sound.inc"',snd)
    (base/'run.c').write_text(s,encoding='utf8')
    sp.run(['C:/Program Files/LLVM/bin/clang.exe','-std=c17','-fms-extensions','-D_CRT_SECURE_NO_WARNINGS','-fno-strict-aliasing','-I',base,'-I',pc,'-O2','-Wl,/subsystem:windows,/entry:mainCRTStartup','run.c',pc/'main.c',pc/'third_party/lzma/LzmaDec.c','pvrtc.obj','night.res','-o',exe],cwd=base,check=True)
def test(tag,n):
    folder=base/tag
    assert folder.parent==base and tag.isalnum()
    folder.mkdir(exist_ok=True)
    env={k:v for k,v in os.environ.items() if not k.startswith('CODZ_')}
    env.update(CODZ_TEST_CLOCK='1',CODZ_TEST_SIZE='800x450',CODZ_FPS='90',CODZ_FOV='110',CODZ_FRAMES=str(n+222),CODZ_TRIAL='idle',MULE_TEST=tag,CODZ_CAPTURE=str(folder/'last.bmp'))
    with (folder/'test.log').open('wb') as f:
        c=sp.run([exe],cwd=folder,env=env,stdout=f,stderr=f,creationflags=sp.CREATE_NO_WINDOW,timeout=180)
    for image in dest.glob('f[0-9]*.bmp'):image.replace(folder/image.name)
    log=(folder/'test.log').read_text(errors='replace')
    print(tag,c.returncode,log[-430:])
    assert c.returncode==0 and "CUSTOM playing one-window" in log and "GL 0000" in log
if __name__=='__main__':
    if 'build' in sys.argv:make()
    if 'run' in sys.argv:test(sys.argv[-2],int(sys.argv[-1]))
