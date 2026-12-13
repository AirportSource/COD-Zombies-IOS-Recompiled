/* Native Windows launcher, live PC settings and the game's text-entry service. */
#include <commctrl.h>
#pragma comment(lib,"comctl32.lib")
enum {APPLY=100,FIELD,SLIDER,FPS,SHOWFPS,NOAIM,ADSSLIDER,ROOMS,ROOM_ACTION,SERVER_BROWSER,MOUSE_SLIDER,DEV_PIN,DEV_OPEN,DEV_GOD,DEV_POINTS,DEV_ITEM,PROFILE_BTN,PING_BTN};
enum {COMMUNITY_BTN=125,UPDATES_BTN,SETTINGS_TAB,MAPS_TAB,MAP_LIST,LEAVE_MAP,MAP_HOST,MAP_JOIN};
enum {RS_NAME=410,RS_MAP,RS_MODE,RS_CREATE,RS_INVITE,RS_JOIN,RS_CODE,RS_COPY,RS_BACK,RS_PLAYERS,RS_QUICK,RS_HOSTNAME,RS_BROWSE,RS_LIST,RS_REFRESH,RS_PUBLIC,RS_ONAME,RS_CONNECT};
static struct Panel {
    HWND window,slider,ads,mouse,list,edit,maps;
    int custom;
    int type,done,secret,angle,scale,percent,width,height,side,counter,ping,unassisted,tools,flags;
    HFONT fonts[4];HBRUSH bg;
    u32 answer;
} panel;
#define INK RGB(15,16,17)
#define TILE RGB(37,37,36)
#define LITE RGB(245,240,226)
#define ASH RGB(194,192,185)
#define RED RGB(168,26,23)
#define ORANGE RGB(250,102,76)
static void rectfill(HDC brushdc,int x,int y,int width,int height,COLORREF color){
    RECT r={x,y,x+width,y+height};
    SetDCBrushColor(brushdc,color);FillRect(brushdc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
#include "night.inc"
static void label(HDC brushdc,int font,COLORREF col,int x,int y,int width,int height,int align,const wchar_t *value){
    RECT r={x,y,x+width,y+height};
    HGDIOBJ old=SelectObject(brushdc,panel.fonts[font]);
    SetTextColor(brushdc,col);SetBkMode(brushdc,TRANSPARENT);
    wchar_t caps[144];
    if(font==2&&col!=ORANGE){
        lstrcpynW(caps,value,144);CharUpperBuffW(caps,lstrlenW(caps));value=caps;
    }
    if(font!=2||!night_title_text(brushdc,31,col,r,align,value))
        DrawTextW(brushdc,value,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|align|DT_END_ELLIPSIS);
    SelectObject(brushdc,old);
}
static HWND control(const wchar_t *cls,const wchar_t *s,int id,int x,int y,int width,int height,DWORD style){
    HWND child=CreateWindowExW(0,cls,s,WS_CHILD|WS_VISIBLE|WS_TABSTOP|style,panel.side+x,y,width,height,
        panel.window,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    SendMessageW(child,WM_SETFONT,(WPARAM)panel.fonts[1],TRUE);
    return child;
}
static void choice(const wchar_t *caption,int id,int x,int y,int width,int height){
    control(L"BUTTON",caption,id,x,y,width,height,BS_OWNERDRAW);
}
#include "account_launcher.inc"
static u32 profile_input(int secret,u32 answer);
/* The catalog and the four stock map slots are separate namespaces. */
static const CustomMap *selected_custom_map(void){
    LRESULT i=SendMessageW(panel.maps,LB_GETCURSEL,0,0);
    return i>=0&&(unsigned)i<CUSTOM_COUNT?custom_catalog+i:NULL;
}
static void map_tab(int open){
    HWND p=panel.window;
    panel.custom=open;
    for(HWND c=GetWindow(p,GW_CHILD);c;c=GetWindow(c,GW_HWNDNEXT)){
        int id=GetDlgCtrlID(c);
        if(id==SETTINGS_TAB||id==MAPS_TAB||id==IDCANCEL||id==APPLY)continue;
        ShowWindow(c,(id==MAP_LIST||id==MAP_HOST||id==MAP_JOIN)==open?SW_SHOWNA:SW_HIDE);
    }
    SetDlgItemTextW(p,IDCANCEL,open?L"Back":L"Exit");
    SetDlgItemTextW(p,APPLY,open?L"Play Solo":L"Play");
    SetFocus(open?panel.maps:GetDlgItem(p,APPLY));
    RedrawWindow(p,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
static void map_page(HDC dc){
    const CustomMap *m=selected_custom_map();
    if(!m)return;
    label(dc,0,ASH,28,91,330,24,DT_LEFT,L"SELECT A CHALLENGE");
    label(dc,0,ORANGE,360,91,132,24,DT_RIGHT,L"SOLO   /   LAN");
    label(dc,1,ORANGE,28,207,464,28,DT_LEFT,m->base);
    label(dc,1,LITE,28,248,464,28,DT_LEFT,m->brief);
    label(dc,1,LITE,28,277,464,28,DT_LEFT,m->gear);
    rectfill(dc,28,329,464,1,TILE);
    label(dc,0,ORANGE,28,349,464,24,DT_LEFT,L"LOCAL CO-OP    /    2 TO 4 PLAYERS");
    label(dc,0,LITE,28,378,464,26,DT_LEFT,L"Join the first open One Window room on this network.");
    label(dc,0,ASH,28,477,464,26,DT_LEFT,L"PC and Android players need the same map version.");
    label(dc,0,ASH,28,508,464,26,DT_LEFT,L"No saves, records or Hub stats in Custom Maps.");
    rectfill(dc,28,panel.height-82,464,1,TILE);
}
static void draw_map_row(DRAWITEMSTRUCT *d){
    if(d->itemID>=CUSTOM_COUNT)return;
    RECT r=d->rcItem;
    int selected=!!(d->itemState&ODS_SELECTED),w=r.right-r.left;
    rectfill(d->hDC,0,r.top,w,50,selected?TILE:INK);
    if(selected)rectfill(d->hDC,0,r.top,4,50,RED);
    label(d->hDC,1,selected?LITE:ASH,16,r.top,w-100,50,DT_LEFT,custom_catalog[d->itemID].name);
    if(selected)label(d->hDC,0,ORANGE,w-98,r.top,82,50,DT_RIGHT,L"SELECTED");
    if(d->itemState&ODS_FOCUS)DrawFocusRect(d->hDC,&r);
}
static void paint_choice(DRAWITEMSTRUCT *draw){
    int id=draw->CtlID,bw=draw->rcItem.right,bh=draw->rcItem.bottom;
    HDC out=draw->hDC;
    int focus=draw->itemState&ODS_FOCUS,press=draw->itemState&ODS_SELECTED;
    COLORREF bg=(draw->itemState&ODS_DISABLED)?RGB(53,56,60):(id==APPLY||id==ROOM_ACTION||id==RS_CONNECT||id==RS_CREATE)?(press?RGB(145,36,26):RED):(press?RGB(68,70,75):TILE);
    rectfill(out,0,0,bw,bh,focus?LITE:bg);rectfill(out,1,1,bw-2,bh-2,bg);
    wchar_t value[96];GetWindowTextW(draw->hwndItem,value,96);
    if(id==SETTINGS_TAB||id==MAPS_TAB){
        int selected=panel.custom==(id==MAPS_TAB);
        rectfill(out,1,1,bw-2,bh-2,selected?TILE:INK);
        if(selected)rectfill(out,0,bh-3,bw,3,RED);
        label(out,1,selected?LITE:ASH,0,0,bw,bh-2,DT_CENTER,value);
        return;
    }
    if(id==PROFILE_BTN&&!panel.type){paint_profile_button(out,bw,bh);return;}
    if(id==SHOWFPS||id==NOAIM||id==PING_BTN){
        int on=id==SHOWFPS?panel.counter:id==PING_BTN?panel.ping:!panel.unassisted;
        label(out,1,LITE,14,0,bw-110,bh,DT_LEFT,value);
        label(out,0,on?LITE:ASH,bw-114,0,52,bh,DT_RIGHT,on?L"On":L"Off");
        COLORREF track=on?RED:RGB(83,88,93);
        HGDIOBJ pen=SelectObject(out,GetStockObject(NULL_PEN));
        HGDIOBJ brush=SelectObject(out,GetStockObject(DC_BRUSH));
        SetDCBrushColor(out,track);RoundRect(out,bw-53,bh/2-10,bw-13,bh/2+11,21,21);
        int x=bw-(on?24:42);
        SetDCBrushColor(out,LITE);Ellipse(out,x-7,bh/2-7,x+8,bh/2+8);
        SelectObject(out,brush);SelectObject(out,pen);
    }else{
        if(id==SERVER_BROWSER||id==RS_BROWSE)rectfill(out,0,0,4,bh,RED);
        CharUpperBuffW(value,lstrlenW(value));
        label(out,1,(draw->itemState&ODS_DISABLED)?ASH:(id==ROOMS||id==SERVER_BROWSER||id==RS_BROWSE)?ORANGE:LITE,0,press?1:0,bw,bh,DT_CENTER,value);
    }
}
static void paint_panel(HDC out){
    int width=panel.width,entry=panel.type==2;
    night_scene(out,panel.side,width,panel.height);
    night_tally(out,30,23);
    const wchar_t *title=entry?(panel.secret?L"Game password (use a unique one)":L"Enter Text"):L"Settings   /   F1";
    if(!panel.type&&panel.custom){map_page(out);return;}
    if(panel.type)label(out,2,LITE,72,17,entry?width-96:206,46,DT_LEFT,title);
    if(entry){
        label(out,0,ASH,28,63,width-56,24,DT_LEFT,L"PRESS ENTER TO CONFIRM");
        return;
    }
    wchar_t resolution[64]=L"Auto Display";
    MONITORINFO display={.cbSize=sizeof display};
    HWND target=panel.type&&wnd?wnd:panel.window;
    if(GetMonitorInfoW(MonitorFromWindow(target,MONITOR_DEFAULTTONEAREST),&display)){
        RECT screen=display.rcMonitor;
        swprintf(resolution,64,L"Auto   \u00b7   %ld \u00d7 %ld",screen.right-screen.left,screen.bottom-screen.top);
    }
    if(panel.type)label(out,0,ASH,260,23,width-288,34,DT_RIGHT,resolution);
    else label(out,0,ASH,355,23,137,34,DT_RIGHT,resolution);
    rectfill(out,28,74,width-56,1,RGB(81,78,73));
    wchar_t angle[32];swprintf(angle,32,L"%d\u00b0",panel.angle);
    label(out,1,LITE,28,92,345,28,DT_LEFT,L"Horizontal Field of View");
    label(out,2,ORANGE,width-118,89,90,32,DT_RIGHT,angle);
    label(out,1,LITE,28,156,345,28,DT_LEFT,L"ADS FOV Scale");
    swprintf(angle,32,L"%d.%02d\u00d7",panel.scale/100,panel.scale%100);
    label(out,2,ORANGE,width-118,153,90,32,DT_RIGHT,angle);
    label(out,1,LITE,28,222,345,28,DT_LEFT,L"Mouse Sensitivity   (F6 / F7)");
    swprintf(angle,32,L"%d%%",panel.percent);
    label(out,2,ORANGE,width-118,219,90,32,DT_RIGHT,angle);
    label(out,1,LITE,28,295,width-225,32,DT_LEFT,L"Frame Rate Limit");
    rectfill(out,28,panel.height-82,width-56,1,TILE);
}
static void finish_panel(int id){
    if(id==IDCANCEL){
        if(panel.custom){map_tab(0);return;}
        panel.done=-1;return;
    }
    if(panel.custom){
        custom_map=selected_custom_map();
        if(!custom_map)return;
    }
    if(panel.type==2){
        wchar_t text[64]={0};GetWindowTextW(panel.edit,text,64);
        WideCharToMultiByte(CP_UTF8,0,text,-1,span(panel.answer,256),256,NULL,NULL);
        SecureZeroMemory(text,sizeof text);
        SetWindowTextW(panel.edit,L"");
    }else{
        int index=(int)SendMessageW(panel.list,CB_GETCURSEL,0,0);
        if(index>=0&&index<NCAPS)rate=caps[index];
        view_dirty|=fov!=panel.angle||ads_scale!=panel.scale;
        if(panel.tools&&solo_unlocked&&solo_enabled)solo_request=panel.flags;
        set_mouse_percent(panel.percent);
        fov=panel.angle;ads_scale=panel.scale;
        show_fps=panel.counter;show_ping=panel.ping;no_assist=panel.unassisted;
        save_options();
    }
    panel.done=1;
}
#include "room_ui.inc"
#ifdef CODZ_PUBLIC
static int public_page(void);
static int public_shortcut(int live);
#endif
static void solo_labels(HWND win){
    SetDlgItemTextW(win,DEV_GOD,solo_god^!!(panel.flags&1)?L"God Mode  ON":L"God Mode  OFF");
    SetDlgItemTextW(win,DEV_POINTS,(panel.flags&2)?L"+10,000  ON":L"Give 10,000");
    static const wchar_t *names[]={L"Give Weapon  -",L"Give Ray Gun",L"Give Thompson",L"Give MP40"};
    SetDlgItemTextW(win,DEV_ITEM,names[(panel.flags>>2)&3]);
    for(int id=DEV_GOD;id<=DEV_ITEM;id++)InvalidateRect(GetDlgItem(win,id),NULL,FALSE);
}
static void solo_buttons(HWND win){
    choice(L"",DEV_GOD,28,446,145,42);
    choice(L"",DEV_POINTS,179,446,139,42);
    choice(L"",DEV_ITEM,324,446,168,42);
    solo_labels(win);
}
static LRESULT CALLBACK panel_proc(HWND window,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_MOVE:case WM_DISPLAYCHANGE:{
        RECT header={panel.side+248,23,panel.side+492,57};InvalidateRect(window,&header,FALSE);break;
    }
    case WM_TIMER:if(wp==745)profile_poll(window);return 0;
    case WM_CLOSE:panel.done=-1;return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC out=BeginPaint(window,&ps);paint_panel(out);EndPaint(window,&ps);return 0;
    }
    case WM_NOTIFY:
        if((wp==SLIDER||wp==ADSSLIDER||wp==MOUSE_SLIDER)&&((NMHDR*)lp)->code==NM_CUSTOMDRAW)
            return night_slider((NMCUSTOMDRAW*)lp);
        break;
    case WM_CTLCOLOREDIT:case WM_CTLCOLORSTATIC:
        if((HWND)lp==panel.slider||(HWND)lp==panel.ads||(HWND)lp==panel.mouse)return (LRESULT)panel.bg;
        SetBkColor((HDC)wp,INK);SetTextColor((HDC)wp,LITE);
        return (LRESULT)panel.bg;
    case WM_CTLCOLORLISTBOX:
        if(panel.maps&&(HWND)lp==panel.maps)return (LRESULT)panel.bg;
        break;
    case WM_MEASUREITEM:
        if(wp==MAP_LIST){((MEASUREITEMSTRUCT*)lp)->itemHeight=52;return TRUE;}
        if(wp==FPS){((MEASUREITEMSTRUCT*)lp)->itemHeight=25;return TRUE;}
        break;
    case WM_DRAWITEM:{
        DRAWITEMSTRUCT *item=(DRAWITEMSTRUCT*)lp;
        if(wp==MAP_LIST){draw_map_row(item);return TRUE;}
        if(wp==FPS){
            RECT r=item->rcItem;int index=(int)item->itemID;
            int hot=(item->itemState&ODS_SELECTED)&&!(item->itemState&ODS_COMBOBOXEDIT);
            rectfill(item->hDC,r.left,r.top,r.right-r.left,r.bottom-r.top,hot?RED:TILE);
            if(index>=0&&index<NCAPS){
                wchar_t text[48];swprintf(text,48,L"%u FPS",caps[index]);
                label(item->hDC,1,LITE,r.left+10,r.top,r.right-r.left-16,r.bottom-r.top,DT_LEFT,
                    index?text:L"0    /    Unlimited");
            }
        }else paint_choice(item);
        return TRUE;
    }
    case WM_HSCROLL:
        if(lp&&((HWND)lp==panel.slider||(HWND)lp==panel.ads||(HWND)lp==panel.mouse)){
            int ads=(HWND)lp==panel.ads,mouse=(HWND)lp==panel.mouse,top=mouse?217:ads?151:87;
            int value=(int)SendMessageW((HWND)lp,TBM_GETPOS,0,0);
            if(mouse)panel.percent=value;else if(ads)panel.scale=value;else panel.angle=value;
            RECT r={panel.side+panel.width-120,top,panel.side+panel.width-22,top+36};InvalidateRect(window,&r,FALSE);
        }
        return 0;
    case WM_COMMAND:{
        int id=LOWORD(wp);
        if(!panel.type&&(id==MAPS_TAB||id==SETTINGS_TAB)&&HIWORD(wp)==BN_CLICKED){
            map_tab(id==MAPS_TAB);return 0;
        }
        if(id==MAP_LIST){
            if(HIWORD(wp)==LBN_SELCHANGE)InvalidateRect(window,NULL,FALSE);
            if(HIWORD(wp)==LBN_DBLCLK&&panel.custom)finish_panel(APPLY);
            return 0;
        }
        if(panel.custom&&(id==MAP_HOST||id==MAP_JOIN)&&HIWORD(wp)==BN_CLICKED){
            if(!selected_custom_map())return 0;
            window_lobby=id;
            if(room_dialog(window))finish_panel(APPLY);
            else SetFocus(GetDlgItem(window,id));
            window_lobby=0;
            return 0;
        }
        if(id==LEAVE_MAP&&custom_map){
            should_restart=quit=1;panel.done=-1;return 0;
        }
        if((panel.custom||custom_map)&&(id==ROOMS||id==PROFILE_BTN||id==SERVER_BROWSER))return 0;
        if((id==COMMUNITY_BTN||id==UPDATES_BTN)&&HIWORD(wp)==BN_CLICKED){
            wchar_t path[2048],cmd[2150],hubArgs[80]=L"--hub";
            char currentAlias[32]={0};
            if(id==COMMUNITY_BTN){
                wchar_t accountName[34]={0};
                if(hub_snapshot(currentAlias)&&*currentAlias)MultiByteToWideChar(CP_UTF8,0,currentAlias,-1,accountName,34);
                else if(account_status==ACCOUNT_VERIFIED)lstrcpynW(accountName,launcher_user,34);
                size_t len=wcslen(accountName);
                if(len>=2&&len<=30&&wcsspn(accountName,L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==len)
                    swprintf(hubArgs,80,L"--hub %ls",accountName);
            }
            DWORD n=GetEnvironmentVariableW(L"CODZ_LAUNCHER_EXE",path,2048);
            STARTUPINFOW start={.cb=sizeof(start)};PROCESS_INFORMATION proc={0};
            if(n&&n<2048&&swprintf(cmd,2150,L"\"%ls\" %ls",path,id==COMMUNITY_BTN?hubArgs:L"--updates")>0&&
               CreateProcessW(path,cmd,NULL,NULL,FALSE,0,NULL,NULL,&start,&proc)){
                CloseHandle(proc.hThread);CloseHandle(proc.hProcess);
            }else MessageBoxW(window,L"Open the game through the Recompiled setup EXE to use these services.",L"Zombies Recompiled",MB_OK);
            return 0;
        }
#ifdef CODZ_PUBLIC
        if(id==SERVER_BROWSER&&panel.type!=2&&HIWORD(wp)==BN_CLICKED){
            if(panel.type==1){pending_view=VIEW_BROWSER;finish_panel(APPLY);}
            else if(public_shortcut(0))finish_panel(APPLY);
            return 0;
        }
#endif
        if(panel.type==1&&(id==ROOMS||id==PROFILE_BTN)&&HIWORD(wp)==BN_CLICKED){
            pending_view=id==ROOMS?VIEW_ROOMS:VIEW_PROFILE;
            finish_panel(APPLY);return 0;
        }
        if(id==PROFILE_BTN&&!panel.type&&HIWORD(wp)==BN_CLICKED){
            launch_monitor=MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST);
            edit_profile(window);
            if(pending_view==VIEW_BROWSER){
                pending_view=VIEW_NONE;
                SendMessageW(GetDlgItem(window,SERVER_BROWSER),BM_CLICK,0,0);
            }else profile_probe_start(window);
            return 0;
        }
        if(panel.tools&&id==DEV_OPEN&&HIWORD(wp)==BN_CLICKED){
            wchar_t pin[12]={0};GetDlgItemTextW(window,DEV_PIN,pin,12);
            if(wcscmp(pin,L"1945")){
                SetDlgItemTextW(window,DEV_OPEN,L"Wrong Code   /   Retry");
                SetDlgItemTextW(window,DEV_PIN,L"");SetFocus(GetDlgItem(window,DEV_PIN));return 0;
            }
            solo_unlocked=1;
            DestroyWindow(GetDlgItem(window,DEV_PIN));DestroyWindow(GetDlgItem(window,DEV_OPEN));
            solo_buttons(window);SetFocus(GetDlgItem(window,DEV_GOD));return 0;
        }
        if(panel.tools&&solo_unlocked&&id>=DEV_GOD&&id<=DEV_ITEM&&HIWORD(wp)==BN_CLICKED){
            if(id==DEV_GOD)panel.flags^=1;
            if(id==DEV_POINTS)panel.flags^=2;
            if(id==DEV_ITEM)panel.flags=(panel.flags+4)&15;
            solo_labels(window);return 0;
        }
        if(id==ROOMS&&!panel.type&&HIWORD(wp)==BN_CLICKED){
            if(room_dialog(window))finish_panel(APPLY);
        }else if((id==SHOWFPS||id==NOAIM||id==PING_BTN)&&HIWORD(wp)==BN_CLICKED){
            int *setting=id==SHOWFPS?&panel.counter:id==PING_BTN?&panel.ping:&panel.unassisted;
            *setting=!*setting;
            InvalidateRect(GetDlgItem(window,id),NULL,FALSE);
        }else if(id==IDCANCEL||id==IDOK||id==APPLY)finish_panel(id);
        return 0;
    }}
    return DefWindowProcW(window,msg,wp,lp);
}
static int open_panel(int type,int secret,u32 answer,const char *initial){
    static int registered;
    if(!registered){
        INITCOMMONCONTROLSEX init={sizeof(init),ICC_BAR_CLASSES};InitCommonControlsEx(&init);
        WNDCLASSW cls={.lpfnWndProc=panel_proc,.lpszClassName=L"CODZOptions",.hInstance=GetModuleHandleW(NULL),
            .hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512))};
        if(!RegisterClassW(&cls))return 0;registered=1;
    }
    int entry=type==2,width=entry?458:520,height=entry?274:540;
#ifdef CODZ_PUBLIC
    int browser=type!=2&&!custom_map;
    if(browser||(custom_map&&type==1))height+=50;
    if(!type)height+=50;
#endif
    int tools=type==1&&playing&&solo_enabled&&!room.active&&!network_match;
    if(tools)height+=50;
    panel=(struct Panel){.tools=tools,.angle=fov,.scale=ads_scale,.percent=mouse_percent,.counter=show_fps,.ping=show_ping,.unassisted=no_assist,.type=type,.width=width,.height=height,.secret=secret,.answer=answer};
    panel.bg=CreateSolidBrush(INK);
    int heights[]={17,20,31,40};
    for(int i=0;i<4;++i)panel.fonts[i]=night_font(heights[i],i==2);
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN|(type?0:WS_MINIMIZEBOX);
    RECT bounds={0,0,width,height};AdjustWindowRect(&bounds,style,FALSE);
    int cw=bounds.right-bounds.left,ch=bounds.bottom-bounds.top;
    POINT anchor={0};GetCursorPos(&anchor);
    HMONITOR display=wnd?MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST):MonitorFromPoint(anchor,MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO m={.cbSize=sizeof m};
    if(!GetMonitorInfoW(display,&m))SystemParametersInfoW(SPI_GETWORKAREA,0,&m.rcWork,0);
    int space=m.rcWork.right-m.rcWork.left-cw-16;
    panel.side=min(entry?240:456,max(0,space));cw+=panel.side;
    HWND p=CreateWindowExW(WS_EX_CONTROLPARENT,L"CODZOptions",L"Call of Duty   /   Zombies",style,
        m.rcWork.left+(m.rcWork.right-m.rcWork.left-cw)/2,m.rcWork.top+(m.rcWork.bottom-m.rcWork.top-ch)/2,cw,ch,wnd,NULL,GetModuleHandleW(NULL),NULL);
    if(!p)return 0;panel.window=p;night_chrome(p);
    if(!entry){
        panel.slider=control(TRACKBAR_CLASSW,L"",SLIDER,24,120,width-48,30,TBS_NOTICKS|TBS_HORZ);
        SendMessageW(panel.slider,TBM_SETRANGE,TRUE,MAKELONG(70,120));
        SendMessageW(panel.slider,TBM_SETPOS,TRUE,fov);
        panel.ads=control(TRACKBAR_CLASSW,L"",ADSSLIDER,24,185,width-48,30,TBS_NOTICKS|TBS_HORZ);
        SendMessageW(panel.ads,TBM_SETRANGE,TRUE,MAKELONG(100,150));
        SendMessageW(panel.ads,TBM_SETPAGESIZE,0,5);
        SendMessageW(panel.ads,TBM_SETPOS,TRUE,ads_scale);
        panel.mouse=control(TRACKBAR_CLASSW,L"",MOUSE_SLIDER,24,251,width-48,30,TBS_NOTICKS|TBS_HORZ);
        SendMessageW(panel.mouse,TBM_SETRANGE,TRUE,MAKELONG(10,480));
        SendMessageW(panel.mouse,TBM_SETPAGESIZE,0,5);
        SendMessageW(panel.mouse,TBM_SETPOS,TRUE,mouse_percent);
        panel.list=control(L"COMBOBOX",L"",FPS,width-194,295,166,435,CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|CBS_DROPDOWNLIST|WS_VSCROLL);
        for(int i=0;i<NCAPS;i++){
            wchar_t val[64];swprintf(val,64,L"  %u FPS",caps[i]);
            SendMessageW(panel.list,CB_ADDSTRING,0,(LPARAM)(i?val:L"  0    /    Unlimited"));
        }
        SendMessageW(panel.list,CB_SETCURSEL,rate_index(rate),0);
        choice(L"FPS   (F3)",SHOWFPS,28,346,228,42);
        choice(L"Ping   (F4)",PING_BTN,264,346,228,42);
        choice(L"Aim Assist",NOAIM,28,396,228,42);
        choice(L"Community Hub",COMMUNITY_BTN,264,396,228,42);
    }else{
        wchar_t txt[64]={0};
        if(initial&&!secret)MultiByteToWideChar(CP_UTF8,0,initial,-1,txt,64);
        panel.edit=control(L"EDIT",txt,FIELD,28,115,width-56,36,WS_BORDER|ES_AUTOHSCROLL|(secret?ES_PASSWORD:0));
        SendMessageW(panel.edit,EM_SETLIMITTEXT,31,0);
        SendMessageW(panel.edit,EM_SETSEL,0,-1);
    }

#ifdef CODZ_PUBLIC
    if(!type){
        choice(L"Settings",SETTINGS_TAB,72,16,116,46);
        choice(L"Custom Maps",MAPS_TAB,193,16,156,46);
        panel.maps=control(L"LISTBOX",L"",MAP_LIST,28,126,464,58,
            LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|WS_VSCROLL);
        for(unsigned i=0;i<CUSTOM_COUNT;i++)SendMessageW(panel.maps,LB_ADDSTRING,0,(LPARAM)custom_catalog[i].name);
        SendMessageW(panel.maps,LB_SETCURSEL,0,0);
        ShowWindow(panel.maps,SW_HIDE);
        choice(L"Host Co-op",MAP_HOST,28,417,226,44);
        choice(L"Join Co-op",MAP_JOIN,266,417,226,44);
        ShowWindow(GetDlgItem(p,MAP_HOST),SW_HIDE);
        ShowWindow(GetDlgItem(p,MAP_JOIN),SW_HIDE);
        choice(L"Online Profile",PROFILE_BTN,28,446,width-56,42);
        choice(L"Updates",UPDATES_BTN,307,496,185,42);
    }
    if(browser){
        int y=(tools||!type)?496:446;
        choice(L"Server Browser   (F5)",SERVER_BROWSER,28,y,271,42);
        if(type)choice(account_status==ACCOUNT_SAVED?L"Profile Saved":
            account_status==ACCOUNT_DENIED?L"Sign In Again":L"Online Profile",PROFILE_BTN,307,y,185,42);
    }
#endif
    if(tools){
        if(solo_unlocked)solo_buttons(p);
        else{
            HWND pin=control(L"EDIT",L"",DEV_PIN,28,450,162,34,ES_NUMBER|WS_BORDER|ES_CENTER);
            SendMessageW(pin,EM_SETLIMITTEXT,4,0);
            SendMessageW(pin,EM_SETCUEBANNER,TRUE,(LPARAM)L"Solo code");
            choice(L"Unlock Developer Mode",DEV_OPEN,198,446,294,42);
        }
    }
    if(custom_map&&!entry)choice(L"Leave Custom Map",LEAVE_MAP,28,tools?496:446,width-56,42);
    else if(!entry)choice(L"Host / Join",ROOMS,28,height-61,150,39);
    choice(type?L"Cancel":L"Exit",IDCANCEL,width-326,height-61,135,39);
    choice(entry?L"Confirm":type?L"Apply":L"Play",APPLY,width-179,height-61,151,39);
    if(wnd)EnableWindow(wnd,FALSE);
    ShowWindow(p,SW_SHOW);UpdateWindow(p);SetForegroundWindow(p);
    SetFocus(entry?panel.edit:type?panel.slider:GetDlgItem(p,APPLY));
    /* Co-op must continue pumping packets while settings are open. */
    if(type==1&&!paused){live_options=1;return 1;}
    if(!type){
        enum MenuView next=pending_view;pending_view=VIEW_NONE;
        profile_probe_start(p);SetTimer(p,745,110,NULL);
        if(next==VIEW_ROOMS)PostMessageW(p,WM_COMMAND,MAKEWPARAM(ROOMS,BN_CLICKED),0);
    }
    MSG msg;
    while(!panel.done&&GetMessageW(&msg,NULL,0,0)>0){
        if(msg.message==WM_KEYDOWN){
            int islist=panel.list&&SendMessageW(panel.list,CB_GETDROPPEDSTATE,0,0);
#ifdef CODZ_PUBLIC
            if(browser&&(msg.wParam==VK_F1||msg.wParam==VK_F2)){
                if(islist)SendMessageW(panel.list,CB_SHOWDROPDOWN,FALSE,0);
                if(type==1&&!(msg.lParam&(1u<<30)))panel.done=-1;
                continue;
            }
            if(browser&&!panel.custom&&msg.wParam==VK_F5){
                if(islist)SendMessageW(panel.list,CB_SHOWDROPDOWN,FALSE,0);
                if(!(msg.lParam&(1u<<30)))SendMessageW(GetDlgItem(p,SERVER_BROWSER),BM_CLICK,0,0);
                continue;
            }
#endif
            if(!islist&&msg.wParam==VK_ESCAPE){
                if(panel.custom){map_tab(0);continue;}
                panel.done=-1;break;
            }
            if(!islist&&msg.wParam==VK_RETURN){
                int id=GetDlgCtrlID(GetFocus());
                if(id==SETTINGS_TAB||id==MAPS_TAB||id==LEAVE_MAP){SendMessageW(GetFocus(),BM_CLICK,0,0);continue;}
                if(id==DEV_PIN){SendMessageW(GetDlgItem(p,DEV_OPEN),BM_CLICK,0,0);continue;}
                if(id>=DEV_OPEN&&id<=DEV_ITEM){SendMessageW(GetFocus(),BM_CLICK,0,0);continue;}
                if(id==MAP_HOST||id==MAP_JOIN||id==SHOWFPS||id==NOAIM||id==PING_BTN||id==PROFILE_BTN||id==COMMUNITY_BTN||id==UPDATES_BTN||id==ROOMS||id==SERVER_BROWSER){SendMessageW(GetFocus(),BM_CLICK,0,0);continue;}
                finish_panel(id==IDCANCEL?IDCANCEL:APPLY);break;
            }
        }
        if(!IsDialogMessageW(p,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    if(wnd)EnableWindow(wnd,TRUE);
    if(!type){KillTimer(p,745);profile_probe_end();}
    if(!type&&panel.done>0)launch_monitor=MonitorFromWindow(p,MONITOR_DEFAULTTONEAREST);
    DestroyWindow(p);
    if(wnd){SetForegroundWindow(wnd);SetFocus(wnd);reset_controls();}
    for(int i=0;i<4;i++){DeleteObject(panel.fonts[i]);}
    DeleteObject(panel.bg);
    return panel.done>0;
}
static int live_options_message(MSG *msg){
    if(msg->message==WM_KEYDOWN){
        if(msg->wParam==VK_F5&&!custom_map){
            if(!(msg->lParam&(1u<<30))){pending_view=VIEW_BROWSER;finish_panel(APPLY);}
            return 1;
        }
        if(msg->wParam==VK_ESCAPE||msg->wParam==VK_F1||msg->wParam==VK_F2){
            if(!(msg->lParam&(1u<<30)))panel.done=-1;
            return 1;
        }
        if(msg->wParam==VK_RETURN&&!SendMessageW(panel.list,CB_GETDROPPEDSTATE,0,0)){
            int id=GetDlgCtrlID(GetFocus());
            if(id==LEAVE_MAP||id==SHOWFPS||id==NOAIM||id==PING_BTN||id==PROFILE_BTN||id==COMMUNITY_BTN||id==UPDATES_BTN||id==ROOMS||id==SERVER_BROWSER)SendMessageW(GetFocus(),BM_CLICK,0,0);
            else finish_panel(id==IDCANCEL?IDCANCEL:APPLY);
            return 1;
        }
    }
    return IsDialogMessageW(panel.window,msg);
}
static void close_live_options(void){
    if(!panel.done&&!quit)return;
    live_options=0;
    EnableWindow(wnd,TRUE);DestroyWindow(panel.window);
    for(int i=0;i<4;i++)DeleteObject(panel.fonts[i]);
    DeleteObject(panel.bg);
    SetForegroundWindow(wnd);SetFocus(wnd);reset_controls();
}
static int settings(int live){return open_panel(live,0,0,NULL);}
static u32 ask_input(u32 initial,int password){
    static u32 answer;
    if(!answer)answer=bytes(256);
    SecureZeroMemory(span(answer,256),256);
    if(desktop_rooms)return desktop_rooms->operation==ACCOUNT_EDIT?profile_input(password,answer):answer;
    if(online_answer(password,(char*)span(answer,256)))return answer;
    if(preview){
        if(live_options){panel.done=-1;close_live_options();}
        reset_controls();suspend_sound(1);
        open_panel(2,password,answer,initial?str(initial):NULL);
        suspend_sound(0);paused=0;elapsed_origin=0;
    }
    return answer;
}
