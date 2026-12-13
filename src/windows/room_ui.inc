/* Modal rooms page of the launcher. Settings remain a draft until launch. */
enum { ROOMS_LAN, ROOMS_ONLINE };
static struct {
    HWND window;
    int page,done,can,ready,count,was_public;
    u32 mask;
    wchar_t error[180];
} lobby;
static int window_lobby;
static const wchar_t *room_levels[]={L"Nacht der Untoten",L"Zombie Verr\u00fcckt",L"Shi No Numa",L"Der Riese",L"One Window"};
static int room_mode(void){
    return (int)SendDlgItemMessageW(lobby.window,RS_MODE,CB_GETCURSEL,0,0);
}
#include "browser_ui.inc"
static void room_paint(HDC out){
    int page=lobby.page;
    night_scene(out,panel.side,520,panel.height);night_tally(out,30,23);
    label(out,2,LITE,72,17,298,46,DT_LEFT,window_lobby?L"One Window":page==3?L"Public Rooms":page!=2?L"Co-op Rooms":
          !room.host?L"Co-op Room":!directory.publish?(lobby.was_public?L"Unlisted Room":L"Private Room"):room.count>=4?L"Room Full":
          directory.status==1?L"Public Room":directory.status<0?L"Not Listed":L"Listing Room\u2026");
    wchar_t info[64];
    if(page==2)swprintf(info,64,L"%d / 4 PLAYERS",room.count);
    else if(page==3)swprintf(info,64,L"%d ROOM%ls",shown,shown!=1?L"S":L"");
    else lstrcpyW(info,L"2 \u2013 4 PLAYERS");
    label(out,0,ASH,330,23,162,34,DT_RIGHT,info);
    rectfill(out,28,74,464,1,TILE);rectfill(out,28,493,464,1,TILE);
    if(page==3){browser_paint(out);return;}
    if(!page){
        int direct=room_mode()==ROOMS_ONLINE;
        int listed=SendMessageW(rchild(RS_ONAME),CB_GETCURSEL,0,0)==0;
        label(out,0,ASH,28,81,296,22,DT_LEFT,L"Network");
        if(direct){
            label(out,1,LITE,28,151,154,32,DT_LEFT,L"Visibility");
            label(out,0,ASH,28,192,464,27,DT_LEFT,listed?
                L"Listed in Server Browser. Use a verified Online profile.":
                L"Private. Share your exact Online name to invite friends.");
        }else{
            label(out,1,LITE,28,151,133,30,DT_LEFT,L"Your Name");
            label(out,0,ASH,28,194,464,25,DT_LEFT,L"For players on the same local network.");
        }
        rectfill(out,28,229,464,1,TILE);
        label(out,0,ORANGE,28,239,390,23,DT_LEFT,direct?(listed?L"HOST A PUBLIC MATCH":L"HOST A PRIVATE MATCH"):L"CREATE A ROOM");
        label(out,0,ASH,28,266,155,22,DT_LEFT,L"Map");
        if(direct)label(out,0,ASH,233,266,125,22,DT_LEFT,L"Start Match");
        rectfill(out,28,347,464,1,TILE);
        label(out,0,ORANGE,28,357,457,24,DT_LEFT,direct?L"JOIN A PRIVATE MATCH BY HOST NAME":L"JOIN WITH A CODE");
        if(lobby.error[0])label(out,0,ORANGE,28,425,465,26,DT_LEFT|DT_END_ELLIPSIS,lobby.error);
        else label(out,0,ASH,28,425,464,26,DT_LEFT,direct?
            (SendMessageW(rchild(RS_PLAYERS),CB_GETCURSEL,0,0)==3?
                L"Manual start. Press Start Game when a guest joins.":
                L"For public matches, use Server Browser."):
            L"Paste the host's 16-character code.");
        if(direct)label(out,0,ASH,184,514,136,39,DT_RIGHT,L"On this map");
    }else if(page==1){
        label(out,2,LITE,28,168,464,50,DT_CENTER,L"Joining room\u2026");
        label(out,1,ASH,28,225,464,32,DT_CENTER,window_lobby?L"Looking for a host on this network":L"Checking room code");
    }else{
        if(!room.host||window_lobby)label(out,0,ASH,28,90,120,26,DT_LEFT,L"MAP");
        label(out,1,LITE,210,90,282,26,DT_RIGHT,room_levels[room.level]);
        for(int i=0;i<4;i++){
            int y=135+i*52;
            int set=i<room.count,ready=room.ready_mask&(1u<<i);
            rectfill(out,28,y,464,44,set?TILE:RGB(27,30,33));
            label(out,1,set?LITE:ASH,42,y,295,44,DT_LEFT|DT_END_ELLIPSIS,set?room.names[i]:L"Open Slot");
            if(set)label(out,0,ready?RGB(134,219,168):ASH,345,y,131,44,DT_RIGHT,
                          !i?L"HOST":ready?L"READY":L"WAITING");
        }
        if(window_lobby){
            label(out,1,ORANGE,28,353,464,32,DT_LEFT,L"Local network   /   PC + Android");
            label(out,0,LITE,28,393,464,27,DT_LEFT,room.host?
                L"Open on this network. Friends select Join Co-op.":
                L"The host will start the match when everyone is ready.");
            label(out,0,ASH,28,428,464,27,DT_LEFT,room.host?
                (room_can_start()?L"Everyone is ready.":L"Windows needs local network access to host."):
                (room.ready?L"You are ready.":L"Select Ready to confirm."));
        }else if(room.host){
            label(out,0,directory.publish?ORANGE:ASH,28,353,463,22,DT_LEFT,
                  directory.publish?(directory.status<0?L"DIRECTORY UNAVAILABLE \u00b7 RETRYING":
                  L"CODE SHARED WITH ALL PLAYERS ON THIS NETWORK"):L"ROOM CODE");
            label(out,0,ASH,28,424,464,27,DT_LEFT,room_can_start()?L"Everyone is ready. Start the match when you like.":
                directory.publish?L"Unlisting hides the room. The code still works.":
                lobby.was_public?L"The code works until the room closes.":room.count<2?L"Share this code with your friends.":L"Waiting for players to get ready.");
        }else{
            label(out,1,LITE,28,350,464,34,DT_LEFT,room.ready?L"You're ready.":L"Select Ready to confirm.");
            label(out,0,ASH,28,392,464,35,DT_LEFT,L"The game will open when the host starts the match.");
        }
    }
}
static void room_refresh(int force){
    if(!force&&lobby.page==2&&room.count==lobby.count&&room.ready_mask==lobby.mask&&
       room_can_start()==lobby.can&&room.ready==lobby.ready)return;
    lobby.count=room.count;lobby.mask=room.ready_mask;lobby.can=room_can_start();lobby.ready=room.ready;
    HWND action=rchild(ROOM_ACTION);
    if(lobby.page==2){
        SetWindowTextW(action,room.host?L"Start Match":room.ready?L"Not Ready":L"Ready");
        EnableWindow(action,!room.host||lobby.can);InvalidateRect(action,NULL,FALSE);
    }
    InvalidateRect(lobby.window,NULL,FALSE);
}
static void room_mode_ui(void){
    int direct=room_mode()==ROOMS_ONLINE,show=!lobby.page;
    int browse=lobby.page==3,host=lobby.page==2&&room.host;
    SetWindowTextW(rchild(RS_BROWSE),direct?L"Server Browser":L"Public Rooms");
    ShowWindow(rchild(RS_BROWSE),show?SW_SHOW:SW_HIDE);
    ShowWindow(rchild(RS_REFRESH),browse?SW_SHOW:SW_HIDE);
    ShowWindow(rchild(RS_CONNECT),browse?SW_SHOW:SW_HIDE);
    ShowWindow(rchild(RS_LIST),browse&&shown?SW_SHOW:SW_HIDE);
    ShowWindow(rchild(RS_PUBLIC),host&&!window_lobby?SW_SHOW:SW_HIDE);
    SetWindowTextW(rchild(RS_PUBLIC),directory.publish?L"Unlist Room":L"List Room");
    InvalidateRect(rchild(RS_PUBLIC),NULL,FALSE);
    ShowWindow(rchild(RS_ONAME),show&&direct?SW_SHOW:SW_HIDE);
    MoveWindow(rchild(RS_NAME),panel.side+165,browse?383:151,327,30,TRUE);
    ShowWindow(rchild(RS_NAME),browse||(show&&!direct)?SW_SHOW:SW_HIDE);
    ShowWindow(rchild(RS_INVITE),show&&!direct?SW_SHOW:SW_HIDE);
    ShowWindow(rchild(RS_HOSTNAME),show&&direct?SW_SHOW:SW_HIDE);
    ShowWindow(rchild(RS_PLAYERS),show&&direct?SW_SHOW:SW_HIDE);
    ShowWindow(rchild(RS_QUICK),show&&direct?SW_SHOW:SW_HIDE);
    MoveWindow(rchild(RS_MAP),panel.side+28,296,direct?197:283,210,TRUE);
    MoveWindow(rchild(RS_CREATE),panel.side+(direct?359:328),293,direct?133:164,39,TRUE);
    SetWindowTextW(rchild(RS_CREATE),direct?L"Host":L"Create Room");
    InvalidateRect(rchild(RS_CREATE),NULL,FALSE);
}
static void room_page(int page){
    lobby.page=page;
    if(!page)lobby.was_public=0;
    if(page!=3){shown=0;SendMessageW(rchild(RS_LIST),LB_RESETCONTENT,0,0);}
    for(int id=RS_NAME;id<=RS_JOIN;id++)ShowWindow(rchild(id),page?SW_HIDE:SW_SHOW);
    room_mode_ui();
    if(page==2&&room.host)SetWindowTextW(rchild(RS_CODE),room.invite);
    else SetWindowTextW(rchild(RS_CODE),L"");
    for(int id=RS_CODE;id<=RS_COPY;id++)ShowWindow(rchild(id),page==2&&room.host&&!window_lobby?SW_SHOW:SW_HIDE);
    ShowWindow(rchild(ROOM_ACTION),page==2?SW_SHOW:SW_HIDE);
    SetWindowTextW(rchild(RS_BACK),(!page||page==3)?L"Back":page==1?L"Cancel":L"Leave Room");
    room_refresh(1);
    SetFocus(rchild(!page?RS_MODE:page==3?RS_REFRESH:page==1?RS_BACK:room.host?(window_lobby?RS_BACK:RS_COPY):ROOM_ACTION));
}
static void room_reset_page(void){
    if(window_lobby){
        if(room.error[0]){KillTimer(lobby.window,1);MessageBoxW(lobby.window,room.host?L"Could not open the room. Check the local network.":
            L"No One Window room found. Start a host on the same network and try again.",L"One Window",MB_ICONINFORMATION);}
        lobby.done=-1;return;
    }
    lstrcpynW(lobby.error,room.error,180);
    room_clear();room_page(0);
}
static void room_tick(void){
    if(desktop_rooms&&InterlockedCompareExchange(&desktop_rooms->stop,0,0)){lobby.done=-1;return;}
    if(!lobby.page||lobby.done)return;
    if(lobby.page==3){directory_tick();browser_update();return;}
    room_pump();
    int status=directory.status;
    if(lobby.page==2&&room.host)directory_tick();
    if(room.error[0]){room_reset_page();return;}
    if(room.start){lobby.done=1;return;}
    if(lobby.page==1&&room.count>=2)room_page(2);
    else if(lobby.page==2)room_refresh(status!=directory.status);
}
/* This dialog belongs to the launcher or an isolated chooser. Never
 * initialise a second LAN room against the game thread's active sockets. */
static int allow_session_switch(int host){
    if(!desktop_rooms||desktop_rooms->direct)return 1;
    return MessageBoxW(lobby.window,host?
        L"Leave your current session and host this match?":
        L"Leave your current session and join a new match?",
        L"Switch session",MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES;
}
static void room_browser(void){
    if(lobby.done)return;
    if((lobby.page==1||lobby.page==2)&&MessageBoxW(lobby.window,
       L"Leave this LAN room to open Server Browser?",L"Co-op Rooms",
       MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return;
    if(lobby.page)room_reset_page();
    if(desktop_rooms)desktop_rooms->next=VIEW_BROWSER;
    else public_open(GetTickCount64());
    lobby.done=1;
}
static void room_click(int id){
    HWND w=lobby.window;
    if(id==RS_BACK||id==IDCANCEL){
        if(lobby.page)room_reset_page();else lobby.done=-1;
    }else if(id==RS_BROWSE&&!lobby.page){
        if(room_mode()==ROOMS_ONLINE){
            room_browser();
            return;
        }
        lobby.error[0]=0;directory_begin(ROOM_PORT);room_page(3);room_tick();
    }else if(id==RS_REFRESH&&lobby.page==3){
        directory.scan=0;directory.beat=0;room_tick();
    }else if(id==RS_PUBLIC){
        if(lobby.page==2&&room.host){
            directory_visibility(!directory.publish);
            lobby.was_public=1;
        }
        else return;
        lobby.error[0]=0;room_mode_ui();room_refresh(1);
    }else if(id==RS_CONNECT&&lobby.page==3){
        int i=picked_card();if(i<0)return;
        LobbyCard c=displayed[i];
        directory_tick();
        int found=0;
        for(int j=0;j<directory.n;j++)if(c.map==directory.rows[j].map&&same_card(&c,directory.rows+j))found=1;
        if(!found){browser_update();return;}
        if(c.kind!=B_LAN)return;
        {
            wchar_t code[17],alias[21];GetDlgItemTextW(w,RS_NAME,alias,21);
            if(!alias[0]||wcsspn(alias,L" \t")==wcslen(alias)){
                lstrcpyW(lobby.error,L"Choose a room nickname.");
                SetFocus(rchild(RS_NAME));room_refresh(1);return;
            }
            directory_code(&c,code);SetWindowTextW(rchild(RS_INVITE),code);
        }
        directory_stop();
        SendMessageW(rchild(RS_MODE),CB_SETCURSEL,ROOMS_LAN,0);
        SendMessageW(rchild(RS_MAP),CB_SETCURSEL,c.map,0);
        room_page(0);room_click(RS_JOIN);
    }else if((id==RS_CREATE||id==RS_JOIN||id==RS_QUICK)&&!lobby.page&&room_mode()==ROOMS_ONLINE){
        wchar_t target[64]={0};
        GetDlgItemTextW(w,RS_HOSTNAME,target,64);
        int level=(int)SendMessageW(rchild(RS_MAP),CB_GETCURSEL,0,0);
        int which=(int)SendMessageW(rchild(RS_PLAYERS),CB_GETCURSEL,0,0);
        int listed=SendMessageW(rchild(RS_ONAME),CB_GETCURSEL,0,0)==0;
        int action=id==RS_JOIN?ON_JOIN:id==RS_CREATE?(listed?ON_PUBLIC:ON_HOST):ON_QUICK;
        if(!online_request(action,level,which>=0&&which<3?which+2:0,target)){
            lstrcpyW(lobby.error,L"Enter the host's Online name (up to 31 bytes).");
            SetFocus(rchild(RS_HOSTNAME));room_refresh(1);return;
        }
        if(!allow_session_switch(id==RS_CREATE)){online_stop("cancelled");return;}
        lobby.done=1;
    }else if((id==RS_CREATE||id==RS_JOIN)&&!lobby.page){
        wchar_t alias[21],code[112];
        GetDlgItemTextW(w,RS_NAME,alias,21);
        GetDlgItemTextW(w,RS_INVITE,code,112);
        int n=0;
        for(int j=0;code[j];j++)if(!iswspace(code[j])&&code[j]!=L'-')code[n++]=code[j];
        code[n]=0;
        int level=(int)SendMessageW(rchild(RS_MAP),CB_GETCURSEL,0,0);
        if(!alias[0]||wcsspn(alias,L" \t")==wcslen(alias)){
            lstrcpyW(lobby.error,L"Choose a room nickname.");room_refresh(1);return;
        }
        if(!allow_session_switch(id==RS_CREATE))return;
        int ok=room_relay(alias,NULL,ROOM_PORT,level,id==RS_CREATE?NULL:code);
        if(!ok){room_reset_page();return;}
        lobby.error[0]=0;
        if(*ini)WritePrivateProfileStringW(L"Rooms",L"Alias",alias,ini);
        SetWindowTextW(rchild(RS_COPY),L"Copy");
        room_page(room.host?2:1);
    }else if(id==RS_COPY&&lobby.page==2&&room.host){
        HWND code=rchild(RS_CODE);
        SendMessageW(code,EM_SETSEL,0,-1);SendMessageW(code,WM_COPY,0,0);
        SetWindowTextW(rchild(RS_COPY),L"Copied");
        InvalidateRect(rchild(RS_COPY),NULL,FALSE);
    }else if(id==ROOM_ACTION&&lobby.page==2){
        if(room.host){
            if(room_launch())lobby.done=1;
        }else{room.ready=!room.ready;room.dirty=1;}
        room_tick();
    }
}
static LRESULT CALLBACK room_proc(HWND window,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CLOSE:lobby.done=-1;return 0;
    case WM_TIMER:room_tick();return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC out=BeginPaint(window,&ps);room_paint(out);EndPaint(window,&ps);return 0;
    }
    case WM_MEASUREITEM:
        if(wp==RS_MODE||wp==RS_MAP||wp==RS_PLAYERS||wp==RS_ONAME){((MEASUREITEMSTRUCT*)lp)->itemHeight=25;return TRUE;}
        if(wp==RS_LIST){((MEASUREITEMSTRUCT*)lp)->itemHeight=46;return TRUE;}
        break;
    case WM_CTLCOLORLISTBOX:case WM_CTLCOLOREDIT:case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp,LITE);SetBkColor((HDC)wp,TILE);
        SetDCBrushColor((HDC)wp,TILE);return (LRESULT)GetStockObject(DC_BRUSH);
    case WM_DRAWITEM:
        if(wp==RS_MODE||wp==RS_MAP||wp==RS_PLAYERS||wp==RS_ONAME){
            DRAWITEMSTRUCT *it=(DRAWITEMSTRUCT*)lp;RECT r=it->rcItem;
            int hot=(it->itemState&ODS_SELECTED)&&!(it->itemState&ODS_COMBOBOXEDIT);
            rectfill(it->hDC,r.left,r.top,r.right-r.left,r.bottom-r.top,hot?RED:TILE);
            wchar_t name[100]={0};
            if(it->itemID!=(UINT)-1&&SendMessageW(it->hwndItem,CB_GETLBTEXTLEN,it->itemID,0)<99)
                SendMessageW(it->hwndItem,CB_GETLBTEXT,it->itemID,(LPARAM)name);
            label(it->hDC,1,LITE,r.left+7,r.top,r.right-r.left-8,r.bottom-r.top,DT_LEFT,name);
        }else if(wp==RS_LIST)browser_row((DRAWITEMSTRUCT*)lp);
        else paint_choice((DRAWITEMSTRUCT*)lp);
        return TRUE;
    case WM_COMMAND:
        if(LOWORD(wp)==RS_LIST&&lobby.page==3){
            if(HIWORD(wp)==LBN_SELCHANGE){lobby.error[0]=0;browser_selection();}
            if(HIWORD(wp)==LBN_DBLCLK)room_click(RS_CONNECT);
            return 0;
        }
        if((LOWORD(wp)==RS_MODE||LOWORD(wp)==RS_ONAME||LOWORD(wp)==RS_PLAYERS)&&HIWORD(wp)==CBN_SELCHANGE){lobby.error[0]=0;room_mode_ui();room_refresh(1);}
        if(!HIWORD(wp))room_click(LOWORD(wp));
        return 0;
    }
    return DefWindowProcW(window,msg,wp,lp);
}
static HWND room_field(const wchar_t *text,int id,int x,int y,int width,int limit,DWORD style){
    HWND field=control(L"EDIT",text,id,x,y,width,30,WS_BORDER|ES_AUTOHSCROLL|style);
    SendMessageW(field,EM_SETLIMITTEXT,limit,0);
    SendMessageW(field,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELONG(6,6));
    return field;
}
static int room_dialog(HWND owner){
    if(!room_init())return 0;
    WNDCLASSW cls={.lpfnWndProc=room_proc,.lpszClassName=L"CODZRoomsV1",.hInstance=GetModuleHandleW(NULL),
                   .hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512))};
    if(!RegisterClassW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return 0;
    RECT rect;
    if(owner)GetWindowRect(owner,&rect);
    else{
        RECT area=desktop_rooms->work,bounds={0,0,520+panel.side,panel.height};
        AdjustWindowRect(&bounds,WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|WS_MINIMIZEBOX,FALSE);
        int width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;
        rect.left=(area.left+area.right-width)/2;rect.top=(area.top+area.bottom-height)/2;
        rect.right=rect.left+width;rect.bottom=rect.top+height;
    }
    HWND p=CreateWindowExW(WS_EX_CONTROLPARENT,cls.lpszClassName,L"COD Zombies   /   Co-op Rooms",
        WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|WS_MINIMIZEBOX,rect.left,rect.top,rect.right-rect.left,
        rect.bottom-rect.top,owner,NULL,cls.hInstance,NULL);
    if(!p)return 0;
    memset(&lobby,0,sizeof lobby);lobby.window=p;night_chrome(p);
    panel.window=p;
    wchar_t alias[21]=L"Player";
    if(*ini)GetPrivateProfileStringW(L"Rooms",L"Alias",L"Player",alias,21,ini);
    HWND mode=control(L"COMBOBOX",L"",RS_MODE,28,105,279,140,CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|CBS_DROPDOWNLIST|WS_VSCROLL);
    SendMessageW(mode,CB_ADDSTRING,0,(LPARAM)L"Local Network");
    SendMessageW(mode,CB_ADDSTRING,0,(LPARAM)L"Internet   /   Online P2P");
    SendMessageW(mode,CB_SETCURSEL,ROOMS_ONLINE,0);
    choice(L"Public Rooms",RS_BROWSE,319,99,173,38);
    HWND visibility=control(L"COMBOBOX",L"",RS_ONAME,181,151,311,140,CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|CBS_DROPDOWNLIST|WS_VSCROLL);
    SendMessageW(visibility,CB_ADDSTRING,0,(LPARAM)L"Public");
    SendMessageW(visibility,CB_ADDSTRING,0,(LPARAM)L"Private");
    SendMessageW(visibility,CB_SETCURSEL,0,0);
    choice(L"List Room",RS_PUBLIC,28,83,173,38);
    control(L"LISTBOX",L"",RS_LIST,28,137,464,232,
            LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT|WS_VSCROLL|WS_BORDER);
    choice(L"Refresh",RS_REFRESH,204,514,125,39);
    choice(L"Join",RS_CONNECT,341,514,151,39);
    room_field(alias,RS_NAME,165,151,327,20,0);
    HWND maps=control(L"COMBOBOX",L"",RS_MAP,28,296,283,210,CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|CBS_DROPDOWNLIST|WS_VSCROLL);
    for(int i=0;i<4;i++)SendMessageW(maps,CB_ADDSTRING,0,(LPARAM)room_levels[i]);
    SendMessageW(maps,CB_SETCURSEL,0,0);
    HWND players=control(L"COMBOBOX",L"",RS_PLAYERS,233,296,118,180,CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|CBS_DROPDOWNLIST|WS_VSCROLL);
    const wchar_t *sizes[]={L"2 players",L"3 players",L"4 players",L"Manual"};
    for(int i=0;i<4;i++)SendMessageW(players,CB_ADDSTRING,0,(LPARAM)sizes[i]);
    SendMessageW(players,CB_SETCURSEL,0,0);
    choice(L"Create Room",RS_CREATE,328,293,164,39);
    room_field(L"",RS_INVITE,28,388,283,111,0);
    SendMessageW(rchild(RS_INVITE),EM_SETCUEBANNER,0,(LPARAM)L"Room Code");
    HWND target=room_field(L"",RS_HOSTNAME,28,388,283,62,0);
    SendMessageW(target,EM_SETCUEBANNER,TRUE,(LPARAM)L"Host's Online name");
    choice(L"Join",RS_JOIN,328,384,164,38);
    HWND code=room_field(L"",RS_CODE,28,382,346,111,ES_READONLY);
    SendMessageW(code,WM_SETFONT,(WPARAM)panel.fonts[1],TRUE);
    choice(L"Copy",RS_COPY,384,378,108,38);
    choice(L"Back",RS_BACK,28,514,164,39);
    choice(L"Ready",ROOM_ACTION,266,514,226,39);
    choice(L"Quick Match",RS_QUICK,328,514,164,39);
    panel.window=owner;
    if(owner)EnableWindow(owner,FALSE);
    room_page(0);
    ShowWindow(p,SW_SHOW);SetForegroundWindow(p);SetFocus(mode);
    if(window_lobby){
        if(!*alias)lstrcpyW(alias,L"Player");
        int host=window_lobby==MAP_HOST;
        if(room_relay(alias,NULL,ROOM_PORT,ROOM_WINDOW,host?NULL:L""))room_page(host?2:1);
        else room_reset_page();
    }
    SendMessageW(rchild(RS_NAME),EM_SETSEL,0,-1);
    SetTimer(p,1,45,NULL);
    MSG msg;
    while(!lobby.done&&GetMessageW(&msg,NULL,0,0)>0){
        if(msg.message==WM_KEYDOWN&&shortcut_view((unsigned)msg.wParam)){
            if(!(msg.lParam&(1u<<30))){
                if(msg.wParam==VK_F5){if(!window_lobby)room_browser();}
                else if((lobby.page!=1&&lobby.page!=2)||MessageBoxW(p,
                        L"Leave this LAN room and return to Settings?",L"Co-op Rooms",
                        MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES){
                    if(desktop_rooms)desktop_rooms->next=VIEW_SETTINGS;
                    lobby.done=-1;
                }
            }
            continue;
        }
        if(msg.message==WM_KEYDOWN&&!SendMessageW(visibility,CB_GETDROPPEDSTATE,0,0)&&!SendMessageW(players,CB_GETDROPPEDSTATE,0,0)&&!SendMessageW(maps,CB_GETDROPPEDSTATE,0,0)&&!SendMessageW(mode,CB_GETDROPPEDSTATE,0,0)){
            int id=GetDlgCtrlID(GetFocus());
            if(msg.wParam==VK_ESCAPE){room_click(RS_BACK);continue;}
            if(msg.wParam==VK_RETURN){
                if(lobby.page==3&&(id==RS_NAME||id==RS_LIST||id==RS_CONNECT))room_click(RS_CONNECT);
                else if(id==RS_PUBLIC||id==RS_BROWSE||id==RS_REFRESH)room_click(id);
                else if(id==RS_INVITE||id==RS_HOSTNAME)room_click(RS_JOIN);
                else if(id==RS_QUICK||id==ROOM_ACTION||id==RS_BACK||id==RS_CREATE||id==RS_COPY||id==RS_JOIN)room_click(id);
                continue;
            }
        }
        if(!IsDialogMessageW(p,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    KillTimer(p,1);if(owner)EnableWindow(owner,TRUE);DestroyWindow(p);
    lobby.window=NULL;
    if(lobby.done!=1){
        room_clear();
        if(owner){SetForegroundWindow(owner);SetFocus(GetDlgItem(owner,ROOMS));}
        else if(!desktop_rooms->next)desktop_rooms->next=VIEW_SETTINGS;
    }
    return lobby.done==1;
}

static int standalone_rooms(void){
    /* A picker has its own panel fonts and draft. It never shows the
     * launcher or boots the game on Back, F1 or F5. */
    RECT area=desktop_rooms->work;
    panel=(struct Panel){.width=520,.height=590,.side=min(456,max(0,area.right-area.left-555))};
    int heights[]={17,20,31,40};
    for(int i=0;i<4;i++)panel.fonts[i]=night_font(heights[i],i==2);
    int picked=room_dialog(NULL);
    for(int i=0;i<4;i++)DeleteObject(panel.fonts[i]);
    panel=(struct Panel){0};
    return picked;
}
