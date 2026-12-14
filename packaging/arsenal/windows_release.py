"""Adapt the generated, non-lab Arsenal host to the stable import directory."""
import os
from pathlib import Path
from launcher import desktop
import lobbies
import weapon_speed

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
    edit('#include "profiles.h"',weapon_speed.even((bank/"profiles.h").read_text(encoding="utf-8")))
    edit('static void movement(float x,float y){','''#include "../coop/aim_motion.h"
static AimMotion pc_aim;
int pc_local_pad(u32 pad){return pad&&local_player().pad==pad;}
void pc_move_delta(u32 player,u32 transform,u32 delta){
    if(!playing||player!=pc_aim.player)return;
    int x,z;
    if(aim_motion_step(&pc_aim,player,(int)rd(transform+20),(int)rd(transform+44),&x,&z)){
        word(delta)=(u32)x;word(delta+8)=(u32)z;
    }
}
static void movement(float x,float y){''')
    edit('        movement(x,y);','''        aim_motion_input(&pc_aim,status==2?loc.player:0,x,y,
                     POSE_WALK*pose.speed*ar_move(),elapsed);
        movement(x,y);''')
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
    return lobbies.windows(desktop(s))
