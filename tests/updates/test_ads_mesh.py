"""Compare the release catalogue with the previous converted archive."""
from pathlib import Path
import sys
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
    expected={(h('CIwAnimSkin'),h(n+'_ads')) for n in irons+optics}
    for n in optics:
        expected.update([(h('CIwModel'),h(n+'_ads')),(h('CIwTexture'),h(n+'_ads_red')),
                         (h('CIwMaterial'),h(n+'_ads_emit'))])
    changed={k for k in before.keys()|after.keys() if before.get(k)!=after.get(k)}
    assert changed==expected,changed^expected
    for name in irons+optics:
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
    print('PASS only the five ADS models changed, base AK74u and MPL untouched, no Android overlay')

if __name__=='__main__':
    verify(*map(Path,sys.argv[1:]))
