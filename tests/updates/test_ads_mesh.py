"""Compare the release catalogue with the previous converted archive."""
from pathlib import Path
import struct, sys, hashlib, os, json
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
    # Material references can change, while geometry must match the approved rigs.
    def geometry(name):
        key=h(name+'_ads')
        b=rec(new,'CIwModel')[key].body
        count=1+max(native.decode_model(b).face_materials)
        return b[:-4*count]+rec(new,'CIwAnimSkin')[key].body
    preserved=b''.join(map(geometry,irons+optics))
    assert hashlib.sha256(preserved).hexdigest()=='45e0bf079c45a7bc88f0da53d0fd358e842f45aab0a8f2ae663e79ed88f5cbb8'
    optics+=('aug50m3','epc','phantom')
    expected={(h('CIwAnimSkin'),h(n+'_ads')) for n in names}
    sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'packaging/arsenal'))
    from pap_finish import ATLAS
    assert set(ATLAS)==set(names[30:])
    for name,atlas in ATLAS.items():
        tex=h(f'pap_blue_{atlas:x}')
        expected.add((h('CIwTexture'),tex))
        original=before[h('CIwTexture'),atlas]
        painted=after[h('CIwTexture'),tex]
        assert original[:95]==painted[:95] and len(original)==len(painted) and original!=painted
        for suffix in ('','_ads'):
            key=h(name+suffix)
            expected.add((h('CIwModel'),key))
            def slots(data):
                b=data[h('CIwModel'),key]
                n=1+max(native.decode_model(b).face_materials)
                return struct.unpack_from(f'<{n}I',b,-4*n)
            found=False
            for src,dst in zip(slots(before),slots(after),strict=True):
                if native.decode_material(before[h('CIwMaterial'),src]).textures[0]==atlas:
                    assert dst==h(f'pap_m_{src:x}')
                    expected.add((h('CIwMaterial'),dst))
                    assert native.decode_material(after[h('CIwMaterial'),dst]).textures[0]==tex
                    found=True
                elif dst!=src:
                    assert suffix and name in optics and dst==h(name+'_ads_emit')
            assert found,name
    idle=set(range(18))|set(range(19,24))|set(range(30,58))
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
    from utils import uint,ushort,find
    for mode,parent,reloads in (('bo_altgl','skullcrusher',(0x88a89f39,)),
                                ('bo_master','aug50m3',(0x1b90b368,0xa1ce4292,0x8da73b49))):
        item=(h('CItemGun'),h(mode))
        machine=(h('CIsAnimStateMachine'),h(mode+'_asm'))
        expected.update((item,machine))
        assert after[item][4:]==before[item][4:]
        assert uint(after[item],0)==machine[1]!=uint(before[item],0)
        for state in (*reloads,0x181b1607,0x76a49273):
            for part in ('arm','item'):
                expected.add((h('CIwAnim'),h(f'{mode}_{state:x}_{part}')))
        graph=after[machine]
        offsets=find(graph,h('CIsAnimState'))
        assert len(offsets)==53
        for i in range(20,32):
            if len(reloads)==1 and (i-20)%3!=1:continue
            state=reloads[(i-20)%3 if len(reloads)>1 else 0]
            o=offsets[i]
            assert uint(graph,o+8)==h(f'{mode}_{state:x}_arm')
            events={ushort(graph,e):uint(graph,e+2)
                    for e in range(o+32,o+32+8*uint(graph,o+28),8)}
            assert events[20]==h(f'{mode}_{state:x}_item')
            assert events.get(12)==((1,1,None)[(i-20)%3] if len(reloads)>1 else 0)
    changed={k for k in before.keys()|after.keys() if before.get(k)!=after.get(k)}
    assert changed==expected,changed^expected
    for name in names:
        key=h(name+'_ads')
        skin=anim.decode_skin(rec(new,'CIwAnimSkin')[key].body)
        model=native.decode_model(rec(new,'CIwModel')[key].body)
        ids=[i for st in skin.sets for i,_,_ in st.vertices]
        assert sorted(ids)==sorted(set(model.position_remap))
        if name in optics:
            points=[p[0] for _,p,_ in next(st for st in skin.sets if st.bones==[0]).vertices[-17:]]
            assert points[0]=={'ak74u2':(0,460,246),'mpllf':(0,320,-120),'aug50m3':(-1,606,-200),'epc':(0,500,-190),'phantom':(0,366,-490)}[name]
            assert all(tuple(x+y for x,y in zip(points[i],points[i+8]))==tuple(2*x for x in points[0]) for i in range(1,9))
    for arch in ['ARM32','ARM64']:
        with zipfile.ZipFile(release/f'COD-Zombies-Recompiled-Android-{arch}.apk') as z:
            assert not any('ads-' in f for f in z.namelist())
            assert b'AdsArt' not in z.read('classes.dex')
    print('PASS 28 PaP finishes, 51 local idle skins, unchanged remote and display models, 58 ADS skins, 10 restored meshes, five approved geometries unchanged, no Android overlay')

if __name__=='__main__':
    verify(*map(Path,sys.argv[1:]))
