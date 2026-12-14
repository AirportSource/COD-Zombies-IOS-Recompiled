from base10 import *
import tempfile,wave
stage=x/'mobile'/sys.argv[1]/'src/android'
proof=root/'outputs/Arsenal-10-Checks/Launcher-and-perks'
song=Path.home()/'Desktop/black ops assets/sounds/music/perksacola/mulekick.wav'
with wave.open(str(song),'rb') as wav:
    samples=[(a+b)//2 for a,b in struct.iter_unpack('<hh',wav.readframes(wav.getnframes()))]
hdr=read(x/'mk-song.h')
pcm=list(map(int,hdr[hdr.index('{')+1:hdr.index('}')].strip().rstrip(',').split(',')))
assert samples==pcm
for parent in ['arm32/native','arm64']:
    assert read(stage/parent/'mk-song.h')==hdr
source=read(x/'run.c')
mixer=source[source.index('static int mk_chime('):source.index('static int mk_perks(void);')]
for audio in ['arm32/native/audio.c','arm64/sound.inc']:
    assert mixer.strip() in read(stage/audio)
with tempfile.TemporaryDirectory(dir=x) as tmp:
    save(Path(tmp)/'sound.c','#include <stdatomic.h>\n#include <stdint.h>\n#include <assert.h>\n#include "mk-song.h"\nstatic atomic_int mk_voice;\n'+mixer+r'''
int main(void){
   unsigned clocks[]={44100,48000};
   for(unsigned k=0;k<2;k++){
      unsigned hz=clocks[k],n=sizeof(mk_song)/sizeof(*mk_song);
      unsigned duration=(unsigned)(((uint64_t)n*hz+44099)/44100);
      for(int pass=0;pass<2;pass++){
         assert(mk_chime(hz)==0);atomic_store(&mk_voice,1);
         for(unsigned i=0;i<duration;i++)assert(mk_chime(hz)==mk_song[(uint64_t)i*44100/hz]*3/5);
         for(int i=0;i<1024;i++)assert(!mk_chime(hz));
      }
   }
}
''')
    sp.run(['C:/Program Files/LLVM/bin/clang.exe','-O1','-std=c17','-I',str(x),'sound.c','-o','sound.exe'],cwd=tmp,check=True)
    sp.run([Path(tmp)/'sound.exe'],cwd=tmp,timeout=8,check=True)
print('All three mixers match the supplied jingle. Replay and termination passed at 44.1 and 48 kHz.',len(samples),'input frames.')
for n in names:
    f=x/'tests'/n/('stock.log' if n in names[:3] else 'walkcheck.log')
    lines=read(f).splitlines()
    assert sum(a=='MK purchase 10500 -> 6500' for a in lines)==1
    if n=='verruckt':
        assert any('ids=0 1 2 3 count=4 owned=1 state=7' in a for a in lines)
    if n in names[:3]:
        assert any('CABINET front=338 side=0 prompt=1' in a for a in lines)
        assert any('owned=1 state=7' in a for a in lines)
    else:
        f=next(a for a in lines if a.startswith('WALK 375 '))
        assert 290<=int(f.split('front=')[1].split(' ')[0])<500
    print(n,'single charge and cabinet checks passed')
