"""Assemble complete item/GUI catalogs in a private copy of the verified WaW archive."""
from utils import *
from convert_all import put,add
import convert as cv, lzma
from runner import base,data,prep
cache=base/'cache'
def icon(model,template):
    m=native.decode_model(model)
    # Draw the orthographic silhouette, supersampled; leave room for the HUD shadow.
    z0,z1=min(v[2] for v in m.vertices),max(v[2] for v in m.vertices)
    y0,y1=min(v[1] for v in m.vertices),max(v[1] for v in m.vertices)
    k=min(98/max(z1-z0,1),29/max(y1-y0,1))
    pts=[(4*(52-(z-(z0+z1)*.5)*k),4*(17-(y-(y0+y1)*.5)*k)) for x,y,z in m.vertices]
    pix=[bytearray(416) for _ in range(136)]
    for t in m.triangles:
        a,b,c=(pts[i] for i in t)
        for j in range(math.floor(min(a[1],b[1],c[1])),math.ceil(max(a[1],b[1],c[1]))):
            y=j+.5
            ends=[x0+(y-y0)*(x1-x0)/(y1-y0) for (x0,y0),(x1,y1) in ((a,b),(b,c),(c,a)) if min(y0,y1)<=y<max(y0,y1)]
            if len(ends)<2:continue
            l=max(0,round(min(ends)));u=min(416,round(max(ends)))
            if l<u:pix[j][l:u]=b'\1'*(u-l)
    cov=[[sum(sum(s[i:i+4]) for s in pix[j:j+4]) for i in range(0,416,4)] for j in range(0,136,4)]
    buf=bytearray(128*64*4)
    for j in range(1,33):
        for i in range(1,103):
            thick=cov[j][i]
            alpha=max(thick,.68*max(max(s[i-1:i+2]) for s in cov[j-1:j+2]))
            if alpha:
                val=round(232*thick/alpha)
                struct.pack_into('<4B',buf,(j*128+i)*4,val,val,val,round(218*alpha/16))
    return native.build_texture(128,64,buf,template)
def gui(ui,g,rows):
    texture=rec(ui,'CIwTexture')[0x2f66d01c].body
    mat=rec(ui,'CIwMaterial')[0x2f66d01c].body
    resource=rec(ui,'CIwGuiResource')[h('hud_guns')]
    b=bytearray(resource.body)
    assert uint(b,305)==24 and uint(b,953)==t
    icons=bytearray()
    for r in rows:
        name=r['slug'];key=h(name+'_hud')
        model=rec(g,'CIwModel')[h(r.get('parent_item',name)+'_display')].body
        file=cache/(sha(model)+'.ico.bin')
        if not file.exists():file.write_bytes(icon(model,texture))
        add(ui,'CIwTexture',key,file.read_bytes())
        add(ui,'CIwMaterial',key,mat.replace(chunk(0x2f66d01c),chunk(key)))
        z=b[949:1029]
        put(z,4,h(name))
        struct.pack_into('<II4H',z,45,key,key,0,0,104,34)
        icons+=z
    put(b,305,24+len(rows))
    b[1509:1509]=icons
    resource.body=bytes(b)
# name, X centre, half width, first Y to trim, first/last Z.
CLEAR={}
for aliases,bounds in [
    (('rpk','r115'),(0,1,38,-30,-28)),
    (('spas12','spas24'),(0,3,20,26,28)),
    (('bo_mp40','bo_burner'),(5,4,25,145,149)),
    (('mp5k','mp115'),(0,3,41,50,55)),
    (('m14','mnesia'),(0,2,28,17,18))]:
    for key in aliases:CLEAR[key]=bounds
def clear_bridge(g,slug):
    # Only the imported ADS mesh. Keep the block sizes, indices of all other
    # faces and skin seams intact. The 1/16 conversion closed the upper loop.
    obj=rec(g,'CIwModel')[h(slug+'_ads')]
    m=native.decode_model(obj.body)
    cx,sx,y0,z0,z1=CLEAR[slug]
    bridge={i for i,(x,y,z) in enumerate(m.vertices) if abs(x-cx)<=sx and y>=y0 and z0<=z<=z1}
    def covered(t):
        if slug in ('rpk','r115'):return all(i in bridge for i in t)
        return any(i in bridge for i in t)
    count=sum(covered(t) for t in m.triangles)
    assert 4<=count<=80,(slug,count)
    if slug in ('rpk','r115'):assert count=={'rpk':70,'r115':36}[slug]
    b=bytearray(obj.body)
    for pos in native._blocks(obj.body,native._TRIS):
        count=ushort(b,pos+6)
        assert count%3==0
        for k in range(pos+14,pos+14+count*2,6):
            t=struct.unpack_from('<HHH',b,k)
            if covered(t):struct.pack_into('<HHH',b,k,t[0],t[0],t[0])
    obj.body=bytes(b)
    check=native.decode_model(obj.body)
    assert check.triangles==[t for t in m.triangles if not covered(t)]
    print('Open ADS',slug,len(m.triangles)-len(check.triangles))
# Each gameplay profile owns its splash record. The original upgraded Colt
# stays intact and Mustang & Sally uses that baseline.
BLAST={'chinalake':600,'chinabeach':800,'bo_altgl':450}
def grenade_profile(g,item,slug):
    source=rec(g,'CIwEntSpec')
    projectile=bytearray(source[uint(item,88)].body)
    assert len(projectile)==105 and uint(projectile,9)==h('CProjectileSpec')
    assert uint(projectile,50)==h('CDeathActionSpawnSpec')
    splash=bytearray(source[uint(projectile,62)].body)
    assert len(splash)==87 and uint(splash,9)==h('CSplashEffectSpec')
    assert uint(splash,13)==1000 and uint(splash,17)==16384
    if slug=='mustang':return
    impact=h(slug+'_impact')
    entity=h(slug+'_projectile')
    put(splash,13,BLAST[slug])
    put(projectile,62,impact)
    add(g,'CIwEntSpec',impact,splash)
    add(g,'CIwEntSpec',entity,projectile)
    put(item,88,entity)
def link(g,r,spec,available):
    slug=r['slug'];kind=r['behaviour']
    src='thompson'
    if kind==1:src='colt45' if slug in ('bo_colt45','cz75','calamity','mustang') else 'g43'
    if kind in (4,5,15):src='shotgun'
    if slug in CLEAR:clear_bridge(g,slug)
    if kind==6:src='magnum'
    if kind==17:src='wunderwaffe'
    if slug in ('bo_raygun','bo_rayx2'):src='raygun'
    if slug in BLAST or slug=='mustang':src='colt45_upgrade'
    item=bytearray(rec(g,'CItemGun')[h(src)].body)
    assert item.endswith(src.encode()+b'\0') and len(item)==284+len(src)
    if src=='colt45_upgrade':
        grenade_profile(g,item,slug)
        r['splash']=BLAST.get(slug,1000)
        # Use the imported arm rig, not the Colt's second viewmodel override.
        put(item,8,0)
    if src=='shotgun':
        # WaW's multi-target query takes the four planes of a cone.
        # Full aperture in game turn units, converted to a half angle by WaW.
        assert uint(item,143)==113
        if kind==15:
            aperture=900
            assert uint(item,163)==8192
            put(item,163,1200*16)
            put(item,159,3200)
        else:
            aperture=2*round(174*(spec['m_accuracy.m_spreadMin']+spec['m_accuracy.m_spreadMax'])/2)
        put(item,143,aperture)
        r['aperture']=aperture
    up=r.get('upgrade')
    for off,s in [(0,'_asm'),(12,''),(16,''),(20,'_ads'),(24,'_ads'),(28,'_lod'),(32,'_lod'),(36,'_display')]:put(item,off,h(r.get('parent_item',slug)+s))
    for off in (44,48,52,56):put(item,off,0)
    put(item,60,h(up) if up in available else 0)
    for off,v in ((151,'m_clipSize'),(155,'m_ammoSize')):
        assert 0<=spec[v]<100000
        put(item,off,spec[v])
    # The WaW view offset belongs to the donor template, not the new mesh.
    for off in (203,207,211):put(item,off,0)
    item[137]=int(kind in (2,3,5,10))
    from tuning import adapt
    adapt(r,item)
    add(g,'CItemGun',h(slug),item[:283]+slug.encode('ascii')+b'\0')
    return src
def archive(changes):
    path=REF/'_main.dz'
    src=derbh.Pack(path);raw=path.read_bytes()
    assert sha(raw)==cv.WAW
    rows=sorted(cv.rows(raw),key=lambda r:r[1])
    buf=bytearray(raw[:rows[0][1]])
    edits={src._entries[name][0]:b for name,b in changes.items()}
    for j,(pos,off,n,m,f,aux) in enumerate(rows):
        end=rows[j+1][1] if j+1<len(rows) else len(raw)
        put(buf,pos,len(buf))
        if off not in edits:
            buf.extend(raw[off:end]);continue
        b=edits.pop(off)
        assert n==m and f==512
        cp=cache/(sha(b)+'.lzma')
        if not cp.exists():
            block=lzma.compress(b,format=lzma.FORMAT_ALONE,filters=[dict(id=lzma.FILTER_LZMA1,dict_size=65536,lc=3,lp=0,pb=2,preset=2)])
            cp.write_bytes(block[:5]+struct.pack('<Q',len(b))+block[13:])
        buf.extend(cp.read_bytes())
        struct.pack_into('<II',buf,pos+4,len(b),len(b))
    assert not edits
    temp=base/'new.tmp';temp.write_bytes(buf)
    out=derbh.Pack(temp)
    try:
        assert set(src.names())==set(out.names())
        for name in src.names():
            assert out.read(name)==(changes[name] if name in changes else src.read(name)),name
    finally:src.close();out.close()
    temp.replace(data/'_main.dz')
    return dict(sha256=sha(buf),bytes=len(buf),entries=len(rows))
def pack():
    prep()
    manifest=json.loads((cache/'manifest.json').read_text())
    rows=[r for r in json.loads((base/'catalog.json').read_text()) if r['kind']!='other']
    d=waw();g=group.parse(d[cv.PLAYER])
    uikey='ingame/ui/ui.group.bin';ui=group.parse(d[uikey])
    types={tb.class_hash:tb for tb in g.types()}
    # Shared dependencies are emitted once by the conversion stage, in catalog order.
    for r in rows:
        slug=r['slug'];b=(cache/(slug+'.assets')).read_bytes();i=0
        assert manifest[slug]['source']==r['source']
        while i<len(b):
            kind,key,length=struct.unpack_from('<III',b,i);i+=12
            tb=types[kind]
            tb.resources.append(group.Resource(tb.resources[0].name_hash,key,b[i:i+length]))
            i+=length
        assert i==len(b)
    if 'small' in sys.argv:rows=rows[:int(sys.argv[sys.argv.index('small')+1])]
    available={r['slug'] for r in rows}
    for r in rows:r['profile']=link(g,r,manifest[r['slug']]['spec'],available)
    from convert_all import source_items
    p,_=read_bo('hires')
    try:auxspec=source_items(group.parse(p.read('ingame/weapons/weapons_kino.group.bin')))
    finally:p.close()
    modes=[r for r in json.loads((base/'catalog.json').read_text()) if r.get('parent_item')]
    assert {m['slug'] for m in modes}=={'bo_master','bo_altgl'}
    for m in modes:
        spec=auxspec[m['source']]
        assert m['parent_item'] in available
        m['profile']=link(g,m,spec,available)
        m['clip'],m['spare']=spec['m_clipSize'],spec['m_ammoSize']
    print('registered',len(rows),'modes',modes,flush=True)
    if 'noui' not in sys.argv:gui(ui,g,rows+modes)
    from box_rules import one_window_box
    c,pool,stock=one_window_box(d['console.bin'],rows,include='nobox' not in sys.argv)
    print('pool',len(pool),len(b','.join(pool)),flush=True)
    from tuning import retime
    retime(g,rows)
    from sound_profiles import SFX,mark_reloads
    audio=mark_reloads(g,d[SFX])
    changes={'console.bin':c,cv.PLAYER:group.encode(g),uikey:group.encode(ui),SFX:audio}
    for key in (cv.PLAYER,uikey,SFX):
        new=group.parse(changes[key]);old=group.parse(d[key])
        assert group.encode(new)==changes[key]
        for ta,tb in zip(old.types(),new.types(),strict=True):
            assert ta.class_hash==tb.class_hash
            if len(ta.resources)<len(tb.resources):assert len({v.in_group_hash for v in tb.resources})==len(tb.resources)
            for a,b in zip(ta.resources,tb.resources):
                if key==uikey and a.in_group_hash==h('hud_guns'):continue
                assert a.body==b.body and a.in_group_hash==b.in_group_hash
    report=dict(items=rows,modes=modes,stock=len(stock),pool=[s.decode() for s in pool],archive=archive(changes))
    (base/'packed.json').write_text(json.dumps(report,indent=2))
    print(report['archive'])
if __name__=='__main__':pack()
