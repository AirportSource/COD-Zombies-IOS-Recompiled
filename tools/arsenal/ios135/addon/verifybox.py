from pathlib import Path
import os,sys,shutil,subprocess as sp,hashlib
here=Path(__file__).resolve().parent
ws=here.parents[2]
pc=ws/'zedbridge/repository/src/windows'
ref=ws/'ow-coop/w2'
q=here
q.mkdir(exist_ok=True)
(q/'data').mkdir(exist_ok=True)
def build():
    for name in ['session.dll','session_config.h','night.res','pvrtc.obj']:
        shutil.copyfile(ref/name,q/name)
    assert hashlib.sha256((q/'session.dll').read_bytes()).hexdigest()=='dbf532bab82f975e04fdcf97f8cf3ebf26b375977200e67eeaa423c47708fcc5'
    for path in (ref/'data').iterdir():
        if path.suffix in ('.decoded','.dz') and not (q/'data'/path.name).exists():shutil.copyfile(path,q/'data'/path.name)
    src=(pc/'host.c').read_text(encoding='utf-8')
    code=(pc/'controls.inc').read_text(encoding='utf-8')
    anchor='    solo_request=0;solo_god=sandbox_game.god;'
    inject=r'''
    if(!preview&&solo_enabled&&!network_match){
        static int nf;nf++;
        if(nf==44){
            solo_tools(loc.player,0,1,3);
            u32 e=rd(rd(0xa1a54c)+8),inv=rd(e+0xac);
            if(!getenv("BOX"))invoke(0xfdd34,inv,0x0f7de62e,UINT32_MAX,0);
            else solo_tools(loc.player,0,1,8);
            fprintf(stderr,"TEST SOLO | grant at %i / %u\n",nf,frame);
        }
        if(getenv("LONG")?(nf>=439&&nf%20==0):(nf==1210||nf==1040||nf==60||nf==105||nf%90==0||nf==205||nf==285||nf==333||nf==420||nf==500||nf==560||nf==675||nf==735)){
            char file[80];snprintf(file,sizeof file,"frame-%03d.bmp",nf);
            capture_to(file);
            fprintf(stderr,"TEST SOLO | render %i / %u\n",nf,frame);
        }
        if(getenv("BOX")){
            button('1',nf==180||(!getenv("LONG")&&nf==1095));
            button(VK_LBUTTON,nf>=110&&nf<121);
            if(nf>=50&&nf<70)dx=nf%2?98:97;
            if(nf>=92&&nf<114)dy+=17;
            button('Z',(nf>=100&&nf<322)||(nf>=362&&nf<377));
            if(nf>=344&&nf<354)dx= 98;
            int f=nf%760;
            button('F',(f>=439&&f<484)||(nf>760&&f>=168&&f<195));
            if(nf%7000==0)solo_tools(loc.player,0,1,2);
            if(nf%60==0){
                u32 e=rd(loc.player+0x118);
                WalkPoint x=walk_point(rd(e+28));
                fprintf(stderr,"POS %d %d %d %d pts %d\n",nf,x.x,x.y,x.z,rd(rd(e+0x9c)+28));
            }
        }else{
        button(VK_RBUTTON,nf>=211&&nf<310);
        button(VK_LBUTTON,nf>=358&&nf<(getenv("AUTO")?810:383));
        button('R',!getenv("AUTO")&&nf==431);
        button(VK_LBUTTON,nf>=358&&nf<(getenv("AUTO")?810:383)||nf>=1290&&nf<1302);
        }
        if(nf==1320&&!getenv("BOX"))solo_tools(loc.player,0,1,8);
    }
'''
    assert anchor in code
    code=code.replace(anchor,anchor+'\n'+inject)
    src=src.replace('#include "controls.inc"',code)
    sfx=(pc/'sound.inc').read_text(encoding='utf8').replace('if(++plays<=8)fprintf(stderr,"Sound %u length %u rate %u\\n",a,v->count,v->rate);','++plays;fprintf(stderr,"SFX %u %u %u %u\\n",frames,a,v->count,v->rate);')
    src=src.replace('#include "sound.inc"',sfx)
    (q/'trial.c').write_text(src,encoding='utf-8')
    sp.run(['C:/Program Files/LLVM/bin/clang.exe','-std=c17','-fms-extensions','-D_CRT_SECURE_NO_WARNINGS','-fno-strict-aliasing','-I',q,'-I',pc,'-O2','-Wl,/subsystem:windows,/entry:mainCRTStartup','trial.c',pc/'main.c',pc/'third_party/lzma/LzmaDec.c','pvrtc.obj','night.res','-o','Lab.exe'],cwd=q,check=True)
if 'build' in sys.argv:build()
if 'run' in sys.argv:
    tag=sys.argv[sys.argv.index('run')+1]
    output=here/tag
    assert output.parent==here and output!=q
    output.mkdir(exist_ok=True)
    env={k:v for k,v in os.environ.items() if not k.startswith('CODZ_')}
    env.update(CODZ_TEST_CLOCK='1',CODZ_TEST_SIZE='800x450',CODZ_FPS='90',CODZ_FOV='110',CODZ_FRAMES='1470' if 'box' in tag else '1640',CODZ_TRIAL='idle',CODZ_CAPTURE=str(output/'last.bmp'))
    if 'long' in tag:env.update(LONG="1",CODZ_FRAMES="3960",CODZ_TEST_SIZE="480x270")
    if 'box' in tag:env['BOX']='1'
    if 'auto' in tag:env['AUTO']='1'
    if 'nacht' in sys.argv:env.update(CODZ_CLICKS='180,92,77/240,85,118/300,114,238')
    else:env.update(CODZ_CUSTOM_MAP='one-window')
    with (output/'test.log').open('wb') as log:
        r=sp.run([q/'Lab.exe'],cwd=q,env=env,creationflags=sp.CREATE_NO_WINDOW,stdout=log,stderr=log,timeout=220)
    for f in q.glob('frame-*.bmp'):
        assert f.resolve().parent==q
        f.replace(output/f.name)
    print("test exit",r.returncode)
    print((output/'test.log').read_text(errors="replace")[-730:])
