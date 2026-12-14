"""Offline visual probe, two verified user inputs only. No changes to an installed game."""
from pathlib import Path
import sys,json,lzma,shutil,os,zipfile,tempfile
from archives import sha,EXPECTED
from dade.marmalade import resgroup
from bozkit import derbh, group, viewmodel, weapons, native, anim, weapon_model as wm, resources, spec_fields,assets
from bozkit.hashing import iw_hash as h
import struct, math, collections, hashlib
def tab(g,k):return next(t for t in g.types() if t.class_hash==h(k))
def rec(g,k):return {r.in_group_hash:r for r in tab(g,k).resources}

WAW=EXPECTED['_main.dz']
BO_IPA='b7eba04a7ccf957a7530e65164b33f6cb7151827160de37ff11b775f6cef332d'
BO_PACK='7a6e7ebe151c1786536578d223beb19ff8cf3031b94de0fae6bb7678c4f7f44d'
PLAYER='ingame/player/player.group.bin'
BO_PATH='ingame/weapons/weapons_kino.group.bin'
target=h('thompson')
src=0xcb77580f
# Source view, alternate first-person view, and reduced detail model.
PAIRS={0x3a5973c8:target,0xcb770fc4:0xd985f2f4,0x3a5f28fd:0x0a4a722d}
def rows(data):
    assert data[:4]==b'DTRZ'
    nf,nd=struct.unpack_from('<HH',data,4)
    i=9
    for _ in range(nf+nd-1):i=data.index(b'\0',i)+1
    for _ in range(nf):
        i+=2
        while struct.unpack_from('<H',data,i)[0]!=65535:i+=2
        i+=2
    n=struct.unpack_from('<H',data,i+2)[0]
    return [(p,*struct.unpack_from('<IIIHH',data,p)) for p in range(i+4,i+4+n*16,16)]
def repack(path,off,old,new,dest):
    data=path.read_bytes()
    assert sha(data)==WAW and path.resolve()!=dest.resolve()
    table=rows(data)
    start,a,b,c,f,_=next(r for r in table if r[1]==off)
    assert b==c==len(old) and f==512
    end=min(r[1] for r in table if r[1]>off)
    assert data[off:off+5]==bytes.fromhex("5d00000100")
    block=lzma.compress(new,format=lzma.FORMAT_ALONE,filters=[dict(id=lzma.FILTER_LZMA1,dict_size=65536,lc=3,lp=0,pb=2,preset=3)])
    block=block[:5]+struct.pack('<Q',len(new))+block[13:]
    assert block[:5]==data[off:off+5] and lzma.decompress(block,format=lzma.FORMAT_ALONE)==new
    diff=len(block)-(end-off)
    buf=bytearray(data[:off]+block+data[end:])
    assert len(buf)<0x1000000
    for pos,ofs,*rest in table:
        if ofs>off:struct.pack_into('<I',buf,pos,ofs+diff)
    struct.pack_into('<II',buf,start+4,len(new),len(new))
    tmp=dest.with_suffix('.probe.tmp')
    tmp.write_bytes(buf)
    s=derbh.Pack(path)
    t=derbh.Pack(tmp)
    try:
        assert set(s.names())==set(t.names())
        for n in t.names():
            assert t.read(n)==(new if n==PLAYER else s.read(n)),n
    finally:s.close();t.close()
    tmp.replace(dest)
    return dict(entries=len(table),bytes=len(buf),sha256=sha(buf))
def fit(v,scale,delta):
    return tuple(round(c*scale+d) for c,d in zip(v,delta))
def mesh_body(b,old,scale,delta):
    m=native.decode_model(b)
    m.vertices=[fit(v,scale,delta) for v in m.vertices]
    raw=native.encode_model(m,b)
    n,u=struct.unpack_from('<HH',raw,4)
    assert n==len(m.vertices) and n>=u
    # Retain the original unique positions and UV seams. Use WaW's block order.
    v_end=28+18+u*6+(n-u)*2
    vb=raw[28:v_end]
    uv_start=native._block(raw,native._UVS)-4
    uv=raw[uv_start:uv_start+14+4*n]
    uv2=struct.pack('<II',native._UVS2,native._UVS2)+uv[8:]
    col=struct.pack('<IIHHHB',native._COLS,native._COLS,28+4*n,n,0,1)+bytes([208])*n
    tri_pos=native._blocks(raw,native._TRIS)[0]-4
    assert len(native._blocks(raw,native._TRIS))==2 and raw[-16:-8]==struct.pack('<II',0,2)
    assert old[-52:-48]==struct.pack('<I',2) and old[-12:-8]==struct.pack('<I',2)
    tri=raw[tri_pos:-16]
    lo=[min(v) for v in zip(*m.vertices)]
    hi=[max(v) for v in zip(*m.vertices)]
    ctr=tuple((a+b)//2 for a,b in zip(lo,hi))
    radius=math.ceil(max(math.dist(v,ctr) for v in m.vertices))
    head=struct.pack('<IHH3iII',0x30000,n,u,*ctr,radius,6)
    result=head+vb+uv+uv2+col+tri+old[-52:-12]+raw[-12:]
    parsed=native.decode_model(result)
    assert parsed.vertices==m.vertices and parsed.uvs==m.uvs and parsed.triangles==m.triangles and parsed.position_remap==m.position_remap
    assert parsed.face_materials==m.face_materials and native.encode_model(parsed,result)==result
    return result,parsed
def build(pack_path,waw,dest,scale=.055,delta=(0,0,-5),ads=(0,0,-5)):
    assert sha(pack_path.read_bytes())==BO_PACK and sha(waw.read_bytes())==WAW
    pack=derbh.Pack(pack_path); base=derbh.Pack(waw)
    try:
        raw=base.read(PLAYER); offset=base._entries[PLAYER][0]
        g=group.parse(raw); bo=group.parse(pack.read(BO_PATH))
        rig=viewmodel.Rig(pack.read,'kino','galil')
        assert rig.gun_model_hash==next(iter(PAIRS)) and rig.gun_skin.skeleton==src
        assert h('lamentation') in rec(bo,'CIsEntitySpec')
    finally:pack.close();base.close()
    report=dict(source_level="Kino",source_asset="galil",source_pack=BO_PACK,donor_bones=len(rig.gun_bones),
        base_asset="thompson",scale=scale,offset=list(delta),ads_offset=list(ads),models=[],textures=[])
    skeleton=rec(g,'CIwAnimSkel')[target].body
    bones=anim.decode_skel(skeleton)
    report['base_bones']=len(bones)
    scale0=anim.SKEL_SCALE
    anim.SKEL_SCALE=anim.skel_value(skeleton)/4096
    assert anim.SKEL_SCALE==10.0
    before=collections.Counter(t.class_hash for t in g.types() for r in t.resources)
    bo_mats=set()
    for i,(source,dst) in enumerate(PAIRS.items()):
        src_skin=anim.decode_skin(rec(bo,'CIwAnimSkin')[source].body)
        model=rec(g,'CIwModel')[dst]
        skin=rec(g,'CIwAnimSkin')[dst]
        old=anim.decode_skin(skin.body)
        assert src_skin.model==source and src_skin.skeleton==src and old.model==dst and old.skeleton==target
        donor=rec(bo,'CIwModel')[source].body
        model.body,m=mesh_body(donor,model.body,scale,ads if i==1 else delta)
        bo_mats.update(struct.unpack_from('<II',model.body,len(model.body)-8))
        u=struct.unpack_from('<H',model.body,6)[0]
        links=[None]*u
        # Keep the local rig. Map the moving animation channels by their role.
        channel={0:0,4:1,5:0,9:2}
        for st in src_skin.sets:
            for vid,_,weights in st.vertices:
                assert links[vid] is None
                links[vid]=[(channel[b],w) for b,w in zip(st.bones,weights)]
        assert all(links)
        mapped=anim.build_skin(dst,target,bones,m.vertices[:u],links)
        skin.body=anim.encode_skin(mapped)
        read=anim.decode_skin(skin.body)
        restored=anim.skin_positions(read,anim.pose(bones),len(m.vertices),remap=m.position_remap)
        err=max(math.dist(a,b) for a,b in zip(restored,m.vertices,strict=True))
        assert err<=.3
        report['models'].append(dict(role=['first_person','alternate','reduced'][i],vertices=len(m.vertices),triangles=len(m.triangles),max_bind_error=err))
    anim.SKEL_SCALE=scale0
    for mk in sorted(bo_mats):
        mat=native.decode_material(rec(bo,'CIwMaterial')[mk].body)
        assert len(mat.textures)==1
        tk=mat.textures[0]
        tex=rec(bo,'CIwTexture')[tk]
        td=native.decode_texture_rgba(tex.body)
        assert td.format=='PVRTC4'
        assert mk not in rec(g,'CIwMaterial') and tk not in rec(g,'CIwTexture')
        # Preserve the original PVRTC levels. Supply a WaW-format material.
        template=native.decode_material(rec(g,'CIwMaterial')[0x4f4d7b45].body)
        template.textures[0]=tk
        tab(g,'CIwTexture').resources.append(group.Resource(None,tk,tex.body))
        tab(g,'CIwMaterial').resources.append(group.Resource(None,mk,native.encode_material(template)))
        report['textures'].append(dict(format=td.format,width=td.width,height=td.height))
    changed=group.encode(g)
    parsed=group.parse(changed)
    assert group.encode(parsed)==changed and len(bo_mats)==2
    d=resgroup.parse(changed)
    assert [sha(r.body) for t in parsed.types() for r in t.resources]==[sha(r.body) for rs in d.resources.values() for r in rs]
    prev=group.parse(raw)
    for a,b in zip(prev.types(),parsed.types(),strict=True):
        assert a.class_hash==b.class_hash
        for r,r2 in zip(a.resources,b.resources):
            assert r.in_group_hash==r2.in_group_hash
            if r.body!=r2.body:
                assert a.class_hash in (h("CIwModel"),h("CIwAnimSkin")) and r.in_group_hash in PAIRS.values()
    report['player_group_bytes']=[len(raw),len(changed)]
    report['replacement_archive']=repack(waw,offset,raw,changed,dest)
    assert sha(waw.read_bytes())==WAW
    return report
def build_from_ipa(ipa,waw,dest,params):
    with ipa.open('rb') as handle:
        if hashlib.file_digest(handle,'sha256').hexdigest()!=BO_IPA:
            raise ValueError("Expected the original Black Ops iOS 1.3.5 IPA used for this test.")
    with tempfile.TemporaryDirectory() as d, zipfile.ZipFile(ipa) as z:
        part=z.getinfo("Payload/blackops.app/blackops_hires.dz")
        if part.file_size!=464615424:raise ValueError("Unexpected archive length")
        pack=Path(d)/'blackops_hires.dz'
        with z.open(part) as a,pack.open("wb") as b:shutil.copyfileobj(a,b,1024*1024)
        return build(pack,waw,dest,**params)

if __name__=='__main__':
    HERE=Path(__file__).resolve().parent
    params=json.loads((HERE/'fit.json').read_text()) if (HERE/'fit.json').exists() else {}
    if not __debug__:raise RuntimeError('Run with assertions enabled.')
    if len(sys.argv)!=2:raise SystemExit('Provide the path of the original Black Ops iOS 1.3.5 IPA.')
    report=build_from_ipa(Path(sys.argv[1]),HERE.parents[1]/'ow-coop/w2/data/_main.dz',HERE/'lab/data/_main.dz',params)
    (HERE/'conversion.json').write_text(json.dumps(report,indent=2)+'\n')
    print(report)
