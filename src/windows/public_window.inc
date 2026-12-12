/* Shared Online browser. From the launcher it is an independent desktop window. */
static HWND public_window,public_list;
static HFONT public_fonts[2];
static int public_revision,public_side;
static PublicRoom public_highlight;
static int public_highlighted;
static ULONGLONG confirm_after;
static void public_ui_close(void){
    confirm_switch=desktop_check=0;
    if(!public_window)return;
    public_revision=public_highlighted=0;memset(&public_highlight,0,sizeof public_highlight);
    HWND old=public_window;public_window=public_list=NULL;
    if(wnd)EnableWindow(wnd,TRUE);
    DestroyWindow(old);
    for(int i=0;i<2;i++)DeleteObject(public_fonts[i]);
    if(wnd){SetForegroundWindow(wnd);SetFocus(wnd);reset_controls();}
}
static int can_edit_profile(void){
    return desktop_rooms&&!desktop_rooms->in_game&&pub.phase==PUB_IDLE&&(pub.error==4||pub.error==3);
}
static void public_join(void){
    if(can_edit_profile()){desktop_rooms->request_edit=1;pub.cancel=1;return;}
    int i=(int)SendMessageW(public_list,LB_GETCURSEL,0,0);
    if((live_query||(desktop_rooms&&desktop_rooms->in_game))&&!confirm_switch){
        if(pub.phase!=PUB_IDLE||pub.cancel||pub.refresh||public_revision!=pub.revision||i<0||i>=pub.n)return;
        confirm_switch=1;confirm_after=GetTickCount64()+GetDoubleClickTime();pub.dirty=1;
        return;
    }
    if(confirm_switch&&(confirm_switch==1||GetTickCount64()<confirm_after))return;
    confirm_switch=0;
    public_select(i,public_revision);
}
static int public_visible(void){return public_window!=NULL;}
static void browser_go(enum MenuView next){
    if(pub.cancel)return;
    if(desktop_rooms)desktop_rooms->next=next;
    else pending_view=next;
    pub.cancel=1;
}
static int public_message(MSG *msg){
    if(!public_window)return 0;
    if(msg->message==WM_KEYDOWN){
        if(msg->wParam==VK_F1||msg->wParam==VK_F2){
            if(!(msg->lParam&(1u<<30)))browser_go(VIEW_SETTINGS);
            return 1;
        }
        if(msg->wParam==VK_ESCAPE){
            if(!(msg->lParam&(1u<<30)))browser_go(VIEW_NONE);
            return 1;
        }
        if(msg->wParam==VK_F5){
            if(!confirm_switch&&pub.phase==PUB_IDLE&&!(msg->lParam&(1u<<30)))pub.refresh=1;
            return 1;
        }
        if(msg->wParam==VK_RETURN&&GetFocus()==public_list){if(!confirm_switch&&!(msg->lParam&(1u<<30)))public_join();return 1;}
    }
    return IsDialogMessageW(public_window,msg);
}
static void public_text(HDC dc,int big,int x,int y,int width,int h,COLORREF color,const wchar_t *txt){
    HFONT old=SelectObject(dc,public_fonts[big]);RECT r={x,y,x+width,y+h};
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    if(!big||!night_title_text(dc,30,color,r,DT_LEFT,txt))
        DrawTextW(dc,txt,-1,&r,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS);
    SelectObject(dc,old);
}
static LRESULT CALLBACK public_proc(HWND win,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CLOSE:pub.cancel=1;return 0;
    case WM_COMMAND:
        if(LOWORD(wp)==IDCANCEL)browser_go(VIEW_NONE);
        if(LOWORD(wp)==RS_BACK)browser_go(confirm_switch?VIEW_NONE:VIEW_SETTINGS);
        if(LOWORD(wp)==RS_CREATE&&!confirm_switch)browser_go(VIEW_ROOMS);
        if(LOWORD(wp)==RS_REFRESH&&pub.phase==PUB_IDLE&&!confirm_switch)pub.refresh=1;
        if(LOWORD(wp)==RS_LIST&&HIWORD(wp)==LBN_SELCHANGE&&pub.phase==PUB_IDLE){
            int index=(int)SendMessageW(public_list,LB_GETCURSEL,0,0);
            if(index>=0&&index<pub.n&&pub.revision==public_revision){
                public_highlight=pub.rows[index];public_highlighted=1;
                EnableWindow(GetDlgItem(win,RS_CONNECT),TRUE);
            }
        }
        if(LOWORD(wp)==RS_CONNECT||(!confirm_switch&&LOWORD(wp)==RS_LIST&&HIWORD(wp)==LBN_DBLCLK))public_join();
        return 0;
    case WM_MEASUREITEM:((MEASUREITEMSTRUCT*)lp)->itemHeight=40;return TRUE;
    case WM_CTLCOLORLISTBOX:
        SetBkColor((HDC)wp,TILE);SetDCBrushColor((HDC)wp,TILE);return (LRESULT)GetStockObject(DC_BRUSH);
    case WM_DRAWITEM:{
        DRAWITEMSTRUCT *it=(DRAWITEMSTRUCT*)lp;RECT r=it->rcItem;
        if(wp!=RS_LIST){
            int enabled=!(it->itemState&ODS_DISABLED);
            rectfill(it->hDC,0,0,r.right,r.bottom,enabled&&wp==RS_CONNECT?RED:TILE);
            wchar_t caption[48];GetWindowTextW(it->hwndItem,caption,48);
            public_text(it->hDC,0,10,0,r.right-14,r.bottom,enabled?LITE:ASH,caption);
            if(it->itemState&ODS_FOCUS)DrawFocusRect(it->hDC,&r);
        }else if(it->itemID<(UINT)pub.n&&pub.revision==public_revision){
            PublicRoom *row=pub.rows+it->itemID;
            int y=r.top;
            rectfill(it->hDC,0,y,r.right,40,it->itemState&ODS_SELECTED?RGB(111,47,40):TILE);
            wchar_t host[40],size[20];
            swprintf(host,40,L"%hs",row->name);
            swprintf(size,20,L"%d / %d",row->count,row->limit);
            public_text(it->hDC,0,12,y,206,40,LITE,host);
            public_text(it->hDC,0,228,y,202,40,LITE,room_levels[row->map]);
            public_text(it->hDC,0,452,y,65,40,LITE,row->count?size:L"Open");
        }
        return TRUE;
    }
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(win,&ps);
        night_scene(dc,public_side,600,488);night_tally(dc,29,21);
        public_text(dc,1,70,13,340,44,LITE,L"SERVER BROWSER");
        public_text(dc,0,403,15,180,40,ORANGE,L"ONLINE  /  P2P");
        public_text(dc,0,36,64,200,30,ASH,L"HOST");
        public_text(dc,0,252,64,200,30,ASH,L"MAP");
        public_text(dc,0,476,64,100,30,ASH,L"PLAYERS");
        if(!pub.n){
            rectfill(dc,24,99,552,256,TILE);
            public_text(dc,1,61,195,450,50,LITE,pub.phase==PUB_IDLE?(pub.error==4?L"Online profile required":pub.error?L"Room unavailable":L"No open rooms"):
                pub.phase==PUB_ERROR?L"Online unavailable":L"Searching...");
        }
        wchar_t hint[164];swprintf(hint,164,L"%hs",confirm_switch?"Leave your current session to join this room?":desktop_check?"Checking the selected room...":can_edit_profile()?(pub.error==4?"Open Online Profile to sign in, then return to this list.":"Search failed. Refresh or reconnect via Online Profile."):pub.error==4?"Open Settings (F1) and select Online Profile to sign in.":public_status());
        public_text(dc,0,24,361,555,44,confirm_switch||pub.error||pub.phase==PUB_ERROR?ORANGE:ASH,hint);
        EndPaint(win,&ps);return 0;
    }}
    return DefWindowProcW(win,msg,wp,lp);
}
static void public_ui_update(void){
    if(!preview){
        fprintf(stderr,"PUBLIC view phase=%d rooms=%d error=%d\n",pub.phase,pub.n,pub.error);
        const char *pick=getenv("CODZ_TEST_PICK");
        if(pub.phase==PUB_IDLE&&pick&&!pub.error)for(int i=0;i<pub.n;i++)
            if(!strcmp(pick,pub.rows[i].name)){public_select(i,pub.revision);break;}
        return;
    }
    if(!public_window){
        WNDCLASSW cls={.lpfnWndProc=public_proc,.lpszClassName=L"CODZOnlineBrowser",
                       .hInstance=GetModuleHandleW(NULL),.hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512))};
        RegisterClassW(&cls);
        RECT pos,r={0,0,600,488};
        if(desktop_rooms)pos=desktop_rooms->work;else GetWindowRect(wnd,&pos);
        DWORD style=WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|(desktop_rooms?WS_MINIMIZEBOX:0);AdjustWindowRect(&r,style,FALSE);
        int width=r.right-r.left,height=r.bottom-r.top;
        public_side=min(408,max(0,pos.right-pos.left-width-16));width+=public_side;
        public_window=CreateWindowExW(WS_EX_CONTROLPARENT,cls.lpszClassName,L"COD Zombies  /  Server Browser",
            style,(pos.left+pos.right-width)/2,(pos.top+pos.bottom-height)/2,width,height,wnd,NULL,cls.hInstance,NULL);
        if(!public_window){pub.cancel=1;return;}
        night_chrome(public_window);
        for(int i=0;i<2;i++)public_fonts[i]=night_font(i?30:19,i);
        public_list=CreateWindowW(L"LISTBOX",L"",WS_CHILD|WS_TABSTOP|LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_NOINTEGRALHEIGHT|WS_VSCROLL,
            public_side+24,99,552,256,public_window,(HMENU)RS_LIST,cls.hInstance,NULL);
        const wchar_t *names[]={L"Settings   F1",L"Host",L"Refresh   F5",L"Join"};
        const int ids[]={RS_BACK,RS_CREATE,RS_REFRESH,RS_CONNECT};
        for(int i=0;i<4;i++)CreateWindowW(L"BUTTON",names[i],WS_CHILD|WS_TABSTOP|WS_VISIBLE|BS_OWNERDRAW,
            public_side+24+140*i,419,132,43,public_window,(HMENU)(INT_PTR)ids[i],cls.hInstance,NULL);
        if(wnd)EnableWindow(wnd,FALSE);
        ShowWindow(public_window,SW_SHOW);
        if(wnd)SetForegroundWindow(public_window);
        SetFocus(GetDlgItem(public_window,RS_BACK));
    }
    int idle=pub.phase==PUB_IDLE&&!pub.cancel;
    if(!public_list){pub.cancel=1;return;}
    if(public_revision!=pub.revision||!pub.n){
        public_revision=pub.revision;
        SendMessageW(public_list,LB_RESETCONTENT,0,0);
        for(int i=0;i<pub.n;i++)SendMessageW(public_list,LB_ADDSTRING,0,i);
        int selected=public_highlighted?-1:0;
        for(int i=0;public_highlighted&&i<pub.n;i++)
            if(same_public(&public_highlight,pub.rows+i))selected=i;
        if(!pub.n)public_highlighted=0;
        else if(selected>=0){
            SendMessageW(public_list,LB_SETCURSEL,selected,0);
            public_highlight=pub.rows[selected];public_highlighted=1;
        }
    }
    ShowWindow(public_list,pub.n?SW_SHOW:SW_HIDE);
    EnableWindow(public_list,idle&&!confirm_switch);
    EnableWindow(GetDlgItem(public_window,RS_CREATE),!confirm_switch&&!pub.cancel);
    EnableWindow(GetDlgItem(public_window,RS_REFRESH),idle&&!confirm_switch);
    SetDlgItemTextW(public_window,RS_CONNECT,confirm_switch?L"Leave & Join":can_edit_profile()?L"Online Profile":L"Join");
    SetDlgItemTextW(public_window,RS_BACK,confirm_switch?L"Cancel   Esc":L"Settings   F1");
    EnableWindow(GetDlgItem(public_window,RS_CONNECT),can_edit_profile()||(idle&&SendMessageW(public_list,LB_GETCURSEL,0,0)!=LB_ERR));
    if(desktop_rooms||live_query){
        wchar_t title[128];
        if(confirm_switch)wcscpy(title,L"COD Zombies  /  Server Browser  /  Confirm switch");
        else if(desktop_check)wcscpy(title,L"COD Zombies  /  Server Browser  /  Checking room...");
        else if(!idle)wcscpy(title,L"COD Zombies  /  Server Browser  /  Searching...");
        else if(can_edit_profile())wcscpy(title,L"COD Zombies  /  Server Browser  /  Open Online Profile");
        else if(pub.error)swprintf(title,128,L"COD Zombies  /  Server Browser  /  %hs",public_status());
        else swprintf(title,128,L"COD Zombies  /  Server Browser  /  %d open room%ls",pub.n,pub.n==1?L"":L"s");
        SetWindowTextW(public_window,title);
    }
    if(idle&&GetForegroundWindow()==public_window&&!IsIconic(public_window))
        SetFocus(confirm_switch?GetDlgItem(public_window,RS_BACK):pub.n?public_list:GetDlgItem(public_window,RS_REFRESH));
    if(confirm_switch)confirm_switch=2;
    InvalidateRect(public_window,NULL,FALSE);InvalidateRect(public_list,NULL,FALSE);
}