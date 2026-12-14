from hub10 import *
def splice(t,l,r,s):
    a=t.index(l);b=t.index(r,a+len(l));return t[:a]+s+t[b:]
def desktop(t):
    t=change(t,'show_ping=0;custom_map=custom_catalog+ar_scene;', 'custom_map=custom_catalog+ar_scene;')
    t=change(t,'label(dc,1,LITE,86,83,348,40,DT_CENTER,custom_map->name);','label(dc,0,LITE,28,83,90,40,DT_LEFT,L"Map");')
    t=change(t,'choice(L"<",AR_PREV,28,83,56,40);choice(L">",AR_NEXT,436,83,56,40);','''DWORD arcombo=CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|CBS_DROPDOWNLIST|WS_VSCROLL;
        HWND scenePick=control(L"COMBOBOX",L"",AR_PREV,145,85,347,250,arcombo);
        for(unsigned j=0;j<CUSTOM_COUNT;j++)SendMessageW(scenePick,CB_ADDSTRING,0,(LPARAM)custom_catalog[j].name);
        SendMessageW(scenePick,CB_SETCURSEL,ar_scene,0);''')
    t=splice(t,'        choice(ar_seats==2?', '        choice(L"Host Online"', '''        HWND seatPick=control(L"COMBOBOX",L"",AR_COUNT_BTN,145,235,130,220,arcombo);
        const wchar_t *arSizes[]={L"Manual",L"2 players",L"3 players",L"4 players"};
        for(int j=0;j<4;j++)SendMessageW(seatPick,CB_ADDSTRING,0,(LPARAM)arSizes[j]);
        SendMessageW(seatPick,CB_SETCURSEL,ar_seats?ar_seats-1:0,0);
''')
    t=change(t,'if(wp==FPS){((MEASUREITEMSTRUCT*)lp)', '''if(wp==AR_PREV||wp==AR_COUNT_BTN){((MEASUREITEMSTRUCT*)lp)->itemHeight=31;return TRUE;}
        if(wp==FPS){((MEASUREITEMSTRUCT*)lp)''')
    t=change(t,'if(wp==FPS){\n            RECT r=item->rcItem;', '''if(wp==AR_PREV||wp==AR_COUNT_BTN){
            RECT r=item->rcItem;
            int hot=(item->itemState&ODS_SELECTED)&&!(item->itemState&ODS_COMBOBOXEDIT);
            rectfill(item->hDC,r.left,r.top,r.right-r.left,r.bottom-r.top,hot?RED:TILE);
            wchar_t name[96]={0};
            if(item->itemID!=(UINT)-1 && SendMessageW(item->hwndItem,CB_GETLBTEXTLEN,item->itemID,0)<96)
                SendMessageW(item->hwndItem,CB_GETLBTEXT,item->itemID,(LPARAM)name);
            label(item->hDC,wp==AR_PREV,LITE,r.left+7,r.top,r.right-r.left-8,r.bottom-r.top,DT_LEFT,name);
            return TRUE;
        }
        if(wp==FPS){
            RECT r=item->rcItem;''')
    t=splice(t,'            if(id==AR_NEXT||id==AR_PREV){','            if(id==AR_HOST){','')
    t=change(t,'        if(!panel.type&&HIWORD(wp)==BN_CLICKED){\n            if(id==AR_PROFILE){','''        if(!panel.type&&HIWORD(wp)==CBN_SELCHANGE&&(id==AR_PREV||id==AR_COUNT_BTN)){
            int idx=(int)SendMessageW((HWND)lp,CB_GETCURSEL,0,0);
            if(id==AR_COUNT_BTN){if(idx>=0&&idx<4)ar_seats=idx?idx+1:0;return 0;}
            if((unsigned)idx<CUSTOM_COUNT){
                ar_scene=idx;custom_map=custom_catalog+ar_scene;
                wchar_t idtext[]={L'0'+ar_scene,0};
                SetEnvironmentVariableW(L"ARSENAL_SCENE",idtext);
                SendMessageW(panel.maps,LB_SETCURSEL,ar_scene,0);
                InvalidateRect(window,NULL,FALSE);
            }
            return 0;
        }
        if(!panel.type&&HIWORD(wp)==BN_CLICKED){
            if(id==AR_PROFILE){''')
    t=change(t,'int islist=panel.list&&SendMessageW(panel.list,CB_GETDROPPEDSTATE,0,0);','''int islist=panel.list&&SendMessageW(panel.list,CB_GETDROPPEDSTATE,0,0);
            int focusId=GetDlgCtrlID(GetFocus());
            if(focusId==AR_PREV||focusId==AR_COUNT_BTN){
                islist=SendMessageW(GetFocus(),CB_GETDROPPEDSTATE,0,0);
                if(msg.wParam==VK_RETURN){SendMessageW(GetFocus(),CB_SHOWDROPDOWN,!islist,0);continue;}
            }''')
    t=change(t,'static int ar_online,ar_seats=2,ar_waiting,ar_travel;', 'static int ar_online,ar_seats=2,ar_waiting,ar_travel,ar_guests;')
    t=change(t,'if(!online_run.players)return;', '''ar_guests=guests;
        if(!online_run.players){
            if(!ar_waiting||!back||!start||guests<1||n!=2+guests||!focused||
               (!taps[VK_RETURN]&&!(pressedPad&XINPUT_GAMEPAD_A)))return;
            online_run.players=2;
        }''')
    t=change(t,'int loading=custom_map&&!custom_started&&!ar_online;','int loading=custom_map&&!custom_started;')
    t=change(t,'        swprintf(text,112,L"Arsenal   /   Auto-start at %d players   /   Esc to leave",online_run.players);','''    {
        if(online_run.players)swprintf(text,112,L"%ls   /   %d of %d players   /   Esc to leave",custom_map->name,ar_guests+1,online_run.players);
        else swprintf(text,112,L"%ls   /   %d of 4   /   %ls   /   Esc to leave",custom_map->name,ar_guests+1,ar_guests?L"Enter or A to start":L"Waiting for players");
    }
    else if(loading&&ar_online)swprintf(text,112,L"%ls   /   %ls   /   Esc to leave",custom_map->name,ar_travel?L"Starting match":L"Connecting to Online");''')
    t=change(t,'    int bh=min(max(22,h/36)', '''    if(loading&&ar_online){
        glPushAttrib(GL_COLOR_BUFFER_BIT);
        glClearColor(.057f,.065f,.069f,1.f);glClear(GL_COLOR_BUFFER_BIT);glPopAttrib();
    }
    int bh=min(max(22,h/36)''')
    t=change(t,'x=(w-bw)/2,y=bh/2;', '''x=(w-bw)/2,y=bh/2;
    if(loading&&ar_online){bh=min(max(27,h/23),w*9/10*BADGE_H/badge_width);bw=bh*badge_width/BADGE_H;x=(w-bw)/2;y=(h-bh)/2;}''')
    t=t.replace('L"Auto-start at"','L"Online start"').replace('L"Arsenal 10    /    Solo, LAN and Online use this map."','L"Use the same map as your friends to find their room."')
    return t.replace('Validate your profile in Extras > Profile first.', 'Open Online Profile in the launcher to sign in.')
