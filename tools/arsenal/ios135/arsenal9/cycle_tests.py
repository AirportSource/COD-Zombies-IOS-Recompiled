"""Verify V6 using the private One Window test client and its inventory trace."""
import json, sys
from concurrent.futures import ThreadPoolExecutor
import runner
from check_modes import trace, snapshots
from check_audio import verify_archive

JOBS=[["paceLastTap",390,"640x360",1],["paceLastTapG",390,"640x360",19],["paceLastTapE",390,"640x360",36],
      ["rapid9",710,"640x360",9],
      ["reloadV318",1000,"640x360",18],
      ["reloadV315",1000,"640x360",15],
      ["reloadV346",1000,"640x360",46],
      ["reloadV320",1000,"640x360",20],
      ["reloadV39",1000,"640x360",9],
      ["reloadV330",1000,"640x360",30],
      ["rapid1",710,"640x360",1],
      ["rapid18",710,"640x360",18],
      ["rapid15",710,"640x360",15],
      ["rapid20",710,"640x360",20],
      ["rapid10",710,"640x360",10],
      ["rapid7",710,"640x360",7],
      ["rapid19",710,"640x360",19],
      ["rapid36",710,"640x360",36],
      ["rapid28",710,"640x360",28],
      ["rapid57",710,"640x360",57],
      ["rapidPart9",905,"640x360",9],
      ["rapidEmpty9",905,"640x360",9],
      ["rapidOne9",905,"640x360",9],
      ["rapidPart15",905,"640x360",15],
      ["rapidEmpty15",905,"640x360",15],
      ["rapidOne15",905,"640x360",15],
      ["rapidPart20",905,"640x360",20],
      ["rapidEmpty20",905,"640x360",20],
      ["rapidOne20",905,"640x360",20],
      ["rapidEmptyShort20",780,"640x360",20],
      ["rapidAdsView15",700,"640x360",15],
      ["rapidAdsView18",700,"640x360",18],
      ["rapidEmpty2",920,"640x360",2],
      ["rapidEmpty38",920,"640x360",38],
      ["rapidEmpty44",920,"640x360",44],
      ["rapidEmpty50",920,"640x360",50],
      ["wave2350HPBands",2420,"640x360",25],
      ["wave2500HPRange",2560,"640x360",55],
      ["probeHD26",350,"640x360",26],
      ["probeHD56",350,"640x360",56],
      ["wave3500HPTest",3575,"640x360",25],
      ["wave3000HPFar",3070,"640x360",55]]
JOBS.extend(['rapidRate%dItem%d'%(fps,i),690,'640x360',i,fps] for fps in (60,144) for i in (1,20,15,18))
def ammo(tag):
    rows=[(int(n),int(ms),int(clip),int(spare)) for n,ms,clip,spare,state in
          (line.split()[2:] for line in trace(tag).splitlines() if line.startswith('CLICK ')) if int(n)>=136]
    assert len(rows)>=3,tag
    return [(b[1],b[2],b[3],b[2]-a[2],a[3]-b[3]) for a,b in zip(rows,rows[1:]) if a[2:4]!=b[2:4]]
def shots(tag):
    spent=[t for t,clip,res,diff,cost in ammo(tag) if diff<0]
    assert len(spent)>=2 and all(diff==-1 and cost==0 for t,c,r,diff,cost in ammo(tag) if diff<0),tag
    return spent
def verify():
    verify_archive()
    order=json.loads((runner.base/'order.json').read_text())
    results={}
    for i in (7,9,10,15,18,20,28,57):
        cycle=order[i].get('tune',{}).get('ms',733)
        for tag in (['rapid','rapidAdsView'] if i in (15,18) else ['rapid']):
            t=shots(tag+str(i))
            gaps=[b-a for a,b in zip(t,t[1:])]
            assert min(gaps)>=cycle,(tag,i,gaps)
            assert min(gaps)<cycle+175,(tag,i,gaps)
            results[tag+str(i)]={'min_interval_ms':min(gaps),'shots':len(t)}
    for fps in (60,144):
        for i in (1,20,15,18):
            tag='rapidRate%dItem%d'%(fps,i)
            t=shots(tag)
            gap=order[i]['tune']['ms']
            if i==1:
                t=t[::3]
                gap=gap*3+175
            shortest=min(b-a for a,b in zip(t,t[1:]))
            assert gap<=shortest<gap+200,(tag,shortest,gap)
            results[tag]=shortest
    for i in (1,19,36):
        t=shots('rapid'+str(i))
        cycle=order[i]['tune']['ms']
        starts=[t[j]-t[j-3] for j in range(3,len(t),3)]
        assert len(starts)>=3 and min(starts)>=3*cycle+175,(i,t)
        for j in range(0,len(t)-2,3):
            assert abs(t[j+2]-t[j]-2*cycle)<30,(i,t)
        tag={1:'paceLastTap',19:'paceLastTapG',36:'paceLastTapE'}[i]
        last=[l.split() for l in trace(tag).splitlines() if l.startswith('PACE '+str(i)+' ') and 120<int(l.split()[2])<243]
        assert [int(l[5]) for l in last]==[1,0] and abs(int(last[1][3])-int(last[0][3])-cycle)<18,(i,last)
        results['burst'+str(i)]={'min_start_ms':min(starts),'shots':len(t)}
    for i in (9,15,20):
        cap=order[i]['tune']['clip']
        for tag,missing in [('Empty',cap),('Part',3),('One',1)]:
            events=ammo('rapid'+tag+str(i))
            assert len(events)==missing+1 and events[0][3:]==(-1,0),(i,tag,events)
            assert all(e[3:]==(1,1) for e in events[1:]),(i,events)
            assert events[-1][1]==cap
            results[tag+str(i)]=[e[1] for e in events]
    events=ammo('rapidEmptyShort20')
    assert [r[1:3] for r in events]==[(0,2),(1,1),(2,0)],events
    for i in (2,38,44,50):
        events=ammo('rapidEmpty'+str(i))
        cap=order[i]['tune']['clip']
        assert len(events)==2 and events[-1][3:]==(cap,cap),(i,events)
    for i in (9,15,18,20,30,46):
        # Same view exit, shot and reload keys, including reload during a pump.
        before,after,done=[next(l.split() for l in trace('reloadV3'+str(i)).splitlines()
                              if l.startswith('OBS %d %d '%(i,n))) for n in (91,320,915)]
        assert before[6]!=after[6] and before[6]==done[6] and before[7]!=done[7],(i,before,after,done)
    for i in (26,56):
        assert snapshots('probeHD'+str(i),'VIEW')[320][-1]==str(i)
        assert (runner.base/'tests'/('probeHD'+str(i))/'320.bmp').exists()
    def targets(tag,t):
        w=snapshots(tag,'WAVE')
        def hp(n):
            return {a.split('/')[0]:int(a.split('/')[-1]) for a in w[n][4:]}
        a,b=hp(t-1),hp(t+3)
        assert int(w[t-1][0])-int(w[t+3][0])==1
        return [a[k]-b[k] for k in a if k in b]
    controlled=targets('wave2350HPBands',2350)
    assert controlled==[1800,75,15,0,0],controlled
    results['wind_test_hp_lost']=controlled
    for tag,t in [('wave3500HPTest',3500),('wave3000HPFar',3000)]:
        hits=targets(tag,t)
        assert hits.count(1800)>=2,hits
        results[tag]=hits
    trace('final')
    exe=(runner.dest/'Arsenal.exe').read_bytes()
    assert not any(k in exe for k in (b'AR_TEST',b'CLICK %d',b'WIND %d',b'PACE %d'))
    (runner.base/'cycle-results.json').write_text(json.dumps(results,indent=2))
    print('PASS - rapid clicks, burst recovery, reload counts, upgrades, view exit, wind bands and clean solo client')
if __name__=='__main__':
    if 'run' in sys.argv:
        runner.exe=runner.dest/'Lab.exe'
        with ThreadPoolExecutor(max_workers=3) as workers:
            list(workers.map(lambda args:runner.test(*args),JOBS))
    verify()
