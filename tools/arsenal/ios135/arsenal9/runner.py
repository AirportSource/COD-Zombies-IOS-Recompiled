from pathlib import Path
import os,sys,shutil,subprocess as sp,hashlib
from archives import sha
base=Path(__file__).resolve().parent
mule=base.parent/'mule'
prev=base.parent/'addon'
pc=base.parents[2]/'zedbridge/repository/src/windows'
ref=base.parents[2]/'ow-coop/w2'
outputs=base.parents[3]/'outputs'
source=outputs/'Mule-Kick-One-Window'
dest=outputs/'Arsenal-One-Window-9'
data=dest/'data'
exe=dest/'Arsenal.exe'
lab='lab' in sys.argv
if lab:exe=dest/('Loop.exe' if 'loop' in sys.argv else 'Lab.exe')
def sub(s,b,a):
    assert s.count(b)==1,b
    return s.replace(b,a)
def prep():
    data.mkdir(parents=True,exist_ok=True)
    for src in (source/'data').iterdir():
        if src.suffix not in ['.decoded','.dz']:continue
        out=data/src.name
        if not out.exists():shutil.copyfile(src,out)
        if src.name!='_main.dz':assert sha(out.read_bytes())==sha(src.read_bytes())
    for n in ['pvrtc.obj','night.res','session_config.h','session.dll','challenge.h','emblem.h']:
        out=(dest if n.endswith('.dll') else base)/n
        src=(source if n.endswith('.dll') else mule)/n
        if not out.exists():shutil.copyfile(src,out)
        assert sha(out.read_bytes())==sha(src.read_bytes())
def make():
    prep()
    s=(mule/'run.c').read_text(encoding='utf8')
    assert 'MULE_TEST' not in s and 'MK purchase' in s
    def read(n):return (base/n).read_text(encoding='utf8')
    s=s.replace('Mule Kick + Galil  /  One Window  /  Solo','BO Zombies Arsenal  /  One Window  /  Solo')
    if lab:
        s=sub(s,'    mk_update(loc.player,active,solo_enabled,frame);',read('qa.inc')+'\n    mk_update(loc.player,active,solo_enabled,frame);')
    if lab:
        s=sub(s,'    free(v->pcm);v->pcm=pcm;',r'''    if(v->user && layout_ptr(v->user,32))fprintf(stderr,"CUE %d %d %08x\n",ar_frame,ar_index,word(v->user+4));
    free(v->pcm);v->pcm=pcm;''')
    import config
    config.make()
    if lab:
        box=(mule/'qa.inc').read_text()
        box=box[box.index('        button(VK_F12'):box.index('        if(n==380||')]
        box=sub(box,'        button(VK_F12,n==510);','        int repeats=!strncmp(test,"boxLong",7);\n        button(VK_F12,n==510||(repeats&&(n==650||n==720)));')
        box=sub(box,"            button('F',(n>=852&&n<864)||(n>=1330&&n<1370));",r"""            if(repeats){
                int at=(n-852)%740;
                button('F',n>=852&&(at<12||(at>=478&&at<518)));
            }else button('F',(n>=852&&n<864)||(n>=1330&&n<1370));""")
        box=sub(box,"button('1',n==1500||n==1650||n==1800);","button('1',!repeats&&(n==1710||n==1950||n==2190));")
        (base/'box.inc').write_text(box+read('box_check.inc'))
        s=sub(s,'case 0x47b4c:{','case 0x47b4c:{if(ar_frame==205&&getenv("AR_TEST"))fprintf(stderr,"DRAW %d %d %d %d %u\\n",bound_texture(),a,b,d,hud_atlas);')
    s=sub(s,'static void convert_vertices(u32 count){',read('view.inc')+'\nstatic void convert_vertices(u32 count){')
    s=sub(s,'static int mk_match(MkSlot a,MkSlot b){',read('modes.inc')+'\nstatic int mk_match(MkSlot a,MkSlot b){\n    if(ar_related(a,b))return 1;')
    s=sub(s,'static void mk_hud(void){',read('effects.inc')+'\nstatic void mk_hud(void){')
    s=sub(s,'widescreen();draw_fps();mk_hud();','widescreen();ar_effects();draw_fps();mk_hud();')
    s=sub(s,'    }else{\n        for(u32 i=0;i<count;i++)for(u32 k=0;k<vertexSize;k++)','        ar_adjust(converted,count);\n    }else{\n        for(u32 i=0;i<count;i++)for(u32 k=0;k<vertexSize;k++)')
    if lab:
        s=sub(s,'ar_adjust(converted,count);','''ar_adjust(converted,count);
        if(ar_near&&ar_frame>95&&count>10&&(!getenv("AR_TEST")||strncmp(getenv("AR_TEST"),"pace",4))&&(!getenv("AR_TEST")||strncmp(getenv("AR_TEST"),"boxLong",7)))fprintf(stderr,"VERT %d %u %.3f %.3f %.3f %.3f %.3f %.3f\\n",ar_frame,count,converted[0]*65536,converted[1]*65536,converted[2]*65536,converted[24]*65536,converted[25]*65536,converted[26]*65536);''')
        s=sub(s,'glDepthRange(lo,hi);','''glDepthRange(lo,hi);
    if(!preview&&getenv("AR_TEST")&&!strncmp(getenv("AR_TEST"),"mask",4)&&hi>.832&&hi<.835){
        glPushAttrib(GL_COLOR_BUFFER_BIT|GL_SCISSOR_BIT);glDisable(GL_SCISSOR_TEST);glColorMask(1,1,1,1);
        glClearColor(.7f,.83f,.88f,1);glClear(GL_COLOR_BUFFER_BIT);glPopAttrib();
    }''')
    s=sub(s,'case 0x47b3c:glDepthRange(', 'case 0x47b3c:ar_depth(')
    s=sub(s,'glDepthRange(l,h);','ar_depth(l,h);')
    s=sub(s,'    mk_update(loc.player,active,solo_enabled,frame);','    mk_update(loc.player,active,solo_enabled,frame);\n'+read('controls.inc'))
    if lab:
        s=sub(s,'ar_last_item=ai;',r'''ar_last_item=ai;
        if(ar_fx.ms==(ar_fx.wind?480:192))fprintf(stderr,"FX %d %d %u %d %d %u\n",ar_frame,ar_index,ar_loaded,ar_fx.ms,ar_list[cur].aperture,rd(ai+0x60));''')
    s=sub(s,'(!mule.owned&&!mule.in_range&&!mule.toast)','(!mule.owned&&!mule.in_range&&!mule.toast&&!(ar_index>=0&&ar_timer))')
    s=sub(s,'    if(msg){\n        static const wchar_t *texts[]=', '    if(!msg&&ar_index>=0&&ar_timer)msg=10+ar_index;\n    if(msg){\n        static const wchar_t *texts[]=')
    s=sub(s,'if(update_badge(texts[msg]))','if(update_badge(msg>=10?ar_list[msg-10].name:texts[msg]))')
    s=sub(s,'mk_rect((w-wd)*.5f,h*.682f,wd,ht);','mk_rect((w-wd)*.5f,h*(msg>=10+AR_COUNT?.926f:msg>=10?.868f:.682f),wd,ht);')
    s=sub(s,'        GLuint texture=bound_texture();','        GLuint texture=bound_texture();\n        if(ar_hide_tick(texture,a,b,d))break;')
    files=sub((pc/'files.inc').read_text(),'n<=0||n>0x1000000','n<=0||n>(!strcmp(name,"_main.dz")?0x1800000:0x1000000)')
    s=sub(s,'#include "files.inc"',files)
    from audio_build import mix
    s=mix(s,base,lab,sub)
    s=sub(s,'static int ar_hide_tick(',read('handling.inc')+'\nstatic int ar_hide_tick(')
    s=sub(s,'4096.f*pose.speed/fmaxf','4096.f*pose.speed*ar_move()/fmaxf')
    s=sub(s,'(aiming?1.f:-1.f)*at/145.f','(aiming?1.f:-1.f)*at/ar_aim_ms(aiming)')
    s=sub(s,'        if(shoot)action(fire?4:3);', '''        reload=ar_reload_input(reload,change||melee||frag||interact||(shoot&&!fire));
        int command=ar_fire_input(shoot,fire,elapsed,change||reload||melee||frag||interact||!active||!custom_started||network_match||room.active||paused||live_options);
        if(command)action(command);''')
    s=sub(s,'        subx=suby=0;fire=use=grenade=sprint=0;','        ar_reload_due=0;ar_cancel();subx=suby=0;fire=use=grenade=sprint=0;')
    s=sub(s,'        if(cur!=ar_index){','        if(cur!=ar_index){\n            ar_reload_due=0;ar_cancel();')
    s=sub(s,'{ar_index=-1;ar_timer=0;', '{ar_reload_due=0;ar_cancel();ar_index=-1;ar_timer=0;')
    core=(pc/'main.c').read_text()
    core=sub(core,'static void execute(void){',read('wind_dispatch.inc')+'\nstatic void execute(void){')
    core=sub(core,'    game_clip=lookup','    if(!ar_install_wind())return 2;\n    game_clip=lookup')
    s=sub(s,'static void ar_prune(void){',('#define AR_VERIFY_WIND\n' if lab else '')+read('wind.inc')+'\nstatic void ar_prune(void){')
    from coop_build import enable
    s=enable(s,pc,base,lab,sub)
    import internet
    s,core=internet.enable(s,core,pc,base,lab,sub)
    if lab and 'loop' in sys.argv:
        import loop
        s=loop.patch(s,pc,sub)
    (base/'engine.c').write_text(core)
    (base/'run.c').write_text(s,encoding='utf8')
    sp.run(['C:/Program Files/LLVM/bin/clang.exe','-std=c17','-fms-extensions','-D_CRT_SECURE_NO_WARNINGS','-fno-strict-aliasing','-I',base,'-I',pc,'-O2','-Wl,/subsystem:windows,/entry:mainCRTStartup','run.c','engine.c',pc/'third_party/lzma/LzmaDec.c','pvrtc.obj','night.res','audio.res','-o',exe],cwd=base,check=True)
def test(tag,n,size='800x450',start=0,fps=90):
    folder=base/'tests'/tag
    assert folder.parent==base/'tests' and tag.isalnum()
    folder.mkdir(parents=True,exist_ok=True)
    env={k:v for k,v in os.environ.items() if not k.startswith('CODZ_')}
    env.update(CODZ_TEST_CLOCK='1',CODZ_TEST_SIZE=size,CODZ_FPS=str(fps),CODZ_FOV='110',CODZ_FRAMES=str(n+222),CODZ_TRIAL='idle',AR_TEST=tag,AR_DIR=folder.as_posix(),AR_START=str(start),CODZ_CAPTURE=str(folder/'last.bmp'))
    with (folder/'test.log').open('wb') as f:
        c=sp.run([exe],cwd=folder,env=env,stdout=f,stderr=f,creationflags=sp.CREATE_NO_WINDOW,timeout=480)
    log=(folder/'test.log').read_text(errors='replace')
    print(tag,c.returncode,log[-465:])
    assert c.returncode==0 and "CUSTOM playing one-window" in log and "GL 0000" in log
if __name__=='__main__':
    if 'build' in sys.argv:make()
    if 'run' in sys.argv:
        a=sys.argv[sys.argv.index('run')+1:]
        test(a[0],int(a[1]),a[2] if len(a)>2 else '800x450',int(a[3]) if len(a)>3 else 0)
