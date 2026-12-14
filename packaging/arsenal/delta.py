"""Build copy/literal streams against the verified 1.5.0 archives."""
from pathlib import Path
import hashlib, json, os, re, struct, zlib

FILES = ["_main.dz","_derriese.dz","_nacht.dz","_verruckt.dz","_shinonuma.dz"]

def delta(source, target):
    # Sparse anchors keep memory proportional to roughly one entry per 256 B.
    anchor = re.compile(b'\x00.{23}', re.DOTALL)
    offsets = {m.group():m.start() for m in anchor.finditer(source)}
    out = bytearray(b'CZP1' + struct.pack('>I',len(target)))
    cursor = 0
    for m in anchor.finditer(target):
        i=m.start()
        if i<cursor: continue
        j=offsets.get(m.group())
        if j is None: continue
        start=i
        while i>cursor and j and source[j-1]==target[i-1]:
            i-=1
            j-=1
        n=start-i+24
        limit=min(len(target)-i,len(source)-j)
        for size in (65536,1024,32,1):
            while n+size<=limit and source[j+n:j+n+size]==target[i+n:i+n+size]:
                n+=size
        if n<64: continue
        if cursor<i:
            out.extend(struct.pack('>i',cursor-i))
            out.extend(target[cursor:i])
        out.extend(struct.pack('>II',n,j))
        cursor=i+n
    if cursor<len(target):
        out.extend(struct.pack('>i',cursor-len(target)))
        out.extend(target[cursor:])
    return out

if __name__=='__main__':
    base=Path(os.environ['CODZ_STOCK'])
    data=Path(os.environ['CODZ_SOURCE'])/'data'
    dest=Path(os.environ['CODZ_DELTA'])
    dest.mkdir(parents=True,exist_ok=True)
    manifest={}
    for f in FILES:
        original=(base/f).read_bytes()
        result=(data/f).read_bytes()
        patch=delta(original,result)
        (dest/(f+'.czp')).write_bytes(patch)
        print(f,len(patch),len(zlib.compress(patch)),flush=True)
        manifest[f]=[hashlib.sha256(b).hexdigest() for b in (original,result,patch)]
    (dest/'manifest.json').write_text(json.dumps(manifest,indent=2))
