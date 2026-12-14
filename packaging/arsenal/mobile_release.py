"""Use the Arsenal conversion stage with the original release identities."""
import hashlib, os, sys
from pathlib import Path

lab=Path(os.environ['ARSENAL_WORK'])
v=lab.parent/'arsenal9'
source=Path(os.environ['CODZ_SOURCE'])/'data'
patches=Path(os.environ['CODZ_DELTA'])
sys.path[0:0]=[str(lab/'mobile'),str(lab)]

def read(f):return f.read_text(encoding="utf-8")
def put(f,s):f.write_text(s,encoding="utf-8")
def sub(t,a,b):
    if t.count(a)!=1:raise RuntimeError('Stale staging source: '+a[:80])
    return t.replace(a,b)
def replace(f,*pairs):
    s=read(f)
    for pair in pairs:s=sub(s,*pair)
    put(f,s)

def prepare(build):
    import mobile_java, network, runtime, android10, hub10, perk11, launchMobile11
    mobile_java.prepare(build)
    network.prepare(build)
    runtime.prepare(build)
    android10.extend(build)
    hub10.android(build)
    perk11.mobile(build)
    launchMobile11.mobile(build)
    j=build/'src/android/java'
    f=j/'SetupActivity.java'
    t=read(f)
    # No automatic import from an external APK test folder.
    t=t[:t.index('            File drop=getExternalFilesDir(null);')]+t[t.index('            final boolean valid=ok;'):]
    put(f,t)
    replace(f,('"Arsenal 10",Bitmap','"COD Zombies Recompiled",Bitmap'),
        ('if(mode==9){','if(mode==11){ReleaseUpdates.show(this);return;}\n        if(mode==9){'),
        ('row(box,new String[]{"Settings","Community Hub"},10,9);',
         'row(box,new String[]{"Settings","Community Hub","Updates"},10,9,11);'),
        ('"Select / View opens Settings. Choose the same map to join a room."',
         '"Arsenal"+ReleaseUpdates.installedLabel(this)+"   ·   Select / View opens Settings"'),
        ('        setContentView(sky);\n        busy=true;', '''        CommunityPanel.button(this,row,"Updates",()->ReleaseUpdates.show(this));
        setContentView(sky);
        ReleaseUpdates.start(this);
        busy=true;'''))
    f=j/'ChallengeActivity.java'
    t=read(f).replace('"one-window"','"arsenal"').replace("Could not prepare One Window.","Could not prepare Arsenal.")
    t=sub(t,hashlib.sha256((v/'audio.res').read_bytes()[64:]).hexdigest(),read(patches/'audio.sha256').strip())
    t=sub(t,'''            try(java.io.InputStream in=getAssets().open("arsenal/"+names[i])){
                java.nio.file.Files.copy(in,tmp.toPath(),java.nio.file.StandardCopyOption.REPLACE_EXISTING);
            }''','''            boolean audio=names[i].endsWith(".pcm");
            try(java.io.InputStream in=getAssets().open("arsenal/"+(audio?"bank.cza":names[i]+".czp"))){
                if(audio)ArsenalData.sound(in,tmp);
                else ArsenalData.map(new File(source,names[i]),in,tmp);
            }''')
    t=sub(t,'        new File(dir,"complete.v1").createNewFile();','''        ArsenalData.migrate(source,dir);
        new File(dir,"complete.v1").createNewFile();''')
    put(f,t)

def assets(archive):
    for name in ['mk-hud.png','mk-use.png']:
        archive.write(lab/name,'assets/arsenal/'+name)
    for name in ['_main.dz.czp','_nacht.dz.czp','_verruckt.dz.czp','_shinonuma.dz.czp','_derriese.dz.czp','bank.cza']:
        archive.write(patches/name,'assets/arsenal/'+name)
