from utils import *
dest=W.parent/'outputs/Galil-One-Window'
report=json.loads((A/'conversion.json').read_text())
assert sha((dest/'data/_main.dz').read_bytes())==report['replacement_archive']['sha256']
d=waw()
p=derbh.Pack(dest/'data/_main.dz')
assert set(p.names())==set(d)
for k,v in d.items():
    out=p.read(k)
    if k=='console.bin':
        for name,pool in report['pools'].items():
            prefix=('MysteryWeapons'+name).encode()+b'\0'
            old=v.split(prefix)[1].split(b'\0')[0]
            assert old.split(b',').count(b'thompson')==1
            assert out.split(prefix)[1].split(b'\0')[0]==old.replace(b',fg42',b',galil,fg42')
            assert pool.count('galil')==1 and [s for s in pool if s!='galil']==old.decode().split(',')
        continue
    if v==out:continue
    old=group.parse(v);new=group.parse(out)
    for c in old.types():
        after={r.in_group_hash:r for r in next(o for o in new.types() if o.class_hash==c.class_hash).resources}
        for obj in c.resources:
            if c.class_hash==h('CIwGuiResource') and obj.in_group_hash==h('hud_guns'):continue
            assert obj.body==after[obj.in_group_hash].body
g=group.parse(p.read('ingame/player/player.group.bin'))
s=group.parse(p.read('ingame/sound/sfx.group.bin'))
a=rec(g,'CItemGun')[gal].body;b=rec(g,'CItemGun')[t].body
assert len(rec(g,'CItemGun'))==49 and a[283:]==b'galil\0' and b[283:]==b'thompson\0'
assert (uint(a,151),uint(a,155))==(35,315) and (uint(b,151),uint(b,155))==(20,200)
for i in [0,12,16,20,24,28,32,36,40]:
    assert uint(a,i)!=uint(b,i)
for k,stats in report['sounds'].items():
    spec=rec(s,'CIwSoundSpec')[int(k,16)].body
    assert sha(rec(s,'CIwSoundData')[uint(spec,39)].body)==stats['sha256']
for k,typ,n,count,duration in report['clips']:
    body=rec(g,'CIwAnim')[int(k,16)].body
    assert uint(body)==(gal if typ=='item' else 0xf2700b67)
    assert uint(body,12)==count and uint(body,-12)==duration
asm=rec(g,'CIsAnimStateMachine')[uint(a)].body
for idx,frames,samples in [(21,35,3),(24,49,4),(27,35,3),(30,49,4)]:
    o=find(asm,h('CIsAnimState'))[idx]
    assert all(uint(rec(g,'CIwAnim')[uint(asm,o+j)].body,12)==frames for j in (8,34))
    assert uint(rec(s,'CSoundSequence')[uint(asm,o+42)].body,1)==samples*2
for scenario,expected in [('partial3',[28549,24157,4392]),('auto3',[28549,24157,4392,17569])]:
    log=(A/scenario/'test.log').read_text(errors='replace')
    sounds=[int(l.split()[3]) for l in log.splitlines() if l.startswith('SFX ') and l.endswith(' 11025') and l.split()[3]!='13176']
    assert sounds==expected
    assert 'Engine error' not in log and 'STOP 463cc' in log
print('Verified all stock resources, independent ASM, models, sound and item IDs, full pools, reload cases, 7 audio resources and 20 clips.')
