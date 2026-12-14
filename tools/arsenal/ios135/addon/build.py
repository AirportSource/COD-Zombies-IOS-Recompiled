"""Local-only conversion from the two supplied game archives."""
from utils import *
import lzma,copy
sys.path.insert(0,str(A.parent))
import convert as cv
def put(b,i,v):struct.pack_into('<I',b,i,v)
def add(g,kind,k,b):
    assert k not in rec(g,kind),(kind,hex(k))
    tab(g,kind).resources.append(group.Resource(tab(g,kind).resources[0].name_hash,k,bytes(b)))
def save(changes,report):
    path=REF/'_main.dz'
    src=derbh.Pack(path)
    data=path.read_bytes()
    assert sha(data)==cv.WAW
    table=sorted(cv.rows(data),key=lambda r:r[1])
    buf=bytearray(data[:table[0][1]])
    edits={src._entries[name][0]:v for name,v in changes.items()}
    for j,(pos,off,n,m,f,aux) in enumerate(table):
        end=table[j+1][1] if j+1<len(table) else len(data)
        put(buf,pos,len(buf))
        if off not in edits:
            buf.extend(data[off:end]);continue
        b=edits.pop(off)
        assert n==m and f==512,(n,m,f)
        block=lzma.compress(b,format=lzma.FORMAT_ALONE,filters=[dict(id=lzma.FILTER_LZMA1,dict_size=65536,lc=3,lp=0,pb=2,preset=3)])
        buf.extend(block[:5]+struct.pack('<Q',len(b))+block[13:])
        struct.pack_into('<II',buf,pos+4,len(b),len(b))
    assert not edits and len(buf)<0x1000000
    tmp=B/'converted.tmp'
    tmp.write_bytes(buf)
    out=derbh.Pack(tmp)
    try:
        assert set(src.names())==set(out.names())
        for name in src.names():
            assert out.read(name)==(changes[name] if name in changes else src.read(name)),name
    finally:src.close();out.close()
    tmp.replace(B/'_main.dz')
    report['replacement_archive']=dict(sha256=sha(buf),bytes=len(buf),verified_entries=len(table))
    (A/'conversion.json').write_text(json.dumps(report,indent=2))
    print(report['replacement_archive'])
def sample(a,j,i,bone):
    frames=a.keyframes
    keys=[k for k,f in enumerate(frames) if i in f.keys]
    if not keys:return bone.position,bone.rotation
    u=max([k for k in keys if k<=j] or [keys[0]])
    v=min([k for k in keys if k>=j] or [keys[-1]])
    p,q=frames[u].keys[i];p=p or bone.position;q=q or bone.rotation
    if u==v:return p,q
    r,s=frames[v].keys[i];r=r or bone.position;s=s or bone.rotation
    if sum(x*y for x,y in zip(q,s))<0:s=[-x for x in s]
    f=(frames[j].time-frames[u].time)/(frames[v].time-frames[u].time)
    def lerp(x,y):return tuple(a+(b-a)*f for a,b in zip(x,y))
    rot=lerp(q,s);length=math.hypot(*rot)
    return lerp(p,r),tuple(x/length for x in rot)
def clip(a,bones,skel,length):
    n=len(bones);mask=(1<<n)-1
    assert a.bone_count==n and n<32
    b=bytearray(struct.pack('<IIII',skel,n,mask,len(a.keyframes)))
    for j,frame in enumerate(a.keyframes):
        when=round(frame.time*length/a.duration) if a.duration else 0
        b+=struct.pack('<IIIB6xBIIB',h('CIwAnimKeyFrame'),0,when,2,1,mask,n,1)
        poses=[sample(a,j,i,bone) for i,bone in enumerate(bones)]
        for axis in range(3):
            b+=struct.pack('<'+'h'*(n+1),0,*[round(p[axis]*.15625) for p,q in poses])
        for p,q in poses:b+=chunk(anim.compress_quat(*q))
    b+=struct.pack('<III',length,40960,0)
    assert len(b)==28+(35+10*n)*len(a.keyframes)
    return b
ids=[gal,h('galil_ads'),h('galil_lod'),h('galil_display')]
def models(g,bo,rig,log):
    bones=copy.deepcopy(rig.gun_bones)
    for bone in bones:
        bone.position=tuple(round(o*.15625) for o in bone.position)
        bone.value=409
    skel=anim.encode_skel(bones,40960)
    add(g,'CIwAnimSkel',gal,skel)
    bones=anim.decode_skel(skel)
    oldscale=anim.SKEL_SCALE
    anim.SKEL_SCALE=10
    for i,(key,template) in enumerate(cv.PAIRS.items()):
        model,m=cv.mesh_body(rec(bo,'CIwModel')[key].body,rec(g,'CIwModel')[template].body,.0625,(0,0,0))
        add(g,'CIwModel',ids[i],model)
        skin=anim.decode_skin(rec(bo,'CIwAnimSkin')[key].body)
        links=[None]*ushort(model,6)
        for st in skin.sets:
            for v,_,weights in st.vertices:links[v]=list(zip(st.bones,weights))
        assert all(links)
        bb=anim.encode_skin(anim.build_skin(ids[i],gal,bones,m.vertices[:len(links)],links))
        add(g,'CIwAnimSkin',ids[i],bb)
        restored=anim.skin_positions(anim.decode_skin(bb),anim.pose(bones),len(m.vertices),remap=m.position_remap)
        err=max(math.dist(a,b) for a,b in zip(restored,m.vertices,strict=True))
        assert err<.35,err
        log['models'].append([len(m.vertices),len(m.triangles),err])
    anim.SKEL_SCALE=oldscale
    body=rec(bo,'CIwModel')[0x3a5f28ff].body
    m=native.decode_model(body)
    mats=struct.unpack('<II',body[-8:])
    m.vertices=[cv.fit(v,.054,(0,0,-54)) for v in m.vertices]
    display=native.build_model(m.vertices,m.uvs,m.triangles,mats,m.face_materials,flags=0x20000,uvs2=m.uvs,colours=[(208,208,208,255)]*len(m.vertices))
    assert native.decode_model(display).vertices==m.vertices
    add(g,'CIwModel',ids[3],display)
    for mk in mats:
        tk=native.decode_material(rec(bo,'CIwMaterial')[mk].body).textures[0]
        template=native.decode_material(rec(g,'CIwMaterial')[0x4f4d7b45].body)
        template.textures[0]=tk
        add(g,'CIwTexture',tk,rec(bo,'CIwTexture')[tk].body)
        add(g,'CIwMaterial',mk,native.encode_material(template))
def sounds(s,bs,log):
    sequence=sound.decode_sequence(rec(bs,'CSoundSequence')[1545392804].body)
    for k in [870962730,870962731,1170121994]+[x for cmd,x in sequence if cmd=='play']:
        spec=rec(bs,'CIwSoundSpec')[k].body
        key=sound.decode_spec(spec).data
        data=rec(bs,'CIwSoundData')[key].body
        add(s,'CIwSoundData',key,data)
        b=bytearray(rec(s,'CIwSoundSpec')[0x52a8a7e2].body)
        b[:14]=spec[:14];put(b,39,key)
        add(s,'CIwSoundSpec',k,b)
        log['sounds'][hex(k)]={'bytes':len(data),'sha256':sha(data)}
    if "noseq" in sys.argv:return
    for k in (0,1,2,3):
        quick=(k>=2)
        sequence=sound.decode_sequence(rec(bs,'CSoundSequence')[2969862288 if k%2 else 1545392804].body)
        seq=bytearray(struct.pack('<BI',0,len(sequence)))
        for cmd,val in sequence:
            if cmd=='delay' and quick:val=round(val/2)
            seq+=struct.pack('<III',0x81621638 if cmd=='delay' else 0xc7de97fd,0,val)
        add(s,'CSoundSequence',h('galil_reload_'+str(k)),seq)
def machine(g,rig,log):
    asm=bytearray(rec(g,'CIsAnimStateMachine')[0x52a60faf].body)
    offsets=find(asm,h('CIsAnimState'))+[len(asm)]
    def load(arm,st,ticks=None):
        an,states,bones,skeleton=(rig.arm_anims,rig.arm_states,rig.arm_bones,0xf2700b67) if arm else (rig.gun_anims,rig.gun_states,rig.gun_bones,gal)
        name=h(st) if isinstance(st,str) else st
        a=rig._anim(an,states,name)
        if a is None:
            assert not arm
            return load(False,'idle')
        size=a.duration if ticks is None else ticks
        id=h('galil_%d_%08x_%d'%(int(arm),name,size))
        if id not in rec(g,'CIwAnim'):
            add(g,'CIwAnim',id,clip(a,bones,skeleton,size))
            log['clips'].append([hex(id),'arms' if arm else 'item',str(st),len(a.keyframes),size])
        return id
    for i,o in enumerate(offsets[:-1]):
        arm=gun=None;length=None
        if i in (11,51):
            arm='raising' if i==11 else 'lowering';gun='idle'
            length=uint(rec(g,'CIwAnim')[uint(asm,o+8)].body,-12)
        elif i in (12,13,14,15):
            arm='idle' if i==12 else None;gun='idle'
        elif i in (16,17,18,19):arm='firing_from_idle';gun='shooting'
        elif i in (21,24,27,30):
            # WaW uses the second state of each pair when the magazine is empty.
            arm=gun='reloading' if i in (24,30) else 'reloading_partial'
            length=rig._anim(rig.arm_anims,rig.arm_states,h(arm)).duration
            quick=i in (27,30)
            put(asm,o+12,8192 if quick else 4096)
            delay=length//(8 if quick else 4)
            put(asm,o+16,delay)
            struct.pack_into('<H',asm,o+54,delay)
            put(asm,o+42,h('galil_reload_'+str(((i-21)//3)^1)))
        elif i in (32,33,34):
            arm=gun=['aim_up','aim_down','aim_idle'][i-32]
            length=uint(rec(g,'CIwAnim')[uint(asm,o+8)].body,-12)
        elif i in (35,36,37,38):arm=0x486908a;gun='aim_shoot'
        if arm:put(asm,o+8,load(True,arm,length))
        for j in range(uint(asm,o+28)):
            e=o+32+8*j
            typ=ushort(asm,e)
            if typ==20:put(asm,e+2,load(False,gun or 'idle',length))
            elif typ==15 and uint(asm,e+2)==0x52a8a7e2:put(asm,e+2,870962731 if i>=35 else 870962730)
            elif typ==4 and uint(asm,e+2)==0x19571fe7:put(asm,e+2,1170121994)
    add(g,'CIsAnimStateMachine',h('galil_asm'),asm)
def build():
    d=waw()
    before=d[cv.PLAYER]
    g=group.parse(before);skey='ingame/sound/sfx.group.bin';uikey='ingame/ui/ui.group.bin'
    s=group.parse(d[skey]);ui=group.parse(d[uikey])
    assert sha((A.parent/'blackops_hires.dz').read_bytes())==cv.BO_PACK
    p,bo=read_bo('hires')
    rig=viewmodel.Rig(p.read,'kino','galil')
    bs=group.parse(p.read('ingame/ingame.group.bin'))
    log=dict(models=[],clips=[],sounds={},pools={},stock_unchanged=True)
    models(g,bo,rig,log)
    sounds(s,bs,log)
    machine(g,rig,log)
    item=bytearray(rec(g,'CItemGun')[t].body)
    for off,value in {0:h('galil_asm'),12:gal,16:gal,20:ids[1],24:ids[1],28:ids[2],32:ids[2],36:ids[3],40:870962730,60:0}.items():put(item,off,value)
    values=next(o.values for o in weapons.read_group(bo) if o.name_hash==gal)
    put(item,151,values['m_clipSize'])
    put(item,155,values['m_ammoSize'])
    for off in (44,48,52,56):put(item,off,0)
    assert item.endswith(b'thompson\0')
    add(g,'CItemGun',gal,item[:-9]+b'galil\0')
    if "insert" in sys.argv:
        stock=tab(g,'CItemGun').resources
        pos=next(j for j,o in enumerate(stock) if o.in_group_hash==h('mp40'))
        stock.insert(pos,stock.pop())
    import hud
    hud.install(ui,g,ids[3],add)
    c=d['console.bin']
    for name in ('Nacht','Derriese','Verruckt','Shinonuma','Playground'):
        tag=('MysteryWeapons'+name).encode()+b'\0'
        start=c.index(tag)+len(tag);end=c.index(b'\0',start)
        pool=c[start:end].split(b',')
        assert b'thompson' in pool and b'galil' not in pool
        pool.insert(pool.index(b'fg42'),b'galil')
        if 'pair' in sys.argv:pool=[b'thompson',b'galil']
        if 'fixed' in sys.argv:pool=[b'galil']*len(pool)
        log['pools'][name]=[v.decode() for v in pool]
        c=c[:start]+b','.join(pool)+c[end:]
    changes={'console.bin':c,cv.PLAYER:group.encode(g),skey:group.encode(s),uikey:group.encode(ui)}
    if "nosfx" in sys.argv:del changes[skey]
    for key in list(changes):
        if key=="console.bin":continue
        new=group.parse(changes[key]);old=group.parse(d[key])
        assert group.encode(new)==changes[key]
        for ta,tb in zip(old.types(),new.types(),strict=True):
            assert ta.class_hash==tb.class_hash
            saved={r.in_group_hash:r for r in tb.resources}
            for a in ta.resources:
                if key==uikey and a.in_group_hash==h('hud_guns'):continue
                assert saved[a.in_group_hash].body==a.body
    save(changes,log)
if __name__=='__main__':build()
