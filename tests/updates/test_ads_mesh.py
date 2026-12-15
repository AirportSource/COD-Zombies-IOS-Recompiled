"""Compare the release catalogue with the previous converted archive."""
from pathlib import Path
import sys, hashlib, os, json
import zipfile
from utils import anim, native, derbh, group, rec, h
from convert import PLAYER

def verify(original, updated, release):
    a,b=derbh.Pack(original),derbh.Pack(updated)
    try:
        assert set(a.names())==set(b.names())
        for entry in a.names():
            if entry!=PLAYER:
                assert a.read(entry)==b.read(entry),entry
        old,new=[group.parse(p.read(PLAYER)) for p in (a,b)]
    finally:
        a.close()
        b.close()
    irons=('m16','commando','famas')
    optics=('ak74u2','mpllf')
    def fields(g):
        return {(t.class_hash,r.in_group_hash):r.body for t in g.types() for r in t.resources}
    before,after=fields(old),fields(new)
    order=Path(os.environ['ARSENAL_WORK']).parent/'arsenal9/order.json'
    names=[r['slug'] for r in json.loads(order.read_text())]
    assert len(set(names))==58 and 'skullcrusher' in names
    # Golden skin and mesh digest from the approved 0.3.21 catalogue.
    preserved=b''.join(rec(new,t)[h(n+'_ads')].body for n in irons+optics
                       for t in ('CIwModel','CIwAnimSkin'))
    assert hashlib.sha256(preserved).hexdigest()=='0a2cb9aa0bc54eadab960ca6aa127fdb3b5f7e5a5acf496ca50fd28f39617738'
    expected={(h('CIwAnimSkin'),h(n+'_ads')) for n in names}
    idle=set(range(18))|set(range(19,24))|set(range(30,46))|set(range(47,54))
    for i in idle:
        key=h(names[i])
        expected.add((h('CIwAnimSkin'),key))
        a,b=[anim.decode_skin(rec(g,'CIwAnimSkin')[key].body) for g in (old,new)]
        for st,updated in zip(a.sets,b.sets,strict=True):
            assert st.bones==updated.bones
            for (j,p,w),(k,q,u) in zip(st.vertices,updated.vertices,strict=True):
                assert j==k and w==u
                if st.bones==[0]:
                    assert max(abs(x-y) for x,y in zip(p[0],q[0]))<=5
                else:assert p==q
    for n in ('m14','bo_mp40','mp5k','spas12','rpk','mnesia','bo_burner','mp115','spas24','r115'):
        key=h(n+'_ads')
        expected.add((h('CIwModel'),key))
        a,b=[native.decode_model(rec(g,'CIwModel')[key].body) for g in (old,new)]
        assert len(b.triangles)>len(a.triangles) and b.uvs==a.uvs,n
    for n in optics:
        expected.update([(h('CIwModel'),h(n+'_ads')),(h('CIwTexture'),h(n+'_ads_red')),
                         (h('CIwMaterial'),h(n+'_ads_emit'))])
    changed={k for k in before.keys()|after.keys() if before.get(k)!=after.get(k)}
    assert changed==expected,changed^expected
    for name in names:
        key=h(name+'_ads')
        skin=anim.decode_skin(rec(new,'CIwAnimSkin')[key].body)
        model=native.decode_model(rec(new,'CIwModel')[key].body)
        ids=[i for st in skin.sets for i,_,_ in st.vertices]
        assert sorted(ids)==sorted(set(model.position_remap))
        if name in optics:
            points=[p[0] for _,p,_ in skin.sets[0].vertices[-17:]]
            assert points[0]=={'ak74u2':(0,460,246),'mpllf':(0,320,-120)}[name]
            assert all(tuple(x+y for x,y in zip(points[i],points[i+8]))==tuple(2*x for x in points[0]) for i in range(1,9))
    for arch in ['ARM32','ARM64']:
        with zipfile.ZipFile(release/f'COD-Zombies-Recompiled-Android-{arch}.apk') as z:
            assert not any('ads-' in f for f in z.namelist())
            assert b'AdsArt' not in z.read('classes.dex')
    print('PASS 46 local idle skins, unchanged remote and display models, 58 ADS skins, 10 restored meshes, five approved models unchanged, no Android overlay')

if __name__=='__main__':
    verify(*map(Path,sys.argv[1:]))
