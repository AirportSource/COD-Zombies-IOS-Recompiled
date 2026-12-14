"""Regression gates on captured guest and renderer observations. Run after the lab batches."""
import re
def inspect_motion(read,rows):
    motions={}
    fx=set()
    for first in range(0,len(rows),10):
        stride=read('stride'+str(first))
        points={}
        for n,v in re.findall(r'VERT (\d+) \d+ ([^\n]+)',stride):
            points.setdefault(int(n),v)
        samples={}
        for groups in re.findall(r'STRIDE (\d+) (\d+) (-?\d+) (\d+) (\d+)',stride):
            i,j,item,status,n=map(int,groups)
            assert i==item,(i,item)
            samples[i,j]=(status,n)
        for i in range(first,min(len(rows),first+10)):
            assert [samples[i,j][0] for j in (173,227,370)]==[1,1,0],i
            n=samples[i,173][1]
            samples3d={points[t] for t in range(n+4,n+50) if t in points}
            assert len(samples3d)>=20,(i,len(samples3d))
            motions[i]=len(samples3d)
        log=read('reload'+str(first))
        for groups in re.findall(r'FX (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)',log):
            frame,i,clip,time,plan,live=map(int,groups)
            assert plan==live==rows[i]['aperture'] and time==(480 if rows[i]['behaviour']==15 else 192)
            assert 207 <= (frame-50)%940 < 250
            fx.add(i)
    assert fx=={i for i,r in enumerate(rows) if r['behaviour'] in (4,5,15)}
    epc=read('probeEPC')
    assert 'VIEW 400 2 30 0 36' in epc and 'VIEW 480 2 27 0 36' in epc
    x={int(n):float(x) for n,c,x in re.findall(r'VERT (\d+) (\d+) ([^ ]+) ',epc) if 390<=int(n)<500 and int(c)>1000}
    assert len(x)==110 and max(x.values())-min(x.values())<2
    print('Run loops verified',len(motions),'minimum distinct vertex samples',min(motions.values()))
    print('Aperture checks',len(fx),'EPC ADS frames',len(x))
    return motions
def inspect_wave(read,t,i):
    lines={int(s[1]):s for s in (line.split() for line in read('wave%de%d'%(t,i)).splitlines() if line.startswith('WAVE '))}
    def actors(n):
        line=lines[n]
        return int(line[2]),int(line[3]),{z.split('/')[0]:int(z.split('/')[-1]) for z in line[6:]}
    clip,score,a=actors(t-1)
    after,total,b=actors(t+11)
    changed=[actor for actor in a if actor in b and a[actor]>b[actor]]
    assert clip-after==1 and total>score and len(changed)>=2,(i,a,b)
    print('Wave',i,'targets affected',len(changed),'score delta',total-score)
