/* The desktop launcher waits here BEFORE entering the game's main loop.
 * Short-lived workers own the Online callbacks. A profile worker can
 * return a display name and status but never credentials or tokens.
 * There is no password, saved ticket or host address on the command line. */
enum {ACCOUNT_CHECK=1,ACCOUNT_EDIT,ACCOUNT_NEEDED,ACCOUNT_VERIFIED,ACCOUNT_SAVED,ACCOUNT_DENIED,ACCOUNT_CONFLICT,ACCOUNT_OFFLINE};
enum {ROOMS_PICKER=20};
static int edit_profile(HWND owner);
static int standalone_rooms(void);
static int direct_room_page(void);
static int resume_online_request(int action,int map,int players,const wchar_t *name);
typedef struct {
    int operation,status,request_edit;
    wchar_t user[34];
    RECT work;
    PublicRoom selected;
    int join,in_game;
    enum MenuView next;
    int direct,action,map,players;
    wchar_t target[32];
    volatile LONG ready;
    volatile LONG stop;
} RoomChoice;
static RoomChoice *desktop_rooms;
static void public_ui_update(void);
static int desktop_check;

static int live_query,confirm_switch;
static PublicRoom join_on_start;
static int joining_on_start;
typedef struct {HANDLE process;RoomChoice *choice;} RoomTask;
static RoomTask background_browser;
static RoomChoice *room_handoff;
/* A confirmed room can continue in the picker process. The old session
 * stays alive until startup checks pass in the new session. */
static void signal_room_ready(void){
    if(!room_handoff)return;
    if(InterlockedCompareExchange(&room_handoff->stop,0,0))quit=1;
    else InterlockedExchange(&room_handoff->ready,1);
    UnmapViewOfFile(room_handoff);room_handoff=NULL;
}

static int valid_choice(const PublicRoom *r){
    return (unsigned)r->map<4&&r->name[0]&&memchr(r->name,0,sizeof r->name);
}
int browser_arguments(int argc,char **argv){
    if(argc<2)return 1;
    int join=!strcmp(argv[1],"--join-room");
    if(!join&&strcmp(argv[1],"--desktop-rooms"))return 1;
    if(argc!=3)return 0;
    char *end=NULL;
    uintptr_t raw=(uintptr_t)strtoull(argv[2],&end,10);
    if(!raw||!end||*end)return 0;
    HANDLE h=(HANDLE)raw;
    RoomChoice *choice=MapViewOfFile(h,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof *choice);
    CloseHandle(h);
    if(!choice)return 0;
    if(!join){desktop_rooms=choice;return (choice->operation>=0&&choice->operation<=ACCOUNT_EDIT)||choice->operation==ROOMS_PICKER;}
    joining_on_start=choice->join&&valid_choice(&choice->selected);
    join_on_start=choice->selected;
    launch_monitor=MonitorFromRect(&choice->work,MONITOR_DEFAULTTONEAREST);
    UnmapViewOfFile(choice);
    return joining_on_start;
}
static int start_worker(RoomTask *task,const PublicRoom *selected,int operation){
    SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};
    HANDLE h=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(RoomChoice),NULL);
    if(!h)return 0;
    RoomChoice *choice=MapViewOfFile(h,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof *choice);
    if(choice){
        MONITORINFO m={.cbSize=sizeof m};
        if(!launch_monitor||!GetMonitorInfoW(launch_monitor,&m))
            SystemParametersInfoW(SPI_GETWORKAREA,0,&m.rcWork,0);
        *choice=(RoomChoice){.work=m.rcWork,.in_game=wnd!=NULL,.operation=operation};
        if(operation==ROOMS_PICKER)choice->direct=direct_room_page();
        if(selected){choice->selected=*selected;choice->join=1;}
        wchar_t path[32768],cmd[128];
        DWORD n=GetModuleFileNameW(NULL,path,32768);
        swprintf(cmd,128,L"Player %ls %llu",selected?L"--join-room":L"--desktop-rooms",(unsigned long long)(uintptr_t)h);
        STARTUPINFOEXW si={0};si.StartupInfo.cb=sizeof si;
        PROCESS_INFORMATION pi={0};
        SIZE_T bytes=0;
        InitializeProcThreadAttributeList(NULL,1,0,&bytes);
        si.lpAttributeList=malloc(bytes);
        if(n&&n<32768&&si.lpAttributeList&&InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes)){
            if(UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&h,sizeof h,NULL,NULL)&&
               CreateProcessW(path,cmd,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT,NULL,NULL,&si.StartupInfo,&pi)){
                CloseHandle(pi.hThread);
                task->process=pi.hProcess;task->choice=choice;
            }
            DeleteProcThreadAttributeList(si.lpAttributeList);
        }
        free(si.lpAttributeList);
        if(!task->process)UnmapViewOfFile(choice);
    }
    CloseHandle(h);
    return task->process!=NULL;
}
static int start_room_task(RoomTask *task,const PublicRoom *selected){
    return start_worker(task,selected,0);
}
static void release_room_task(RoomTask *task){
    if(task->process)CloseHandle(task->process);
    if(task->choice)UnmapViewOfFile(task->choice);
    *task=(RoomTask){0};
}
static int collect_room_task(RoomTask *task,PublicRoom *out){
    DWORD code;
    int status=-1;
    if(GetExitCodeProcess(task->process,&code)&&!code){
        if(!task->choice->join){
            enum MenuView next=task->choice->next;
            if(next==VIEW_SETTINGS||next==VIEW_BROWSER||next==VIEW_ROOMS||next==VIEW_PROFILE)
                pending_view=next;
            status=0;
        }
        else if(valid_choice(&task->choice->selected)){
            *out=task->choice->selected;status=1;
        }
    }
    release_room_task(task);
    return status;
}
static void stop_background_browser(void){
    if(!background_browser.process)return;
    InterlockedExchange(&background_browser.choice->stop,1);
    release_room_task(&background_browser);
}
static DWORD wait_worker(RoomTask *worker){
    HANDLE process=worker->process;
    DWORD result;
    while((result=MsgWaitForMultipleObjectsEx(1,&process,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE))==WAIT_OBJECT_0+1){
        MSG msg;
        while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
        if(quit)InterlockedExchange(&worker->choice->stop,1);
    }
    if(result!=WAIT_OBJECT_0)InterlockedExchange(&worker->choice->stop,1);
    return result;
}
static int choose_desktop_room(PublicRoom *out){
    RoomTask task={0};
    if(!start_room_task(&task,NULL))return -1;
    /* Only the desktop launcher waits for the worker here. */
    wait_worker(&task);
    if(!wnd&&task.choice->request_edit){
        release_room_task(&task);return 2;
    }
    return collect_room_task(&task,out);
}
/* Start in a fresh game state only after the player confirms leaving and
 * the browser has found the exact listing again. The old session remains
 * playable if process creation fails. No credentials in the handoff. */
static void switch_room(const PublicRoom *selected){
    RoomTask task={0};
    if(!start_room_task(&task,selected)){
        MessageBoxW(wnd,L"Could not open the selected room.",L"Server Browser",MB_OK|MB_ICONWARNING);
        return;
    }
    release_room_task(&task);
    quit=1;reason=0x463cc;
}
static int start_selected_room(PublicRoom choice){
    if(!online_request(ON_QUICK,choice.map,0,L""))return 0;
    public_begin(GetTickCount64());
    pub.target=choice;pub.joining=1;pub.origin=1;pub.dirty=0;
    return 1;
}
static int launcher_start(void){
    if(desktop_rooms){
        if(desktop_rooms->operation==ROOMS_PICKER){
            launch_monitor=MonitorFromRect(&desktop_rooms->work,MONITOR_DEFAULTTONEAREST);
            if(!standalone_rooms()||desktop_rooms->next||InterlockedCompareExchange(&desktop_rooms->stop,0,0))return 0;
            if(!room.active&&!online_run.action)return 0;
            if(desktop_rooms->direct&&online_run.action){
                /* The parent can host from a recognised front-end page.
                 * Return only map, visibility, launch threshold and nickname. */
                desktop_rooms->action=online_run.action;
                desktop_rooms->map=online_run.level;
                desktop_rooms->players=online_run.players;
                if(online_run.action==ON_JOIN&&!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,
                    online_run.target,-1,desktop_rooms->target,32))desktop_rooms->action=0;
                return 0;
            }
            room_handoff=desktop_rooms;desktop_rooms=NULL;
            atexit(stop_background_browser);
            return 1;
        }
        if(desktop_rooms->operation==ACCOUNT_EDIT)return 1;
        public_open(GetTickCount64());
        pub.origin=1;
        if(!desktop_rooms->operation)public_ui_update();
        pub.deadline=GetTickCount64()+18000;
        return 1;
    }
    atexit(stop_background_browser);
    if(joining_on_start)return start_selected_room(join_on_start);
    while(settings(0)){
        if(pub.phase!=PUB_DIRECT)return 1;
        memset(&pub,0,sizeof pub);
        PublicRoom choice;
        int result;
        do {
            result=choose_desktop_room(&choice);
            if(result==2&&!edit_profile(NULL)){
                if(pending_view==VIEW_BROWSER)pending_view=VIEW_NONE;
                else{result=0;break;}
            }
        }while(result==2);
        if(result<0){
            MessageBoxW(NULL,L"Could not open the desktop browser. Please try again.",
                L"Server Browser",MB_ICONWARNING|MB_OK);
        }else if(result>0)return start_selected_room(choice);
    }
    return 0;
}
