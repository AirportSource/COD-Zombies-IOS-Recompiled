"""Verify the Windows LAN path and the package without using external services."""
import os,re,json,shutil,tempfile,subprocess as sp
from runner import base,dest,exe
from check_audio import verify_archive,docs
from check_modes import trace

def rejection():
    # Use a separate local test directory and change exactly one byte in
    # a disposable copy. The catalog must be rejected before game decoding.
    with tempfile.TemporaryDirectory(dir=base/'tests') as tmp:
        where=base/'tests'/tmp
        for f in ('session.dll','Arsenal.exe'):shutil.copyfile(dest/f,where/f)
        shutil.copytree(dest/'data',where/'data')
        with (where/'data/_main.dz').open('r+b') as f:
            x=f.read(1);f.seek(0);f.write(bytes([x[0]^1]))
        env={k:v for k,v in os.environ.items() if not k.startswith(('CODZ_','AR_'))}
        env.update(CODZ_TEST_CLOCK='1',CODZ_TEST_SIZE='640x360',CODZ_FRAMES='380',CODZ_TRIAL='idle')
        result=sp.run([where/'Arsenal.exe'],cwd=where,env=env,capture_output=True,creationflags=sp.CREATE_NO_WINDOW,timeout=45)
        assert result.returncode==21 and b'item catalog does not match' in result.stderr,result.stderr[-400:]
        print('Mismatched catalog rejected')

def room(tag,players):
    for i in range(players):
        log=trace(f'{tag}/{i}')
        assert f'ROOM live players={players} map=4' in log and 'CUSTOM playing one-window' in log
        if tag.startswith('ui'):
            assert ('UI Start Match' if not i else 'UI Ready') in log
            assert 'player=1' in log or 'pos=' in log
        txrx=[tuple(map(int,m)) for m in re.findall(r'EXCHANGE active=(\d+) tx=(\d+) rx=(\d+)',log)]
        assert len(txrx)>=4 and all(t and r for f,t,r in txrx[:4])
        assert txrx[3][1]>txrx[0][1] and txrx[3][2]>txrx[0][2]
        if tag=='ui4':
            expected=({33,58},{47,59},{15},{25})
            self_ids=set(map(int,re.findall(r'SOURCE \d+ self (\d+) 1',log)))
            peer_ids=set(map(int,re.findall(r'SOURCE \d+ peer (\d+) 1',log)))
            assert self_ids==expected[i] and peer_ids==set.union(*expected)-expected[i],(i,self_ids,peer_ids)
            assert len(re.findall('PEER 720 ',log))==3
        if tag.endswith('Exit') and i:assert 'ARSENAL host connection ended' in log
    print(tag,players,'clients passed')

def package():
    verify_archive()
    assert 'ARSENAL catalog verified' in trace('final')
    blob=exe.read_bytes()
    assert all(k not in blob for k in (b'AR_PAIR',b'UI play ready',b'AUDIO %d',b'AR_TEST',b'AR_UI'))
    assert (base/'audio.res').read_bytes()[64:] in blob
    docs()
    if not (dest/'Audio-preview.wav').exists():
        shutil.copyfile(dest.parent/'Arsenal-One-Window-7/Audio-preview.wav',dest/'Audio-preview.wav')
    print('Verified shipping client and imported audio')

if __name__=='__main__':
    rejection()
    room('ui4',4)
    room('uiExit',2)
    room('finalPair',2)
    package()
