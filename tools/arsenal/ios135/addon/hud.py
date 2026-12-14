"""Build a native HUD sprite from the imported display mesh at loadout scale."""
from utils import *
def make_icon(model,template):
    m=native.decode_model(model)
    size=4
    points=[((52-z*.26)*size,(14-y*.26)*size) for x,y,z in m.vertices]
    w,hgt=128,64
    hits=set()
    for tri in m.triangles:
        a,b,c=(points[i] for i in tri)
        def edge(q,r,x,y):return (r[0]-q[0])*(y-q[1])-(r[1]-q[1])*(x-q[0])
        if abs(edge(a,b,*c))<.01:continue
        for x in range(math.floor(min(a[0],b[0],c[0])),math.ceil(max(a[0],b[0],c[0]))):
            for y in range(math.floor(min(a[1],b[1],c[1])),math.ceil(max(a[1],b[1],c[1]))):
                s=[edge(q,r,x+.5,y+.5) for q,r in ((a,b),(b,c),(c,a))]
                if min(s)>=0 or max(s)<=0:hits.add((x,y))
    cov=collections.Counter((x//size,y//size) for x,y in hits)
    buf=bytearray()
    for j in range(hgt):
        for i in range(w):
            thick=cov[i,j]
            shadow=max(cov[i+di,j+dj] for di in (-1,0,1) for dj in (-1,0,1))
            alpha=max(thick,shadow*.68)
            val=round(232*thick/alpha) if alpha else 0
            buf+=bytes([val,val,val,round(218*alpha/(size*size))])
    return native.build_texture(w,hgt,buf,template)
def install(ui,g,model,add):
    key=h('galil_hud')
    texture=rec(ui,'CIwTexture')[0x2f66d01c].body
    add(ui,'CIwTexture',key,make_icon(rec(g,'CIwModel')[model].body,texture))
    material=rec(ui,'CIwMaterial')[0x2f66d01c].body.replace(chunk(0x2f66d01c),chunk(key))
    add(ui,'CIwMaterial',key,material)
    resource=rec(ui,'CIwGuiResource')[h('hud_guns')]
    b=bytearray(resource.body)
    assert uint(b,305)==24 and uint(b,953)==t
    icon=b[949:1029]
    struct.pack_into('<I',icon,4,gal)
    struct.pack_into('<II4H',icon,45,key,key,0,0,104,34)
    struct.pack_into('<I',b,305,25)
    b[1509:1509]=icon
    resource.body=bytes(b)
