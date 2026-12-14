"""Connect the always-on Arsenal game to the same consent and reporting path as Online."""
from base10 import *
def change(text,old,new):
    if text.count(old)!=1: raise ValueError((old,text.count(old)))
    return text.replace(old,new)
def serialize(t,capacity):
    # The original game and guest handshake use a four-value map ID.
    # Only the outgoing Hub report gets a fifth map. Never put 0xf4 on the
    # guest channel as a map offer, as it is already the request signal.
    return change(t,'event.map,event.solo?1u:4u,event.players,round,stats);',
        'ar_scene==4&&event.map==3?4u:event.map,event.solo?1u:('+capacity+'),event.players,round,stats);')
def android(stage):
    a=stage/'src/android'
    f=a.parent/'hub/reporter.h'
    save(f,serialize(read(f),'challenge_mode>=6&&challenge_mode<=8?(unsigned)challenge_mode-4:4u'))
    for sub in ['arm32/native/coop.c','arm64/coop64.c']:
        f=a/sub
        t=change(read(f),'''    if(challenge_mode){
        if(challenge_frame(active,frame))return;
    }else{
        hub_account_tick();
        hub_match_frame(active,hub_networked||online_run.action,
            room.active||(online_run.action&&online_run.action!=ON_PUBLIC),hub_tools,room_time());
    }''','''    if(challenge_mode!=2&&challenge_mode!=3){
        hub_account_tick();
        if(challenge_mode!=4)hub_match_frame(active,challenge_mode>=5||hub_networked||online_run.action,
            room.active,hub_tools,room_time());
    }
    if(challenge_mode&&challenge_frame(active,frame))return;''')
        save(f,t)
    f=a/'java/NativeGameActivity.java'
    t=change(read(f),'}else hubReporter=new HubReporter(this);','''}
        if(challenge!=2&&challenge!=3)hubReporter=new HubReporter(this);''')
    t=change(t,'hint(box,sceneTitle()+" · Arsenal");','''hint(box,sceneTitle()+" · Arsenal");
            if(hubReporter!=null)btn(box,"Community Hub",v->communitySettings());''')
    save(f,t)
    f=a/'java/SetupActivity.java'
    t=change(read(f),'if(m==5)NightTheme.button(b,true);','if(m==5)NightTheme.button(b,true);')
    t=change(t,'row(box,new String[]{"Online Profile","Server Browser"},4,5);','row(box,new String[]{"Online Profile","Server Browser","Community Hub"},4,5,9);')
    t=change(t,'        startActivity(new Intent(this,ChallengeActivity.class)', '''        if(mode==9){
            if(reporter==null)reporter=new HubReporter(this);
            CommunityPanel.open(this,reporter);
            return;
        }
        startActivity(new Intent(this,ChallengeActivity.class)''')
    t=change(t,'One account per player. Press Back after signing in.','Sign in to Online. Link your profile to share public results.')
    save(f,t)
def windows(t):
    header=serialize(read(pc.parent/'hub/reporter.h'),'ar_seats>=2&&ar_seats<=4?(unsigned)ar_seats:4u')
    save(x/'reporter10.h',header.replace('#include "events.h"','#include "../hub/events.h"'))
    worker=read(pc/'hub.inc').replace('#include "../hub/reporter.h"','#include "reporter10.h"')
    t=change(t,'#include "hub.inc"',worker)
    t=change(t,'if(preview&&!desktop_rooms&&!custom_map)hub_start();','if(preview&&!desktop_rooms&&!room.active)hub_start();')
    t=change(t,'''    }else{
        hub_account_tick();
        hub_match_frame(active,network_match||online_run.action,
            room.active||(online_run.action&&online_run.action!=ON_PUBLIC),
            sandbox_game.god||(solo_unlocked&&solo_request),GetTickCount64());
    }''','''    }
    if(preview&&!desktop_rooms&&!room.active){
        hub_account_tick();
        hub_match_frame(active,ar_online||network_match||online_run.action,0,
            sandbox_game.god||(solo_unlocked&&solo_request),GetTickCount64());
    }''')
    t=change(t,'''    if(solo_enabled&&!network_match&&!room.active&&custom_started&&!live_options&&!paused){
        if(taps[VK_F12]&&mule.visible&&rd(mule.score+28)<99970000)invoke(0x131b44,mule.score,10000,0,0);
    }''','')
    t=change(t,'Custom matches do not update your Community Hub stats.','Link your Online profile to share public match results.')
    t=change(t,'    prepare_options();','''    prepare_options();
    wchar_t helper[2048];
    DWORD hlen=GetModuleFileNameW(NULL,helper,2048);
    if(hlen&&hlen<2015&&wcsrchr(helper,L'\\\\')){
        wcscpy(wcsrchr(helper,L'\\\\')+1,L"Community.exe");
        SetEnvironmentVariableW(L"CODZ_LAUNCHER_EXE",helper);
    }''')
    t=change(t,'choice(L"Play",MAPS_TAB,193,16,156,46);','''choice(L"Play",MAPS_TAB,193,16,112,46);
        choice(L"Community Hub",COMMUNITY_BTN,310,16,182,46);''')
    t=change(t,'if(id==SETTINGS_TAB||id==MAPS_TAB||id==IDCANCEL||id==APPLY)continue;',
                  'if(id==SETTINGS_TAB||id==MAPS_TAB||id==COMMUNITY_BTN||id==IDCANCEL||id==APPLY)continue;')
    t=change(t,'if(id==ROOMS||id==PROFILE_BTN||id==COMMUNITY_BTN||id==UPDATES_BTN)return 0;',
                  'if(id==ROOMS||id==PROFILE_BTN||id==UPDATES_BTN)return 0;')
    return t
