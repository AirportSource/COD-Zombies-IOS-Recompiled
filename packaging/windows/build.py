"""Build the Windows installer from source using the reviewed offline tool bundle.
Usage: python build.py <external-inputs-directory> <empty-output-directory>
Never ships the user's IPA, generated translations, profiles or local settings.
"""
from pathlib import Path
import hashlib, json, os, subprocess, sys, zipfile

HERE = Path(__file__).resolve().parent
SRC = HERE.parents[1] / 'src/windows'
TOOLS = Path(sys.argv[1]).resolve()
OUT = Path(sys.argv[2]).resolve()
LLVM = Path(os.environ.get('LLVM_BIN', 'C:/Program Files/LLVM/bin'))
CSC = Path(os.environ['SystemRoot'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
VERSION = '0.3.21'
PLAYER = 'Player-' + VERSION + '-airfield.exe'
SETUP = 'COD-Zombies-Recompiled-Windows-x64.exe'
SESSION = 'dbf532bab82f975e04fdcf97f8cf3ebf26b375977200e67eeaa423c47708fcc5'
BUNDLE = '4f6407ee3cd243863c5f1f52e6203bf9100b622ed5d3bce9c282d25bd1a34654'

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def out(name, text):
    (OUT/name).write_text(text, encoding='utf-8')

def run(*cmd, cwd=OUT):
    subprocess.run(cmd, check=True, cwd=cwd)

SDK='1.0.4370.26'
def webview():
    from urllib.request import urlopen
    import io
    package=f'https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/{SDK}/microsoft.web.webview2.{SDK}.nupkg'
    with urlopen(package,timeout=40) as response:
        data=response.read()
    if hashlib.sha256(data).hexdigest()!='1c0dacac84b70109b3fd42f90c53a0ba942abc3a87590d7a4e0ccd86e4a06cf4':
        raise ValueError('WebView2 SDK digest mismatch')
    dlls=['Microsoft.Web.WebView2.Core.dll','Microsoft.Web.WebView2.WinForms.dll']
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        for lib in dlls:(OUT/lib).write_bytes(archive.read('lib/net462/'+lib))
        (OUT/'WebView2Loader.dll').write_bytes(archive.read('runtimes/win-x64/native/WebView2Loader.dll'))
        for name in ['LICENSE.txt','NOTICE.txt']:(OUT/('WebView2-'+name)).write_bytes(archive.read(name))
    return ['/reference:'+lib for lib in dlls]+['/resource:'+lib+','+lib for lib in dlls+['WebView2Loader.dll']]

def sign(file):
    import re
    thumb=os.environ.get('CODZ_SIGN_THUMBPRINT','').strip()
    if not thumb:
        if '--require-signing' in sys.argv:
            raise RuntimeError('No code-signing certificate selected for a trusted release')
        print('Local build only. Authenticode certificate not configured.')
        return
    if not re.fullmatch('[a-fA-F0-9]{40}',thumb):raise ValueError('Invalid certificate thumbprint')
    sdk=Path(os.environ['ProgramFiles(x86)'])/'Windows Kits/10/bin'
    tool=sorted(sdk.glob('*/x64/signtool.exe'))[-1]
    run(tool,'sign','/sha1',thumb,'/fd','SHA256','/tr','http://timestamp.digicert.com','/td','SHA256',file)
    run(tool,'verify','/pa','/all','/tw',file)

def notices():
    with zipfile.ZipFile(OUT/'Notices.zip','w',zipfile.ZIP_DEFLATED) as archive:
        archive.writestr('NOTICE.txt',f"""Call of Duty Zombies Recompiled {VERSION} / Windows x64
Independent compatibility project. Game and trademarks belong to their respective owners.
No game license is provided. Use your own lawful copy. Do not redistribute imported or generated files.
Platform adapters based on aurelioochoa/codwawzpc (MPL-2.0) with local modifications.
CPU translation based on sp00nznet/iparecomp (MIT).
S3E, audio, socket and DNS-SD adaptations based on Producdevity/cod-boz-port (MIT).
PVRTDecompress (Imagination Technologies, MIT), LZMA SDK (Igor Pavlov, public domain).
CPython 3.12.10, Capstone 5.0.6 and LLVM 23.1.4 are bundled for offline compilation.
""")
        for path in sorted(SRC.rglob('*')):
            if path.is_file() and (path.suffix in {'.c','.cpp','.inc','.h','.md'} or path.name=='LICENSE'):
                archive.write(path,'source/'+path.relative_to(SRC).as_posix())
        for path in (HERE.parents[1]/'licenses').glob('*.txt'):
            archive.write(path,path.name)
        for family in ('rubikdirt','barlowcondensed'):
            archive.write(TOOLS/'theme'/family/'OFL.txt','fonts/'+family+'/OFL.txt')
        with zipfile.ZipFile(TOOLS/'Tools.zip') as tools:
            for name in ['LICENSE.txt','llvm-LICENSE.txt','capstone/LICENSE.TXT']:
                archive.writestr('tools/'+name,tools.read(name))
        archive.write(TOOLS/'theme/title_cache.py','source/title_cache.py')
        archive.write(OUT/'session_config.h','source/session_config.h')
        for name in ['Setup.cs','Community.cs','Updates.cs']:archive.write(HERE/name,'source/'+name)
        archive.write(SRC.parent/'hub/events.h','source/hub/events.h')
        archive.write(SRC.parent/'hub/reporter.h','source/hub/reporter.h')
        archive.write(SRC.parent/'coop/challenge_lan.h','source/coop/challenge_lan.h')
        archive.write(SRC.parent/'coop/one_window.h','source/coop/one_window.h')
        archive.write(SRC.parent/'coop/interpolation.h','source/coop/interpolation.h')
        archive.write(SRC.parent/'coop/aim_motion.h','source/coop/aim_motion.h')
        for name in ['LICENSE.txt','NOTICE.txt']:archive.write(OUT/('WebView2-'+name),'webview2/'+name)

def build():
    if sha(TOOLS/'Tools.zip')!=BUNDLE:
        raise ValueError('Offline compiler bundle does not match the reviewed manifest')
    if OUT.exists() and any(OUT.iterdir()):
        raise FileExistsError('Use a clean output directory')
    OUT.mkdir(parents=True,exist_ok=True)
    theme=TOOLS/'theme'
    out('session_config.h',f'#define CODZ_SESSION_SHA256 "{SESSION}"\n#define CODZ_SESSION_SIZE 25572864u\n')
    sys.path.insert(0,str(HERE.parent/'arsenal'))
    from windows_release import host,engine,lab,bank
    from delta import FILES
    cache='arsenal-'+VERSION
    patches=Path(os.environ['CODZ_DELTA'])
    manifest=json.loads((patches/'manifest.json').read_text())
    for name in FILES:
        if sha(patches/(name+'.czp'))!=manifest[name][2]:
            raise ValueError('Modified map patch '+name)
    player=host(cache).replace('RegisterClassA(&wc);', 'wc.hIcon=(HICON)LoadImageW(NULL,L"game.ico",IMAGE_ICON,0,0,LR_LOADFROMFILE|LR_DEFAULTSIZE); RegisterClassA(&wc);')
    out('host.c',player)
    # host.c includes challenge.h from its own directory before ARSENAL_WORK.
    import one_window_rules
    out('challenge.h',one_window_rules.apply((lab/'challenge.h').read_text(encoding='utf-8')))
    out('engine.c',engine())
    run(sys.executable,'-B','title_cache.py',cwd=theme)
    art=HERE.parent/'art/airfield.png'
    out('night.rc',f'701 RCDATA "{art.as_posix()}"\n702 RCDATA "title-alpha.bin"\n703 RCDATA "barlowcondensed/BarlowCondensed-SemiBold.ttf"\n')
    run(LLVM/'llvm-rc.exe','/fo',OUT/'night.res',OUT/'night.rc',cwd=theme)
    run(LLVM/'clang.exe','-std=c++17','-DNDEBUG','-O2','-c',SRC/'pvrtc.cpp','-o','pvrtc.obj')
    run(LLVM/'clang.exe','-std=c17','-fms-extensions','-D_CRT_SECURE_NO_WARNINGS','-fno-strict-aliasing',
        '-I',OUT,'-I',lab,'-I',bank,'-I',SRC,'-O2','-Wl,/subsystem:windows,/entry:mainCRTStartup',
        'host.c','engine.c',SRC/'third_party/lzma/LzmaDec.c','pvrtc.obj','night.res',bank/'audio.res','-o',PLAYER)
    sign(PLAYER)
    flags=webview()
    notices()
    checks={PLAYER:sha(OUT/PLAYER)}
    with zipfile.ZipFile(TOOLS/'Tools.zip') as tools:
        for name,(_,digest) in json.loads(tools.read('manifest.json')).items():
            if name=='kiwi':
                name='kiwi.decoded'
                digest='749e8eb760419ae64c01f8d709d94f96e1b844c3e98cb963c49a7c91fca6cf6d'
            checks['data\\'+name]=digest
    template=(HERE/'Setup.cs').read_text(encoding='utf-8')
    for name in FILES:
        if checks['data\\'+name]!=manifest[name][0]:raise ValueError('Unexpected base '+name)
    template=template.replace('@ARSENAL_FOLDER@',cache).replace('@MAP_NAMES@',json.dumps(FILES)[1:-1])
    template=template.replace('@MAP_HASHES@',json.dumps([manifest[n][1] for n in FILES])[1:-1])
    out('Installer.cs',template.replace('@PLAYER@',PLAYER).replace('@REQUIRED@',json.dumps(list(checks))[1:-1])
        .replace('@EXPECTED@',json.dumps(list(checks.values()))[1:-1]).replace('@SESSION_SHA256@',SESSION))
    out('Community.cs',(HERE/'Community.cs').read_text(encoding='utf-8').replace('@LOADER_SHA256@',sha(OUT/'WebView2Loader.dll')))
    run(CSC,'/reference:System.Web.Extensions.dll','/reference:System.Security.dll',*flags,'/target:winexe','/nologo','/optimize+','/platform:x64','/reference:System.IO.Compression.dll',
        '/win32icon:'+str(TOOLS/'ZedBridge.ico'),'/resource:'+str(art)+',airfield',
        '/resource:'+str(theme/'rubikdirt/RubikDirt-Regular.ttf')+',titlefont',
        '/resource:'+str(theme/'barlowcondensed/BarlowCondensed-SemiBold.ttf')+',bodyfont',
        '/resource:'+str(TOOLS/'Tools.zip')+',tools','/resource:Notices.zip,notices',
        *['/resource:'+str(patches/(name+'.czp'))+',patch.'+name for name in FILES],
        '/resource:'+PLAYER+',player','/out:'+SETUP,'Installer.cs','Community.cs',HERE/'Updates.cs')
    sign(SETUP)
    if (OUT/SETUP).stat().st_size>256*1024*1024:raise ValueError('Exceeds stable updater limit')
    hashes={SETUP:sha(OUT/SETUP),PLAYER:sha(OUT/PLAYER),'session.dll':SESSION}
    out('hashes.json',json.dumps(hashes,indent=2))
    print(hashes)

if __name__=='__main__':
    build()
