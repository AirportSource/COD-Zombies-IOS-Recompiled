"""Verify the private test build, including the effects instantiated by the game."""
import json,re,struct
from runner import base, data, dest
from utils import derbh,group,rec,uint,h,sha
from convert import PLAYER
def trace(name):
    text=(base/'tests'/name/'test.log').read_text(errors='replace')
    assert all(s in text for s in ('CUSTOM playing one-window','STOP 463cc','GL 0000','CODZ Win64')),name
    assert all(s not in text for s in ('Engine error','Uncompiled target')),name
    return text
def snapshots(tag,kind):
    return {int(z[1]):z[2:] for z in (line.split() for line in trace(tag).splitlines()) if z and z[0]==kind}
def verify():
    pack=json.loads((base/'packed.json').read_text())
    assert sha((data/'_main.dz').read_bytes())==pack['archive']['sha256']
    assert len(pack['items'])==58 and len(pack['modes'])==2
    a=derbh.Pack(data/'_main.dz')
    try:
        g=group.parse(a.read(PLAYER))
        ui=group.parse(a.read('ingame/ui/ui.group.bin'))
    finally:a.close()
    items=rec(g,'CItemGun')
    ents=rec(g,'CIwEntSpec')
    for name,dmg in [('colt45_upgrade',1000),('mustang',1000),('chinalake',600),('chinabeach',800),('bo_altgl',450)]:
        item=items[h(name)].body
        flight=ents[uint(item,88)].body
        effect=ents[uint(flight,62)].body
        assert uint(flight,9)==h('CProjectileSpec') and uint(flight,50)==h('CDeathActionSpawnSpec')
        assert uint(effect,9)==h('CSplashEffectSpec') and uint(effect,13)==dmg
    for label,parent,mode,i,j,c,res,stock in [('M16','skullcrusher','bo_altgl',47,59,1,9,270),('AUG','aug50m3','bo_master',33,58,6,30,390)]:
        assert mode not in pack['pool'] and h(mode+'_hud') in rec(ui,'CIwMaterial')
        assert uint(items[h(parent)].body,0)==uint(items[h(mode)].body,0)
        a=snapshots('modeHud' if i==47 else 'modeMaster','MODE')
        for n,k,gone,ammo in [(150,i,29,stock),(210,j,c,res),(260,j,c-1,res),(720,j,c,res-1),(840,i,29,stock),(930,i,28,stock),(1010,j,c,res-1),(1200,i,28,stock),(1340,j,c,res-1)]:
            assert a[n][:4]==[str(k),'%08x'%h(parent if k==i else mode),str(gone),str(ammo)],(label,n,a[n])
        b=snapshots('swap'+label,'SWAP')
        assert int(b[240][0])==j and int(b[240][-1])==2
        assert b[820][1]=='f6e38840' and b[820][4]=='%08x'%h(mode)
        assert b[1050][:4]==b[1390][:4] and int(b[1050][0])==j
        assert b[1200][:4]==[str(i),'%08x'%h(parent),'29',str(stock)]
        u=snapshots('pap'+label,'PAP')
        assert u[900][3:5]==['5500','%08x'%h(parent)] and u[1000][4]=='%08x'%h(mode)
        print(label,'primary, alternate, reload, ADS, controller input, holster and Pack-a-Punch passed')
    u=snapshots('papChina','PAP')
    assert u[900][3:5]==['5500','%08x'%h('chinabeach')]
    for i in [18,30,46]:
        records={int(j):(int(c),int(s)) for j,c,s in re.findall(r'OBS '+str(i)+r' (\d+) .*clip=(\d+) spare=(\d+)',trace('reloadV3'+str(i)))}
        assert records[91][0]>records[320][0] and records[91][0]==records[915][0] and records[91][1]>records[915][1],(i,records)
    for i in [30,18,46,47]:
        w=snapshots('wave3900e'+str(i),'WAVE')
        assert int(w[3899][0])-int(w[4000][0])==1 and int(w[4000][1])>int(w[3899][1])
        print('Live impact',i,'score',w[3899][1],w[4000][1])
    remaining={}
    for i in (30,46,18,47):
        w=snapshots('wave3900HPmatch'+str(i),'WAVE')
        def hp(n):
            return {row.split('/')[0]:int(row.split('/')[-1]) for row in w[n][4:]}
        before,after=hp(3899),hp(4000)
        changed=[k for k in before if k in after and before[k]>after[k]]
        assert len(changed)==1 and before[changed[0]]==950,(i,before,after)
        remaining[i]=after[changed[0]]
    assert 0==remaining[30]<remaining[46]<remaining[18]<remaining[47]<950,remaining
    print('Matched test, starting HP 950, final HP by item',remaining)
    trace('final')
    exe=(dest/'Arsenal.exe').read_bytes()
    assert b'AR_TEST' not in exe and b'SWAP %d' not in exe
    print('Clean binary and startup passed',sha(exe))
if __name__=='__main__': verify()
