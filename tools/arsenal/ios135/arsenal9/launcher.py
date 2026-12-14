"""Use the stock settings and room controls with a dedicated Arsenal play tab."""
def launcher(s,win,base,lab,sub):
    panel=win('panel.inc')
    panel=sub(panel,'MAP_HOST,MAP_JOIN};','MAP_HOST,MAP_JOIN,AR_NAME,AR_HOST,AR_COUNT_BTN,AR_PROFILE};')
    panel=sub(panel,'id==MAP_LIST||id==MAP_HOST','id==AR_NAME||id==SERVER_BROWSER||id==AR_HOST||id==AR_COUNT_BTN||id==AR_PROFILE||id==MAP_HOST')
    panel=sub(panel,'open?L"Back":L"Exit"','L"Exit"')
    panel=sub(panel,'open?L"Play Solo":L"Play"','open?L"Play Solo":L"Done"')
    panel=sub(panel,'SetFocus(open?panel.maps:GetDlgItem(p,APPLY));','SetFocus(GetDlgItem(p,open?MAP_HOST:APPLY));')
    panel=panel[:panel.index('static void map_page(')]+(base/'play_page.inc').read_text()+panel[panel.index('static void draw_map_row('):]
    panel=sub(panel,'if(panel.custom){map_tab(0);return;}','')
    panel=sub(panel,'if(panel.custom){map_tab(0);continue;}','if(!type&&!panel.custom){map_tab(1);continue;}')
    panel=sub(panel,'if(!selected_custom_map())return 0;', 'if(!selected_custom_map()||panel.type)return 0;')
    panel=sub(panel,'if((panel.custom||custom_map)&&(id==ROOMS||id==PROFILE_BTN||id==SERVER_BROWSER))return 0;',
        '''if(!panel.type&&HIWORD(wp)==BN_CLICKED){
            if(id==AR_PROFILE){
                launch_monitor=MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST);
                edit_profile(window);
                if(pending_view==VIEW_BROWSER){pending_view=VIEW_NONE;SendMessageW(window,WM_COMMAND,SERVER_BROWSER,0);}
                return 0;
            }
            if(id==AR_COUNT_BTN){
                ar_seats=ar_seats==4?2:ar_seats+1;
                SetDlgItemTextW(window,id,ar_seats==2?L"2 players":ar_seats==3?L"3 players":L"4 players");
                return 0;
            }
            if(id==AR_HOST){
                if(online_request(ON_PUBLIC,3,ar_seats,L""))finish_panel(APPLY);
                return 0;
            }
        }
        if(id==ROOMS||id==PROFILE_BTN||id==COMMUNITY_BTN||id==UPDATES_BTN)return 0;
        if(!panel.type&&!panel.custom&&(id==APPLY||id==IDOK)){map_tab(1);return 0;}''')
    panel=sub(panel,'L"Call of Duty   /   Zombies"', 'L"Arsenal 9   /   One Window"')
    panel=sub(panel,'choice(L"Community Hub",COMMUNITY_BTN,264,396,228,42);','')
    panel=sub(panel,'choice(L"Aim Assist",NOAIM,28,396,228,42);','choice(L"Aim Assist",NOAIM,28,396,464,42);')
    panel=sub(panel,'choice(L"Custom Maps",MAPS_TAB,193,16,156,46);','choice(L"Play",MAPS_TAB,193,16,156,46);')
    panel=sub(panel,'choice(L"Online Profile",PROFILE_BTN,28,446,width-56,42);',r'''choice(L"Online Profile",AR_PROFILE,28,182,188,42);
        choice(L"Server Browser   F5",SERVER_BROWSER,226,182,266,42);
        choice(ar_seats==2?L"2 players":ar_seats==3?L"3 players":L"4 players",AR_COUNT_BTN,145,233,130,39);
        choice(L"Host Online",AR_HOST,285,233,207,39);
        wchar_t alias[21]=L"Player";
        if(*ini)GetPrivateProfileStringW(L"Rooms",L"Alias",L"Player",alias,21,ini);
        HWND name=control(L"EDIT",alias,AR_NAME,151,360,341,34,ES_AUTOHSCROLL|ES_CENTER|WS_BORDER);
        SendMessageW(name,EM_SETLIMITTEXT,13,0);''')
    panel=sub(panel,'choice(L"Updates",UPDATES_BTN,307,496,185,42);','')
    panel=sub(panel,'if(custom_map&&!entry)choice(L"Leave Custom Map"','if(custom_map&&type==1)choice(L"Leave Match"')
    panel=sub(panel,'else if(!entry)choice(L"Host / Join",ROOMS,28,height-61,150,39);','')
    panel=sub(panel,'profile_probe_start(p);SetTimer(p,745,110,NULL);','map_tab(1);')
    panel=sub(panel,'if(!type){KillTimer(p,745);profile_probe_end();}','')
    panel=sub(panel,'if(wnd)EnableWindow(wnd,FALSE);','if(!type)map_tab(1);\n    if(wnd)EnableWindow(wnd,FALSE);')
    panel=sub(panel,'if(!type)height+=50;','if(!type)height=632;')
    panel=panel.replace('browser&&!panel.custom&&msg.wParam==VK_F5','type!=2&&msg.wParam==VK_F5').replace('msg->wParam==VK_F5&&!custom_map','msg->wParam==VK_F5')
    panel=panel.replace('id==MAP_HOST||id==MAP_JOIN||id==SHOWFPS','id==AR_HOST||id==AR_COUNT_BTN||id==AR_PROFILE||id==MAP_HOST||id==MAP_JOIN||id==SHOWFPS')
    panel=panel.replace('if(next==VIEW_ROOMS)PostMessageW(p,WM_COMMAND,MAKEWPARAM(ROOMS,BN_CLICKED),0);','if(next==VIEW_ROOMS)SetFocus(GetDlgItem(p,AR_HOST));')
    panel=panel.replace('L"Host Co-op"','L"Host LAN"').replace('L"Join Co-op"','L"Join LAN"')
    panel=panel.replace('if(!(msg.lParam&(1u<<30)))SendMessageW(GetDlgItem(p,SERVER_BROWSER),BM_CLICK,0,0);','if(!(msg.lParam&(1u<<30)))SendMessageW(p,WM_COMMAND,SERVER_BROWSER,0);')
    panel=panel.replace('if(next==VIEW_ROOMS)SetFocus(GetDlgItem(p,AR_HOST));','if(next==VIEW_ROOMS)SetFocus(GetDlgItem(p,AR_HOST));else if(next==VIEW_SETTINGS)map_tab(0);')
    panel=panel.replace('if(custom_map&&type==1)choice(L"Leave Match",LEAVE_MAP,28,tools?496:446,width-56,42);','''if(custom_map&&type==1){
        int y=tools?496:446;
        choice(L"Leave Match",LEAVE_MAP,28,y,196,42);
        choice(L"Server Browser   F5",SERVER_BROWSER,234,y,258,42);
    }''')
    ui=win('room_ui.inc')
    ui=sub(ui,'if(*ini)GetPrivateProfileStringW(L"Rooms",L"Alias",L"Player",alias,21,ini);','if(window_lobby&&owner)ar_name(owner,alias);')
    ui=ui.replace('Local network   /   PC + Android','Arsenal 9   /   Local network').replace('L"One Window":page','L"Arsenal 9":page')
    ui=ui.replace('No One Window room found. Start a host on the same network and try again.', 'No matching room found. Check that the host has Arsenal 9 open on this network.')
    ui=ui.replace('COD Zombies   /   Co-op Rooms','Arsenal 9   /   Co-op Room')
    if lab:
        from ui_trial import trial
        panel,ui=trial(panel,ui,sub)
        s=sub(s,'if(!preview&&getenv("CODZ_TEST_ROOM"))room_trial();','if(!preview&&!room.active&&getenv("CODZ_TEST_ROOM"))room_trial();')
    panel=sub(panel,'#include "room_ui.inc"',ui)
    s=sub(s,'#include "panel.inc"',panel)
    s=sub(s,'#include "profile.inc"',win('profile.inc').replace('CODZombies-PC','COD-Zombies-Recompiled').replace('settings.ini','arsenal9.ini').replace('if(!addr||!keep_profile())','if(!desktop_rooms||!addr||!keep_profile())'))
    s=sub(s,'if(desktop_rooms||joining_on_start)exit(4);','''if(desktop_rooms&&desktop_rooms->operation==ROOMS_PICKER)exit(4);
    prepare_options();
    if(preview&&!launcher_start())exit(0);''')
    if lab:s=sub(s,'if(preview&&!launcher_start())','if((preview||getenv("AR_UI"))&&!launcher_start())')
    s=sub(s,'int restart_requested(void){return 0;}','int restart_requested(void){return preview&&should_restart;}')
    return s
