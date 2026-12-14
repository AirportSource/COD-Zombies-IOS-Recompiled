"""Fit the stereo bank in the v0.3.13 Android updater's 64 MiB limit.

Each 64-frame block stores its own peak and nine-bit signed samples.
Identical channels and silent blocks are stored once. No timing changes.
"""
import hashlib, os, struct
from pathlib import Path
import numpy as np

def encode(bank, output):
    frames=np.frombuffer(bank,'<i2').reshape(-1,2)
    samples=np.pad(frames,((0,-len(frames)%64),(0,0))).reshape(-1,64,2)
    digest=hashlib.sha256()
    error=energy=0.0
    with output.open("wb") as stream:
        stream.write(b"CZA1"+struct.pack(">I",len(frames)))
        for i in range(0,len(samples),4096):
            part=samples[i:i+4096].astype(np.int32)
            peak=np.max(np.abs(part),axis=(1,2))
            stereo=np.any(part[:,:,0]!=part[:,:,1],axis=1)
            scale=np.maximum(peak,1)[:,None,None]
            q=np.rint(part*255.0/scale).astype(np.int32)
            restored=np.sign(q)*((np.abs(q)*scale+127)//255)
            digest.update(restored.reshape(-1,2)[:len(frames)-i*64].astype('<i2').tobytes())
            error+=np.square(part-restored,dtype=np.float64).sum()
            energy+=np.square(part,dtype=np.float64).sum()
            flat=q.transpose(0,2,1).reshape(len(q),16,8)
            packed=np.empty((len(q),16,9),'u1')
            packed[:,:,0]=np.packbits(flat<0,axis=2,bitorder="little")[:,:,0]
            packed[:,:,1:]=np.abs(flat)
            raw=packed.reshape(len(q),144)
            for n,p in enumerate(peak):
                if p>=32768:raise ValueError("Unsupported peak")
                stream.write(struct.pack(">H",int(p)|(32768 if stereo[n] else 0)))
                if p:stream.write(raw[n,:144 if stereo[n] else 72])
    print(len(frames),'frames',output.stat().st_size,'bytes',round(10*np.log10(energy/error),2),'dB SNR')
    return digest.hexdigest()

if __name__=="__main__":
    v=Path(os.environ['ARSENAL_WORK']).parent/'arsenal9'
    dest=Path(os.environ['CODZ_DELTA'])
    digest=encode((v/'audio.res').read_bytes()[64:],dest/'bank.cza')
    (dest/'audio.sha256').write_text(digest)
