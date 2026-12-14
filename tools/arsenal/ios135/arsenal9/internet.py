"""Compose Arsenal's Online variant using the Windows community lobby, profile and browser."""
import json
def enable(s,core,pc,base,lab,sub):
    def stock(name):return (pc/name).read_text(encoding='utf8')
    def embed(s,name,t):return sub(s,'#include "'+name+'"',t)
    from utils import h
    digest=json.loads((base/'packed.json').read_text())['archive']['sha256']
    key='ar9'+digest[:12]
    tag=h(key+('test' if lab else ''))
    assert tag not in [0,268200787,3540139707,3692239767,911915992]
    marker='#define AR_ONLINE_MAP '+str(tag)+'u\n'
    # Tag only the two public map fields at the registration boundary.
    # Game state and resource names always use the original internal level.
    core=sub(core,'static Block game_results,game_create;',marker+r'''
static Block ar_map_a,ar_map_b;
static void ar_tag_first(Arm32Ctx *c){
    if(c->r[0]!=911915992u)exit(32);
    c->r[0]=AR_ONLINE_MAP;ar_map_a(c);
}
static void ar_tag_second(Arm32Ctx *c){
    if(c->r[0]!=911915992u)exit(32);
    c->r[0]=AR_ONLINE_MAP;
    fprintf(stderr,"ARSENAL Online map registered %08x\n",AR_ONLINE_MAP);
    ar_map_b(c);
}
static Block game_results,game_create;''')
    core=sub(core,'    game_clip=lookup',r'''    ar_map_a=lookup[0x1c8b9c];ar_map_b=lookup[0x1c8bb0];
    if(!ar_map_a||!ar_map_b){fprintf(stderr,"Missing map blocks\n");return 2;}
    lookup[0x1c8b9c]=ar_tag_first;lookup[0x1c8bb0]=ar_tag_second;
    game_clip=lookup''')
    header=stock('community.h').replace('#pragma once','')
    header=header[:header.index('    static const uint32_t maps[]')]+'''    if(public_word(p+0x15c)!=9||public_word(p+0x158)!=AR_ONLINE_MAP)return 0;
    int m=3;
'''+header[header.index('    *r=(PublicRoom)'):]
    header=sub(header,'        pub.phase=PUB_HANDOFF;',r'''        uint32_t level=911915992u;
        memcpy(data+0x158,&level,4);
        if(public_word(data+0x11c)==AR_ONLINE_MAP)memcpy(data+0x11c,&level,4);
        pub.phase=PUB_HANDOFF;''')
    s=embed(s,'community.h',marker+'static int ar_online,ar_seats=2,ar_waiting,ar_travel;\n'+header)
    flow=stock('public_flow.inc')
    flow=sub(flow,'    if(!pub.joining&&pub.phase!=PUB_BACK)return 0;',r'''    if(ar_online&&online_run.action==ON_PUBLIC&&online_run.level==3&&
       online_run.stage==ON_WAIT&&online_run.creating==2&&layout_ptr(command,0x58)){
        u32 name=rd(command+0x54);
        if(layout_ptr(name,11)&&ACCESS(uint8_t,name)=='Q'&&
           !_strnicmp(span(name+2,9),"derriese",9))return 0;
        fprintf(stderr,"ARSENAL unsupported room name\n");
    }''')
    flow=sub(flow,'    if(!pub.joining&&pub.phase!=PUB_BACK)return;',r'''    if(!pub.joining&&pub.phase!=PUB_BACK){
        u32 t=rd(command+0x3c);
        if(layout_ptr(t,0x3c))word(t+0x24)=0;
        return;
    }''')
    if lab:
        flow=sub(flow,'        public_collect(n?',r'''        fprintf(stderr,"ARSENAL search total=%u compatible=%d\n",n,n&&public_word(span(buf, MATCH_SIZE)+0x158)==AR_ONLINE_MAP);
        public_collect(n?''')
    flow=sub(flow,'            manual_lobby=front;','            manual_lobby=front;ar_waiting=1;')
    s=embed(s,'public_flow.inc',flow)
    play=sub(stock('online_play.inc'),'online_stop("starting hosted match");','ar_travel=1;online_stop("starting hosted match");')
    s=embed(s,'online_play.inc',play)
    s=embed(s,'desktop_rooms.inc',stock('desktop_rooms.inc').replace('(unsigned)r->map<4','r->map==3').replace('if(!online_request(ON_QUICK,choice.map','if(choice.map!=3||!online_request(ON_QUICK,choice.map'))
    browser=stock('public_window.inc').replace('room_levels[row->map]','L"One Window"').replace('L"SERVER BROWSER"','L"ARSENAL   /   ROOMS"').replace('COD Zombies','Arsenal 9').replace('L"No open rooms"','L"No open Arsenal rooms"')
    browser=browser.replace('L"Host",L"Refresh','L"Back",L"Refresh').replace('browser_go(VIEW_ROOMS)','browser_go(VIEW_NONE)')
    browser=browser.replace('if(LOWORD(wp)==RS_CREATE&&!confirm_switch)browser_go(VIEW_NONE);','if(LOWORD(wp)==RS_CREATE&&!confirm_switch)browser_go(desktop_rooms&&!desktop_rooms->in_game?VIEW_ROOMS:VIEW_NONE);')
    browser=browser.replace('L"Back",L"Refresh','desktop_rooms&&!desktop_rooms->in_game?L"Host setup":L"Back",L"Refresh')
    s=embed(s,'public_window.inc',browser)
    s=embed(s,'pc.inc',stock('pc.inc').replace('key==VK_F5&&!custom_map','key==VK_F5&&(!ar_online||custom_started)'))
    s=embed(s,'fps.inc',stock('fps.inc').replace('loading=custom_map&&!custom_started','loading=custom_map&&!custom_started&&!ar_online'))
    s=sub(s,'return (!network_match&&!room.active)||','return ar_online||(!network_match&&!room.active)||')
    s=sub(s,'!custom_started&&!room.active)custom_enter','!custom_started&&!room.active&&!ar_online)custom_enter')
    s=sub(s,'(solo_enabled||(ar_room()&&room.complete))','(solo_enabled||ar_online||(ar_room()&&room.complete))')
    s=sub(s,'solo_available(player,network_match)||ar_room()', 'solo_available(player,network_match)||ar_online||ar_room()')
    s=sub(s,'if(loc.phase==3)network_match=1;', 'if(loc.phase==3||(active&&ar_online))network_match=1;')
    s=sub(s,'int direction=!!taps[VK_NEXT]', 'int direction=ar_online?0:!!taps[VK_NEXT]')
    # During startup accept only the explicit action from the Play tab.
    # A stale listing or a failed login must never enter the stock map picker.
    s=sub(s,'    if(!pub.phase&&online_run.action&&(back_request',r'''    if(ar_online&&!custom_started&&preview){
        static ULONGLONG no_progress;
        if((back_request||pressedPad&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_BACK))&&!public_visible()){
            should_restart=quit=1;reason=0x463cc;return;
        }
        if(!online_run.action&&(!pub.phase||pub.phase==PUB_HANDOFF)&&loc.phase==UINT32_MAX){
            ULONGLONG now=GetTickCount64();
            if(!no_progress)no_progress=now;
            if(now-no_progress>(ar_travel||pub.phase==PUB_HANDOFF?22000:700)){
                MessageBoxW(wnd,ar_travel||ar_waiting||pub.phase==PUB_HANDOFF?
                    L"The room closed or the connection timed out. Refresh the Server Browser.":
                    L"The Online session could not start. Open Online Profile on the Play tab and reconnect, then try again.",
                    L"Arsenal 9   /   Online",MB_OK|MB_ICONINFORMATION);
                should_restart=quit=1;reason=0x463cc;return;
            }
        }else no_progress=0;
    }
    if(!ar_online&&!pub.phase&&online_run.action&&(back_request''')
    s=sub(s,'    if(pub.phase&&!live_query)public_tick(frame,active,GetTickCount64());',r'''    if(pub.phase&&!live_query){
        int leaving=pub.cancel;
        public_tick(frame,active,GetTickCount64());
        if(leaving&&ar_online&&!pub.phase&&!custom_started&&!active&&preview){
            should_restart=quit=1;reason=0x463cc;return;
        }
    }''')
    s=sub(s,'if(!desktop_rooms||!addr||!keep_profile())return;', 'if(!desktop_rooms||desktop_rooms->operation!=ACCOUNT_EDIT||!addr||!keep_profile())return;')
    s=sub(s,'    if(loading)lstrcpyW(text,room.active?',r'''    if(ar_online&&!custom_started&&online_run.action==ON_PUBLIC&&ar_waiting)
        swprintf(text,112,L"Arsenal   /   Auto-start at %d players   /   Esc to leave",online_run.players);
    else if(loading)lstrcpyW(text,room.active?''')
    s=sub(s,'if(!loading&&!value&&!*latency)return;', 'if(!loading&&!value&&!*latency&&!(ar_online&&!custom_started&&ar_waiting&&online_run.action==ON_PUBLIC))return;')
    qa=''
    if lab:
        qa=r'''    if(!preview&&getenv("AR_NET")){
        if(!strcmp(getenv("AR_NET"),"host")){if(!online_request(ON_PUBLIC,3,2,L""))exit(19);}
        else if(!public_shortcut(0))exit(20);
    }
'''
        s=sub(s,'    playing=active;',r'''    if(!preview&&getenv("AR_NET")){
        if(frame%120==0)fprintf(stderr,"ARSTATE %u active=%d host=%d peer=%d phase=%d stage=%d\n",frame,active,remote.hosting,remote.visible,pub.phase,online_run.stage);
        if(pub.phase==PUB_IDLE&&!pub.joining&&!strcmp(getenv("AR_NET"),"list")){
            quit=1;reason=0x463cc;return;
        }
    }
    playing=active;''')
    s=sub(s,'network_ready=ar_room();',qa+'''    ar_online=!!(desktop_rooms||online_run.action||pub.phase);
    network_ready=ar_room()||ar_online;''')
    s=sub(s,'        init_device();','        init_device();if(ar_online)read_profile();')
    s=s.replace('Arsenal 8','Arsenal 9')
    import account9
    s=account9.apply(s,pc,sub)
    if lab:
        import net_ui
        s=net_ui.drive(s,sub)
        core=sub(core,'static Block ar_map_a,ar_map_b;',r'''static Block ar_dry_next;
void ar_dry_registered(u32 command);
static void ar_dry_check(Arm32Ctx *c){ar_dry_registered(c->r[5]);ar_dry_next(c);}
static Block ar_map_a,ar_map_b;''')
        core=sub(core,'    ar_map_a=lookup',r'''    ar_dry_next=lookup[0x1c8bcc];
    if(!ar_dry_next)return 2;
    lookup[0x1c8bcc]=ar_dry_check;
    ar_map_a=lookup''')
    return s,core
