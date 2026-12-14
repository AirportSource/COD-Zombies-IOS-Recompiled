"""Read an existing verified WaW iOS 1.5.0 import. Never overwrite game data."""
from pathlib import Path
import hashlib,sys,lzma,struct
EXPECTED={'_derriese.dz': '5d82b999474420ad4788dfd2898379692f25aa98502d68e1f7176ed855e35f76', '_derriese_full.dz': '303db70c8266683411172998f433293132f2fe8fe3f624594f62d1ac730bfa04', '_main.dz': '261632adae37f33fa167ef6e22a662a9fd304ffdeb59788db7afa058412e164e', '_nacht.dz': '3bcd8aade69cbb65518e8624d796aecf2719814d6f1b80f53ba81908b172ff1b', '_nacht_full.dz': '377f6cab4cf64d84f0a1363e002ba6bc4a7f5c1c2db3a78540b61d9468cf6996', '_shinonuma.dz': '54cea58e553413dbc33f458c647df25397d708810d2bfbf75fe3bc47e1289082', '_shinonuma_full.dz': '22ecda04a3afc7f5ae682736bce94cd657c1faff8b8921f3dd171ff81dfae63d', '_verruckt.dz': 'd96389f12abe3c566b5dc50ec1e4615a3c60ca55f57576eff64a9300a64c6d94', '_verruckt_full.dz': '6bfca495372b91ad98dd01d8a306ff09ea69829980d4128431eebd274f2449b1'}
def sha(data):
    return hashlib.sha256(data).hexdigest()

def verified(root):
    for name,digest in EXPECTED.items():
        p=root/name
        if sha(p.read_bytes())!=digest:
            raise ValueError('Unexpected 1.5.0 archive: '+name)
        yield p

def decode(p):
    data=p.read_bytes()
    if not data.startswith(b'DTRZ') or sha(data)!=EXPECTED[p.name]:
        raise ValueError('Unexpected archive')
    nf,nd=struct.unpack_from('<HH',data,4)
    pos=9
    names=[]
    for _ in range(nf+nd-1):
        end=data.index(b'\0',pos)
        names.append(data[pos:end].decode('latin1'))
        pos=end+1
    dirs=['']+names[nf:]
    index=[]
    for name in names[:nf]:
        d,=struct.unpack_from('<H',data,pos)
        pos+=2
        chunks=[]
        while True:
            c,=struct.unpack_from('<H',data,pos)
            pos+=2
            if c==65535:break
            chunks.append(c)
        index.append(((dirs[d]+'/'+name).strip('/').replace('\\','/').lower(),chunks))
    _,n=struct.unpack_from('<HH',data,pos)
    table=list(struct.iter_unpack('<IIIHH',data[pos+4:pos+4+16*n]))
    def fetch(c):
        off,_,size,flags,_=table[c]
        assert size<100_000_000 and flags==512 and data[off]==0x5d
        extent=min([r[0] for r in table if r[0]>off]+[len(data)])
        assert struct.unpack_from('<Q',data,off+5)[0]==size
        opts=dict(id=lzma.FILTER_LZMA1,dict_size=struct.unpack_from('<I',data,off+1)[0],lc=3,lp=0,pb=2)
        raw=lzma.LZMADecompressor(format=lzma.FORMAT_RAW,filters=[opts]).decompress(data[off+13:extent],max_length=size)
        assert len(raw)==size
        return raw
    return {name:b''.join(fetch(c) for c in chunks) for name,chunks in index}
