from __main__ import v,read,put,sub,replace
import re
def readpc(name):return read(v/name)
def section(t,a,b):return t[t.index(a):t.index(b,t.index(a))]
def actors(d,big):
    f=d/('coop64.c' if big else 'coop.c')
    pc=readpc('run.c')
    view=readpc('view.inc')
    ar=r'''
#include <stdatomic.h>
#include <math.h>
#include <wchar.h>
#define ar_online (challenge_mode>=5)
#define ar_room() (challenge_mode==2||challenge_mode==3)
#define custom_started (challenge_loaded==7)
#define ar_lane() (challenge_mode!=4&&challenge_mode>0)
#define preview 1
#define min(A,B) ((A)<(B)?(A):(B))
#define max(A,B) ((A)>(B)?(A):(B))
'''
    ar+=view[:view.index('static int ar_hide_tick')].replace('#include "sights.h"',readpc('sights.h')).replace('static int ar_index=-1,ar_timer,ar_near,ar_frame;','_Atomic int ar_index=-1;')
    ar+=section(view,'static int ar_lookup','static void ar_depth')
    ar+=readpc('handling.inc').replace('#include "profiles.h"',readpc('profiles.h'))
    ar+=section(pc,'typedef struct {u32 item,clip,spare;} MkSlot;','static int mk_chime')
    ar+=section(pc,'static MkSlot mk_slot','// One saved ammo pair')
    ar+=readpc('modes.inc')
    ar+=section(pc,'static int mk_match','static void play_frame(u32 frame){')
    ar=ar.replace('solo_available(player,network_match)','challenge_mode==1')
    if not big:ar=ar.replace('u32 dst=invoke(0x228019,','u32 dst=((u32(*)(u32,u32,u32,u32))0x228019)(')
    ar=ar.replace('static int mk_buy(u32 player,int use){','static int mk_buy(u32 player,int use){(void)player;').replace('static ArFX ar_fx;','').replace('static unsigned ar_seed;','')
    ar+=readpc('wind.inc')
    ar+=r'''
static atomic_int ar_request;
static unsigned ar_msec;
int ar_fire(int fire,int held,int canceled){return ar_fire_input(fire,held,ar_msec,canceled);}
int ar_reload(int yes,int cancel){return ar_reload_input(yes,cancel);}
int ar_interact(void){
    if(!mule.in_range)return 0;
    mk_buy(0,1);mk_buy(0,0);
    if(mule.feedback==2)codz_room_status(34,"Mule Kick costs 4,000 points.","",0);
    if(mule.feedback==3)codz_room_status(34,"Mule Kick acquired.","",0);
    return 1;
}
void ar_mode(void){atomic_store(&ar_request,1);}
float ar_speed(void){return ar_move();}
u32 ar_read(u32 addr){return rd(addr);}
int ar_current_hash(void){return mule.visible?rd(rd(mule.inventory+0x14)+4):0;}
int ar_count_loaded(void){return ar_loaded;}
int ar_speaker_info(u32 sp,u32* actor,u32* item,u32* ammo){
    if((!ar_online&&(!ar_room()||!room.complete))||!layout_ptr(sp,192)||rd(sp+47*4)!=0x1a0838)return 0;
    u32 player=rd(sp+42*4),it=rd(sp+43*4),entity=rd(player+0x118);
    *actor=UINT32_MAX;
    if(!pose_remote_player(entity)||rd(entity+0x98)!=player||rd(it)!=0x2b515c)return 0;
    u32 inv=rd(entity+0xac);
    if(rd(inv)!=0x2a268c||rd(inv+0x14)!=it)return 0;
    *actor=entity;*item=rd(it+4);*ammo=rd(inv+0x18);
    for(int n=0;n<3;n++)if(remote.slot[n].entity==entity)return n+1;
    return 1;
}
static void ar_update(u32 player,unsigned dt){
    static int old;
    int req=atomic_exchange(&ar_request,0);
    ar_msec=dt;
    if(!player||!custom_started||!ar_lane()){
        ar_index=-1;ar_loaded=0;ar_last_item=0;ar_cancel();ar_reload_due=0;
        ar_run=ar_phase=ar_blend=0;
        if(!challenge_playing){mule.visible=0;mule.in_range=0;}
    }else{
        mk_update(player,1,1,0);
        if(mule.visible){
            ar_prune();
            int cur=ar_lookup(ar_current_hash());
            if(req==1&&ar_toggle(cur))cur=ar_lookup(ar_current_hash());
            if(req==2&&mule.in_range)ar_interact();
            unsigned ms=dt>250?0:dt;
            u32 item=rd(mule.inventory+0x14),prev=ar_loaded;
            ar_loaded=rd(mule.inventory+0x18);
            if(cur!=ar_index){
                ar_cancel();ar_reload_due=0;ar_index=cur;ar_blend=ar_run=ar_phase=0;
            }
            ar_observe(item,prev,ms);ar_last_item=item;
            int state=rd(player+0xf0),aiming=state==2;
            ar_run=fmaxf(0,fminf(1,ar_run+(state==1?1.f:-1.f)*ms/155.f));
            if(ar_run>0)ar_phase=fmodf(ar_phase+ms*.01047f,6.2831853f);else ar_phase=0;
            ar_blend=fminf(1.f,fmaxf(0.f,ar_blend+(aiming?1.f:-1.f)*ms/ar_aim_ms(aiming)));
        }else ar_index=-1;
    }
    int state=0,i=ar_index;
    if(i>=0&&(i>=AR_COUNT||ar_list[i].alt>=0))state=i>=AR_COUNT?3:1;
    if(player&&mule.in_range&&!mule.owned)state=2;
    if(old!=state){old=state;codz_room_status(33,"","",state);}
}
int ar_matrix(float *m){
    int i=ar_index;
    if(i<0||!mule.visible)return 0;
    const ArsenalEntry *e=ar_list+i;
    if(ar_blend<=0&&(e->hash!=0xc73b067cu||ar_run<=0))return 0;
    float pts[12]={1,0,0,0,1,0,0,0,1,0,0,0};
    ar_transform(pts,4);
    for(int j=0;j<4;j++)for(int k=0;k<3;k++)
        m[j*4+k]=pts[j*3+k]-(j<3?pts[9+k]:0);
    m[3]=m[7]=m[11]=0;m[15]=1;
    return 1;
}
#undef preview
#undef ar_lane
#undef ar_room
#undef ar_online
#undef custom_started
#undef max
#undef min
'''
    adjust=view[view.index('static void ar_adjust'):].replace('ar_adjust','ar_transform').replace('!ar_near||','')
    ar=ar.replace('int ar_matrix(float *m){',adjust+'\nint ar_matrix(float *m){')
    t=read(f).replace('static int challenge_playing;', 'static int challenge_playing;\nstatic atomic_int ar_request;')
    ar=ar.replace('static atomic_int ar_request;', '')
    t=sub(t,'    if(cmd==21){','    if(cmd==31&&challenge_mode&&map>=1&&map<=2){atomic_store(&ar_request,map);return;}\n    if(cmd==21){')
    t=sub(t,'static int hub_networked,hub_tools;',ar+'\nstatic int hub_networked,hub_tools;')
    t=sub(t,'    challenge_playing=local->player!=0;','    challenge_playing=local->player!=0;\n    ar_update(local->player,elapsed);')
    put(f,t)
    f=d/('pad.inc' if big else 'gamepad.c')
    t=read(f)
    t='int ar_fire(int,int,int),ar_reload(int,int),ar_interact(void);void ar_mode(void);float ar_speed(void);\n'+t
    x,y=('PX','PY') if big else ('X','Y')
    t=sub(t,'if(next_fire){if(!fire)action(3);else action(4);}',f'''if(in.pressed&LEFT)ar_mode();
        int reload=ar_reload(!!(in.pressed&{x}),next_fire||(in.pressed&{y}));
        int shot=ar_fire(next_fire,fire,reload||(in.pressed&({y}|RB|RS|UP|LEFT)));
        if(shot)action(shot);''')
    t=sub(t,'if(in.pressed&'+x+')action(7);','if(reload)action(7);')
    t=sub(t,'{action(1);interact=1;}','{if(!ar_interact()){action(1);interact=1;}}')
    t=t.replace('movement(in.lx,-in.ly);','movement(in.lx*ar_speed(),-in.ly*ar_speed());')
    put(f,t)
def hud(src):
    f=src/'java/NativeGameActivity.java'
    replace(f,('    private int challenge;',r'''    private Button arExtra;
    private int challenge;'''),('        if(challenge>0&&challenge<=3)challengeLoading(root);',r'''        arExtra=new Button(this);
        arExtra.setVisibility(View.GONE);
        NightTheme.button(arExtra,true);
        FrameLayout.LayoutParams arRect=new FrameLayout.LayoutParams(-2,dp(40),Gravity.TOP|Gravity.CENTER_HORIZONTAL);
        arRect.topMargin=dp(32);root.addView(arExtra,arRect);
        if(challenge>0&&challenge<=3)challengeLoading(root);'''),('            if(kind==22){',r'''            if(kind==33){
                arExtra.setVisibility(flags==0?View.GONE:View.VISIBLE);
                arExtra.setText(flags==2?"Mule Kick   /   4000":flags==3?"Primary":"Alternate");
                arExtra.setOnClickListener(v->nativeCoop(31,flags==2?2:1,0,"","","",0));return;
            }
            if(kind==34){toast(text);return;}
            if(kind==22){'''))
def graphics(d,big):
    helper=r'''
extern int ar_matrix(float *m);
static int ar_near;
static int ar_begin(void){
    float m[16];if(!ar_near||!ar_matrix(m))return 0;
    GLint mode=GL_MODELVIEW;glGetIntegerv(GL_MATRIX_MODE,&mode);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glMultMatrixf(m);
    return mode;
}
static void ar_end(int mode){if(mode){glPopMatrix();glMatrixMode((GLenum)mode);}}
'''
    if big:
        f=d/'graphics.inc'
        t=read(f)
        t=helper+t.replace('glDepthRangex((GLfixed)a','ar_near=a==0&&b>54525&&b<54723;glDepthRangex((GLfixed)a').replace('glDepthRangef(l,h);','ar_near=l==0&&h>.832f&&h<.835f;glDepthRangef(l,h);')
        t=re.sub(r'(glDraw(?:Elements|Arrays)\(a,[^;]+;)',r'{int arMode=ar_begin();\1ar_end(arMode);}',t)
        put(f,t)
    else:
        f=d/'texture.cpp'
        t=read(f)
        helper=helper.replace('extern int','extern "C" int')+r'''
extern "C" void ar_depthf(GLfloat l,GLfloat h){ar_near=l==0&&h>.832f&&h<.835f;glDepthRangef(l,h);}
extern "C" void ar_depthx(GLfixed l,GLfixed h){ar_near=l==0&&h>54525&&h<54723;glDepthRangex(l,h);}
'''
        t=sub(t,'static GLuint legacy_icon;',helper+'static GLuint legacy_icon;')
        t=re.sub(r'(glDraw(?:Elements|Arrays)\(mode,[^;]+;)',r'{int arMode=ar_begin();\1ar_end(arMode);}',t)
        put(f,t)
        replace(d/'loader.c',('            if(p[2]==0x47b4c)',r'''            extern void ar_depthf(GLfloat,GLfloat),ar_depthx(GLfixed,GLfixed);
            if(p[2]==0x47b38)forward=(void*)ar_depthf;
            if(p[2]==0x47b3c)forward=(void*)ar_depthx;
            if(p[2]==0x47b4c)'''))
def prepare(build):
    src=build/'src/android'
    hud(src)
    for big in (True,False):
        d=src/('arm64' if big else 'arm32/native')
        if big:
            wind=readpc('wind_dispatch.inc').split('static int ar_install_wind')[0]
            replace(d/'import64/entry.c',('static Block ar1,ar2;',wind+'\nstatic Block ar1,ar2;'),('!hook(0x1c8b9c,','!hook(0x20d694,&ar_original_hit,ar_hit,"impact")||!hook(0x20d704,&ar_original_power,ar_power,"effect")||\n       !hook(0x1c8b9c,'))
        else:
            asm=d/'bridge.S'
            put(asm,read(asm)+r'''
.text
.arm
.hidden ar_impact
.global ar_impact
.type ar_impact,%function
ar_impact:
    push {r0-r4,lr}
    mov r4,sp
    bic sp,sp,#7
    bl ar_pressure
    cmp r0,#0
    mov sp,r4
    pop {r0-r4,lr}
    moveq r0,#0
    bxeq lr
    push {r4-r11,lr}
    sub sp,sp,#0x4c
    ldr pc,[pc,#-4]
    .word 0x20d69c
.size ar_impact,.-ar_impact
.hidden ar_effect
.global ar_effect
.type ar_effect,%function
ar_effect:
    push {r0-r4,lr}
    mov r0,r5
    mov r1,r4
    mov r4,sp
    bic sp,sp,#7
    bl ar_pressure
    cmp r0,#0
    strgt r0,[r4]
    mov sp,r4
    pop {r0-r4,lr}
    mov r10,r0
    ldr r0,[r5,#0xb4]
    ldr pc,[pc,#-4]
    .word 0x20d70c
.size ar_effect,.-ar_effect
''')
            replace(d/'coop.c',('int codz_public_patch(void){',r'''int codz_public_patch(void){
    extern void ar_impact(void),ar_effect(void);
    if(word(0x20d694)!=0xe92d4ff0||word(0x20d698)!=0xe24dd04c||
       word(0x20d704)!=0xe1a0a000||word(0x20d708)!=0xe59500b4)return 0;
    word(0x20d694)=word(0x20d704)=0xe51ff004;
    word(0x20d698)=(uintptr_t)ar_impact;word(0x20d708)=(uintptr_t)ar_effect;'''))
            replace(d/'android_jni.c',('freopen("boot.log","w",stderr);','freopen("/dev/null","w",stderr);'))
        actors(d,big)
        graphics(d,big)
        if (v/'mobile/music.py').exists():
            import music
            music.audio(d,big)
