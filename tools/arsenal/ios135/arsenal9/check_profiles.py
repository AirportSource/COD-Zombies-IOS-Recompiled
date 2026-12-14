"""Compare local reference targets to the actions and health recorded by One Window."""
import json,re
from runner import base,dest,data
from utils import h,derbh,group,rec,uint
from check_modes import trace,snapshots
from convert import PLAYER
from check_audio import verify_archive

def attempts(tag,i):
    return [(int(z[2]),int(z[3]),int(z[4],16),int(z[5]),int(z[6]),int(z[7]),int(z[9]))
            for z in (s.split() for s in trace(tag).splitlines()) if z and z[0]=='PACE' and z[1]==str(i)]
def equipped(rows):
    return next(r for r in rows if r[0]==120)
def changes(rows):
    return [r for r in rows if 120<r[0]<243]
def interval(rows):
    return (rows[-1][1]-rows[0][1])/(len(rows)-1)

def inspect():
    verify_archive()
    order=json.loads((base/'order.json').read_text())
    assert len(order)==58
    m=derbh.Pack(data/'_main.dz')
    try:
        items=rec(group.parse(m.read(PLAYER)),'CItemGun')
    finally:m.close()
    pc=json.loads((base/'pc_profiles.json').read_text())['stats']
    assert {r['slug'] for r in order}-pc.keys()=={'lazarus','humangun'}
    assert {r['slug'] for r in order if 'tune' in r}==pc.keys()
    total=0
    report={}
    for i,item in enumerate(order):
        name=item['slug']
        body=items[h(name)].body
        rows=attempts('paceFull'+str(i-i%10),i)
        start=equipped(rows)
        change=changes(rows)
        assert start[2:5]==(h(name),uint(body,151),uint(body,155)),(name,start)
        assert change and start[3]>change[0][3],(name,change)
        if name not in pc:continue
        p=item['tune']
        assert (p['clip'],p['reserve'])==start[3:5]
        if p['damage'] is not None:assert uint(body,159)==p['damage']
        if p['mode']=='burst_3':
            assert len(change)==3 and start[3]-change[-1][3]==3,(i,change)
        elif p['mode']=='single_shot':
            assert start[3]-change[-1][3]==1,(i,change)
        else:assert len(change)>=2,(name,change)
        if p['spin']:assert 245<=change[0][1]-start[1]<310
        ms=round(interval(change),1) if len(change)>=2 else None
        if ms is not None:assert abs(ms-p['ms'])<=max(16,p['ms']*.07),(name,ms,p['ms'])
        report[name]={'target_ms':p['ms'],'observed_average_ms':ms,'spent_held':start[3]-change[-1][3]}
        total+=1
    assert total==56
    for tag,i in [('paceAdsTapM',1),('paceAdsTapG',19),('paceAdsTapE',36)]:
        r=attempts(tag,i)
        assert equipped(r)[5]==2 and len(changes(r))==3
    assert [c[3] for c in changes(attempts('paceLastTap',1))]==[1,0]
    assert len(changes(attempts('paceCancelTap',1)))==1
    for tag,i in [('paceReload22',22),('paceReload22',23),('paceReload5',5),('paceReload5',6),('paceReload8',8)]:
        rows=attempts(tag,i)
        start=next(r[1] for r in rows if r[0]==243)
        refill=next(r for r in rows if r[0]>243 and r[3]==equipped(rows)[3])
        ms=refill[1]-start
        assert abs(ms-order[i]['tune']['reload'])<175,(i,ms)
        report[order[i]['slug']]['reload_observed_ms']=ms
    for label,i in [('P',0),('L',8),('S',12)]:
        rows=attempts('paceWalk'+label,i)
        distance=equipped(rows)[6]-rows[0][6]
        if i==0:normal=distance
        ratio=distance/normal
        assert abs(order[i]['tune']['move']-ratio)<.02
        report[order[i]['slug']]['walk_ratio']=round(ratio,3)
    for tag,i,j,stock,c,res in [('modeHud',47,59,270,1,9),('modeMaster',33,58,390,6,30)]:
        a=snapshots(tag,'MODE')
        for n,k,mag,spare in [(150,i,29,stock),(210,j,c,res),(260,j,c-1,res),(720,j,c,res-1),(840,i,29,stock),(930,i,28,stock),(1010,j,c,res-1),(1200,i,28,stock),(1340,j,c,res-1)]:
            assert [int(a[n][p]) for p in (0,2,3)]==[k,mag,spare],(tag,n,a[n])
    for i in (22,52):
        w=snapshots('wave3900HPCompare'+str(i),'WAVE')
        values=[]
        previous={}
        for n,t in sorted(w.items()):
            if n<3899:continue
            now={row.split('/')[0]:int(row.split('/')[-1]) for row in t[4:]}
            values.extend(previous[k]-now[k] for k in now.keys()&previous.keys() if now[k]<previous[k])
            previous=now
        name=order[i]['slug']
        assert len(values)>=2 and set(values)=={pc[name]['damage']},(name,values)
        report[name]['observed_hp_deltas']=values
    trace('final')
    exe=(dest/'Arsenal.exe').read_bytes()
    assert b'AR_TEST' not in exe and b'PACE %d' not in exe
    (base/'performance.json').write_text(json.dumps(report,indent=2))
    print('Passed 58 selector items, 56 matched profiles, three ADS bursts, cancellation, partial burst, movement, reload, HP deltas, both secondary modes and playable binary startup.')
if __name__=='__main__':inspect()
