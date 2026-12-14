"""Compile the imported cabinet into the courtyard's native render mesh."""
from pathlib import Path
import sys,struct,lzma
base=Path(__file__).resolve().parent
sys.path[:0]=[str(base.parent/'addon'),str(base.parent)]
from utils import *
import convert as cv

# build is the local directory if invoked directly. Avoid importing sibling build scripts.
from copy import deepcopy
pc=W/'zedbridge/repository/src/windows'
dest=base.parents[3]/'outputs/Mule-Kick-One-Window'
def patch():
    pack=REF/'_derriese.dz'
    raw=pack.read_bytes()
    script=(pc.parent/'coop/one_window.h').read_text()
    assert sha(raw) in script
    name='levels/derriese/environment/environment.group.bin'
    old=derbh.Pack(pack)
    off=old._entries[name][0]
    v=old.read(name)
    g=group.parse(v)
    assert len(v)==11841320
    target=rec(g,'CIwModel')[0x18b4cb2d]
    m=native.decode_model(target.body)
    mats=list(struct.unpack('<4I',target.body[-16:]))
    assert len(m.vertices)==134 and len(m.triangles)==len(m.face_materials)
    def add(kind,key,body):
        assert key not in rec(g,kind)
        tab(g,kind).resources.append(group.Resource(None,key,body))
    def material(key,texture):
        mat=native.decode_material(rec(g,'CIwMaterial')[mats[0]].body)
        mat.textures=[texture,0,0,0]
        mat.flags=0
        add('CIwMaterial',key,native.encode_material(mat))
        mats.append(key)
    p,_=read_bo('hires')
    donor=group.parse(p.read('levels/callofthedead/callofthedead_dynamics.group.bin'))
    model=native.decode_model(rec(donor,'CIwModel')[0xb885cdd].body)
    tk=0x904a672e
    add('CIwTexture',tk,rec(donor,'CIwTexture')[tk].body)
    material(h("mk_cabinet"),tk)
    label=h('mk_sign')
    add('CIwTexture',label,native.build_texture(512,512,(base/'label.bgra').read_bytes(),rec(g,'CIwTexture')[0xead6a4e9].body))
    material(label,label)
    # Static model origin in the WaW courtyard. X points into the playable area.
    def point(x,y,z):return (round(-1990-928+z*4.8),round(-22-634+y*4.8),round(-4610+2489-x*4.8))
    def vert(pos,uv,col):
        j=len(m.vertices)
        m.vertices.append(point(*pos));m.uvs.append(uv);m.uvs2.append((.5,.5))
        m.vertex_colours.append(col+(255,))
        return j
    # Keep the cabinet and its dispenser. Replace the donor's entire branded canopy.
    cache={}
    for j,(tri,submesh) in enumerate(zip(model.triangles,model.face_materials)):
        if 332<=j<=341:continue
        if submesh!=1 or max(model.vertices[i][1] for i in tri)>129:continue
        for i in tri:
            x,y,z=model.vertices[i]
            if i not in cache:
                shade=1 if z>=19 else .77
                cache[i]=vert((x,y,z),model.uvs[i],tuple(round(c*shade) for c in (197,244,206)))
        m.triangles.append(tuple(cache[i] for i in tri));m.face_materials.append(4)
    print('retained',len(cache))
    def face(pos,uv,col=(255,255,255)):
        ids=[vert(q,t,col) for q,t in zip(pos,uv)]
        for j in range(2,len(pos)):
            for tri in [(ids[0],ids[j-1],ids[j]),(ids[0],ids[j],ids[j-1])]:
                m.triangles.append(tri);m.face_materials.append(5)
    def block(x0,x1,y0,y1,z0,z1,col):
        solid=[(.525,.525)]*4
        for x in (x0,x1):face([(x,y0,z1),(x,y1,z1),(x,y1,z0),(x,y0,z0)],solid,col)
        for y in (y0,y1):face([(x0,y,z1),(x1,y,z1),(x1,y,z0),(x0,y,z0)],solid,col)
        face([(x1,y0,z0),(x0,y0,z0),(x0,y1,z0),(x1,y1,z0)],solid,col)
        face([(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)],solid,col)
    face([(-26,78,21),(25,78,21),(25,113,21),(-26,113,21)],[(.502,.996),(.998,.996),(.998,.502),(.502,.502)],(175,194,169))
    block(-39,39,117,155,-28,32,(210,220,200))
    block(-6,6,148,199,-10,4,(185,190,182))
    face([(-39,117,33),(39,117,33),(39,155,33),(-39,155,33)],[(0,.498),(.998,.498),(.998,.001),(.001,.001)],(213,219,194))
    for i in range(32):
        def disc(j,z):
            x=math.cos(j*math.pi/16);y=math.sin(j*math.pi/16)
            return (x*25,183+y*25,z),(.25+.246*x,.75-.246*y)
        a,u=disc(i,10);b,w=disc(i+1,10);c,_=disc(i,-3);d,_=disc(i+1,-3)
        face([(0,183,10),a,b],[(.25,.75),u,w])
        face([a,b,d,c],[(.525,.525)]*4)
    pristine=target.body
    target.body=native.build_model(m.vertices,m.uvs,m.triangles,mats,m.face_materials,flags=0x20000,uvs2=m.uvs2,colours=m.vertex_colours)
    mesh=bytearray(target.body)
    for at in native._blocks(mesh,native._TRIS):struct.pack_into('<H',mesh,at+8,0)
    assert pristine[2837:2841]==chunk(1)
    target.body=bytes(mesh[:-32])+pristine[2837:-20]+bytes(mesh[-28:])
    test=native.decode_model(target.body)
    print('new',len(test.vertices),len(test.triangles),len(target.body))
    assert len(test.triangles)==len(m.triangles)
    new=group.encode(g)
    diff=len(new)-len(v)
    assert new[11600000+diff:]==v[11600000:]
    table=cv.rows(raw);index,_,n,count,flags,_=next(r for r in table if r[1]==off)
    print('table',index,n,count,flags,off)
    assert n==count==len(v) and flags==512
    end=min([o for _,o,*r in table if o>off]+[len(raw)])
    block=lzma.compress(new,format=lzma.FORMAT_ALONE,filters=[dict(id=lzma.FILTER_LZMA1,dict_size=65536,lc=3,lp=0,pb=2,preset=3)])
    block=block[:5]+struct.pack('<Q',len(new))+block[13:]
    out=bytearray(raw[:off]+block+raw[end:])
    for pos,start,*_ in table:
        if start>off:struct.pack_into('<I',out,pos,start+len(out)-len(raw))
    struct.pack_into('<II',out,index+4,len(new),len(new))
    tmp=base/'level.tmp';tmp.write_bytes(out)
    test=derbh.Pack(tmp)
    for path in old.names():assert test.read(path)==(new if name==path else old.read(path))
    test.close();old.close()
    tmp.replace(dest/'data'/'_derriese.dz')
    script=script.replace(sha(raw),sha(out)).replace('11841320,"environment"',str(len(new))+',"environment"')
    script=script.replace('Four perks','Five perks')
    script=re.sub(r'\b116\d{5}\b',lambda m:str(int(m.group())+diff),script)
    (base/'challenge.h').write_text(script)
    print('map',sha(out),diff)
if __name__=='__main__':patch()
