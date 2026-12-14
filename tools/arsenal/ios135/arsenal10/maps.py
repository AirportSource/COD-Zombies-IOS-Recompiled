from geom import *
from box_rules import eligible,BEAR_RULES
import convert as cv,lzma
# centre at floor level; last two values = outward normal.
spots=[(-10924,0,-3230,1,0),(8746,491,1720,1,0),(3000,1858,1593,0,1),(-2374,-22,-4610,1,0)]
targets=[0xccbc6806,0x4bf58045,0x91086570]
def archive(path,changes):
 src=derbh.Pack(path);raw=path.read_bytes()
 rows=sorted(cv.rows(raw),key=lambda r:r[1])
 buf=bytearray(raw[:rows[0][1]])
 edits={src._entries[name][0]:b for name,b in changes.items()}
 for j,(pos,off,n,m,f,aux) in enumerate(rows):
    end=rows[j+1][1] if j+1<len(rows) else len(raw)
    struct.pack_into('<I',buf,pos,len(buf))
    if off not in edits:
        buf.extend(raw[off:end]);continue
    b=edits.pop(off)
    assert n==m and f==512
    block=lzma.compress(b,format=lzma.FORMAT_ALONE,filters=[dict(id=lzma.FILTER_LZMA1,dict_size=65536,lc=3,lp=0,pb=2,preset=3)])
    buf.extend(block[:5]+struct.pack('<Q',len(b))+block[13:])
    struct.pack_into('<II',buf,pos+4,len(b),len(b))
 assert not edits
 temp=x/'new.tmp';temp.write_bytes(buf)
 out=derbh.Pack(temp)
 try:
    assert set(src.names())==set(out.names())
    for name in src.names():
        assert out.read(name)==(changes[name] if name in changes else src.read(name)),name
 finally:src.close();out.close()
 temp.replace(data/path.name)
def main():
 b=derbh.Pack(REF/'_main.dz').read('console.bin')
 rows=json.loads(read(v/'packed.json'))['items']
 bonus=[r['slug'].encode('ascii') for r in rows if eligible(r)]
 console=bytearray(b)
 for n in names[:4]:
    key=f'MysteryWeapons{n.capitalize()}\0'.encode()
    off=console.index(key)+len(key);end=console.index(0,off)
    stock=bytes(console[off:end]).split(b',')
    at=stock.index(b'fg42')
    pool=stock[:at]+bonus+stock[at:]
    assert len(set(pool))==len(pool) and all(t not in pool for t in (b'humangun',b'bo_wunder'))
    console[off:end]=b','.join(pool)
    print(n,len(stock),'+',len(bonus),'=',len(pool))
 c=bytes(console)
 archive(src/'data/_main.dz',{'console.bin':c})
 offsets=[]
 for k,(old,new) in BEAR_RULES.items():
    i=c.index(k)+len(k);assert uint(c,i)==old
    offsets.append((i,new))
 save(x/'rules.json',json.dumps([len(c),offsets]))
def perk_vertex(a,v):
 # The imported cabinet uses a separate branded header. Preserve its mesh
 # indices and materials, folding the header into the rim of the dispenser.
 if a<453:return v
 u,y,w=v
 if a<477 or 501<=a<505:
    return (-2918+round((u+2918)*.77),-656+(562 if y<0 else 617),-2121+round((w+2121)*.86))
 if a<501:return (u,y-117,w)
 return (u,y-117,w)
def move_der():
 g=env('derriese',src/'data')
 target=rec(g,'CIwModel')[0x18b4cb2d]
 b=bytearray(target.body);m=native.decode_model(b)
 i=native._blocks(b,native._VERTS)[0]
 n=ushort(b,i+6)
 assert n==ushort(b,i+10)==729
 new=spots[3]
 for a in range(134,n):
    newv=perk_vertex(a,m.vertices[a])
    for axis,shift in enumerate((new[0]+1990,new[1]+22,new[2]+4610)):
        at=i+14+2*(axis*n+a)
        struct.pack_into('<h',b,at,newv[axis]+shift)
 target.body=bytes(b)
 check=native.decode_model(target.body)
 assert check.vertices[:134]==m.vertices[:134]
 path='levels/derriese/environment/environment.group.bin'
 sign=rec(g,'CIwTexture')[h('mk_sign')]
 sign.body=native.build_texture(512,512,(x/'sign.bgra').read_bytes(),sign.body)
 enc=group.encode(g)
 assert len(enc)==12947572 and enc[12000000:]==derbh.Pack(src/'data/_derriese.dz').read(path)[12000000:]
 archive(src/'data/_derriese.dz',{path:enc})
def cabinet(j):
 n=names[j];g=env(n);old=env('derriese',src/'data')
 for typ,keys in [('CIwTexture',[0x904a672e,h('mk_sign')]),('CIwMaterial',[h('mk_cabinet'),h('mk_sign')])]:
    for k in keys:
        assert k not in rec(g,typ)
        tab(g,typ).resources.append(group.Resource(None,k,rec(old,typ)[k].body))
 sign=rec(g,'CIwTexture')[h('mk_sign')]
 sign.body=native.build_texture(512,512,(x/'sign.bgra').read_bytes(),sign.body)
 donor=native.decode_model(rec(old,'CIwModel')[0x18b4cb2d].body)
 target=rec(g,'CIwModel')[targets[j]]
 b=target.body;assert uint(b)==0x40000
 ox,oy,oz=refs(g).get(targets[j],[(0,0,0)])[0]
 m=native.decode_model(b);orig=len(m.vertices);mapping={}
 nm=max(m.face_materials)+1
 assert uint(b,len(b)-4-4*nm)==nm
 mats=list(struct.unpack(f'<{nm}I',b[-nm*4:]))+[h('mk_cabinet'),h('mk_sign')]
 cx,cy,cz,nx,nz=spots[j];cx-=ox;cy-=oy;cz-=oz
 for tri,idx in zip(donor.triangles,donor.face_materials):
    if idx<4:continue
    for a in tri:
        if a in mapping:continue
        mapping[a]=len(m.vertices)
        u,y,w=perk_vertex(a,donor.vertices[a])
        u+=2918;y+=656;w+=2121
        m.vertices.append((cx+nx*u-nz*w,cy+y,cz+nz*u+nx*w))
        m.uvs.append(donor.uvs[a]);m.uvs2 and m.uvs2.append(donor.uvs2[a]);m.vertex_colours.append(donor.vertex_colours[a])
    m.triangles.append(tuple(mapping[a] for a in tri));m.face_materials.append(nm+idx-4)
 mesh=bytearray(native.build_model(m.vertices,m.uvs,m.triangles,mats,m.face_materials,flags=0x20000,uvs2=m.uvs2,colours=m.vertex_colours))
 for at in native._blocks(mesh,native._TRIS):struct.pack_into('<H',mesh,at+8,0)
 from sector import sector
 target.body=sector(b,m,mesh,orig,nm,j)
 test=native.decode_model(target.body)
 assert len(test.triangles)==len(m.triangles) and test.vertices==m.vertices
 print(n,orig,len(m.vertices),tuple((min(a),max(a)) for a in zip(*m.vertices[orig:])))
 enc=group.encode(g);assert group.encode(group.parse(enc))==enc
 archive(REF/f'_{n}.dz',{f'levels/{n}/environment/environment.group.bin':enc})
if __name__=='__main__':
 copy()
 if len(sys.argv)==1 or 'main' in sys.argv:main()
 if len(sys.argv)==1 or '3' in sys.argv:move_der()
 for j in range(3):
    if len(sys.argv)==1 or str(j) in sys.argv:cabinet(j)
