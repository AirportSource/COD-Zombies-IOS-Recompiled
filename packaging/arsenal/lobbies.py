"""Stable launcher integration, applied to all three generated clients."""
from pathlib import Path


def edit(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f'Unexpected lobby source ({text.count(old)}): {old}')
    return text.replace(old, new)


def directory(s, windows):
    # The backend returns one mixed list. Keep the public scene distinct from
    # the native loader slot (both One Window and Der Riese use slot three).
    tag = 'AR_ONLINE_MAP' if windows else 'ar_wire()'
    return edit(s, f'''    if(public_word(p+0x15c)!=9||public_word(p+0x158)!={tag})return 0;
    int m=ar_slot();''', '''    static const uint32_t maps[]={0xde2d40ceu,0xafab532cu,0x9e21586bu,0x5912e420u,0x2a285b34u};
    if(public_word(p+0x15c)!=9)return 0;
    int m=0;
    while(m<5&&maps[m]!=public_word(p+0x158))++m;
    if(m==5)return 0;''')


def reporter():
    # Auto-start is a threshold. The game can still admit four players
    # during the countdown, so a lower capacity would invalidate reports.
    h = (Path(__file__).resolve().parents[2]/'src/hub/reporter.h').read_text(encoding="utf-8")
    return edit(h,'event.map,event.solo?1u:4u,event.players,round,stats);',
                'ar_scene==4&&event.map==3?4u:event.map,event.solo?1u:4u,event.players,round,stats);')


def waiting(s):
    # The native menu removes Start Game along with the last Kick row.
    # An empty registered lobby must still publish the host's single slot.
    s = edit(s,'if(online_run.action==ON_PUBLIC&&back&&start&&guests>=0&&guests<=3)',
             'if(online_run.action==ON_PUBLIC&&back&&(start||guests==0)&&guests<=3)')
    return edit(s, 'if(now>online_run.until){online_stop("timeout, manual control");return;}',
                '''if(online_run.action==ON_PUBLIC&&online_run.stage==ON_WAIT&&
       hub_feed.lobby&&now>=hub_feed.lobby&&now-hub_feed.lobby<1500)
        online_run.until=now+300000;
    if(now>online_run.until){online_stop("timeout, manual control");return;}''')


def windows(s):
    s = directory(s, True)
    s = waiting(s)
    s = edit(s,'Use the same map as your friends to find their room.',
             'Server Browser shows open rooms on all maps.')
    s = edit(s,'Select the same map to join. Find new items in the box.',
             'For LAN play, choose the same map on each device.')
    s = edit(s,'    hub_feed.lobby=GetTickCount64();','    hub_host_lobby(online_run.level,GetTickCount64());')
    s = edit(s,'static void hub_start(void){','''static void hub_flush_final(void){
    ULONGLONG until=GetTickCount64()+6000;
    while(atomic_load(&hub_feed.finishing)&&GetTickCount64()<until)Sleep(50);
}
static void hub_start(void){''')
    s = edit(s,'HANDLE thread=CreateThread(NULL,0,hub_worker,NULL,0,NULL);','''HANDLE thread=CreateThread(NULL,0,hub_worker,NULL,0,NULL);
    if(thread)atexit(hub_flush_final);''')
    s = edit(s,'#include "reporter10.h"',reporter().replace('#include "events.h"','').replace('#pragma once',''))
    s = edit(s,'        account.action=1;return 0;',r'''        if(account.creating){
            if(strspn(account.user,"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")!=strlen(account.user)){
                account.hint=L"Use letters, numbers, - or _ in your name.";
                SecureZeroMemory(account.pass,sizeof account.pass);InvalidateRect(win,NULL,FALSE);return 0;
            }
            if(MessageBoxW(win,L"Create an Online account and a public profile on codzrecompiled.win?\n\n"
                   L"Anyone can see your name, live rooms, solo and co-op scores and match history. Your game password is never sent to the Hub. You can change sharing in My account.\n\n"
                   L"Yes accepts and creates the account. No cancels. Offline play remains available.",
                   L"Public profile",MB_YESNO|MB_DEFBUTTON2|MB_ICONINFORMATION)!=IDYES){
                SecureZeroMemory(account.pass,sizeof account.pass);return 0;
            }
        }
        account.action=1;return 0;''')
    s = edit(s,'static void hub_welcome(const char *alias){','static void hub_prompt(const char *alias,int registering){')
    s = edit(s,'if(swprintf(cmd,2200,L"\\"%ls\\" --hub-welcome %ls",path,name)>0&&',
             'if(swprintf(cmd,2200,L"\\"%ls\\" %ls %ls",path,registering?L"--hub-register":L"--hub-welcome",name)>0&&')
    s = edit(s,'static void hub_welcome(const char *alias);','static void hub_prompt(const char *alias,int registering);')
    s = s.replace('hub_welcome(alias);','hub_prompt(alias,0);')
    s = edit(s,'        finish_account(ACCOUNT_SAVED);return;', '''        if(account.creating)hub_prompt(account.user,1);
        finish_account(ACCOUNT_SAVED);return;''')
    s = edit(s,'        hub_account_tick();','''        if(!ar_online&&!network_match&&!online_run.action)hub_account_refresh(1);
        else hub_account_tick();''')
    s = edit(s,'return r->map==ar_slot()&&','return (unsigned)r->map<CUSTOM_COUNT&&')
    s = edit(s,'if(choice.map!=ar_slot()||!online_request(ON_QUICK,choice.map,0,L""))return 0;',
             '''if(!valid_choice(&choice))return 0;
    ar_scene=choice.map;
    custom_map=custom_catalog+ar_scene;
    if(!online_request(ON_QUICK,ar_slot(),0,L""))return 0;''')
    s = edit(s,'202,40,LITE,custom_catalog[ar_scene].name);',
             '202,40,LITE,custom_catalog[row->map].name);')
    s = edit(s,'public_request(pub.target.map);','''ar_scene=pub.target.map;
            custom_map=custom_catalog+ar_scene;
            public_request(ar_slot());''')
    # Expose the game's actual roster and Kick controls once the host has
    # registered. Leave these inputs with the lobby until gameplay begins.
    s = edit(s,'if((custom_map&&!custom_started)||(room.active&&!room.complete))',
             'if((custom_map&&!custom_started&&!ar_waiting)||(room.active&&!room.complete))')
    s = edit(s,'online_stop("manual click");','if(!ar_waiting)online_stop("manual click");')
    s = edit(s,'int loading=custom_map&&!custom_started;',
             '''if(ar_waiting&&!custom_started&&!ar_travel)return;
    int loading=custom_map&&!custom_started;''')
    s = edit(s,'#include "menu.inc"','#define HOST_ROSTER_VISIBLE ar_waiting\n#include "menu.inc"')
    s = edit(s,'if(stage!=10)manual_lobby=0;', 'if(stage!=10){manual_lobby=0;ar_waiting=0;}')
    s = edit(s,'ar_guests=guests;', '''if(ar_guests!=guests)online_run.ready_since=0;
        ar_guests=guests;''')
    # Keep Enter/A on the focused native control, including Kick. Without a
    # selected control the default is Start, never the first guest.
    s = edit(s,'''if(!online_run.players){
            if(!ar_waiting||!back||!start||guests<1||n!=2+guests||!focused||
               (!taps[VK_RETURN]&&!(pressedPad&XINPUT_GAMEPAD_A)))return;
            online_run.players=2;
        }''','''if(ar_waiting&&focused&&back&&!live_options){
            menu_controls(frame,UINT32_MAX);
            if(touch_when||touch_count||menu_drag){online_run.ready_since=0;return;}
        }
        if(!online_run.players)return;''')
    s = edit(s,'if(now-online_run.ready_since<1700)return;',
             'if(now-online_run.ready_since<6000u)return;')
    return s


def mobile(native):
    (native.parent/'hub/reporter.h').write_text(reporter(),encoding='utf-8')
    def patch(path, fn):
        path = native / path
        path.write_text(fn(path.read_text(encoding="utf-8")),encoding="utf-8")

    def runtime(s):
        s = edit(s,'        hub_account_tick();','''        if(challenge_mode==1||challenge_mode==4||(!challenge_mode&&!hub_networked&&!online_run.action))
            hub_account_refresh(1);
        else hub_account_tick();''')
        s = edit(s,'if(online_run.action)online_stop("manual");',
                 '''if(online_run.action&&!(online_run.action==ON_PUBLIC&&manual_lobby))
            online_stop("manual");''')
        return s

    def flow(s):
        s = edit(s,'    hub_feed.lobby=room_time();','    hub_host_lobby(online_run.level,room_time());')
        return edit(s,'public_request(pub.target.map);',
              '''ar_scene=pub.target.map;
            public_request(ar_slot());''')

    # Keep the worker alive until the last score has been acknowledged. Never
    # block the UI thread, and cap the wait if the Hub cannot be reached.
    patch("challenge_flow.inc",lambda s: edit(s,'    if(started){','''    if(started){
        static uint64_t closing;
        if(atomic_load(&hub_feed.finishing)){
            if(!closing)closing=now+6000;
            if(now<closing)return 1;
        }'''))

    def online(s):
        s = waiting(s)
        s = edit(s,'if(guests!=shown){shown=guests;', 'if(guests!=shown){online_run.ready_since=0;shown=guests;')
        s = edit(s,'if(now-online_run.ready_since<1700)return;',
                 'if(now-online_run.ready_since<(challenge_mode==12?1700u:6000u))return;')
        s = edit(s,'if(selector){hub_depart(now);online_stop("left lobby");return;}',
                 '''if(selector){hub_depart(now);online_stop("left lobby");
            if(challenge_mode>=6)codz_room_status(31,"","",0);
            return;}''')
        return s

    for folder,unit in [('arm32/native','coop.c'),('arm64','coop64.c')]:
        d = Path(folder)
        patch(d/'community.h',lambda s: directory(s,False))
        patch(d/'public_flow.inc',flow)
        patch(d/'online_play.inc',online)
        patch(d/unit,runtime)

    def activity(s):
        s = edit(s,'v->profileAction(4)', 'v->confirmNewProfile()')
        s = edit(s,'    private void profileAction(int action){','''    private volatile String creatingName="";
    boolean editingProfile(){return challenge==4;}
    private void confirmNewProfile(){
        LinearLayout form=stack();
        CommunityPanel.label(this,form,"Anyone can see your Online name, rooms, match history and solo and co-op scores on codzrecompiled.win. Your game password is never sent to the Hub. You can change sharing in My account. Decline cancels creation. Offline play remains available.");
        CommunityPanel.show(NightTheme.dialog(this,"Public profile",form,"Decline","Accept",()->profileAction(4)));
    }
    private void profileAction(int action){
        creatingName="";''')
        s = edit(s,'Use a unique game password. Hub sharing is optional.', 'New accounts include a public Hub profile. Use a unique game password.')
        s = edit(s,'if(challenge==4&&(answer.get()==null', '''if(challenge==4&&registering&&flags!=1&&answer.get()!=null){
            if(!answer.get().matches("[A-Za-z0-9_-]{6,12}")){
                runOnUiThread(()->toast("Use 6–12 letters, numbers, - or _ for your name."));
                answer.set(null);
            }else creatingName=answer.get();
        }
        if(challenge==4&&(answer.get()==null''')
        s = edit(s,'if(kind==37&&changeAccount!=null){','''if(kind==37&&changeAccount!=null){
                if(flags!=0&&getIntent().getBooleanExtra("hub_settings",false)){
                    getIntent().removeExtra("hub_settings");
                    hubReporter.showVerifiedSettings(code);
                }
                if(registering&&"Profile validated".equals(text)&&flags!=0&&code.equals(creatingName)&&!code.isEmpty()){
                    registering=false;creatingName="";
                    hubReporter.registerVerified(code);
                }''')
        s = edit(s,'            changeAccount.setEnabled(false);createAccount.setEnabled(false);reconnect.setEnabled(false);',
                 '''            changeAccount.setEnabled(false);createAccount.setEnabled(false);reconnect.setEnabled(false);
            btn(box,"Hub sharing",v->CommunityPanel.account(this,hubReporter));''')
        s = edit(s,'private String sceneTitle(){return new String[]',
                 '''private String sceneTitle(){return titleForMap(scene);}
    private static String titleForMap(int scene){return new String[]''')
        s = edit(s,'+sceneTitle()+"   ·   "+slots','+titleForMap(level)+"   ·   "+slots')
        s = edit(s,'challenge==5?sceneTitle():','challenge==5?"All maps":')
        s = edit(s,'Showing rooms for the selected map.','Searching across all maps.')
        s = edit(s,'if(kind==36&&challenge>=6&&challengeState!=null){',
                 '''if(kind==36&&challenge>=6&&challengeState!=null){
                if(flags>0&&challengeCover!=null){
                    surfaceRoot.removeView(challengeCover);challengeCover=null;
                    toast(challenge==12?"Select a guest to kick or start when ready.":"Auto-start in 6 seconds once enough players join.");
                }''')
        return s
    patch('java/NativeGameActivity.java',activity)
