"""Evaluate real game traces and publish a local, reproducible test inventory."""
from runner import base, dest, data
from utils import *
import csv
from convert import PLAYER
from box_rules import eligible
from check_box import verify_box
verify_box()
rows=json.loads((base/'order.json').read_text())
manifest=json.loads((base/'cache/manifest.json').read_text())
report=json.loads((base/'packed.json').read_text())
def read(tag):
    p=base/'tests'/tag/'test.log'
    text=p.read_text(errors='replace')
    assert 'CUSTOM playing one-window' in text and 'STOP 463cc' in text and 'GL 0000' in text and 'Engine error' not in text,p
    return text
def obs(tag):
    log=read(tag)
    out={}
    for m in re.finditer(r'OBS (\d+) (\d+) expect=([a-f0-9]+) got=([a-f0-9]+) state=(\d+) clip=(\d+) spare=(\d+) idx=(-?\d+)',log):
        i,n,ref,got,state,c,s,idx=m.groups()
        i,n=int(i),int(n)
        if n not in (91,164,320,915,1010):continue
        assert h(rows[i]['slug'])==int(got,16)==int(ref,16) and i==int(idx),(tag,m.group())
        assert (base/'tests'/tag/('%02d-%03d.bmp'%(i,n))).stat().st_size>10000
        out[i,n]=int(state),int(c),int(s)
    return out
assert sha((data/'_main.dz').read_bytes())==report['archive']['sha256']
assert len(rows)==58 and len(set(report['pool']))==50
archive=derbh.Pack(data/'_main.dz')
player=group.parse(archive.read(PLAYER));items=rec(player,'CItemGun')
ui=group.parse(archive.read('ingame/ui/ui.group.bin'))
from check_audio import verify_archive
verify_archive()
live=archive.read('console.bin').split(b'MysteryWeaponsDerriese\x00')[1].split(b'\0')[0].decode('ascii').split(',')
assert live==report['pool']
archive.close()
from check_motion import inspect_motion,inspect_wave
motion=inspect_motion(read,rows)
inspect_wave(read,3500,55)
inspect_wave(read,3850,20)
info=[]
for j in range(0,len(rows),10):
    keys=obs('keysB'+str(j));game=obs('reload'+str(j))
    for i,r in enumerate(rows[j:j+10],j):
        slug=r['slug'];result=manifest[slug]
        assert (slug in live)==eligible(r)
        body=items[h(slug)].body
        assert uint(body,60)==(h(r['upgrade']) if r.get('upgrade') else 0)
        assert uint(body,0) in rec(player,'CIsAnimStateMachine')
        for k in [12,20,28,36]:assert uint(body,k) in rec(player,'CIwModel')
        assert h(slug+'_hud') in rec(ui,'CIwMaterial')
        assert keys[i,164][0]==2 and game[i,164][0]==2
        original=game[i,91]
        assert (uint(body,151),uint(body,155))==original[1:],(i,original)
        assert game[i,320][1]<original[1],(i,game[i,320])
        after=obs('extended')[29,1010] if i==29 else game[i,915]
        assert after[1]==original[1] and after[2]<original[2],(i,after)
        flags=' | '.join(dict.fromkeys(result.get('animation_adaptations',[])+result.get('model_notes',[])))
        info.append([i+1,r['name'],slug,r['kind'],r['level'],r.get('upgrade',''),r['profile'],'yes' if slug in live else 'no','pass','pass','pass','pass','pass',motion[i],flags])
box=read('box1')
assert box.count('MK purchase')==1 and 'MK third' in box and box.count('MK cycle')>=3 and 'pts=5550' in box
assert all(obs(tag)[22,164][0]==2 for tag in ('checkWide','checkHD'))
pap=read('pap2')
assert '10500 0f7de62e' in pap and '5500 aeb58d21' in pap
with (dest/'Inventory.csv').open('w',encoding='utf-8-sig',newline='') as f:
    w=csv.writer(f)
    w.writerow(['Number','Display name','ID','Group','Source map','Upgrade ID','WaW gameplay profile','Box pool','Equip','ADS state','Fire','Reload','Sprint','Run samples (distinct of 46)','Conversion notes'])
    w.writerows(info)
print(len(info),'verified in game |',(len(live)),'pool entries | archive',report['archive']['sha256'])
if 'final' in sys.argv:
    read('final')
    image=(dest/'Arsenal.exe').read_bytes()
    assert b'AR_TEST' not in image and b'MULE_TEST' not in image
    print('Clean build startup OK')
