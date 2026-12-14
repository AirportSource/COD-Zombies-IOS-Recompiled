"""Check mixed game captures and prepare the local V7 notes and short listening reel."""
import json, csv, re, shutil, wave
import numpy as np
from runner import base,dest,data
from utils import REF,derbh,group,sha
from check_modes import trace
from sound_profiles import SFX,CUES
rate=48000
from audio_tests import JOBS
def verify_archive():
    stock=derbh.Pack(REF/'_main.dz')
    local=derbh.Pack(data/'_main.dz')
    try:
        old=group.parse(stock.read(SFX))
        new=group.parse(local.read(SFX))
        added=0
        for a,b in zip(old.types(),new.types(),strict=True):
            assert a.class_hash==b.class_hash
            added+=len(b.resources)-len(a.resources)
            for s,t in zip(a.resources,b.resources):
                assert s.in_group_hash==t.in_group_hash and s.body==t.body
        assert added==2*len(CUES)
    finally:stock.close();local.close()
    assert sha((data/'_main.dz').read_bytes())==json.loads((base/'packed.json').read_text())['archive']['sha256']
def tape(tag):
    return np.fromfile(base/'tests'/tag/'out.s16','<i2').reshape(-1,2).astype(float)
def events(tag):
    return [list(map(int,line.split()[1:])) for line in trace(tag).splitlines() if line.startswith('AUDIO ')]
def coverage():
    report=json.loads((base/'audio_report.json').read_text())
    plans=list(report['plans'].values())
    bank=(base/'audio.res').read_bytes()[64:]
    assert len(plans)==60 and len(bank)==report['bank_bytes']
    assert len([r for r in plans if r['source']=='BOZ iOS'])==3
    pcm={}
    for i,row in enumerate(plans):
        assert row['index']==i
        pcm[i]=[[tuple(map(int,m)) for m in re.findall(r'\{(\d+),(\d+)\}',group)] for group in row['clips']]
        assert len(pcm[i][0])==row['shots']
        assert all(n and (offset+n)*4<=len(bank) for k in ([0,6] if i==27 else [0,1,2,6]) for offset,n in pcm[i][k])
    correlations={}; shots=0; clips={}
    for name,*_ in JOBS:
        y=tape(name)
        assert y.size and len(y)==int(re.search(r'play requests, (\d+) samples',trace(name)).group(1))
        clips[name]=float((np.abs(y)>=32767).mean())
        assert clips[name]<.001,(name,clips[name])
        last={}
        for j,i,k,p,n,t,g,c in events(name):
            assert 0<=i<60 and k in range(1,7)
            if k==1:
                shots+=1
                if plans[i]['shots']>1 and i!=27:assert last.get(i)!=p
                last[i]=p
                offset,count=pcm[i][0][p] if p!=5 else pcm[i][3][0]
            elif k==2:
                offset,count=pcm[i][1 if p<4 else 7][p%4]
            else:
                offset,count=pcm[i][{3:6,4:2,5:4,6:5}[k]][p]
            assert n==count and g>0 and t<len(y),(name,i,k,n,count,t)
            x=np.frombuffer(bank,'<i2',count=2*n,offset=offset*4).reshape(-1,2).astype(float)
            # The live stereo bus also contains music, impacts and native
            # effects. Measure alignment with the exact selected clip.
            m=min(len(y)-t,n)
            y0=y[t:t+m];x0=x[:m]
            den=(x0*x0).sum()
            if den>0:
                gain=(y0*x0).sum()/den/(g/256)
                correlations[i,k]=max(correlations.get((i,k),0),float(gain))
    expect={(i,k) for i in range(60) for k in (1,2) if not (i==27 and k==2)}
    expect.update((i,3) for i in range(58))
    expect.update((i,k) for i in (9,15,20) for k in (5,6))
    expect.update([(22,4),(8,4)])
    missing=[(i,k,round(correlations.get((i,k),0),3)) for i,k in sorted(expect) if correlations.get((i,k),0)<=.24]
    print('Below threshold',missing,'max clipping',max(clips.values()))
    assert not missing
    for i,qty in ((9,6),(15,6),(20,8)):
        ev=events('rapidEmptyTape%d'%i)
        assert [a[2] for a in ev]==[3,1,5]+[2]*(qty-1)+[6],ev
        assert ev[3][5]-ev[2][5]>=rate//2
    for i in (24,25,54,55):
        assert any(q[1:4]==[i,1,5] for q in events('bankTape%d'%(i//6*6)))
        assert any(q[1:4]==[i,1,0] for q in events('rapidOneTape%d'%i))
    for tag in ('sndDryTape','sndDryTape8'):
        assert [r[2] for r in events(tag) if r[2]!=3]==[4,4,4]
    assert sum(r[2]==1 for r in events('sndHoldTape'))>=15
    assert any(r[2:4]==[2,0] for r in events('rapidPartTape22'))
    print(len(JOBS),'runs,',len(plans),'profiles,',shots,'shots and',len(expect),'event/profile combinations verified in PCM')

def check():
    verify_archive()
    trace('final')
    exe=(dest/'Arsenal.exe').read_bytes()
    bank=(base/'audio.res').read_bytes()[64:]
    assert bank in exe and b'AR_TEST' not in exe and b'AUDIO %d' not in exe
    coverage()

def preview():
    pieces=[]
    for tag,i,seconds in [('bankTape0',3,3.25),('bankTape30',32,3.25),('rapidEmptyTape15',15,6.8),
                          ('bankTape24',25,3.35),('modeTape33',58,4.25),('bankTape24',28,3.6)]:
        a=next(row[5] for row in events(tag) if row[1]==i and row[2]==1)-4800
        x=tape(tag)[a:a+round(48000*seconds)]
        x[:2400]*=np.linspace(0,1,2400)[:,None]
        x[-9600:]*=np.linspace(1,0,9600)[:,None]
        pieces.extend([x,np.zeros((12000,2))])
    with wave.open(str(dest/'Audio-preview.wav'),'wb') as w:
        w.setparams((2,2,48000,0,'NONE','not compressed'))
        w.writeframes(np.concatenate(pieces).astype('<i2').tobytes())
def docs():
    for name,out in [('PROCEDURE.md','Import-guide.md'),('README.txt','README.txt')]:
        shutil.copyfile(base/name,dest/out)
    rows=json.loads((base/'order.json').read_text())
    packed=json.loads((base/'packed.json').read_text())
    modes={m['parent_item']:m for m in packed['modes']}
    pool=set(packed['pool'])
    plans=json.loads((base/'audio_report.json').read_text())['plans']
    with (dest/'Inventory.csv').open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f)
        w.writerow(['Number','Display name','ID','Group','Source map','Upgrade','WaW template','In box','Secondary mode','Secondary capacity','Secondary reserve','Primary audio','Secondary audio',
                    'PC reference ID','Trigger','Target cycle ms','Magazine','Reserve','Game damage or effect','Partial reload ms','Empty reload ms','Move scale','Aim in ms','Aim out ms','Spin up ms','Per insert ms','Burst recovery extra ms'])
        for i,r in enumerate(rows):
            slug=r['slug']
            mode=modes.get(slug,{})
            a=r.get('tune',{})
            info=[a.get('pc','Mobile only'),a.get('mode','Mobile').replace('_',' '),a.get('ms',''),a.get('clip',''),a.get('reserve',''),
                  a.get('damage') or 'Local effect',a.get('reload',''),a.get('empty',''),a.get('move',''),a.get('enter',''),a.get('exit',''),a.get('spin','')]
            mix=plans[slug]['source']+(' - spin, loop and release' if slug=='minigun' else ' - fire and reload')
            alt='PC - fire and reload' if mode else ''
            w.writerow([i+1,r['name'],slug,r['kind'],r['level'],r.get('upgrade',''),r['profile'],'yes' if r['slug'] in pool else 'no',mode.get('name',''),mode.get('clip',''),mode.get('spare',''),mix,alt,*info,a.get('shell_ms',''),175 if a.get('mode')=='burst_3' else ''])
if __name__=='__main__':
    check()
    preview()
    docs()
