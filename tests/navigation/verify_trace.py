# Replay a compact selection of numeric records only. No live game required.
from pathlib import Path
w=Path(__file__).resolve().parent
src=w.parents[1]/'src'
p=src/'windows'
a=src/'android/arm64'
b=src/'android/arm32/native'
def get(f):return f.read_text(encoding='utf-8')
from collections import defaultdict, Counter
import math
def rows(tag):
 res=defaultdict(list)
 with (w/(tag+'.txt')).open(errors='replace') as f:
  for line in f:
   if not line.startswith('Z '):continue
   try:q=list(map(int,line.split()[1:]))
   except:continue
   if len(q)==25:res[q[1]].append(q)
 return res
import hashlib
source=get(p/'gameplay.h')
recovery=source[source.index('/* iOS 1.5.0. At small'):source.index('/* Only the solo game thread')]
assert hashlib.sha256(recovery.encode()).hexdigest()=='de102d60255a2e88cc1019c7339b26672b6d574045fa7a8cefa1e0df0a136797'
for folder in [p,b,a]:
 assert recovery in get(folder/'gameplay.h')
 assert hashlib.sha256(get(folder/'round_recovery.h').encode()).hexdigest()=='649d61896b135ac0aa258553a68d17309f46bb908308f5b294ad343cc39c0606'
assert all('walker_recovery(' in get(path) for path in [p/'controls.inc',b/'coop.c',a/'coop64.c'])
assert all(x not in recovery for x in ['word(root+', 'word(col+', 'word(hp+', 'word(wave+'])
assert recovery.count('word(ai+64)=')==1 and 'word(ai+64)=1;' in recovery
assert 'isolated=total==1' in recovery and 'if(!owner)return;' in recovery
assert 'eligible=isolated&&' in recovery and 'round_recovery_update(&s->recovery' in recovery
print("Navigation source SHA-256",hashlib.sha256(recovery.encode()).hexdigest())
print("Archived pre-fix runs (for historical comparison only)")
for level,name,total in [(0,'Nacht der Untoten',2),(1,'Verruckt',2),(2,'Shi No Numa',0),(3,'Der Riese',1)]:
 tag='v'+str(level)
 lines=get(w/(tag+'.txt')).splitlines();data=rows(tag)
 assert 'stopped at 463cc' in lines[-1]
 events=[l.split() for l in lines if l.startswith('NAV ')]
 assert len(events)==total
 print(name,len(data),'controllers,',len(events),'detours')
 for _,ai,eid,x,zz,wx,wz,_,coop,_,timer in events:
  q=data[int(ai,16)];x=int(x);zz=int(zz)
  t=min((i for i in q if abs(i[2]-x)<50 and abs(i[4]-zz)<50),key=lambda i:abs(i[11]-int(timer)))
  moved=next(i for i in q if i[0]>t[0] and max(abs(i[2]-x),abs(i[4]-zz))>=250)
  assert max(abs(x-t[6]),abs(zz-t[8]))>900
  assert moved[0]-t[0]<=4000 and q[-1][5]!=t[5] and q[-1][15]==t[15] and q[-1][11]>0
  print('  Actor',ai,'native timer elapsed (ms)',30000-int(timer),'time to move 250 units after request (ms)',moved[0]-t[0])
 for key,q in data.items():
  if q[-1][11]==0:
   assert max(abs(q[-1][2]-q[-1][6]),abs(q[-1][4]-q[-1][8]))<450
   print('  Archived pre-fix timeout at barrier',hex(key))
for tag in ['force0','force1']:
 line=next(l for l in get(w/(tag+'.txt')).splitlines() if l.startswith('WP '))
 assert line.split()[3:6]==['1273949b','-3755','6499']
print('Matching actor ID and waypoint in two clients in the forced co-op transport test')
