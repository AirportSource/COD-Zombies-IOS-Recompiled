/* Launcher Account tab: one name and password for the Community Hub and the
 * game's Online profile. Sign in or create here; the data-sharing choice is
 * asked only when an account is created and is permanent for that account.
 * Hub calls run on a thread (account_hub.inc). The game's Online profile is
 * then signed in or created with the same name and password by the existing
 * ACCOUNT_EDIT worker, which receives them once through its private mapping
 * and never shows its own form. Every wait has a deadline and a message.
 * The Hub and the game are decoupled: an account the Hub accepts is saved at
 * once ([Account] Name, Game=0). The game profile then only sets Game=1; if it
 * fails, the account stays signed in and Connect game profile retries it. */
#include "account_hub.inc"
enum {ACCOUNT_TAB=150,ACC_NAME,ACC_PASS,ACC_SHARE,ACC_ALT,ACC_GO,ACC_ANOTHER,ACC_CONNECT,ACC_SIGNOUT};
enum {ACC_IDLE,ACC_PROBE,ACC_HUB,ACC_GAME};
#define ACC_HUB_WAIT 25000
#define ACC_GAME_WAIT 30000
#define ACC_PROBE_WAIT 15000
static void map_tab(int open);
static struct {
    int open,view;            /* view: 0 sign in, 1 create, 2 signed in */
    int share,phase,create,legacy,game_try,hub_result,checked,error;
    int game,connecting;      /* game: the game's Online profile is connected */
    char user[33],pass[33],name[33];
    wchar_t status[260];
    HubAccountJob *job;
    RoomTask task;
    ULONGLONG deadline;
} acct;

static int acct_is(int id){return (id>=ACC_NAME&&id<=ACC_SIGNOUT)||id==COMMUNITY_BTN;}
static int acct_visible(int id){
    if(!acct.open)return 0;
    if(acct.view==2)return id==COMMUNITY_BTN||id==ACC_ANOTHER||id==ACC_SIGNOUT||(id==ACC_CONNECT&&!acct.game);
    return id==ACC_NAME||id==ACC_PASS||id==ACC_ALT||id==ACC_GO||(id==ACC_SHARE&&acct.view==1);
}
static void acct_say(const wchar_t *text,int error){
    lstrcpynW(acct.status,text?text:L"",260);acct.error=error;
}
static void acct_layout(void){
    HWND p=panel.window;
    if(!p)return;
    SetDlgItemTextW(p,ACC_ALT,acct.view==1||acct.connecting?L"Back":L"Create account");
    SetDlgItemTextW(p,ACC_GO,acct.view==1?L"Create account":L"Sign in");
    for(int id=ACC_NAME;id<=ACC_SIGNOUT+1;id++){
        int real=id>ACC_SIGNOUT?COMMUNITY_BTN:id;
        HWND c=GetDlgItem(p,real);
        if(!c)continue;
        EnableWindow(c,!acct.phase);
        ShowWindow(c,acct_visible(real)?SW_SHOWNA:SW_HIDE);
    }
    if(acct.open)RedrawWindow(p,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}
static void acct_focus(void){
    HWND p=panel.window;
    if(!acct.open||acct.phase)return;
    if(acct.view==2){SetFocus(GetDlgItem(p,COMMUNITY_BTN));return;}
    wchar_t name[34]={0};GetDlgItemTextW(p,ACC_NAME,name,34);
    SetFocus(GetDlgItem(p,name[0]?ACC_PASS:ACC_NAME));
}
static void acct_load(void){
    wchar_t saved[34]={0};
    if(*ini)GetPrivateProfileStringW(L"Account",L"Name",L"",saved,34,ini);
    char name[33]={0};
    if(WideCharToMultiByte(CP_UTF8,0,saved,-1,name,33,NULL,NULL)&&acct_valid_name(name,0))lstrcpynA(acct.name,name,33);
    acct.view=acct.name[0]?2:0;
    acct.game=!*ini||GetPrivateProfileIntW(L"Account",L"Game",1,ini)!=0;
}
static void account_controls(HWND p){
    (void)p;
    acct_load();
    choice(L"Account",ACCOUNT_TAB,227,16,130,46);
    HWND name=control(L"EDIT",L"",ACC_NAME,28,116,464,38,WS_BORDER|ES_AUTOHSCROLL);
    HWND pass=control(L"EDIT",L"",ACC_PASS,28,196,464,38,WS_BORDER|ES_AUTOHSCROLL|ES_PASSWORD);
    SendMessageW(name,EM_SETLIMITTEXT,30,0);SendMessageW(pass,EM_SETLIMITTEXT,31,0);
    choice(L"Share my data publicly",ACC_SHARE,28,282,464,42);
    choice(L"Create account",ACC_ALT,28,392,226,42);
    choice(L"Sign in",ACC_GO,266,392,226,42);
    choice(L"Community Hub",COMMUNITY_BTN,28,206,464,42);
    choice(L"Create another account",ACC_ANOTHER,28,258,226,42);
    choice(L"Sign out",ACC_SIGNOUT,266,258,226,42);
    choice(L"Connect game profile",ACC_CONNECT,28,310,464,42);
    acct.share=1;
    for(int id=ACC_NAME;id<=ACC_SIGNOUT;id++)ShowWindow(GetDlgItem(panel.window,id),SW_HIDE);
    ShowWindow(GetDlgItem(panel.window,COMMUNITY_BTN),SW_HIDE);
}
static void account_page(HDC dc){
    rectfill(dc,28,74,464,1,RGB(81,78,73));
    int y=450;
    if(acct.view==2){
        wchar_t line[80];
        swprintf(line,80,L"Signed in as %hs",acct.name);
        label(dc,1,LITE,28,90,464,32,DT_LEFT,line);
        int link=acct_link_state(acct.name);
        label(dc,0,link>0?RGB(152,218,168):link<0?ORANGE:ASH,28,128,464,24,DT_LEFT,
            link>0?L"Public sharing: On   (leaderboards, scores, matches, achievements)":
            link==0?L"Public sharing: Off":L"Community Hub: not linked on this PC");
        label(dc,0,ASH,28,154,464,24,DT_LEFT,link>=0?L"Chosen when the account was created. It cannot be changed.":
            L"Sign out, then sign in again to link this PC.");
        label(dc,0,acct.game?ASH:ORANGE,28,178,464,24,DT_LEFT,acct.game?L"Game Online profile: connected":
            L"Game Online profile: not connected (needed for Online play and achievement sync)");
        y=acct.game?318:370;
    }else{
        label(dc,0,ASH,28,90,464,24,DT_LEFT,L"ACCOUNT NAME");
        label(dc,0,ASH,28,170,464,24,DT_LEFT,L"PASSWORD");
        label(dc,0,ASH,28,242,464,24,DT_LEFT,acct.view==1?
            L"Name: 6–12 letters, numbers, - or _.   Password: 6–12 characters.":
            L"One account for Online play and the Community Hub.");
        if(acct.view==1){
            label(dc,0,ASH,28,328,464,22,DT_LEFT,L"(leaderboards, scores, matches, achievements)");
            label(dc,0,ORANGE,28,352,464,22,DT_LEFT,L"Asked once. This choice is permanent for this account.");
        }
    }
    if(acct.status[0]){
        RECT r={panel.side+28,y,panel.side+492,panel.height-90};
        HGDIOBJ old=SelectObject(dc,panel.fonts[0]);
        SetTextColor(dc,acct.error?ORANGE:LITE);SetBkMode(dc,TRANSPARENT);
        DrawTextW(dc,acct.status,-1,&r,DT_WORDBREAK|DT_NOPREFIX|DT_LEFT);
        SelectObject(dc,old);
    }
    rectfill(dc,28,panel.height-82,464,1,TILE);
}
static void acct_idle(void){
    acct.phase=ACC_IDLE;
    SecureZeroMemory(acct.pass,sizeof acct.pass);
    if(panel.window)KillTimer(panel.window,747);
    acct_layout();acct_focus();
}
static void acct_fail(const wchar_t *text){acct_say(text,1);acct_idle();}
/* Saves the signed-in account. game: the game's Online profile is connected. */
static void acct_remember(int game){
    lstrcpynA(acct.name,acct.user,33);
    acct.game=game;
    if(*ini){
        wchar_t wide[34]={0};MultiByteToWideChar(CP_UTF8,0,acct.name,-1,wide,34);
        WritePrivateProfileStringW(L"Account",L"Name",wide,ini);
        WritePrivateProfileStringW(L"Account",L"Game",game?L"1":L"0",ini);
        WritePrivateProfileStringW(L"Account",L"SignedOut",NULL,ini);
    }
}
static void acct_signed_in_as(const wchar_t *note,int error,int game){
    acct_remember(game);
    acct.connecting=0;
    acct.view=2;
    SetDlgItemTextW(panel.window,ACC_PASS,L"");
    acct_say(note&&*note?note:L"Signed in. Online play and the Community Hub use this account.",error);
    acct_idle();
}
static void acct_signed_in(const wchar_t *note,int error){acct_signed_in_as(note,error,1);}
/* The Hub accepted the account but the game's Online profile did not connect. */
static void acct_hub_only(const wchar_t *why){
    wchar_t note[260];
    swprintf(note,260,L"Signed in to the Community Hub. The game's Online profile is not connected: %ls Select Connect game profile to try again.",why);
    acct_signed_in_as(note,1,0);
}
static void acct_wait(int phase,int ms,const wchar_t *text){
    acct.phase=phase;acct.deadline=GetTickCount64()+ms;
    acct_say(text,0);
    SetTimer(panel.window,747,200,NULL);
    acct_layout();
}
static void acct_hub_start(int create,int share){
    HubAccountJob *job=calloc(1,sizeof *job);
    if(job){
        lstrcpynA(job->name,acct.user,33);lstrcpynA(job->pass,acct.pass,33);
        job->create=create;job->share=share;
        HANDLE t=CreateThread(NULL,0,acct_thread,job,0,NULL);
        if(t){
            CloseHandle(t);acct.job=job;
            acct_wait(ACC_HUB,ACC_HUB_WAIT,create?L"Creating your Community Hub account...":L"Signing in to the Community Hub...");
            return;
        }
        SecureZeroMemory(job,sizeof *job);free(job);
    }
    acct_fail(L"Could not start the sign-in. Please try again.");
}
/* preset 1 signs in, 2 creates. The worker copies and clears the password. */
static void acct_game_start(int preset){
    launch_monitor=MonitorFromWindow(panel.window,MONITOR_DEFAULTTONEAREST);
    worker_preset=preset;
    lstrcpynA(worker_user,acct.user,33);lstrcpynA(worker_pass,acct.pass,33);
    int ok=start_worker(&acct.task,NULL,ACCOUNT_EDIT);
    worker_preset=0;SecureZeroMemory(worker_pass,sizeof worker_pass);
    if(!ok){acct_fail(L"Could not start the game's Online sign-in. Please try again.");return;}
    acct_wait(ACC_GAME,ACC_GAME_WAIT,preset==2?L"Creating your game Online profile... (up to 30 seconds)":
        L"Signing in to the game's Online service... (up to 30 seconds)");
}
static const wchar_t *acct_hub_text(int r){
    return r==HUB_TAKEN?L"That name is taken. Choose another name.":
           r==HUB_WRONG?L"Wrong name or password.":
           r==HUB_NEEDS_PASSWORD?L"This Community Hub account has no password yet. Sign in once on the device that is already linked to it, then try again here.":
           r==HUB_BUSY?L"Too many attempts. Wait a few minutes and try again.":
           r==HUB_INVALID?L"Check the name and password and try again.":
           r==HUB_STORE?L"Could not save the account on this PC. Check that the game folder is writable.":
           r==HUB_OFFLINE?L"Could not reach the Community Hub. Check your Internet connection and try again.":
           L"The Community Hub could not complete the request. Please try again later.";
}
static void acct_after_hub(int r){
    acct.hub_result=r;
    if(acct.legacy){
        /* The game sign-in already succeeded. */
        acct_signed_in(r==HUB_OK?L"Signed in. Your Community Hub account was created.":
            r==HUB_TAKEN?L"Signed in to Online. The Community Hub name uses a different password, so this PC is not linked.":
            L"Signed in to Online. The Community Hub account could not be created now. Sign out and sign in again later to link it.",r!=HUB_OK);
        return;
    }
    /* The Hub's answer alone decides the sign-in: save it before the game step. */
    if(r==HUB_OK)acct_remember(0);
    if(acct.create){
        if(r==HUB_OK)acct_game_start(2);else acct_fail(acct_hub_text(r));
        return;
    }
    if(r==HUB_NEEDS_PASSWORD||r==HUB_BUSY||r==HUB_INVALID||r==HUB_STORE){acct_fail(acct_hub_text(r));return;}
    /* HUB_WRONG may be an Online account that is not on the Hub yet. */
    acct_game_start(1);
}
static void acct_after_game(int status,int timed_out){
    if(status==ACCOUNT_SAVED){
        if(acct.create||acct.hub_result==HUB_OK){acct_signed_in(NULL,0);return;}
        if(acct.hub_result==HUB_WRONG){
            int answer=MessageBoxW(panel.window,
                L"Your Online account is not on the Community Hub yet. Create it now with the same name and password?\n\n"
                L"Share my data publicly (leaderboards, scores, matches, achievements)?\n"
                L"This choice is permanent for this account.\n\n"
                L"Yes: create and share.   No: create without sharing.   Cancel: not now.",
                L"Community Hub",MB_YESNOCANCEL|MB_ICONQUESTION);
            if(answer==IDCANCEL){acct_signed_in(L"Signed in to Online. This PC is not linked to the Community Hub.",1);return;}
            acct.legacy=1;acct_hub_start(1,answer==IDYES);
            return;
        }
        acct_signed_in(L"Signed in to Online. The Community Hub could not be reached, so this PC is not linked yet. Sign out and sign in again later to link it.",1);
        return;
    }
    if(!acct.game_try&&status!=ACCOUNT_CONFLICT&&(acct.create||acct.hub_result==HUB_OK)){
        /* After creating, confirm with a normal sign-in. With a Hub-only
         * account, create the matching game Online profile. */
        acct.game_try=1;acct_game_start(acct.create?1:2);
        return;
    }
    if(acct.create||acct.hub_result==HUB_OK){
        acct_hub_only(status==ACCOUNT_CONFLICT?L"the game profile could not be saved. Close other game windows.":
            timed_out||status==ACCOUNT_OFFLINE?L"the game's Online service did not answer within 30 seconds.":
            acct.create?L"the game's Online service did not accept this name. It may already be used there.":
            L"the game's Online service did not accept this name and password.");
        return;
    }
    if(status==ACCOUNT_CONFLICT){acct_fail(L"The game profile could not be saved. Close other game windows and try again.");return;}
    acct_fail(timed_out?L"The game's Online service did not answer within 30 seconds. Check your connection and try again.":
        status==ACCOUNT_DENIED||acct.hub_result==HUB_WRONG?L"Wrong name or password.":
        L"Online is unavailable. Check your connection and try again.");
}
/* A wait ended: stop the timer before any message box can re-enter it.
 * The next step starts its own wait or returns to idle. */
static void acct_settle(void){
    acct.phase=ACC_IDLE;
    if(panel.window)KillTimer(panel.window,747);
}
static int acct_collect(int *status,wchar_t user[34]){
    ULONGLONG now=GetTickCount64();
    DWORD wait=WaitForSingleObject(acct.task.process,0);
    if(wait==WAIT_TIMEOUT&&now<acct.deadline)return 0;
    if(wait==WAIT_TIMEOUT){
        InterlockedExchange(&acct.task.choice->stop,1);
        if(WaitForSingleObject(acct.task.process,1500)==WAIT_TIMEOUT)TerminateProcess(acct.task.process,1);
        *status=0;
    }else{
        DWORD code=1;
        *status=GetExitCodeProcess(acct.task.process,&code)&&!code?acct.task.choice->status:ACCOUNT_OFFLINE;
        if(user)lstrcpynW(user,acct.task.choice->user,34);
    }
    release_room_task(&acct.task);
    acct_settle();
    return 1;
}
static void account_tick(HWND win){
    (void)win;
    if(acct.phase==ACC_HUB){
        HubAccountJob *job=acct.job;
        if(InterlockedCompareExchange(&job->state,0,0)!=1){
            if(GetTickCount64()<acct.deadline)return;
            if(InterlockedExchange(&job->state,2)==1){SecureZeroMemory(job,sizeof *job);free(job);}
            acct.job=NULL;acct_settle();
            if(acct.create&&!acct.legacy){acct_fail(L"The Community Hub did not answer within 25 seconds. Check your connection and try again.");return;}
            acct_after_hub(HUB_OFFLINE);
            return;
        }
        int r=job->result;
        SecureZeroMemory(job,sizeof *job);free(job);acct.job=NULL;acct_settle();
        acct_after_hub(r);
    }else if(acct.phase==ACC_GAME){
        int status;
        if(!acct_collect(&status,NULL))return;
        acct_after_game(status?status:ACCOUNT_OFFLINE,!status);
    }else if(acct.phase==ACC_PROBE){
        int status;wchar_t user[34]={0};
        if(!acct_collect(&status,user))return;
        char name[33]={0};
        if((status==ACCOUNT_VERIFIED||status==ACCOUNT_OFFLINE)&&user[0]&&
           WideCharToMultiByte(CP_UTF8,0,user,-1,name,33,NULL,NULL)&&acct_valid_name(name,0)){
            lstrcpynA(acct.user,name,33);
            acct_signed_in(L"Found the Online account saved on this PC.",0);
        }else{acct_say(NULL,0);acct_idle();}
    }else KillTimer(panel.window,747);
}
/* Existing players: adopt the game's saved Online sign-in once. */
static void acct_probe(void){
    if(acct.checked||acct.name[0]||acct.phase)return;
    acct.checked=1;
    if(*ini&&GetPrivateProfileIntW(L"Account",L"SignedOut",0,ini))return;
    launch_monitor=MonitorFromWindow(panel.window,MONITOR_DEFAULTTONEAREST);
    if(start_worker(&acct.task,NULL,ACCOUNT_CHECK))
        acct_wait(ACC_PROBE,ACC_PROBE_WAIT,L"Looking for an Online account saved on this PC...");
}
static void acct_submit(HWND p){
    wchar_t user[40]={0},pass[40]={0};
    GetDlgItemTextW(p,ACC_NAME,user,40);GetDlgItemTextW(p,ACC_PASS,pass,40);
    int create=acct.view==1;
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,user,-1,acct.user,33,NULL,NULL);
    int m=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,pass,-1,acct.pass,33,NULL,NULL);
    SecureZeroMemory(pass,sizeof pass);
    if(!n||!acct_valid_name(acct.user,create)){
        SecureZeroMemory(acct.pass,sizeof acct.pass);
        acct_say(create?L"Name: use 6–12 letters, numbers, - or _.":L"Enter your account name (letters, numbers, - or _).",1);
        acct_layout();SetFocus(GetDlgItem(p,ACC_NAME));return;
    }
    if(!m||!acct_valid_pass(acct.pass)){
        SecureZeroMemory(acct.pass,sizeof acct.pass);
        acct_say(L"Password: use 6–12 characters without spaces.",1);
        acct_layout();SetFocus(GetDlgItem(p,ACC_PASS));return;
    }
    SetDlgItemTextW(p,ACC_PASS,L"");
    acct.create=create;acct.legacy=0;acct.game_try=0;acct.hub_result=0;
    acct_hub_start(create,create&&acct.share);
}
static void acct_sign_out(HWND p){
    wchar_t ask[160];
    swprintf(ask,160,L"Sign out %hs on this PC?\n\nThis PC stops sharing results for this account. You can sign in again at any time.",acct.name);
    if(MessageBoxW(p,ask,L"Account",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
    char *copy=_strdup(acct.name);
    HANDLE t=copy?CreateThread(NULL,0,acct_unlink_thread,copy,0,NULL):NULL;
    if(t)CloseHandle(t);else{acct_forget_link(acct.name);free(copy);}
    if(*ini){
        WritePrivateProfileStringW(L"Account",L"Name",NULL,ini);
        WritePrivateProfileStringW(L"Account",L"Game",NULL,ini);
        WritePrivateProfileStringW(L"Account",L"SignedOut",L"1",ini);
    }
    wchar_t wide[34]={0};MultiByteToWideChar(CP_UTF8,0,acct.name,-1,wide,34);
    SetDlgItemTextW(p,ACC_NAME,wide);SetDlgItemTextW(p,ACC_PASS,L"");
    acct.name[0]=0;acct.view=0;acct.connecting=0;acct.game=1;
    acct_say(L"Signed out on this PC.",0);
    acct_layout();acct_focus();
}
static int account_command(HWND p,int id,int code){
    if(code!=BN_CLICKED)return 0;
    if(id==ACCOUNT_TAB){map_tab(2);return 1;}
    if(id<ACC_NAME||id>ACC_SIGNOUT||id==ACC_NAME||id==ACC_PASS)return 0;
    if(acct.phase)return 1;
    if(id==ACC_SHARE){acct.share=!acct.share;InvalidateRect(GetDlgItem(p,ACC_SHARE),NULL,FALSE);return 1;}
    if(id==ACC_GO){acct_submit(p);return 1;}
    if(id==ACC_SIGNOUT){acct_sign_out(p);return 1;}
    if(id==ACC_CONNECT){
        /* Sign in again with the same name: the Hub checks the password, then
         * the game profile is connected or created. */
        acct.view=0;acct.connecting=1;
        wchar_t wide[34]={0};MultiByteToWideChar(CP_UTF8,0,acct.name,-1,wide,34);
        SetDlgItemTextW(p,ACC_NAME,wide);SetDlgItemTextW(p,ACC_PASS,L"");
    }else if(id==ACC_ANOTHER){
        acct.view=1;acct.share=1;acct.connecting=0;
        SetDlgItemTextW(p,ACC_NAME,L"");SetDlgItemTextW(p,ACC_PASS,L"");
    }else if(id==ACC_ALT){
        if(acct.connecting){acct.connecting=0;acct.view=2;}
        else acct.view=acct.view==1?(acct.name[0]?2:0):1;
        if(acct.view==1)acct.share=1;
        SetDlgItemTextW(p,ACC_PASS,L"");
    }
    acct_say(NULL,0);acct_layout();acct_focus();
    return 1;
}
/* Enter: name -> password -> Sign in / Create account. */
static int account_enter(HWND p,int id){
    if(!acct.open)return 0;
    if(id==ACC_NAME){SetFocus(GetDlgItem(p,ACC_PASS));return 1;}
    if(id==ACC_PASS){SendMessageW(p,WM_COMMAND,ACC_GO,0);return 1;}
    if(id==ACCOUNT_TAB||(acct_is(id)&&id!=COMMUNITY_BTN)){SendMessageW(GetFocus(),BM_CLICK,0,0);return 1;}
    return 0;
}
static void account_shown(void){
    acct_layout();
    acct_probe();
    acct_focus();
}
/* The launcher is closing: stop any sign-in still in progress. */
static void account_close(void){
    if(acct.job){
        if(InterlockedExchange(&acct.job->state,2)==1){SecureZeroMemory(acct.job,sizeof *acct.job);free(acct.job);}
        acct.job=NULL;
    }
    if(acct.task.process){
        InterlockedExchange(&acct.task.choice->stop,1);
        if(WaitForSingleObject(acct.task.process,1500)==WAIT_TIMEOUT)TerminateProcess(acct.task.process,1);
        release_room_task(&acct.task);
    }
    SecureZeroMemory(acct.pass,sizeof acct.pass);
    acct.phase=ACC_IDLE;acct.open=0;
}
