/* The launcher uses the same restricted child process as the browser.
 * Only an explicit edit can update the game's encrypted user saves. */
static RoomTask account_probe;
static int account_status,account_busy;
static wchar_t launcher_user[34];
static uint64_t account_version,account_next,probe_deadline;
static uint64_t profile_version(void){
    uint64_t version=1469598103934665603ull;
    for(int i=0;i<4;i++){
        WIN32_FILE_ATTRIBUTE_DATA data;
        wchar_t name[1100];swprintf(name,1100,L"%ls\\online%d.dat",folder,i);
        if(GetFileAttributesExW(name,GetFileExInfoStandard,&data)){
            version^=((uint64_t)data.ftLastWriteTime.dwHighDateTime<<32)|data.ftLastWriteTime.dwLowDateTime;
            version=(version^data.nFileSizeLow)*1099511628211ull;
        }
    }
    return version;
}
static void profile_probe_end(void){
    if(!account_probe.process)return;
    InterlockedExchange(&account_probe.choice->stop,1);
    WaitForSingleObject(account_probe.process,200);
    release_room_task(&account_probe);
}
static void profile_probe_start(HWND win){
    profile_probe_end();
    launch_monitor=MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST);
    account_status=0;launcher_user[0]=0;
    account_version=profile_version();probe_deadline=GetTickCount64()+12500;
    if(!start_worker(&account_probe,NULL,ACCOUNT_CHECK))account_status=ACCOUNT_OFFLINE;
    InvalidateRect(GetDlgItem(win,PROFILE_BTN),NULL,FALSE);
}
static void profile_poll(HWND win){
    if(account_busy||panel.type||panel.done)return;
    ULONGLONG now=GetTickCount64();
    if(now>=account_next){
        account_next=now+800;
        if(profile_version()!=account_version){profile_probe_start(win);return;}
    }
    if(!account_probe.process)return;
    DWORD status=WaitForSingleObject(account_probe.process,0);
    if(status==WAIT_TIMEOUT&&now<probe_deadline)return;
    RoomChoice *box=account_probe.choice;
    account_status=status==WAIT_OBJECT_0&&box->status?box->status:ACCOUNT_OFFLINE;
    lstrcpynW(launcher_user,box->user,34);
    if(preview&&account_status==ACCOUNT_VERIFIED&&wcslen(launcher_user)>=2&&wcslen(launcher_user)<=30&&
       wcsspn(launcher_user,L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==wcslen(launcher_user)){
        char alias[32]={0};
        if(WideCharToMultiByte(CP_UTF8,0,launcher_user,-1,alias,sizeof alias,NULL,NULL))hub_welcome(alias);
    }
    profile_probe_end();
    InvalidateRect(GetDlgItem(win,PROFILE_BTN),NULL,FALSE);
}
static int edit_profile(HWND owner){
    RoomTask task={0};
    profile_probe_end();
    if(!start_worker(&task,NULL,ACCOUNT_EDIT)){
        MessageBoxW(owner,L"Could not open Online Profile.",L"Online Profile",MB_ICONWARNING);
        return 0;
    }
    account_busy=1;
    if(owner)EnableWindow(owner,FALSE);
    DWORD result=wait_worker(&task);
    DWORD exit_code=1;
    int status=result==WAIT_OBJECT_0&&GetExitCodeProcess(task.process,&exit_code)&&!exit_code?
        task.choice->status:ACCOUNT_OFFLINE;
    if(task.choice->next==VIEW_BROWSER)pending_view=VIEW_BROWSER;
    release_room_task(&task);
    if(owner){
        EnableWindow(owner,TRUE);SetForegroundWindow(owner);SetFocus(GetDlgItem(owner,PROFILE_BTN));
    }
    account_busy=0;
    if(status==ACCOUNT_CONFLICT||status==ACCOUNT_DENIED||status==ACCOUNT_OFFLINE){
        MessageBoxW(owner,status==ACCOUNT_CONFLICT?
          L"The game profile changed or could not be saved. Close the other game and try again.":
          status==ACCOUNT_DENIED?L"Sign-in failed. Check your Online name and password and try again.":
          L"Online is unavailable. Check your connection and try again.",L"Online Profile",MB_OK|MB_ICONWARNING);
    }
    return status==ACCOUNT_SAVED;
}
static void paint_profile_button(HDC dc,int w,int h){
    int ok=account_status==ACCOUNT_VERIFIED;
    const wchar_t *tag=!account_status?L"Checking...":ok?L"Verified":
         account_status==ACCOUNT_NEEDED?L"Sign in":L"Retry";
    wchar_t text[90];
    swprintf(text,90,L"Online Profile%ls%ls",launcher_user[0]?L"    /    ":L"",launcher_user);
    rectfill(dc,0,0,4,h,ok?RGB(117,182,133):RED);
    label(dc,1,LITE,15,0,w-145,h,DT_LEFT,text);
    label(dc,1,ok?RGB(152,218,168):ORANGE,w-136,0,120,h,DT_RIGHT,tag);
}
