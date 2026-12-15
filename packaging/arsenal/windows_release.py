"""Adapt the generated, non-lab Arsenal host to the stable import directory."""
import os
from pathlib import Path
from launcher import desktop
import lobbies
import weapon_speed
import viewmodel
import box_draw
import developer_items

lab=Path(os.environ["ARSENAL_WORK"])
bank=lab.parent/"arsenal9"

def engine():
    s=(lab/"engine.c").read_text(encoding="utf-8")
    decl='static Block lookup[0x2c45e0];'
    bind='    game_clip=lookup[0x112db8];'
    if s.count(decl)!=1 or s.count(bind)!=1:raise ValueError("Unexpected engine layout")
    tags='lookup[0x1c8b9c]=ar_tag_first;lookup[0x1c8bb0]=ar_tag_second;'
    if s.count(tags)!=1:raise ValueError("Unexpected map hooks")
    s=s.replace(tags,'if(!pc_base_game()){'+tags+'}')
    s=box_draw.desktop(s)
    return s.replace(decl,decl+'\n#include "pc_input.inc"\nint pc_base_game(void);').replace(
        bind,'    if(!pc_bind_input())return 2;\n'+bind)

def host(cache):
    s=(lab/"run.c").read_text(encoding="utf-8")
    if "AR_BUY" in s or "AR_PAIR" in s:
        raise ValueError("A test player cannot be packaged")
    def edit(old,new):
        nonlocal s
        if s.count(old)!=1:raise ValueError("Unexpected player source: "+old)
        s=s.replace(old,new)
    # Keep the runtime catalogue check in sync with the skinned ADS meshes.
    edit("bcf10d0a7a79c1bfad682848595d4d49a994e82d5a77aa34a75374692a0dc04f",
         "0c7f5201bf4258445f7d6de8e81a3fa4b79401d9f10526ed13d43b952f01fb9e")
    edit('#include "profiles.h"',weapon_speed.even((bank/"profiles.h").read_text(encoding="utf-8")))
    # Community Hub and Updates run in the setup EXE. When it reports that an
    # update has started (exit code 10), close this launcher so only the new
    # version stays open.
    edit('static void profile_poll(HWND win){','''static HANDLE service_process;
static void service_poll(HWND win){
    DWORD code=0;
    if(!service_process||!GetExitCodeProcess(service_process,&code)||code==STILL_ACTIVE)return;
    CloseHandle(service_process);service_process=NULL;KillTimer(win,746);
    if(code==10&&!panel.type)panel.done=-1;
}
static void profile_poll(HWND win){''')
    edit('case WM_TIMER:if(wp==745)profile_poll(window);return 0;',
         'case WM_TIMER:if(wp==745)profile_poll(window);if(wp==746)service_poll(window);return 0;')
    edit('''               CreateProcessW(path,cmd,NULL,NULL,FALSE,0,NULL,NULL,&start,&proc)){
                CloseHandle(proc.hThread);CloseHandle(proc.hProcess);''','''               CreateProcessW(path,cmd,NULL,NULL,FALSE,0,NULL,NULL,&start,&proc)){
                CloseHandle(proc.hThread);
                if(service_process)CloseHandle(service_process);
                service_process=proc.hProcess;SetTimer(window,746,250,NULL);''')
    edit('static void movement(float x,float y){','''#include "../coop/aim_motion.h"
static AimMotion pc_aim;
int pc_local_pad(u32 pad){return pad&&local_player().pad==pad;}
void pc_move_delta(u32 player,u32 transform,u32 delta){
    if(!playing||player!=pc_aim.player)return;
    u32 clock=rd(0xa15088);
    if(clock)aim_motion_retime(&pc_aim,rd(clock+28));
    int x,z;
    if(aim_motion_step(&pc_aim,player,(int)rd(transform+20),(int)rd(transform+44),&x,&z)){
        word(delta)=(u32)x;word(delta+8)=(u32)z;
    }
}
/* iOS 1.5.0 rounds each frame's step down three times: stick times speed,
 * times frame time, then the turn into world space. Short frames lose up to
 * a unit per axis, so above 200 FPS walking slows and strafing speed depends
 * on direction. Use the game's own walk and sprint speeds, including surface,
 * crouch and backward scaling, and carry the remainder between frames. */
static int pc_stick[2];
static int pc_native_speed(u32 pad,u32 slot){
    u32 entry=rd(pad+slot);
    return entry?(int)invoke(0x10d198,invoke(0x2353fc,pad,rd(entry+16),0,0),0,0,0):0;
}
static void pc_walk_motion(Local loc,u32 status,unsigned ms){
    u32 pad=loc.pad,player=rd(rd(pad+0xe0)+0x98);
    int sx=pc_stick[0],sy=pc_stick[1];
    if(player!=loc.player||rd(player+0xf0)!=status||status>1||(!sx&&!sy)){pc_aim=(AimMotion){0};return;}
    int strafe=pc_native_speed(pad,0x58+4*status),forward=pc_native_speed(pad,0x34+4*status);
    if(sy<0)forward=(int)(((int64_t)forward*(int)rd(rd(pad+0xc4)+16))>>12);
    // Speeds are units per millisecond in 1/4096 steps; a full stick is 4096.
    const double rate=1000./4096./4096.;
    aim_motion_velocity(&pc_aim,loc.player,sx*rate*strafe,sy*rate*forward,ms);
}
static void movement(float x,float y){''')
    edit('    ACCESS(int16_t,args+6)=(int16_t)lroundf(y*s);',
         '    ACCESS(int16_t,args+6)=(int16_t)lroundf(y*s);\n    pc_stick[0]=ACCESS(int16_t,args+4);pc_stick[1]=ACCESS(int16_t,args+6);')
    edit('        movement(x,y);','''        movement(x,y);
        if(status==2)aim_motion_input(&pc_aim,loc.player,x,y,POSE_WALK*pose.speed*ar_move(),elapsed);
        else pc_walk_motion(loc,status,elapsed);''')
    # Pause still draws the frozen viewmodel. Keep its exact ADS/run pose.
    edit('    int active=loc.player&&loc.phase==0;',
         '''    int active=loc.player&&loc.phase==0;
    int freeze_pose=loc.phase==1&&loc.player&&loc.player==pose.player;
    if(!active)pc_aim=(AimMotion){0};''')
    edit('    if(!active){pose_tick(&pose,0,0,0,0,0);',
         '    if(!active&&!freeze_pose){pose_tick(&pose,0,0,0,0,0);')
    edit('}else if(!active||!custom_started||!ar_lane()){ar_reload_due=0;',
         '}else if((!active&&!freeze_pose)||!custom_started||!ar_lane()){ar_reload_due=0;')
    # Keep the 0.3.13 encrypted slots as the default. A verified profile
    # change goes in its own atomic record, independent of the preview.
    edit("arsenal9.ini","settings.ini")
    edit("arsenal9-online.dat","online-current.dat")
    edit('char full[2200];snprintf(full,sizeof full,"%s%s",datadir,name);',
        '''char full[2200];
    int patched=!strcmp(name,"_main.dz")||!strcmp(name,"_nacht.dz")||
        !strcmp(name,"_verruckt.dz")||!strcmp(name,"_shinonuma.dz")||!strcmp(name,"_derriese.dz");
    snprintf(full,sizeof full,"%s%s%s",datadir,custom_map&&patched?"'''+cache+'''/":"",name);''')
    # Setup supplies the parent path for both Hub and verified updates.
    first=s.index("    wchar_t helper[2048];")
    end=s.index("    if(preview&&!launcher_start())",first)
    s=s[:first]+s[end:]
    edit('if(id==ROOMS||id==PROFILE_BTN||id==UPDATES_BTN)return 0;',
         'if(id==ROOMS)return 0;')
    edit('id==MAPS_TAB||id==COMMUNITY_BTN||id==IDCANCEL',
         'id==MAPS_TAB||id==COMMUNITY_BTN||id==UPDATES_BTN||id==IDCANCEL')
    edit('''choice(L"Settings",SETTINGS_TAB,72,16,116,46);
        choice(L"Play",MAPS_TAB,193,16,112,46);
        choice(L"Community Hub",COMMUNITY_BTN,310,16,182,46);''',
         '''choice(L"Settings",SETTINGS_TAB,28,16,109,46);
        choice(L"Play",MAPS_TAB,142,16,72,46);
        choice(L"Community Hub",COMMUNITY_BTN,219,16,161,46);
        choice(L"Updates",UPDATES_BTN,385,16,107,46);''')
    s = lobbies.windows(desktop(s))
    s = viewmodel.apply(developer_items.windows(s, bank))
    edit('#define AR_ONLINE_MAP ar_wire()', '#define AR_ONLINE_MAP ar_wire()\n#include "multiplayer_update.inc"')
    edit('static int room_init(void){', 'static int room_init(void){\n    if(!require_multiplayer_update())return 0;')
    edit('static int start_worker(RoomTask *task,const PublicRoom *selected,int operation){',
         'static int start_worker(RoomTask *task,const PublicRoom *selected,int operation){\n    if(!require_multiplayer_update())return 0;')
    edit('    if(preview&&!launcher_start())exit(0);',
         '''    if(preview){
        if(desktop_rooms||joining_on_start)version_status=0; /* The parent checks before spawning workers. */
        else check_multiplayer_version();
        if(!launcher_start())exit(0);
    }''')
    edit('    case 0x30e20:\n        if(a>1', '    case 0x30e20:\n        if(!multiplayer_available()){net_error=1;return 0;}\n        if(a>1')
    edit('return lan_call((t-0x2c45c8)/4,r);', 'return multiplayer_available()?lan_call((t-0x2c45c8)/4,r):0;')
    edit('#include "online.inc"', '''#define CODZ_REQUIRE_MULTIPLAYER_UPDATE 1
#include "online.inc"''')
    return s
