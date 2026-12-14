from common import *
import zipfile,tempfile
build=x/'mobile'/sys.argv[1]
srca=build/'src/android'
apks=dest.with_name(dest.name+'-Android')
harness=read(v/'check_browser.py').split("harness=r'''")[1].split("'''")[0]
harness=harness.replace('int main(void){','static int check(void){').replace('==911915992u','==ar_native()').replace('pub.rows[1].map==3','pub.rows[1].map==ar_slot()')
harness+=r'''
int main(void){
    for(int i=0;i<5;i++){
        ar_scene=i;
        assert(!check());
        unsigned a=ar_wire();
        const char *lan=ar_lan();
        assert(ar_slot()==(i==4?3:i));
        for(int j=0;j<5;j++)if(i!=j){
            ar_scene=j;
            PublicRoom r;unsigned char row[MATCH_SIZE]={0};
            make(row,33,a,9,2);
            assert(!public_parse(&r,row));
            assert(strcmp(lan,ar_lan()));
        }
    }
    return 0;
}'''
def parser(hdr):
 with tempfile.TemporaryDirectory(dir=x) as tmp:
    c=Path(tmp)/'parser.c'
    save(c,'#define STOCK 0\n'+read(x/'scene.h').replace('#pragma once','')+'\nint ar_scene;\n'+hdr.replace('#pragma once','')+'\n'+harness)
    sp.run(['C:/Program Files/LLVM/bin/clang.exe','-std=c17','-O2','-D_CRT_SECURE_NO_WARNINGS','parser.c','-o','parser.exe'],cwd=tmp,check=True)
    sp.run([Path(tmp)/'parser.exe'],cwd=tmp,check=True,timeout=10)
run=read(x/'run.c')
parser(run[run.index('#define AR_ONLINE_MAP '):run.index('#define CODZ_PUBLIC')])
assert 'VK_NEXT' not in run and 'taps[VK_F8]' not in run and 'VK_PRIOR' not in run
assert not any(k in (dest/'Arsenal.exe').read_bytes() for k in (b'AR_PAIR',b'AR_BUY',b'AR_TURN'))
for f,g in [('scene.h','scene.h'),('challenge.h','one_window.h')]:assert read(x/f)==read(srca.parent/'coop'/g)
for bits,place,abi in [(32,'arm32/native','armeabi-v7a'),(64,'arm64','arm64-v8a')]:
 parser('#define AR_ONLINE_MAP ar_wire()\n'+read(srca/place/'community.h'))
 print('ARM',bits,'room filters, stale selections and map handoff passed')
 if 'apk' not in sys.argv:continue
 apk=apks/f'Arsenal-10-ARM{bits}.apk'
 with zipfile.ZipFile(apk) as a:
    binary=a.read(f'lib/{abi}/libcodz.so')
    assert binary==(build/str(bits)/'libcodz.so').read_bytes()
    assert binary[:4]==b'\x7fELF' and binary[4]==(2 if bits==64 else 1)
    assert struct.unpack_from('<H',binary,18)[0]==(183 if bits==64 else 40)
    for f in ['_main.dz']+[f'_{s}.dz' for s in names[:4]]:
        assert a.read('assets/arsenal/'+f)==(data/f).read_bytes()
    assert a.read('assets/arsenal/arsenal.pcm')==(v/'audio.res').read_bytes()[64:]
    assert not any(s.endswith(('online0.dat','.ipa','.p12','kiwi.decoded')) for s in a.namelist())
    assert 'android:debuggable="false"' in read(build/str(bits)/'AndroidManifest.xml')
    print(abi,'ELF, five archives and sound bank match',sha(apk.read_bytes()))
p=derbh.Pack(data/'_main.dz');c=p.read('console.bin');p.close()
p=derbh.Pack(REF/'_main.dz');original=p.read('console.bin');p.close()
bonus=[r['slug'].encode('ascii') for r in json.loads(read(v/'packed.json'))['items'] if eligible(r)]
for n in names[:4]:
 k=f'MysteryWeapons{n.capitalize()}\0'.encode()
 i=c.index(k)+len(k);end=c.index(0,i)
 pool=c[i:end].split(b',')
 assert len(pool)==len(set(pool)) and all(g in pool for g in bonus)
 c=c[:i]+b','.join(a for a in pool if a not in bonus)+c[end:]
 if n=='derriese':continue
 d1=env(n);d2=env(n,data)
 assert all(r.body==rec(d2,'CIwModel')[k].body for k,r in rec(d1,'CIwModel').items() if k!=targets[names.index(n)])
 def other(g):
    return [(t.class_hash,r.in_group_hash,r.body) for t in g.types() if t.class_hash not in (h('CIwTexture'),h('CIwMaterial'),h('CIwModel')) for r in t.resources]
 assert other(d1)==other(d2)
assert c==original
print('All console changes limited to four pools. Render-only edits verified.')
