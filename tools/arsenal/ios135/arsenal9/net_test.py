"""Isolated test seats. Copy only test-account encrypted saves to temporary profile directories."""
from runner import dest,base
from pathlib import Path
import tempfile,shutil,subprocess as sp,os,sys,time,re
def seat(root,tag,mode,auth,frames,exe='Lab.exe',more=None):
    assert (auth in ('authQA','authB','oldQA') or (auth=='legacy' and mode=='id')) and tag.isalnum()
    source=base.parents[2]/'codzpc'/('' if auth=='legacy' else auth)/'CODZombies-PC'
    if auth=='oldQA':source=Path(os.environ['LOCALAPPDATA'])/'CODZombies-PC'
    who=root/auth
    profile=who/'COD-Zombies-Recompiled'
    profile.mkdir(parents=True,exist_ok=True)
    for p in source.glob('online*.dat'):shutil.copyfile(p,profile/p.name)
    env={k:v for k,v in os.environ.items() if not k.startswith(('CODZ_','AR_'))}
    out=base/'tests'/tag/mode
    out.mkdir(parents=True,exist_ok=True)
    env.update(CODZ_TEST_CLOCK='1',CODZ_TEST_SIZE='640x360',CODZ_TRIAL='idle',CODZ_FPS='60',
        CODZ_FRAMES=str(frames),CODZ_PACED='1',CODZ_ONLINE='1',CODZ_TEMP_PROFILE=str(who),
        CODZ_CAPTURE=str(out/'last.bmp'),AR_NET=mode,AR_DIR=str(out),AR_TEST='paceOnline')
    if more:env.update(more)
    path=out/'test.log'
    with path.open('wb') as log:
        proc=sp.Popen([dest/exe],cwd=out,env=env,stdout=log,stderr=log,creationflags=sp.CREATE_NO_WINDOW)
    return proc,path
def lines(p):return p.read_text(errors='replace')
def report(pair):
    proc,path=pair
    log=lines(path)
    print(path.parent.name,proc.poll(),'\n'.join(l for l in log.splitlines() if l.startswith(('ARSTATE','PUBLIC','ARSENAL','CUSTOM playing','ONLINE','STOP ','ARTEST','GL 0000')))[-1300:])
    return log
def stop(proc):
    if proc.poll() is None:proc.terminate();proc.wait(6)
def check(tag,auth='authB'):
    from pathlib import Path
    with tempfile.TemporaryDirectory() as d:
        pair=seat(Path(d),tag,'list',auth,1460)
        try:
            pair[0].wait(45)
            log=report(pair)
            assert 'PUBLIC direct rooms=' in log and 'error=0' in log
        finally:stop(pair[0])
if __name__=='__main__':check(*sys.argv[1:])
