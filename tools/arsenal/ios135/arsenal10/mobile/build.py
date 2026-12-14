"""Generate private ARM builds without modifying the stock checkout or its signing key."""
from pathlib import Path
import sys,os,hashlib,shutil,subprocess as sp,secrets
mobile=Path(__file__).resolve().parent
v=mobile.parent.parent/'arsenal9'
sys.path.insert(0,str(mobile.parent))
workspace=v.parents[3]
repo=workspace/'work/zedbridge/repository'
out=workspace/'outputs/Arsenal-10-Android'
source=workspace/'outputs/Arsenal-10/data'
assert (source/'_main.dz').exists()
revision=next(i for i in range(1,1000) if not (mobile/f'b{i}').exists())
where=mobile/f'b{revision}'
print('Build',revision,flush=True)
def read(f):return f.read_text(encoding='utf8')
def put(f,t):f.write_text(t,encoding='utf8')
def sub(t,a,b):
    if t.count(a)!=1:raise RuntimeError((a,t.count(a)))
    return t.replace(a,b)
def replace(f,*pairs):
    t=read(f)
    for a,b in pairs:t=sub(t,a,b)
    put(f,t)
def mod(build):
    import mobile_java,network
    mobile_java.prepare(build)
    network.prepare(build)
    if (mobile/'runtime.py').is_file():
        import runtime
        runtime.prepare(build)
        import android10
        android10.extend(build)
        import hub10
        hub10.android(build)
        import perk11
        perk11.mobile(build)
        import launchMobile11
        launchMobile11.mobile(build)
def assets(archive):
    for icon in ['mk-hud.png','mk-use.png']:archive.write(mobile.parent/icon,'assets/arsenal/'+icon)
    for name in ['_main.dz','_derriese.dz','_nacht.dz','_verruckt.dz','_shinonuma.dz']:
        archive.write(source/name,'assets/arsenal/'+name)
    archive.writestr('assets/arsenal/arsenal.pcm',(v/'audio.res').read_bytes()[64:])
def main():
    keydir=Path.home()/'.android'/'arsenal-local'
    keydir.mkdir(parents=True,exist_ok=True)
    key=keydir/'local.p12'
    keyfile=keydir/'local.secret'
    # DPAPI user-only storage for the separate local build key.
    if not keyfile.exists():
        assert not key.exists()
        os.environ['ZED_LOCAL_PASS']=secrets.token_hex(20)
        sp.run(['pwsh.exe','-NoProfile','-Command',r'$env:ZED_LOCAL_PASS | ConvertTo-SecureString -AsPlainText -Force | ConvertFrom-SecureString | Set-Content -LiteralPath "$HOME\.android\arsenal-local\local.secret"'],check=True)
    else:
        os.environ['ZED_LOCAL_PASS']=sp.check_output(['pwsh.exe','-NoProfile','-Command',r'$s=Get-Content -LiteralPath "$HOME\.android\arsenal-local\local.secret" | ConvertTo-SecureString; [System.Net.NetworkCredential]::new("",$s).Password'],text=True).strip()
    if not key.exists():
        kt=next((workspace/'work/toolchain').glob('jdk/*/bin/keytool.exe'))
        sp.run([kt,'-genkeypair','-keystore',key,'-storetype','PKCS12','-storepass:env','ZED_LOCAL_PASS','-alias','arsenal','-keyalg','RSA','-keysize','3072','-validity','6000','-dname','CN=Arsenal Local Test'],check=True)
    f=repo/'packaging/android/build.py'
    t=read(f)
    t=sub(t,"key=Path.home()/'.android/codzrecompiled/codzrecompiled.p12'","key=localkey")
    t=sub(t,"version='0.3.13'\ncode=12","version='10.0-local'\ncode="+str(100+revision))
    t=sub(t,"sys.path.insert(0,str(a/'tools'))","modify(build)\nsys.path.insert(0,str(a/'tools'))")
    t=sub(t,"'io.airportsource.codzrecompiled'+('.arm64' if is64 else '')","'io.airportsource.arsenal9.arm'+str(bits)")
    t=sub(t,"'COD Zombies Recompiled'+(' 64' if is64 else '')","'Arsenal 10 · '+str(bits)")
    t=sub(t,"'COD-Zombies-Recompiled-Android-ARM{bits}.apk'","'Arsenal-10-ARM{bits}.apk'")
    t=sub(t,"        dest.write(repo/'packaging/art/airfield.png'","        arsenal_assets(dest)\n        dest.write(repo/'packaging/art/airfield.png'")
    t=sub(t,"xml.insert(0,ET.Element('uses-permission',{attr+'name':'android.permission.REQUEST_INSTALL_PACKAGES'}))",'')
    t=sub(t,"assert not any(n.lower().endswith","assert not any(not n.startswith('assets/arsenal/') and n.lower().endswith")
    t=sub(t,"        dest.write(src.parent/'coop/one_window.h'","        dest.write(src.parent/'coop/scene.h','assets/notices/source/coop/scene.h')\n        dest.write(src.parent/'coop/one_window.h'")
    t=sub(t,'for bits in (64,32):','for bits in selected:')
    if os.environ.get("AR_DIAGNOSTIC")=='1':
        t=t.replace("attr+'debuggable','false'","attr+'debuggable','true'").replace("'-DCODZ_IMPORT_RELEASE=1',","")
    choose=tuple(int(i) for i in sys.argv[1:]) or (64,32)
    sys.argv=[str(f),str(workspace),str(where),str(out)]
    exec(compile(t,str(f),'exec'),{'__file__':str(f),'localkey':key,'modify':mod,'arsenal_assets':assets,'selected':choose})
if __name__=='__main__':main()
