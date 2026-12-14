"""Offline multiplayer compatibility tests for local Arsenal mobile builds."""
import subprocess as sp,sys,tempfile,zipfile,struct,hashlib
from pathlib import Path
v=Path(__file__).resolve().parent.parent
build=v/'mobile'/sys.argv[1]
src=build/'src/android'
pc=v.parents[3]/'outputs/Arsenal-One-Window-9'
apks=pc.with_name(pc.name+'-Android')
harness=(v/'check_browser.py').read_text().split("harness=r'''")[1].split("'''")[0]
for bits,place,abi in [(32,'arm32/native','armeabi-v7a'),(64,'arm64','arm64-v8a')]:
    with tempfile.TemporaryDirectory() as tmp:
        c=Path(tmp)/'parser.c'
        c.write_text('#define STOCK 0\n#define AR_ONLINE_MAP 3037181419u\n'+(src/place/'community.h').read_text().replace('#pragma once','')+'\n'+harness)
        sp.run(['C:/Program Files/LLVM/bin/clang.exe','-std=c17','-O2','-D_CRT_SECURE_NO_WARNINGS','parser.c','-o','parser.exe'],cwd=tmp,check=True)
        sp.run([Path(tmp)/'parser.exe'],cwd=tmp,check=True)
        print('ARM',bits,'room filters, stale selections and map handoff passed')
    if 'apk' in sys.argv:
        apk=apks/f'Arsenal-9-ARM{bits}.apk'
        with zipfile.ZipFile(apk) as a:
            binary=a.read(f'lib/{abi}/libcodz.so')
            assert binary== (build/str(bits)/'libcodz.so').read_bytes()
            assert binary[:4]==b'\x7fELF' and binary[4]==(2 if bits==64 else 1)
            assert struct.unpack_from('<H',binary,18)[0]==(183 if bits==64 else 40)
            for f in ['_main.dz','_derriese.dz']:
                assert a.read('assets/arsenal/'+f)==(pc/'data'/f).read_bytes()
            assert a.read('assets/arsenal/arsenal.pcm')==(v/'audio.res').read_bytes()[64:]
            assert not any(s.endswith(('online0.dat','.ipa','.p12','kiwi.decoded')) for s in a.namelist())
            assert 'android:debuggable="false"' in (build/str(bits)/'AndroidManifest.xml').read_text(encoding='utf8')
            print(abi,'ELF + both archives + sound bank match, SHA256',hashlib.sha256(apk.read_bytes()).hexdigest())
