import os,subprocess as sp,sys
from pathlib import Path
w=Path(sys.argv[1]).resolve(strict=True)
for i,name in enumerate(('nacht','verruckt','shinonuma','derriese','one-window')):
    f=w.parent/('smoke-'+name)
    f.mkdir(exist_ok=True)
    env={k:v for k,v in os.environ.items() if not k.startswith(('CODZ_','AR_','ARSENAL_'))}
    env.update(CODZ_TEST_CLOCK='1',CODZ_TEST_SIZE='800x450',CODZ_FPS='90',CODZ_FOV='110',CODZ_FRAMES='390',CODZ_CUSTOM_MAP=name,CODZ_TRIAL='idle',CODZ_CAPTURE=str(f/'last.bmp'),ARSENAL_SCENE=str(i))
    with (f/'run.log').open('wb') as l:
        proc=sp.run([w/'Arsenal.exe'],cwd=f,env=env,stdout=l,stderr=l,creationflags=sp.CREATE_NO_WINDOW,timeout=110)
    t=(f/'run.log').read_text(errors='replace')
    print(name,proc.returncode,(f/'last.bmp').is_file(),[x[:85] for x in t.splitlines() if x.startswith(('GL 0','CUSTOM playing','CUSTOM ERROR','ARSENAL catalog'))][-4:],flush=True)
    if (proc.returncode or not (f/'last.bmp').is_file() or
            'ARSENAL catalog verified' not in t or 'CUSTOM playing '+name+' frame=' not in t or
            'CUSTOM ERROR' in t):
        sys.exit('Failed startup check for '+name)
