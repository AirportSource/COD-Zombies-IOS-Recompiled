"""Windows launcher Account tab (src/windows/account_tab.inc).

Tabs become Settings, Play, Account, Updates. Play keeps only the game
launch controls; the Community Hub button moves into the Account tab. The
ACCOUNT_EDIT worker can receive a name and password from the Account tab and
then runs the native sign-in or creation flow without showing its own form.
"""


def once(s, old, new):
    if s.count(old) != 1:
        raise ValueError(f'Account tab: unexpected player source ({s.count(old)}): {old[:90]}')
    return s.replace(old, new)


def windows(s):
    # Worker hand-off: the name and password go once into the private,
    # inherited mapping of an ACCOUNT_EDIT worker. The worker clears them.
    s = once(s, '''    volatile LONG ready;
    volatile LONG stop;
} RoomChoice;''', '''    volatile LONG ready;
    volatile LONG stop;
    int preset;
    char preset_user[33],preset_pass[33];
} RoomChoice;
static int worker_preset;
static char worker_user[33],worker_pass[33];''')
    s = once(s, '        if(selected){choice->selected=*selected;choice->join=1;}',
             '''        if(selected){choice->selected=*selected;choice->join=1;}
        if(operation==ACCOUNT_EDIT&&worker_preset){
            choice->preset=worker_preset;
            memcpy(choice->preset_user,worker_user,33);memcpy(choice->preset_pass,worker_pass,33);
        }''')
    s = once(s, '    ShowWindow(win,SW_SHOW);SetForegroundWindow(win);SetFocus(user);\n    return 1;',
             '    if(!desktop_rooms->preset){ShowWindow(win,SW_SHOW);SetForegroundWindow(win);SetFocus(user);}\n    return 1;')
    s = once(s, '''        if(!profile_form()){finish_account(ACCOUNT_OFFLINE);return;}
    }''', '''        if(!profile_form()){finish_account(ACCOUNT_OFFLINE);return;}
        if(desktop_rooms->preset){
            memcpy(account.user,desktop_rooms->preset_user,33);account.user[32]=0;
            memcpy(account.pass,desktop_rooms->preset_pass,33);account.pass[32]=0;
            SecureZeroMemory(desktop_rooms->preset_pass,sizeof desktop_rooms->preset_pass);
            account.creating=desktop_rooms->preset==2;account.action=1;
        }
    }''')

    # Launcher tab strip: Settings, Play, Account, Updates.
    s = once(s, '''        choice(L"Settings",SETTINGS_TAB,28,16,109,46);
        choice(L"Play",MAPS_TAB,142,16,72,46);
        choice(L"Community Hub",COMMUNITY_BTN,219,16,161,46);
        choice(L"Updates",UPDATES_BTN,385,16,107,46);''', '''        choice(L"Settings",SETTINGS_TAB,28,16,109,46);
        choice(L"Play",MAPS_TAB,142,16,80,46);
        account_controls(p);
        choice(L"Updates",UPDATES_BTN,362,16,130,46);''')
    # Play: game launch only.
    s = once(s, '        choice(L"Online Profile",AR_PROFILE,28,182,188,42);\n', '')
    s = once(s, 'choice(L"Server Browser   F5",SERVER_BROWSER,226,182,266,42);',
             'choice(L"Server Browser   F5",SERVER_BROWSER,28,182,464,42);')
    s = once(s, '    label(dc,0,ASH,28,507,464,24,DT_LEFT,L"Link your Online profile to share public match results.");\n', '')
    s = once(s, 'static u32 profile_input(int secret,u32 answer);\n/* The catalog',
             '#include "account_tab.inc"\nstatic u32 profile_input(int secret,u32 answer);\n/* The catalog')
    # map_tab(0) Settings, (1) Play, (2) Account.
    s = once(s, '''static void map_tab(int open){
    HWND p=panel.window;
    panel.custom=open;
    for(HWND c=GetWindow(p,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)){
        int id=GetDlgCtrlID(c);
        if(id==SETTINGS_TAB||id==MAPS_TAB||id==COMMUNITY_BTN||id==UPDATES_BTN||id==IDCANCEL||id==APPLY)continue;
        ShowWindow(c,(id==BASE_GAME||id==AR_NAME||id==SERVER_BROWSER||id==AR_HOST||id==AR_PREV||id==AR_NEXT||id==AR_COUNT_BTN||id==AR_PROFILE||id==MAP_HOST||id==MAP_JOIN)==open?SW_SHOWNA:SW_HIDE);
    }
    SetDlgItemTextW(p,IDCANCEL,L"Exit");
    SetDlgItemTextW(p,APPLY,open?L"Play Solo":L"Done");
    SetFocus(GetDlgItem(p,open?MAP_HOST:APPLY));
    RedrawWindow(p,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}''', '''static void map_tab(int open){
    HWND p=panel.window;
    acct.open=open==2;
    panel.custom=open==1;
    for(HWND c=GetWindow(p,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)){
        int id=GetDlgCtrlID(c);
        if(id==SETTINGS_TAB||id==MAPS_TAB||id==ACCOUNT_TAB||id==UPDATES_BTN||id==IDCANCEL||id==APPLY)continue;
        int play=id==BASE_GAME||id==AR_NAME||id==SERVER_BROWSER||id==AR_HOST||id==AR_PREV||id==AR_NEXT||id==AR_COUNT_BTN||id==MAP_HOST||id==MAP_JOIN;
        int shown=acct_is(id)?acct_visible(id):acct.open?0:play==panel.custom;
        ShowWindow(c,shown?SW_SHOWNA:SW_HIDE);
    }
    SetDlgItemTextW(p,IDCANCEL,L"Exit");
    SetDlgItemTextW(p,APPLY,panel.custom?L"Play Solo":L"Done");
    SetFocus(GetDlgItem(p,panel.custom?MAP_HOST:APPLY));
    if(acct.open)account_shown();
    RedrawWindow(p,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}''')
    s = once(s, '''    if(id==SETTINGS_TAB||id==MAPS_TAB){
        int selected=panel.custom==(id==MAPS_TAB);''', '''    if(id==SETTINGS_TAB||id==MAPS_TAB||id==ACCOUNT_TAB){
        int selected=id==ACCOUNT_TAB?acct.open:!acct.open&&panel.custom==(id==MAPS_TAB);''')
    s = once(s, '(id==APPLY||id==ROOM_ACTION||id==RS_CONNECT||id==RS_CREATE)?',
             '(id==APPLY||id==ROOM_ACTION||id==RS_CONNECT||id==RS_CREATE||id==ACC_GO)?')
    s = once(s, '''    if(id==SHOWFPS||id==NOAIM||id==PING_BTN){
        int on=id==SHOWFPS?''', '''    if(id==SHOWFPS||id==NOAIM||id==PING_BTN||id==ACC_SHARE){
        int on=id==ACC_SHARE?acct.share:id==SHOWFPS?''')
    s = once(s, '    if(!panel.type&&panel.custom){map_page(out);return;}',
             '    if(!panel.type&&acct.open){account_page(out);return;}\n    if(!panel.type&&panel.custom){map_page(out);return;}')
    s = once(s, '''        if(!panel.type&&(id==MAPS_TAB||id==SETTINGS_TAB)&&HIWORD(wp)==BN_CLICKED){''',
             '''        if(!panel.type&&account_command(window,id,HIWORD(wp)))return 0;
        if(!panel.type&&(id==MAPS_TAB||id==SETTINGS_TAB)&&HIWORD(wp)==BN_CLICKED){''')
    s = once(s, 'static LRESULT CALLBACK panel_proc(HWND window,UINT msg,WPARAM wp,LPARAM lp){\n    switch(msg){',
             'static LRESULT CALLBACK panel_proc(HWND window,UINT msg,WPARAM wp,LPARAM lp){\n'
             '    if(msg==WM_TIMER&&wp==747){account_tick(window);return 0;}\n    switch(msg){')
    s = once(s, '''                int id=GetDlgCtrlID(GetFocus());
                if(id==SETTINGS_TAB||id==MAPS_TAB||id==BASE_GAME||id==LEAVE_MAP){''', '''                int id=GetDlgCtrlID(GetFocus());
                if(!type&&account_enter(p,id))continue;
                if(id==SETTINGS_TAB||id==MAPS_TAB||id==BASE_GAME||id==LEAVE_MAP){''')
    s = once(s, '''    DestroyWindow(p);
    if(wnd){SetForegroundWindow(wnd);SetFocus(wnd);reset_controls();}''', '''    if(!type)account_close();
    DestroyWindow(p);
    if(wnd){SetForegroundWindow(wnd);SetFocus(wnd);reset_controls();}''')
    # Community Hub opens with the signed-in account.
    s = once(s, '                else if(account_status==ACCOUNT_VERIFIED)lstrcpynW(accountName,launcher_user,34);',
             '''                else if(acct.name[0])MultiByteToWideChar(CP_UTF8,0,acct.name,-1,accountName,34);
                else if(account_status==ACCOUNT_VERIFIED)lstrcpynW(accountName,launcher_user,34);''')
    return s
