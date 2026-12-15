"""Rebuild skinned first-person ADS models from the high-resolution stage."""
from utils import anim, native, derbh, group, rec, h, tab
from pathlib import Path
import convert as cv
import json, os, struct, lzma, sys, math

def write_archive(src, dest, entry, offset, updated):
    raw=src.read_bytes()
    rows=cv.rows(raw)
    end=min(r[1] for r in rows if r[1]>offset)
    coded=lzma.compress(updated,format=lzma.FORMAT_ALONE,filters=[dict(id=lzma.FILTER_LZMA1,dict_size=65536,lc=3,lp=0,pb=2,preset=2)])
    block=coded[:5]+struct.pack('<Q',len(updated))+coded[13:]
    buf=bytearray(raw[:offset]+block+raw[end:])
    for pos,off,n,m,flag,_ in rows:
        if off>offset:struct.pack_into('<I',buf,pos,off+len(buf)-len(raw))
        if off==offset:
            assert n==m and flag==512
            struct.pack_into('<II',buf,pos+4,len(updated),len(updated))
    dest.write_bytes(buf)
    check=derbh.Pack(dest)
    try:assert check.read(entry)==updated
    finally:check.close()


DOTS={'ak74u2':(0,460,246,7),'mpllf':(3,320,-120,8),
      'aug50m3':(0,606,-200,5),'epc':(0,500,-190,3),'phantom':(0,366,-490,2)}

def dot(g,name,model,s):
    # The complete lens is a separate draw group. Replace it with a small
    # double-sided disc in bone space, leaving the housing and UVs intact.
    slot,cy,z,r = DOTS[name]
    m=native.decode_model(model.body)
    n=max(m.face_materials)+1
    mats=list(struct.unpack_from('<%dI'%n,model.body,-4*n))
    mat=native.decode_material(rec(g,'CIwMaterial')[mats[slot]].body)
    tex=None
    for t in rec(g,'CIwTexture').values():
        try:
            if native.texture_layout(t.body).pixel_format==14:
                tex=t.body
                break
        except ValueError:continue
    assert tex is not None
    def add(kind,key,body):
        table=tab(g,kind)
        assert key not in rec(g,kind)
        table.resources.append(group.Resource(table.resources[0].name_hash,key,body))
    mat.textures[0]=h(name+'_ads_red')
    mats[slot]=h(name+'_ads_emit')
    add('CIwTexture',mat.textures[0],native.build_texture(8,8,bytes([26,38,255,255])*64,tex))
    add('CIwMaterial',mats[slot],native.encode_material(mat))
    faces=[(t,k) for t,k in zip(m.triangles,m.face_materials) if k!=slot]
    # Expand UV seams without losing the source bone sets or blend weights.
    owners={i:(st,v,w) for st in s.sets for i,v,w in st.vertices}
    root=next(st for st in s.sets if st.bones==[0])
    for st in s.sets:st.vertices=[]
    for i,j in enumerate(m.position_remap):
        st,v,w=owners[j]
        st.vertices.append((i,v,w))
    center=len(m.vertices)
    cx=-1 if name=='aug50m3' else 0
    pos=[(cx,cy,z)]
    for j in range(16):
        a=j*math.pi/8
        pos.append((cx+round(r*math.cos(a)),cy+round(r*math.sin(a)),z))
        t=(center,center+1+j,center+1+(j+1)%16)
        faces.extend([(t,slot),(t[::-1],slot)])
    root.vertices.extend((center+i,[v],[1.]) for i,v in enumerate(pos))
    uv=m.uvs+[(.5,.5)]*17
    vertices=m.vertices+[tuple(round(c/10) for c in v) for v in pos]
    raw=native.build_model(vertices,uv,[t for t,k in faces],mats,[k for t,k in faces],
          flags=0x30000,uvs2=uv,colours=[(208,208,208,255)]*center+[(255,255,255,255)]*17)
    # Preserve the second block list (animation locators) from the ADS model.
    tail=8+4*n
    loc=model.body[-tail-36:-tail+4]
    assert struct.unpack_from('<I',loc)[0]==2
    model.body=raw[:-tail]+loc+raw[-tail+4:]
    assert len(native.decode_model(model.body).vertices)==len(vertices)

def refine(name,p):
    """Shape the ADS silhouette in donor coordinates before skin quantization."""
    x,y,z=p
    if name=='commando':
        x+=10
        if abs(x)<=25 and z<160 and y>=746:
            x*=1.17
            y=768+(y-768)*1.17
    if name in ('m16','skullcrusher'):
        if abs(x)<29 and -8<=z<=18 and y>=813:
            x=(x+1)*1.28
            y=848+(y-841)*1.28
        if z>3000 and y>=767:y+=53
    if name=='famas':
        if z>950 and y>=1000:y+=11
        if z<160 and abs(x)<27 and y>=1014:y=1041+(y-1036)*1.12
    if name=='ak74u2' and 300<=z<=470 and 660<=y<=835:
        # Round the upper shell while keeping its feet on the existing base.
        if y>=780:
            outer=abs(x)>105 or (y>799 and abs(x)>85) or y>=817
            radius=99 if outer else 86
            a=math.atan2(y-737,x)
            x,y=radius*math.cos(a),737+radius*math.sin(a)
    return tuple(round(c*10/16) for c in (x,y,z))

def build(src,dest):
    assert src.resolve()!=dest.resolve()
    base=Path(os.environ['ARSENAL_WORK']).parent/'arsenal9'
    manifest=json.loads((base/'cache/manifest.json').read_text())
    bo=derbh.Pack(base.parent/'blackops_hires.dz')
    items={}
    for level in ['kino','ascension','callofthedead']:
        items.update(rec(group.parse(bo.read('ingame/weapons/weapons_'+level+'.group.bin')),'CIwModel'))

    pack=derbh.Pack(src)
    offset=pack._entries[cv.PLAYER][0]
    g=group.parse(pack.read(cv.PLAYER))
    pack.close()
    # Only local first-person slots. The separate _lod and _display skins
    # are used for remote players and display props.
    idle={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,19,20,21,22,23,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57}
    for index,row in enumerate(json.loads((base/'order.json').read_text())):
        if index not in idle:continue
        ref=manifest[row['slug']]['models'][0]
        key=h(row['slug'])
        assert key==int(ref['target'],16)
        m=native.decode_model(items[int(ref['source'],16)].body)
        skin=rec(g,'CIwAnimSkin')[key]
        s=anim.decode_skin(skin.body)
        root=next(st for st in s.sets if st.bones==[0])
        for i,v,_ in root.vertices:
            v[0]=tuple(b+round(x*10/16)-round(x/16)*10 for b,x in zip(v[0],m.vertices[i]))
        skin.body=anim.encode_skin(s)

    for row in json.loads((base/'order.json').read_text()):
        name=row['slug']
        key=h(name+'_ads')
        ref=manifest[name]['models'][1]
        donor=items[int(ref['source'],16)].body
        m=native.decode_model(donor)
        model=rec(g,'CIwModel')[key]
        skin=rec(g,'CIwAnimSkin')[key]
        s=anim.decode_skin(skin.body)
        root=next(st for st in s.sets if st.bones==[0])
        for i,v,_ in root.vertices:
            orig=m.vertices[i]
            # Retain any local bind offset baked into the converted skin.
            v[0]=tuple(b+fine-round(x/16)*10 for b,fine,x in zip(v[0],refine(name,orig),orig))
        # Restore faces collapsed by the low precision converter.
        old=native.decode_model(model.body)
        if len(old.triangles)<len(m.triangles):
            assert len(old.vertices)==len(m.vertices),name
            buf=bytearray(model.body)
            for a,b in zip(native._blocks(donor,native._TRIS),native._blocks(model.body,native._TRIS),strict=True):
                assert donor[a+6:a+12]==buf[b+6:b+12],name
                size=2*struct.unpack_from('<H',donor,a+6)[0]
                buf[b+14:b+14+size]=donor[a+14:a+14+size]
            model.body=bytes(buf)
            assert native.decode_model(model.body).triangles==m.triangles,name
        if name in DOTS:dot(g,name,model,s)
        skin.body=anim.encode_skin(s)
    from attachment_modes import build_modes
    build_modes(g,bo,json.loads((base/"order.json").read_text()))
    bo.close()
    import pap_finish
    pap_finish.apply(g)
    write_archive(src,dest,cv.PLAYER,offset,group.encode(g))

if __name__=='__main__':build(Path(sys.argv[1]),Path(sys.argv[2]))
