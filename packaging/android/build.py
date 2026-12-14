"""Build the two import-only APKs in an isolated tree. See the project build notes."""
from pathlib import Path
import shutil,sys,os,zipfile,subprocess as sp,json,hashlib
from xml.etree import ElementTree as ET
repo=Path(__file__).resolve().parents[2]
root=Path(sys.argv[1]).resolve()
build=Path(sys.argv[2]).resolve()
out=Path(sys.argv[3]).resolve()
version='0.3.19'
code=18
if build.exists() and any(build.iterdir()):raise RuntimeError('Use an empty build folder')
if not os.environ.get('ZED_LOCAL_PASS'):raise RuntimeError('Existing signing key required')
key=Path.home()/'.android/codzrecompiled/codzrecompiled.p12'
if not key.is_file():raise RuntimeError('Existing signing key required')
out.mkdir(exist_ok=True,parents=True)
z=root/'work/zedbridge'
tools=root/'work/toolchain'
java=next(tools.glob('jdk/*/bin/java.exe'))
bt=next(tools.glob('build-tools/*/aapt2.exe')).parent
platform=next(tools.glob('platform/*/android.jar'))
ndk=next(tools.glob('ndk/*/NOTICE')).parent
bin=ndk/'toolchains/llvm/prebuilt/windows-x86_64/bin'
src=build/'src/android'
a=src/'arm32'
arm=src/'arm64'
def copy(f,target):
    target.parent.mkdir(exist_ok=True,parents=True)
    shutil.copyfile(f,target)
for sub in ['native','android','third_party','tools']:
    shutil.copytree(root/'outputs/CODZombies-NativeARM32'/sub,a/sub,ignore=shutil.ignore_patterns('__pycache__','*.apk','*.zip'))
origin=root/'outputs/CODZombies-ARM64'
for f in origin.iterdir():
    if f.suffix in ('.h','.inc','.c','.cpp'):copy(f,arm/f.name)
for sub in ['third_party','import64']:
    shutil.copytree(origin/sub,arm/sub,ignore=shutil.ignore_patterns('__pycache__','*.apk','*.zip'))
for sub in ['hub','coop','android']:
    shutil.copytree(repo/'src'/sub,build/'src'/sub,dirs_exist_ok=True)
with (a/'native/network.c').open('a',encoding='utf-8') as socket_source:
    socket_source.write('''
#define CODZ_RTT_COUNT S3E_SOCKET_SLOT_COUNT
#define CODZ_RTT_LIVE(i) (g_socket_slots[i].in_use&&!g_socket_slots[i].connect_pending&&g_socket_slots[i].type!=S3E_SOCKET_UDP&&!g_socket_slots[i].room_listener&&g_socket_slots[i].rx&&g_socket_slots[i].tx)
#define CODZ_RTT_FD(i) g_socket_slots[i].fd
#include "../../service_rtt.h"
''')
sys.path.insert(0,str(a/'tools'))
import build as arm32
sys.path.insert(0,str(repo/'packaging/arsenal'))
from mobile_release import prepare, assets, v, source, read, put, sub, replace
prepare(build)
def run(*args):sp.run(list(map(str,args)),cwd=work,check=True)
def write(name,s):(work/name).write_text(s,encoding='utf-8')
def read(f):return f.read_text(encoding='utf-8')
def build64():
    args=['--target=aarch64-linux-android26','-O2','-DCODZ_IMPORT_ARM64=1','-DCODZ_IMPORT_RELEASE=1','-DNDEBUG','-ffile-prefix-map='+str(root)+'=.', '-ffile-prefix-map='+root.as_posix()+'=.', '-fPIC','-fno-strict-aliasing','-fvisibility=hidden','-ffunction-sections','-I',arm,'-I',root/'outputs/CODZombies-PC','-Wno-misleading-indentation']
    objs=[]
    for f in [arm/'host64.c',arm/'import64/entry.c',arm/'import64/enter.S',arm/'jni64.c',arm/'coop64.c',arm/'third_party/lzma/LzmaDec.c',arm/'pvrtc.cpp']:
        obj=work/(f.stem+'.o')
        objs.append(obj)
        cpp=f.suffix=='.cpp'
        flags=['-std=c++17'] if cpp else [] if f.suffix=='.S' else ['-std=gnu17','-Werror=implicit-function-declaration']
        run(bin/('clang++.exe' if cpp else 'clang.exe'),*args,*flags,'-c',f,'-o',obj)
    run(bin/'clang++.exe',args[0],'-shared','-o','libcodz.so',*objs,'-static-libstdc++','-Wl,--gc-sections,-z,max-page-size=16384,-z,noexecstack,--no-undefined','-lEGL','-lGLESv1_CM','-landroid','-laaudio','-llog','-lm')
def package(bits):
    is64=bits==64
    package='io.airportsource.codzrecompiled'+('.arm64' if is64 else '')
    apk=out/f'COD-Zombies-Recompiled-Android-ARM{bits}.apk'
    manifest=ET.parse(a/'android/AndroidManifest.xml')
    xml=manifest.getroot()
    ns='http://schemas.android.com/apk/res/android'
    ET.register_namespace('android',ns)
    attr='{'+ns+'}'
    xml.set('package',package)
    xml.set(attr+'versionName',version);xml.set(attr+'versionCode',str(code))
    xml.insert(0,ET.Element('uses-permission',{attr+'name':'android.permission.REQUEST_INSTALL_PACKAGES'}))
    app=xml.find('application')
    app.set(attr+'label','COD Zombies Recompiled'+(' 64' if is64 else ''))
    app.set(attr+'debuggable','false')
    prefix='org.codex.codz.nativearm32.'
    activity=app.find('activity')
    activity.set(attr+'name',prefix+'SetupActivity')
    # NativeGameActivity tears down its process on exit. Keep setup alive.
    app.append(ET.Element('activity',{**activity.attrib,attr+'name':prefix+'NativeGameActivity',attr+'process':':base',attr+'exported':'false'}))
    app.append(ET.Element('activity',{**activity.attrib,attr+'name':prefix+'ChallengeActivity',attr+'process':':challenge',attr+'exported':'false'}))
    app.append(ET.Element('receiver',{attr+'name':prefix+'ReleaseUpdates',attr+'exported':'false'}))
    manifest.write(work/'AndroidManifest.xml',encoding='unicode')
    for f in [a/'android/GamepadInput.java',a/'android/ScreenLayout.java',*(src/'java').glob('*.java')]:
        s=read(f)
        if is64:
            s=s.replace('ANDROID ARM32','ANDROID ARM64').replace('CODZ ARM32','CODZ ARM64')
            if f.name=='NativeGameActivity.java':s=s.replace('int result=nativeStart(', 'if(!GameImport.ready(new File(getFilesDir(),"ios150")))throw new IOException("Import your original IPA first.");\n                    int result=nativeStart(')
        write(f.name,s.replace('See boot.log','Restart the app to try again'))
    m=json.loads(read(z/'pc/manifest.json'))
    write('GameImport.java',read(z/'android/GameImport.java').replace('@NAMES@',json.dumps(list(m))[1:-1]).replace('@SIZES@',','.join(str(d[0]) for d in m.values())).replace('@HASHES@',json.dumps([d[1] for d in m.values()])[1:-1]))
    write('GameImport.java',read(work/'GameImport.java').replace('private static String output(', 'static final int FILE_COUNT=NAMES.length;\n    static String output('))
    for d in ('classes','dex'):(work/d).mkdir()
    run(java.with_name('javac.exe'),'-encoding','UTF-8','--release','8','-classpath',platform,'-d','classes',*work.glob('*.java'))
    run(java,'-cp',bt/'lib/d8.jar','com.android.tools.r8.D8','--lib',platform,'--min-api','26','--output','dex',*(work/'classes').rglob('*.class'))
    copy(repo/'packaging/android/ic_launcher.xml',work/'res/mipmap-anydpi-v26/ic_launcher.xml')
    run(bt/'aapt2.exe','compile','--dir','res','-o','resources.zip')
    run(bt/'aapt2.exe','link','-I',platform,'--manifest','AndroidManifest.xml','-R','resources.zip','-o','unsigned.apk')
    if is64:build64()
    else:arm32.build(tools,work,shared=True)
    run(bin/'llvm-strip.exe','--strip-unneeded','libcodz.so')
    raw=(work/'libcodz.so').read_bytes()
    assert raw[:5]==b'\x7fELF'+bytes([2 if is64 else 1]) and b'Java_org_codex_codz_nativearm32_HubReporter_poll' in raw
    abi='arm64-v8a' if is64 else 'armeabi-v7a'
    with zipfile.ZipFile(work/'unsigned.apk','a',zipfile.ZIP_DEFLATED) as dest:
        assets(dest)
        dest.write(repo/'packaging/art/airfield.png','assets/theme/airfield.png')
        for f,name in [('rubikdirt/RubikDirt-Regular.ttf','title.ttf'),('barlowcondensed/BarlowCondensed-SemiBold.ttf','body.ttf')]:
            dest.write(z/'theme'/f,'assets/theme/'+name)
        for family in ('rubikdirt','barlowcondensed'):dest.write(z/'theme'/family/'OFL.txt','assets/notices/fonts/'+family+'/OFL.txt')
        dest.write(work/'dex/classes.dex','classes.dex')
        dest.write(work/'libcodz.so','lib/'+abi+'/libcodz.so')
        base=arm if is64 else a
        for f in (base/'third_party').rglob('*'):
            if f.is_file() and (is64 or f.name.startswith(('LICENSE','NOTICE','README'))):
                dest.write(f,'assets/notices/source/'+f.relative_to(base).as_posix())
        files=[*arm.glob('*.inc'),*arm.glob('*.h'),arm/'host64.c',arm/'coop64.c',arm/'jni64.c',arm/'pvrtc.cpp',arm/'import64/entry.c',arm/'import64/enter.S',arm/'import64/translate.inc'] if is64 else [a/'native'/n for n in ('room_lan.inc','room.inc','room_wire.inc','lan.inc','decompress.c','camera.c','widescreen.c','gamepad.c','sprint.c','sprint.h','motion.h','gameplay.h','round_recovery.h','remote_pose.h','bridge.S','community.h','public_flow.inc','coop.c','online_play.inc')]
        for f in files:
            if f.name not in ('mk-song.h','mk-ui.h'):
                dest.write(f,'assets/notices/source/'+f.relative_to(base).as_posix())
        for f in [src/'service_rtt.h',src/'service_status.h',src.parent/'coop/scene.h']:
            dest.write(f,'assets/notices/source/'+f.name)
        for f in [src/'hub_jni.h',src/'sprint_release.h',src.parent/'hub/events.h']:dest.write(f,'assets/notices/source/'+f.name)
        dest.write(src.parent/'coop/one_window.h','assets/notices/source/coop/one_window.h')
        dest.write(src.parent/'coop/aim_motion.h','assets/notices/source/coop/aim_motion.h')
        dest.write(src/'aim_input.inc','assets/notices/source/android/aim_input.inc')
        if is64:dest.write(arm/'import64/aim_bridge.inc','assets/notices/source/android/arm64/import64/aim_bridge.inc')
        dest.write(src/'challenge_decoder.h','assets/notices/source/android/challenge_decoder.h')
        dest.write(src/'challenge_flow.inc','assets/notices/source/android/challenge_flow.inc')
        dest.write(src.parent/'coop/challenge_lan.h','assets/notices/source/coop/challenge_lan.h')
        dest.write(src.parent/'coop/interpolation.h','assets/notices/source/coop/interpolation.h')
        dest.write(src.parent/'hub/reporter.h','assets/notices/source/hub/reporter.h')
        for name in ('NOTICE','NOTICE.toolchain'):dest.write(ndk/name,'assets/notices/android-ndk/'+name)
        dest.writestr('assets/notices/Recompiled.txt','Independent compatibility software. Use your own lawful copy. MPL 2.0 files with local changes are provided in assets/notices/source/.')
    run(bt/'zipalign.exe','-f','4','unsigned.apk','aligned.apk')
    run(java,'-jar',bt/'lib/apksigner.jar','sign','--ks',key,'--ks-pass','env:ZED_LOCAL_PASS','--v4-signing-enabled','false','--out',apk,'aligned.apk')
    run(java,'-jar',bt/'lib/apksigner.jar','verify',apk)
    if apk.stat().st_size>64*1024*1024:raise ValueError('Too large for the 0.3.13 updater')
    with zipfile.ZipFile(apk) as arc:
        assert not any(n.lower().endswith(('.ipa','.dz','.decoded','.obj','.o','.save','.jks','.p12','.jpg')) or 'assets/game/' in n for n in arc.namelist())
    print(apk.name,apk.stat().st_size,hashlib.sha256(apk.read_bytes()).hexdigest(),flush=True)
for bits in (64,32):
    work=build/str(bits);work.mkdir()
    package(bits)
