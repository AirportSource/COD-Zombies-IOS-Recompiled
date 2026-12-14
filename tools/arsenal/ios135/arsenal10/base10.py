from pathlib import Path
import hashlib,shutil,sys,re,struct,json,os,subprocess as sp
x=Path(__file__).resolve().parent
v=x.parent/'arsenal9'
root=x.parents[3]
pc=root/'work/zedbridge/repository/src/windows'
src=root/'outputs/Arsenal-One-Window-9'
dest=root/'outputs/Arsenal-10'
data=dest/'data'
names=['nacht','verruckt','shinonuma','derriese','one-window']
titles=['Nacht der Untoten','Verr\\u00fcckt','Shi No Numa','Der Riese','One Window']
def sha(b):return hashlib.sha256(b).hexdigest()
def save(f,s):f.write_text(s,encoding='utf8')
def read(f):return f.read_text(encoding='utf8')
def copy():
 data.mkdir(exist_ok=True,parents=True)
 for f in [*(src/'data').glob('*'),src/'session.dll',src/'Inventory.csv']:
    d=dest/f.relative_to(src)
    if f.is_file() and not d.exists():shutil.copyfile(f,d)
def header():
 t=read(v/'challenge.h').replace(sha((src/'data/_derriese.dz').read_bytes()),sha((data/'_derriese.dz').read_bytes()))
 rows,groups=[],[]
 for i,n in enumerate(names[:4]):
    f=data/('_'+n+'.dz')
    from bozkit import derbh
    p=derbh.Pack(f)
    size=len(p.read(f'levels/{n}/environment/environment.group.bin'));p.close()
    groups.append(f'static const CustomGroup map_{i}[]={{{{{size},"environment",keep_world}}}};')
    rows.append(f'{{"{n}","{f.name}","{sha(f.read_bytes())}",L"{titles[i]}",L"Base map",L"Arsenal",L"Mule Kick",{i},map_{i},1}},')
 t=t.replace('static const CustomMap custom_catalog[]={','static void keep_world(MapChunk c){(void)c;}\n'+'\n'.join(groups)+'\nstatic const CustomMap custom_catalog[]={\n'+'\n'.join(rows))
 return t
def compile_pc(lab=True):
 exe=dest/('Lab.exe' if lab else 'Arsenal.exe')
 sp.run(['C:/Program Files/LLVM/bin/clang.exe','-std=c17','-fms-extensions','-D_CRT_SECURE_NO_WARNINGS','-fno-strict-aliasing','-I',x,'-I',v,'-I',pc,'-O2','-Wl,/subsystem:windows,/entry:mainCRTStartup','run.c','engine.c',pc/'third_party/lzma/LzmaDec.c',v/'pvrtc.obj',v/'night.res',v/'audio.res','-o',exe],cwd=x,check=True)
def qa(t):
 return t.replace('    int ar_allowed=active',read(v/'coop_qa.inc').replace('tick++;ar_frame=tick;','tick++;')+'\n    int ar_allowed=active').replace('    WalkPoint p=walk_point(root);\n    if(rd(root)==0x2a2954&&p.x',r'''    WalkPoint p=walk_point(root);
    if(!preview&&f%50==0)fprintf(stderr,"SPAWN %d %d %d %d %d %d\n",f,p.x,p.y,p.z,(int)rd(root+28),(int)rd(root+52));
    if(rd(root)==0x2a2954&&p.x''')
def probe(n,frames=440):
 log=x/'tests'/n;log.mkdir(exist_ok=True,parents=True)
 env={k:v for k,v in os.environ.items() if not k.startswith(('CODZ_','AR_'))}
 if os.getenv('PANEL'):
    env['AR_PANEL']='1';env.pop('CODZ_CUSTOM_MAP',None)
 if os.getenv('PATHQA'):env['AR_WALK']=log.as_posix()
 if os.getenv('VANTAGE'):env['AR_VANTAGE']=log.as_posix()
 if os.getenv('SWEEP'):env['AR_SWEEP']=log.as_posix()
 if os.getenv('BUY'):env['AR_BUY']='1'
 if os.getenv('TURN'):env['AR_TURN']=os.getenv('TURN')
 env.update(CODZ_TEST_CLOCK='1',CODZ_TEST_SIZE='800x450',CODZ_FPS='90',CODZ_FOV='110',CODZ_FRAMES=str(frames),CODZ_CUSTOM_MAP=n,CODZ_TRIAL='idle',CODZ_CAPTURE=str(log/'last.bmp'))
 with (log/'test.log').open('wb') as f: r=sp.run([dest/'Lab.exe'],cwd=log,env=env,stdout=f,stderr=f,creationflags=sp.CREATE_NO_WINDOW,timeout=90)
 s=(log/'test.log').read_text(errors='replace'); print(n,r.returncode,' '.join(a for a in s.splitlines() if a.startswith(('SPAWN','CUSTOM','GL 0')))[:360],s[-160:],flush=True)
if __name__=='__main__':
 copy()
 if 'first' in sys.argv:
    save(x/'challenge.h',header())
    save(x/'run.c',qa(read(v/'run.c')).replace('custom_map==custom_catalog&&','custom_map&&'))
    save(x/'engine.c',read(v/'engine.c'))
    compile_pc()
 if 'test' in sys.argv:
    for n in names:probe(n)
