"""BOZ -> One Window: rebuild first-person, aiming, distant and display assets."""
import copy
import functools
import math
import struct
from utils import A, anim, chunk, derbh, group, h, native, rec, resources, sha, uint, ushort, weapons
import convert as cv

@functools.lru_cache(maxsize=3)
def _projectiles(level):
    p = derbh.Pack(A.parent / 'blackops_hires.dz')
    try:
        return rec(group.parse(p.read('ingame/weapons/weapon_projectiles_' + level + '.group.bin')), 'CIwTexture')
    finally:
        p.close()

def _variants(bo, rig, r, log):
    """Keep model-family links even when a Pack-a-Punch variant reuses the base animation."""
    source = next(y for table in bo.types() if table.class_hash == weapons.ENTITY_SPEC
                  for y in table.resources if y.in_group_hash == r.get('resource',r['source'])
                  and weapons.get_value(weapons.weapon_blob(resources.decode_entity_spec(y.body)), 'm_name') == r['source'])
    spec = weapons.weapon_blob(resources.decode_entity_spec(source.body))
    key = next(weapons.get_value(q.nested,'model') for q in spec.properties if q.name_hash==0x541ac919 and q.nested)
    skel = weapons.get_value(spec, 'skel')
    M, S = rec(bo,'CIwModel'), rec(bo,'CIwAnimSkin')
    assert rig.gun_bones and key in S and uint(S[key].body,8)==skel
    family = {k for k, v in S.items() if uint(v.body,8)==skel and k in M}
    # First use the explicit alternate renderable. A few donor entries ship their
    # alternate renderable under a related hash without a direct spec link.
    alt = next((weapons.get_value(q.nested,'model') for q in spec.properties
                if q.name_hash==0x84218871 and q.nested), None)
    fallback = log.setdefault('model_notes', [])
    if alt not in family:
        # Both crossbow entities refer to the same skeleton but have unique
        # material sets. The upgraded family uses its own alternate mesh.
        alt = 0x738e1fac if key == 0xe55280b0 else (skel - 0x484b) & 0xffffffff
        if alt in family:
            fallback.append('ADS from the matching skeleton family')
        else:
            alt = key
            fallback.append('Full view reused for ADS')
    # _lod1/2/3 form a consecutive sequence. Use the family, not the item
    # name, because several donor asset names do not match their entity names.
    low = (key + 0x5b535) & 0xffffffff
    if low not in family:
        runs = [i for i in sorted(family) if i+1 in family and i not in (key,alt)]
        low = next((i for i in runs if i+2 in family), runs[0] if runs else key)
    display = next((i for i in [low+2,low+1,low] if i in family),key)
    if low==key:
        fallback.append('Full view reused for distant and display meshes')
    return key, alt, low, display

def _materials(g, bo, body, m, r, add, log):
    count = max(m.face_materials)+1
    materials, textures = rec(bo,'CIwMaterial'), rec(bo,'CIwTexture')
    while uint(body,-4*(count+1)) != count:
        count += 1
        if count > 48:
            raise ValueError('Missing donor material index')
    def shared(kind, data):
        digest = sha(data)
        key = h('bo_' + digest[:28])
        found = rec(g,kind).get(key)
        if found:
            if found.body != data:
                raise ValueError('Conflicting material or texture ID')
        else:
            add(g,kind,key,data)
        return key
    out = []
    for mk in struct.unpack_from('<%dI'%count, body,-4*count):
        donor = native.decode_material(materials[mk].body)
        tk = donor.textures[0] if donor.textures else 0
        target = native.decode_material(rec(g,'CIwMaterial')[0x4f4d7b45].body)
        if tk:
            texture = textures.get(tk) or _projectiles(r['level'])[tk]
            target.textures[0] = shared('CIwTexture', texture.body)
        else:
            target.textures[0] = 0
            target.flags = 0
            if donor.colours:
                target.colours = donor.colours
        out.append(shared('CIwMaterial', native.encode_material(target)))
    return out

def _body(src, template, m, mats):
    # Keep the original unique-position / render-vertex seam map. Rebuild the
    # WaW block stream, stripping BOZ-only normal blocks and extra locator sets.
    n, u = struct.unpack_from('<HH', src,4)
    assert n==len(m.vertices) and 0 < u <= n
    m.vertices=[cv.fit(v, .0625,(0,0,0)) for v in m.vertices]
    raw = native.encode_model(m,src)
    assert native._block(raw,native._VERTS)==32
    vb = raw[28:46+6*u+2*(n-u)]
    uv_start = native._block(raw,native._UVS)-4
    uv = raw[uv_start:uv_start+14+4*n]
    uv2 = struct.pack('<II',native._UVS2,native._UVS2)+uv[8:]
    col = struct.pack('<IIHHHB',native._COLS,native._COLS,28+4*n,n,0,1)+bytes([208])*n
    tri = []
    for pos in native._blocks(raw, native._TRIS):
        tri.append(raw[pos-4:pos+14+2*ushort(raw,pos+6)+4])
    assert uint(template,-52)==2 and uint(template,-12)==2
    ctr = tuple((min(v)+max(v))//2 for v in zip(*m.vertices))
    radius=math.ceil(max(math.dist(v,ctr) for v in m.vertices))
    header=struct.pack('<IHH3iII',0x30000,n,u,*ctr,radius,4+len(tri))
    result=header+vb+uv+uv2+col+b''.join(tri)+template[-52:-12]+struct.pack('<%dI'%(1+len(mats)),len(mats),*mats)
    test=native.decode_model(result)
    assert test.vertices==m.vertices and test.uvs==m.uvs and test.position_remap==m.position_remap
    assert test.triangles==m.triangles and test.face_materials==m.face_materials
    return result

def models(g,bo,rig,r,add,log):
    import_ids = _variants(bo,rig,r,log)
    keys=[h(r['slug']+s) for s in ('','_ads','_lod','_display')]
    skel_key=keys[0]
    bones=copy.deepcopy(rig.gun_bones)
    for bone in bones:
        bone.position=tuple(round(o*.15625) for o in bone.position)
        bone.value=409
    skel=anim.encode_skel(bones,40960)
    add(g,'CIwAnimSkel',skel_key,skel)
    bones=anim.decode_skel(skel)
    oldscale=anim.SKEL_SCALE
    anim.SKEL_SCALE=10
    log['models']=[]
    try:
        for i, (source,target) in enumerate(zip(import_ids,keys)):
            raw=rec(bo,'CIwModel')[source].body
            m=native.decode_model(raw)
            mats=_materials(g,bo,raw,m,r,add,log)
            stats=dict(source='%08x'%source,target='%08x'%target,vertices=len(m.vertices),triangles=len(m.triangles),materials=len(mats))
            if i==3:
                m.vertices=[cv.fit(v,.054,(0,0,-54)) for v in m.vertices]
                model=native.build_model(m.vertices,m.uvs,m.triangles,mats,m.face_materials,flags=0x20000,
                                     uvs2=m.uvs,colours=[(208,208,208,255)]*len(m.vertices))
                assert native.decode_model(model).vertices==m.vertices
            else:
                template=rec(g,'CIwModel')[list(cv.PAIRS.values())[i]].body
                model=_body(raw,template,m,mats)
                skin=anim.decode_skin(rec(bo,'CIwAnimSkin')[source].body)
                links=[None]*ushort(model,6)
                for st in skin.sets:
                    assert all(0<=b<len(bones) for b in st.bones)
                    for v,_,weights in st.vertices:
                        links[v]=list(zip(st.bones,weights,strict=True))
                assert all(links)
                bb=anim.encode_skin(anim.build_skin(target,skel_key,bones,m.vertices[:len(links)],links))
                restored=anim.skin_positions(anim.decode_skin(bb),anim.pose(bones),len(m.vertices),remap=m.position_remap)
                err=max(math.dist(a,b) for a,b in zip(restored,m.vertices,strict=True))
                assert err<.35,err
                stats['max_error']=round(err,5)
                add(g,'CIwAnimSkin',target,bb)
            add(g,'CIwModel',target,model)
            log['models'].append(stats)
    finally:
        anim.SKEL_SCALE=oldscale
