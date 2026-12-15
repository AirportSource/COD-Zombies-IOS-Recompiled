"""Use the Arsenal conversion stage with the original release identities."""
import hashlib, os, sys
from launcher import mobile_profile
import lobbies
import mobile_account
import weapon_speed
import viewmodel
import box_draw
import developer_items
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

def movement(native):
    for arm64,unit in [(False,'arm32/native/gamepad.c'),(True,'arm64/pad.inc')]:
        load,state,local,frame,header=(
            ('rd','st','local_controls','static void pad_frame(void){','../aim_input.inc') if arm64 else
            ('read32','state','localControls','void codz_pad_frame(void){','../../aim_input.inc'))
        f=native/unit
        t=sub(read(f),'ingame,playing,network;} Player;', 'ingame,playing,network,paused;} Player;')
        t=sub(t,'result.ingame=1;',f'result.ingame=1;result.paused={load}({state}+0x10)==1;')
        t=sub(t,frame,f'#define AIM_READ {load}\n#include "{header}"\n#undef AIM_READ\n'+frame)
        t=sub(t,'    pose_tick(&pose,',f'''    stick_camera={local}&&in.active?p.controller:0;
    if(!{local}||{load}(p.local+0xf0)!=2)aim_motion=(AimMotion){{0}};
    int freeze=p.paused&&p.local&&pose.player==p.local;
    if(!freeze)pose_tick(&pose,''')
        t=sub(t,'    codz_remote_frame(&pose,','    if(!freeze)codz_remote_frame(&pose,')
        t=sub(t,f'if({load}(p.local+0xf0)==2)action(5);',f'if(!freeze&&{load}(p.local+0xf0)==2)action(5);')
        # ADS scaling is applied once to the raw local axes, before collision.
        t=sub(t,'movement(in.lx*ar_speed(),-in.ly*ar_speed());',
              f'if({load}(p.local+0xf0)==2)movement(in.lx,-in.ly);else movement(in.lx*ar_speed(),-in.ly*ar_speed());')
        if arm64:
            t=sub(t,'4096.f*pose.speed/fmaxf(1.f,hypotf(x,y))',
                  '4096.f*(pose.player&&rd(pose.player+0xf0)==2?1.f:pose.speed)/fmaxf(1.f,hypotf(x,y))')
        put(f,t)
    # 19 engine callbacks, WorldScale and six extension entries exceed the
    # original 24 slots. The two tables and bounds check must stay in sync.
    replace(native/'arm64/import64/translate.inc',
            ('static u32 *origins[24];','enum { ORIGIN_CAPACITY=32 };\nstatic u32 *origins[ORIGIN_CAPACITY];'),
            ('static u32 origin_pc[24];','static u32 origin_pc[ORIGIN_CAPACITY];'),
            ('if(origin_count>=24)return 0;','if(origin_count>=ORIGIN_CAPACITY)return 0;'))
    replace(native/'arm64/import64/entry.c',('int codz_run(const char *image){',
            '#include "aim_bridge.inc"\nint codz_run(const char *image){'),
            ('    if(!hook(0x13014c,','''    if(!hook(0x1e8b68,&original_move_event,move_event,"stick input")||
       !hook(0x207c88,&original_move_world,move_world,"local motion")||
       !hook(0x1e8cac,&original_move_tilt,move_tilt,"controller look")||
       !hook(0x13014c,'''))
    arm=native/'arm32/native'
    put(arm/'bridge.S',read(arm/'bridge.S')+'\n'+read(arm/'aim_bridge.S'))
    replace(arm/'camera.c',('    eye[0]=axes[0]=0xe51ff004;', '''    extern void codz_move_event(void),codz_move_world(void),codz_move_tilt(void);
    uint32_t *event=(void*)0x1e8b68,*world=(void*)0x207c88,*tilt=(void*)0x1e8cac;
    if(event[0]!=0xe92d40f0||event[1]!=0xe1a05001||
       world[0]!=0xe5981038||world[1]!=0xe59d2048||
       tilt[0]!=0xe92d40f0||tilt[1]!=0xe1a04000)return 0;
    event[0]=world[0]=tilt[0]=0xe51ff004;
    event[1]=(uintptr_t)codz_move_event;world[1]=(uintptr_t)codz_move_world;
    tilt[1]=(uintptr_t)codz_move_tilt;
    eye[0]=axes[0]=0xe51ff004;'''))

def prepare(build):
    import mobile_java, network, runtime, android10, hub10, perk11, launchMobile11
    mobile_java.prepare(build)
    network.prepare(build)
    runtime.prepare(build)
    android10.extend(build)
    import one_window_rules
    f=build/'src/coop/one_window.h'
    put(f,one_window_rules.apply(read(f)))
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
        ('if(mode==9){','if(mode==0){startActivity(new Intent(this,NativeGameActivity.class));return;}\n        if(mode==9){'),
        ('row(box,new String[]{"Play Solo","Host Online"},1,6);',
         'row(box,new String[]{"Base Game","Play Solo","Host Online"},0,1,6);'),
        ('if(mode==9){','if(mode==11){ReleaseUpdates.show(this);return;}\n        if(mode==9){'),
        ('row(box,new String[]{"Settings","Community Hub"},10,9);',
         'row(box,new String[]{"Settings","Community Hub","Updates"},10,9,11);'),
        ('"Select / View opens Settings. Choose the same map to join a room."',
         '"COD Zombies Recompiled"+ReleaseUpdates.installedLabel(this)+"   ·   Select / View opens Settings"'),
        ('        setContentView(sky);\n        busy=true;', '''        CommunityPanel.button(this,row,"Updates",()->ReleaseUpdates.show(this));
        setContentView(sky);
        ReleaseUpdates.start(this);
        busy=true;'''))
    replace(j/'NativeGameActivity.java',
        ('Only Arsenal 10 rooms on the selected map are shown.','Showing rooms for the selected map.'),
        ('Arsenal setup failed.','Game setup failed.'),
        ('startManual,changeAccount,reconnect;', 'startManual,changeAccount,reconnect,createAccount;\n    private volatile boolean registering;'),
        ('private void profileAction(int action){','private void profileAction(int action){\n        registering=action==4;'),
        ('changeAccount=btn(actions,"Sign in / Register",v->profileAction(1));',
         '''changeAccount=btn(actions,"Sign in",v->profileAction(1));
            createAccount=btn(actions,"Create account",v->profileAction(4));'''),
        ('changeAccount.setEnabled(true);','changeAccount.setEnabled(true);createAccount.setEnabled(true);'),
        ('String entryTitle=challenge==4&&flags!=1?', '''String entryTitle=challenge==4&&registering?
              (flags==1?"New password (6–12 characters)":"New Online name (6–12 characters)"):
              challenge==4&&flags!=1?'''))
    game=j/'NativeGameActivity.java'
    put(game,read(game).replace('changeAccount.setEnabled(false);','changeAccount.setEnabled(false);createAccount.setEnabled(false);'))
    native=build/'src/android'
    movement(native)
    flow=native/'challenge_flow.inc'
    put(flow,mobile_profile(read(flow)).replace('Arsenal could not','The game could not'))
    for folder,unit in [('arm32/native','coop.c'),('arm64','coop64.c')]:
        replace(native/folder/unit,
                ('cmd==32&&challenge_mode==4&&map>=1&&map<=3','cmd==32&&challenge_mode==4&&map>=1&&map<=4'),
                ('Arsenal connection lost.','Connection lost.'),('No Arsenal host found.','No host found.'))
        f=native/folder/unit
        gfx=native/folder/('graphics.inc' if folder=='arm64' else 'texture.cpp')
        put(gfx,viewmodel.graphics(read(gfx)))
        put(f,viewmodel.apply(weapon_speed.even(read(f)), mobile=True))
        replace(native/folder/'public_flow.inc',
                ('void codz_public_result(uint32_t command){','void codz_public_result(uint32_t command){\n    if(!challenge_mode&&!pub.phase)return;'),
                ('int codz_public_stop_host(uint32_t command){','int codz_public_stop_host(uint32_t command){\n    if(!challenge_mode&&!pub.phase)return 0;'))
    # NativeGameActivity loads the original archives. Leave its map IDs intact.
    replace(native/'arm32/native/coop.c',('for(u32 p=0x1c8b90;', 'if(challenge_mode)for(u32 p=0x1c8b90;'))
    entry=native/'arm64/import64/entry.c'
    t=sub(read(entry),'static Block ar1,ar2;','extern int challenge_mode;\nstatic Block ar1,ar2;')
    arm32=native/'arm32/native/coop.c'
    put(arm32,box_draw.mobile32(read(arm32)))
    t=box_draw.mobile64(t)
    put(entry,t.replace('if(c->r[0]==ar_native())','if(challenge_mode&&c->r[0]==ar_native())'))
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
    lobbies.mobile(native)
    multiplayer_update(native)
    mobile_account.mobile(build)
    developer_items.mobile(native, v)


def multiplayer_update(native):
    java = native/'java'
    replace(java/'SetupActivity.java', ('private void startMode(int mode){',
        'private void startMode(int mode){\n        if(ReleaseUpdates.multiplayerMode(mode)&&!ReleaseUpdates.requireMultiplayer(this))return;'))
    replace(java/'NativeGameActivity.java',
        ('    private native int nativeStart(', '''    private java.util.concurrent.Future<Boolean> multiplayerVersion;
    private native void nativeMultiplayer(boolean allowed);
    private native int nativeStart('''),
        ('        if(!onlySettings&&challenge!=2&&challenge!=3)hubReporter=new HubReporter(this);',
         '''        multiplayerVersion=ReleaseUpdates.start(this,this::nativeMultiplayer);
        if(!onlySettings&&challenge!=2&&challenge!=3)hubReporter=new HubReporter(this);'''),
        ('    private void openFromPanel(int mode){',
         '    private void openFromPanel(int mode){\n        if(ReleaseUpdates.multiplayerMode(mode)&&!ReleaseUpdates.requireMultiplayer(this))return;'),
        ('        btn(inet,"Server Browser",v->{', '        btn(inet,"Server Browser",v->{\n            if(!ReleaseUpdates.requireMultiplayer(this))return;'),
        ('            boolean web=net==0,host=role.getSelectedItemPosition()==0;',
         '            if(!ReleaseUpdates.requireMultiplayer(this))return;\n            boolean web=net==0,host=role.getSelectedItemPosition()==0;'),
        ('v->{panel.dismiss();enableDiscovery();nativeCoop(9,',
         'v->{if(!ReleaseUpdates.requireMultiplayer(this))return;panel.dismiss();enableDiscovery();nativeCoop(9,'),
        ('                    File runtime=runtimeDirectory();', '''                    if(ReleaseUpdates.multiplayerMode(challenge)&&!multiplayerVersion.get()){
                        runOnUiThread(()->leaveChallenge(ReleaseUpdates.multiplayerMessage()));
                        return;
                    }
                    File runtime=runtimeDirectory();'''))
    for folder, jni, sockets, lan in (
        ('arm32/native','android_jni.c','network.c','static u32 lan_call(u32 index,u32 a,u32 b,u32 c,u32 d,u32 e,u32 f){'),
        ('arm64','jni64.c','net.inc','u32 codz_lan_call(u32 index,u32 *r){'),
    ):
        d=native/folder
        f=d/jni
        put(f,read(f)+'''
#include <stdatomic.h>
static atomic_int multiplayer_allowed;
int codz_multiplayer_available(void){return atomic_load(&multiplayer_allowed);}
JNIEXPORT void JNICALL Java_org_codex_codz_nativearm32_NativeGameActivity_nativeMultiplayer(
        JNIEnv *env,jobject activity,jboolean allowed){
    (void)env;
    (void)activity;
    atomic_store(&multiplayer_allowed,allowed);
}
''')
        f=d/sockets
        old=('case 0x30e20:RET(s3eSocketCreate(r[0],r[1]));' if jni=='android_jni.c'
             else 'case 0x30e20:\n        if(a>1')
        new=old.replace('case 0x30e20:', 'case 0x30e20:\n        if(!codz_multiplayer_available())RET(0);\n        ')
        put(f,'extern int codz_multiplayer_available(void);\n'+sub(read(f),old,new))
        f=d/'lan.inc'
        put(f,'extern int codz_multiplayer_available(void);\n'+sub(read(f),lan,
            lan+'\n    if((index==0||index==2)&&!codz_multiplayer_available())return 0;'))

def assets(archive):
    for name in ['mk-hud.png','mk-use.png']:
        archive.write(lab/name,'assets/arsenal/'+name)
    for name in ['_main.dz.czp','_nacht.dz.czp','_verruckt.dz.czp','_shinonuma.dz.czp','_derriese.dz.czp','bank.cza']:
        archive.write(patches/name,'assets/arsenal/'+name)
