"""Private first-person material bindings for upgraded items."""
import struct
import numpy as np
from utils import group, h, native, rec, tab

# Main diffuse atlas of each upgraded rig in the converted catalogue.
# The separate optic housing, glass, effects and decal slots stay unpainted.
ATLAS = dict(zip("""
mustang hades ak74u2 aug50m3 predator g16 epc h115 typhoid mnesia
bo_burner mp115 mpllf tokyo raid cobra chinabeach skullcrusher calamity
g115 spas24 phantom lamentation r115 bo_rayx2 zeuscannon bo_awful lazarus
""".split(), [
    0xf2f12357,0x2adefd94,0x5c50a955,0x45aafc2e,0xa254d47f,
    0x614e35b8,0xd2f2aba1,0x01523e1a,0x5eaf13bd,0x7e8841e7,
    0xd82e5de8,0xe7e2b69d,0x281a3fba,0xe7e2b69d,0x5dda08db,
    0x7dcbc299,0x884b56ef,0xe9fd62ea,0x4fb86ad9,0x4c18d219,
    0x4c18d219,0x3e9c98b9,0xa45992bd,0x7a1a1fa8,0x1a297e93,
    0x553b57ee,0xe43e126b,0xc8627e82], strict=True))

def finish(body):
    """Tint PVRTC endpoints in place on a copy, preserving alpha and modulation."""
    data=bytearray(body)
    levels,w,hgt=struct.unpack_from('<III',data,35)
    assert data[23]==33 and 1<=levels<=12
    offset=95
    for level,size in enumerate(struct.unpack_from(f'<{levels}I',data,47)):
        nx,ny=max(2,w>>level+2),max(2,hgt>>level+2)
        assert size==nx*ny*8
        words=np.frombuffer(data,dtype='<u2',offset=offset,count=size//2).reshape(-1,4)
        offset+=size
        by,bx=np.indices((ny,nx))
        index=native._pvrtc_index(bx,by,nx,ny)
        u,v=(bx+.5)*np.pi*8/nx,(by+.5)*np.pi*8/ny
        wave=np.cos(u+1.6*np.sin(v))+np.sin(v+1.3*np.cos(u))
        vein=np.exp(-5*np.sin(3*wave)**2)*min(1,nx/48)
        for col in (2,3):
            block=words[index,col]
            luma=((block>>10&31)*.27+(block>>5&31)*.58+(block&31)*.15)
            tone=luma*1.14+2.2+vein*(5+.32*luma)
            def channel(value):
                return np.clip(np.rint(value),0,31).astype('<u2')
            out=0x8000|(channel(tone*.84-4*vein)<<10)|(channel(tone)<<5)|channel(tone*1.12+4*vein)
            if col==2:out=(out&0xfffe)|(block&1)
            words[index,col]=np.where(block&0x8000,out,block)
    return bytes(data)

def apply(g):
    textures=rec(g,'CIwTexture')
    materials=rec(g,'CIwMaterial')
    created={}
    def add(kind,key,body):
        if key in created:
            return key
        table=tab(g,kind)
        assert key not in rec(g,kind)
        table.resources.append(group.Resource(table.resources[0].name_hash,key,body))
        created[key]=True
        return key
    for name,atlas in ATLAS.items():
        key=h(f'pap_blue_{atlas:x}')
        if key not in created:
            add('CIwTexture',key,finish(textures[atlas].body))
        for suffix in ('','_ads'):
            model=rec(g,'CIwModel')[h(name+suffix)]
            m=native.decode_model(model.body)
            n=max(m.face_materials)+1
            buf=bytearray(model.body)
            for slot,old in enumerate(struct.unpack_from(f'<{n}I',buf,-4*n)):
                mat=native.decode_material(materials[old].body)
                if mat.textures[0]!=atlas:continue
                mat.textures[0]=key
                mk=add('CIwMaterial',h(f'pap_m_{old:x}'),native.encode_material(mat))
                struct.pack_into('<I',buf,4*(slot-n),mk)
            assert buf!=model.body,(name,suffix)
            model.body=bytes(buf)
