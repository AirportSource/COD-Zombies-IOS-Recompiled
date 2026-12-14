"""Exercise local LAN discovery, native game transport and both local inventories."""
import os,sys,time,re,subprocess as sp,socket
from runner import dest,base

def run(tag,selections,frames=1800,release=False):
    assert 2<=len(selections)<=4 and tag.isalnum()
    exe=dest/('Arsenal.exe' if release else 'Lab.exe')
    folder=base/'tests'/tag
    folder.mkdir(exist_ok=True,parents=True)
    invite=folder/'invite'
    if invite.exists():invite.unlink()
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
        sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    procs=[]
    try:
        for i,item in enumerate(selections):
            env={k:v for k,v in os.environ.items() if not k.startswith(('CODZ_','AR_'))}
            out=folder/str(i);out.mkdir(exist_ok=True)
            env.update(CODZ_TEST_CLOCK='1',CODZ_TEST_SIZE='640x360',CODZ_TRIAL='idle',CODZ_FPS='60',
                CODZ_FRAMES=str(frames+(550 if i and tag.endswith("Exit") else 0)),CODZ_PACED='1',CODZ_TEST_ROOM=str(1 if i else len(selections)),
                CODZ_PORT=str(port),CODZ_INVITE=str(invite),CODZ_LOOP='1',CODZ_CUSTOM_MAP='one-window',
                CODZ_CAPTURE=str(out/'final.bmp'),CODZ_SAMPLE=str(out/'live.bmp'))
            if tag.startswith('ui') and not release:env.update(AR_UI='1')
            if not release:env.update(AR_PAIR=str(item),AR_DIR=str(out))
            with (out/'test.log').open('wb') as log:
                procs.append(sp.Popen([exe],cwd=out,env=env,stdout=log,stderr=log,creationflags=sp.CREATE_NO_WINDOW))
            if not i:
                for _ in range(120):
                    if (invite.exists() and invite.stat().st_size) or procs[0].poll()!=None:break
                    time.sleep(.05)
            time.sleep(.15)
        ok=True
        for i,p in enumerate(procs):
            rc=p.wait(220)
            s=(folder/str(i)/'test.log').read_text(errors='replace')
            print(tag,i,rc,'\n'.join(l for l in s.splitlines() if l.startswith(('ROOM','EXCHANGE','PAIR','CUSTOM playing','STOP','Engine error','AUDIO')))[-650:])
            ok&=rc==0 and f'ROOM live players={len(procs)} map=4' in s and 'CUSTOM playing one-window' in s and 'GL 0000' in s
            if tag.endswith('Exit') and i:ok&='ARSENAL host connection ended' in s
            ok&='ARSENAL catalog verified' in s
            ok&='Engine error' not in s and 'ROOM stopped' not in s
            ok&=len(re.findall('EXCHANGE active=[0-9]+ tx=[1-9][0-9]* rx=[1-9]',s))>=2
        assert ok,tag
    finally:
        for p in procs:
            if p.poll() is None:p.kill();p.wait()
        if invite.exists():invite.unlink()

if __name__=='__main__':
    run(sys.argv[1],list(map(int,sys.argv[3:])),int(sys.argv[2]),sys.argv[1].startswith('final'))
