/* The input controls live in the child that runs the native profile flow.
 * Passwords never cross process boundaries or go into launcher settings. */
enum { USER_FIELD=621,PASS_FIELD,LOGIN_BTN,SAVED_BTN };
static struct {
    HWND win;
    int action,step,input,accepted,had_save;
    unsigned next;
    uint64_t until;
    char user[33],pass[33];
    const wchar_t *hint;
} account;

static int load_identity(u32 profile){
    if(!layout_ptr(profile,0x310))return 0;
    const char *name=span(profile+0x2d5,33);
    if(!memchr(name,0,33))return 0;
    desktop_rooms->user[0]=0;
    if(profile_loaded)MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name,-1,desktop_rooms->user,34);
    return 1;
}
static void finish_account(int status){
    SecureZeroMemory(account.pass,sizeof account.pass);
    desktop_rooms->status=status;
    reason=0x463cc;
}
static LRESULT CALLBACK account_proc(HWND win,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CLOSE:account.action=-1;return 0;
    case WM_ERASEBKGND:return 1;
    case WM_CTLCOLOREDIT:SetTextColor((HDC)wp,LITE);SetBkColor((HDC)wp,INK);return (LRESULT)panel.bg;
    case WM_DRAWITEM:paint_choice((DRAWITEMSTRUCT*)lp);return TRUE;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(win,&ps);
        night_scene(dc,panel.side,468,386);night_tally(dc,29,22);
        label(dc,2,LITE,72,16,365,45,DT_LEFT,L"Online Profile");
        label(dc,0,ASH,28,69,410,23,DT_LEFT,L"ONLINE NAME");
        label(dc,0,ASH,28,151,410,23,DT_LEFT,L"PASSWORD");
        label(dc,0,account.hint?ORANGE:ASH,28,226,412,29,DT_LEFT,account.hint?account.hint:L"Use your existing community account. Saved by the game.");
        rectfill(dc,28,304,412,1,TILE);
        EndPaint(win,&ps);return 0;
    }
    case WM_COMMAND:{
        int id=LOWORD(wp);
        if(id==IDCANCEL){account.action=-1;return 0;}
        if(account.step||account.action||HIWORD(wp)!=BN_CLICKED)return 0;
        if(id==SAVED_BTN&&account.had_save){account.action=2;return 0;}
        if(id!=LOGIN_BTN&&id!=IDOK)return 0;
        wchar_t user[34]={0},pass[34]={0};
        GetDlgItemTextW(win,USER_FIELD,user,34);GetDlgItemTextW(win,PASS_FIELD,pass,34);
        int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,user,-1,account.user,32,NULL,NULL);
        int m=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,pass,-1,account.pass,32,NULL,NULL);
        SecureZeroMemory(pass,sizeof pass);
        if(n<2||m<2){
            account.hint=L"Enter both fields and check their length.";
            SecureZeroMemory(account.pass,sizeof account.pass);
            InvalidateRect(win,NULL,FALSE);return 0;
        }
        account.action=1;return 0;
    }}
    return DefWindowProcW(win,msg,wp,lp);
}
static int profile_form(void){
    const RECT work=desktop_rooms->work;
    int side=min(300,max(0,work.right-work.left-510));
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN;
    RECT r={0,0,468+side,386};AdjustWindowRect(&r,style,FALSE);
    WNDCLASSW cls={.lpfnWndProc=account_proc,.lpszClassName=L"CODZProfile",.hInstance=GetModuleHandleW(NULL),
                   .hCursor=LoadCursorW(NULL,MAKEINTRESOURCEW(32512))};
    if(!RegisterClassW(&cls))return 0;
    panel.side=side;panel.bg=CreateSolidBrush(INK);
    for(int i=0;i<3;i++)panel.fonts[i]=night_font(i==0?17:i==1?20:31,i==2);
    int width=r.right-r.left,height=r.bottom-r.top;
    HWND win=CreateWindowExW(WS_EX_CONTROLPARENT,cls.lpszClassName,L"COD Zombies  /  Online Profile",style,
        (work.left+work.right-width)/2,(work.top+work.bottom-height)/2,width,height,NULL,NULL,cls.hInstance,NULL);
    if(!win)return 0;
    account.win=panel.window=win;night_chrome(win);
    HWND user=control(L"EDIT",desktop_rooms->user,USER_FIELD,28,96,412,38,WS_BORDER|ES_AUTOHSCROLL);
    HWND pass=control(L"EDIT",L"",PASS_FIELD,28,178,412,38,WS_BORDER|ES_AUTOHSCROLL|ES_PASSWORD);
    if(!user||!pass)return 0;
    SendMessageW(user,EM_SETLIMITTEXT,31,0);SendMessageW(pass,EM_SETLIMITTEXT,31,0);
    SendMessageW(user,EM_SETSEL,0,-1);
    if(account.had_save)choice(L"Reconnect saved account",SAVED_BTN,28,259,412,36);
    choice(L"Cancel",IDCANCEL,28,322,165,42);
    choice(L"Sign in",LOGIN_BTN,206,322,234,42);
    ShowWindow(win,SW_SHOW);SetForegroundWindow(win);SetFocus(user);
    return 1;
}
static void account_events(void){
    MSG msg;
    while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){
        if(msg.message==WM_QUIT){account.action=-1;break;}
        if(msg.message==WM_KEYDOWN&&shortcut_view((unsigned)msg.wParam)){
            if(!account.action&&!(msg.lParam&(1u<<30))){
                desktop_rooms->next=shortcut_view((unsigned)msg.wParam);
                account.action=-1;break;
            }
            continue;
        }
        if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){account.action=-1;break;}
        if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN){
            int id=GetDlgCtrlID(GetFocus());
            if(id==USER_FIELD)SetFocus(GetDlgItem(account.win,PASS_FIELD));
            else SendMessageW(account.win,WM_COMMAND,id==PASS_FIELD?LOGIN_BTN:id,0);
            continue;
        }
        if(!IsDialogMessageW(account.win,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
}
static u32 profile_input(int secret,u32 answer){
    if(account.action!=1||account.input!=(secret?2:1)){account.action=-1;return answer;}
    char *value=secret?account.pass:account.user;
    memcpy(span(answer,256),value,strlen(value)+1);
    if(secret)SecureZeroMemory(account.pass,sizeof account.pass);
    account.input=0;
    return answer;
}

static int profile_page(void){
    u32 root=rd(0xa15080);
    if(rd(root)!=0x2b4784||rd(root+32)!=1)return -1;
    u32 states=rd(root+64),count=rd(root+68);
    if(!count||count>32||!layout_ptr(states,count*8))return -1;
    for(u32 i=0;i<count;i++)if(rd(states+i*8)==1){
        u32 front=rd(rd(states+i*8+4)+4);
        if(rd(front)==0x2ac220&&rd(front+16)==rd(front+20))return rd(front+16);
        break;
    }
    return -1;
}
static void profile_tick(unsigned frame){
    uint64_t now=GetTickCount64();
    if(InterlockedCompareExchange(&desktop_rooms->stop,0,0)){finish_account(0);return;}
    u32 pr=rd(0xa1a558);
    if(frame<180){tick+=17;return;}
    if(!load_identity(pr)){finish_account(ACCOUNT_OFFLINE);return;}
    int verified=ACCESS(uint8_t,pr+0x2f7)!=0;
    if(desktop_rooms->operation==ACCOUNT_CHECK){
        if(!verified){finish_account(ACCOUNT_NEEDED);return;}
        if(!network_ready){finish_account(ACCOUNT_OFFLINE);return;}
        search_tick(frame,now);
        if(pub.phase==PUB_IDLE){finish_account(pub.error?ACCOUNT_OFFLINE:ACCOUNT_VERIFIED);return;}
        if(!elapsed_origin){elapsed_origin=wall();game_origin=tick;}
        MsgWaitForMultipleObjectsEx(0,NULL,18,QS_ALLINPUT,MWMO_INPUTAVAILABLE);sync_time();
        messages();return;
    }
    if(!account.win){
        account.had_save=verified;
        if(!profile_form()){finish_account(ACCOUNT_OFFLINE);return;}
    }
    account_events();
    if(account.action<0){finish_account(0);return;}
    if(!account.action){
        MsgWaitForMultipleObjectsEx(0,NULL,80,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        tick+=17;return;
    }
    if(!account.step){
        SetDlgItemTextW(account.win,PASS_FIELD,L"");
        for(int id=USER_FIELD;id<=SAVED_BTN;id++)EnableWindow(GetDlgItem(account.win,id),FALSE);
        account.hint=L"Checking your account with the Online service...";
        SetWindowTextW(account.win,L"COD Zombies  /  Online Profile  /  Checking...");
        InvalidateRect(account.win,NULL,FALSE);
        account.until=now+20000;account.step=1;
    }
    if(now>account.until||!network_ready){finish_account(ACCOUNT_OFFLINE);return;}
    tick+=17;
    MsgWaitForMultipleObjectsEx(0,NULL,account.step==7?16:6,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    if(touch_when||frame<account.next||account.input)return;
    int page=profile_page();
    MenuItem a[128];int n=menu_items(a),back=0,ok=0,fields=0;
    for(int i=0;i<n;i++){
        MenuItem *b=a+i;
        back|=b->x==0&&b->y==272;
        ok|=b->x==game_width-120&&b->y==272;
        if(b->x==0&&b->w==370&&(b->y==80||b->y==140))fields++;
    }
    /* The game can reject a field locally before a network request.
     * Its error dialog has only Back. Never treat it as confirmation. */
    if(account.action==1&&(account.step==5||account.step==6)&&page==16&&n==1&&back&&!ok){
        finish_account(ACCOUNT_DENIED);return;
    }
    int x=80,y=0;
    switch(account.step){
    case 1:if(page!=1||n!=5||!back)return;y=158;break;
    case 2:if(page!=17||n!=6||!back)return;y=78;break;
    case 3:if(page!=15||!back||n<3)return;y=158;break;
    case 4:
        if(page!=16||!ok||fields!=2)return;
        if(account.action==2){account.step=6;return;}
        account.input=1;y=100;break;
    case 5:if(page!=16||!ok||fields!=2)return;account.input=2;y=160;break;
    case 6:if(page!=16||!ok||fields!=2)return;x=game_width-55;y=295;break;
    case 7:
        /* Back alone is normal while the service is processing sign-in. */
        if(page!=16||n!=1||!ok||back)return;
        x=game_width-55;y=295;break;
    case 8:
        if(page!=16||!back||fields!=2)return;
        if(!verified||!online_channel_ready()||(account.action==1&&strcmp(account.user,(char*)span(pr+0x2d5,33)))){
            finish_account(ACCOUNT_DENIED);return;
        }
        account.accepted=1;
        x=48;y=295;break;
    case 9:
        if(page!=15||!back)return;
        if(!account.accepted||!verified||profile_version()!=loaded_profile_version||profile_load_error){
            finish_account(ACCOUNT_CONFLICT);return;
        }
        if(!staged_slots&&account.action==1){finish_account(ACCOUNT_CONFLICT);return;}
        for(int i=0;i<4;i++)if(staged_slots&(1u<<i)){
            if(!persist_profile(i,staged_slots_addr[i],staged_slots_len[i])){finish_account(ACCOUNT_CONFLICT);return;}
        }
        finish_account(ACCOUNT_SAVED);return;
    default:finish_account(ACCOUNT_OFFLINE);return;
    }
    tap_menu(frame+1,x,y);account.next=frame+20;account.step++;
}
