from pathlib import Path
import subprocess as sp
import re
w=Path(__file__).resolve().parent
p=w.parents[1]/'src/windows'
def src(name):return (p/(name+'.inc')).read_text(encoding='utf-8')
def sec(name,a,b):
 s=src(name);return s[s.index(a):s.index(b,s.index(a)+len(a))]
def func(name,label):
 s=src(name);start=s.index(label);return s[start:s.index('\n}',start)+2]
code=r'''
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <wchar.h>
#include <wctype.h>
#include <string.h>
#include <assert.h>
typedef unsigned u32;
typedef struct {int map;char name[34];} PublicRoom;
static int custom_map;
static int network_match,playing,live_options,quit,paused,browsing_match,back_request,reason;
static int last_x,last_y;static int frame_id=400,connected,profile_generation=1,loaded_profile_version=1;
static int phase,page,enabled,request_type,requests,apply,ui,trigger,events,picked,launcher,confirmation,show,failed,last_status,answers;
static int fresh_result,room_started,suspend,elapsed_origin,desktop_check,preview=1;
static int interacted,focus,dir_stops,swaps,account_status;
static HWND wnd=(HWND)1,public_window,public_list;
static HMONITOR launch_monitor;
static struct { int phase,cancel,refresh,joining,origin,dirty; unsigned long long deadline; PublicRoom target; } pub;
static struct {int active;} room;
static struct {HWND window,list; int done;} panel;
static struct {HWND window;int done,page;} lobby;
enum {PUB_IDLE=5,PUB_DIRECT,PUB_HANDOFF,BROWSE_MAIN=1,BROWSE_COOP=5,BROWSE_MAP=7};
enum {APPLY=100,SHOWFPS,NOAIM,PING_BTN,SERVER_BROWSER,PROFILE_BTN,ROOMS,COMMUNITY_BTN,UPDATES_BTN,LEAVE_MAP};
static void directory_stop(void){dir_stops++;}
static int capture_msg(HWND win,const wchar_t *txt,const wchar_t *title,unsigned flags){
    if(flags&MB_YESNO){answers++;assert(flags&MB_DEFBUTTON2);return confirmation;}
    return IDOK;
}
#define MessageBoxW capture_msg
#define IsDialogMessageW(x,y) 0
#define GetFocus() ((HWND)0)
#define GetDlgCtrlID(x) 0
#define SendMessageW(h,m,w,l) 0
#define MonitorFromWindow(x,y) ((HMONITOR)0)
#define MonitorFromRect(x,y) ((HMONITOR)0)
#define WaitForSingleObject(a,b) fresh_result
#define MsgWaitForMultipleObjectsEx(a,b,c,d,e) (fresh_result=0)
#define GetExitCodeProcess(h,p) (*(p)=0,1)
#define EnableWindow(wnd,val) (enabled=val)
#define UnmapViewOfFile(p) ((void)0)
#define atexit(fn) 0
static void finish_panel(int id){panel.done=1;apply++;}
static void public_join(void){picked++;}
static void public_ui_update(void){}
static void public_end(void){pub.phase=0;public_window=0;}
static void public_begin(uint64_t ms){pub.phase=PUB_DIRECT;}
static void public_open(uint64_t ms){pub.phase=PUB_DIRECT;}
static void room_reset_page(void){lobby.page=0;}
static int profile_version(void){return profile_generation;}
static int public_page(void){return page;}
static void tap_menu(int frame,int x,int y){last_x=x;last_y=y;trigger++;}
static struct {unsigned phase;} local_player(void){return (struct {unsigned phase;}){phase};}
static int online_channel_ready(void){return connected;}
static void end_drag(void){}
static void reset_controls(void){}
static int public_shortcut(int v){return 0;}
static int checked_listing(unsigned f,PublicRoom *r){return 0;}
static void messages(void){}
static void suspend_sound(int yes){suspend=yes;}
static void return_to_game(int status,PublicRoom *choice){last_status=status;enabled=1;browsing_match=0;if(status==1)swaps++;}
static int settings(int i){return 0;}
static int edit_profile(HWND owner){return 0;}
static int standalone_rooms(void){return launcher;}
static void stop_background_browser(void){}
static int choose_desktop_room(PublicRoom *out){return 0;}
static int start_selected_room(PublicRoom x){return 1;}
'''.replace('static struct {unsigned phase;} local_player(void){return (struct {unsigned phase;}){phase};}','typedef struct {unsigned phase;} Local;static Local local_player(void){return (Local){phase};}')
code+=src('online')
code+=r'''
static int verified=1;
#define ACCESS(t,a) verified
static u32 sim_time=1000;
#define GetTickCount64() sim_time
static int touch_when=0,network_ready=1,game_width=568,menu_sample,guests_count;
typedef struct {int x,y,w,h;} MenuItem;
static int menu_items(MenuItem *a){
    int n=0;
    a[n++]=(MenuItem){0,272,120,40};
    if(menu_sample==2){
        a[n++]=(MenuItem){348,272,220,40};
        for(int i=0;i<guests_count;i++)a[n++]=(MenuItem){150,100+i*40,128,40};
    }else{
        if(menu_sample==1)a[n++]=(MenuItem){150,60,220,40};
        for(int i=menu_sample;i<4;i++)a[n++]=(MenuItem){0,60+i*40,480,40};
    }
    return n;
}
static u32 rd(u32 x){return x==0xa1a584?1024:2;}
static int layout_ptr(u32 x,u32 len){return 1;}
'''
code+='static struct {unsigned guests;} hub_feed; static void hub_depart(uint64_t now){(void)now;}\n'
code+=src('online_play')

code+=sec('pc','enum MenuView','static void toggle_pause')
code+=sec('desktop_rooms','enum {ACCOUNT_CHECK','static int valid_choice')
code+=func('public_window','static void browser_go')
code+=func('public_window','static int public_message')
code+=func('panel','static int live_options_message')
code+=func('room_ui','static int allow_session_switch')
code+=func('room_ui','static void room_browser')
code+=r'''
static RoomChoice box;
static int start_worker(RoomTask *task,PublicRoom *selected,int op){
    if(failed)return 0;
    ++requests;request_type=op;box=(RoomChoice){.operation=op,.direct=direct_room_page()};
    *task=(RoomTask){(HANDLE)1,&box};return 1;
}
static void release_room_task(RoomTask *p){*p=(RoomTask){0};}
static int valid_choice(const PublicRoom *r){return 1;}
'''
code+=func('desktop_rooms','static int collect_room_task')
code+=func('desktop_rooms','static int launcher_start')
code+=src('match_browser')[src('match_browser').index('static int accept_room_handoff'):]
code+='\nstatic int keypress(unsigned key,unsigned xy){\n'+sec('pc','        if(shortcut_view((unsigned)key))','        if(!(xy&(1u<<30))){')+'\nreturn -1;}\n'
code+=r'''
static void clear(void){
    memset(&online_run,0,sizeof online_run);memset(&pub,0,sizeof pub);
    box=(RoomChoice){0};desktop_rooms=room_handoff=NULL;background_browser=(RoomTask){0};
    pending_view=VIEW_NONE;room.active=0;wnd=(HWND)1;public_window=0;
    phase=UINT32_MAX;page=0;connected=network_match=live_query=confirm_switch=playing=0;
    failed=live_options=browsing_match=paused=quit=reason=panel.done=trigger=swaps=0;
    request_type=-1;fresh_result=WAIT_TIMEOUT;enabled=1;apply=0;profile_generation=1;
}
static void checkkey(unsigned k,int view){
    pending_view=VIEW_NONE;
    assert(keypress(k,0)==0&&pending_view==view&&!quit);
    pending_view=VIEW_NONE;
    keypress(k,1u<<30);assert(!pending_view&&!quit);
}
int main(void){
    for(int i=0;i<6;i++){
        clear();
        page=i==0?BROWSE_MAIN:i==1?BROWSE_COOP:i==2?BROWSE_MAP:0;
        playing=i>=3;network_match=i==4;room.active=i==5;
        phase=playing?0:UINT32_MAX;
        checkkey(VK_F1,VIEW_SETTINGS);checkkey(VK_F2,VIEW_SETTINGS);checkkey(VK_F5,VIEW_BROWSER);
        assert(modal_solo()==(i==3));
        MSG m={.message=WM_KEYDOWN,.wParam=VK_F5};
        live_options=1;assert(live_options_message(&m));assert(panel.done==1&&apply==1&&pending_view==VIEW_BROWSER&&!quit);
        live_options=0;pending_view=VIEW_NONE;
        public_window=(HWND)1;pub.phase=PUB_IDLE;
        assert(public_message(&m)&&pub.refresh&&!pub.cancel&&!quit);
        m.wParam=VK_F1;assert(public_message(&m)&&pub.cancel&&pending_view==VIEW_SETTINGS&&!quit);
        pending_view=VIEW_NONE;pub.cancel=0;browser_go(VIEW_ROOMS);assert(pub.cancel&&pending_view==VIEW_ROOMS&&!quit);
        pub.phase=0;public_window=NULL;
        browse_in_game(400,0);
        assert(request_type==ROOMS_PICKER&&browsing_match&&!enabled&&!quit);
        assert(box.direct==page);
        box.next=VIEW_SETTINGS;fresh_result=WAIT_OBJECT_0;
        browse_in_game(401,0);
        assert(enabled&&!browsing_match&&pending_view==VIEW_SETTINGS&&!quit&&!swaps);
    }
    puts("F1, F2, F5, repeat keys, refresh and back across six states passed");
    clear();custom_map=1;
    assert(shortcut_view(VK_F5)==VIEW_NONE&&shortcut_view(VK_F1)==VIEW_SETTINGS);
    MSG offline={.message=WM_KEYDOWN,.wParam=VK_F5};
    assert(!live_options_message(&offline)&&pending_view==VIEW_NONE&&!quit&&!panel.done);
    custom_map=0;
    clear();phase=3;assert(!modal_solo());
    for(int view=VIEW_SETTINGS;view<=VIEW_ROOMS;view++){
        clear();desktop_rooms=&box;public_window=(HWND)1;
        browser_go(view);assert(pub.cancel&&box.next==view&&!pending_view);
        RoomTask worker={(HANDLE)1,&box};PublicRoom chosen={0};
        assert(!collect_room_task(&worker,&chosen)&&pending_view==view&&!quit&&!swaps);
    }
    clear();pending_view=VIEW_BROWSER;playing=1;network_match=1;room.active=1;
    browse_in_game(405,0);
    assert(request_type==0&&room.active&&browsing_match&&!quit);
    box.next=VIEW_ROOMS;fresh_result=WAIT_OBJECT_0;browse_in_game(420,0);
    assert(!quit&&room.active&&!browsing_match&&pending_view==VIEW_ROOMS);
    puts("Desktop browser and LAN handoff routing passed");
    for(int i=0;i<3;i++)for(int map=0;map<4;map++)for(int start=0;start<=4;start++){
        if(start==1)continue;
        for(int private=0;private<=1;private++){
            clear();page=i==0?1:i==1?5:7;
            pending_view=VIEW_ROOMS;browse_in_game(400,0);assert(box.direct==page);
            box.action=private?ON_HOST:ON_PUBLIC;box.map=map;box.players=start;
            fresh_result=WAIT_OBJECT_0;
            browse_in_game(401,0);
            assert(!quit&&!browsing_match&&online_run.action==box.action&&online_run.level==map&&online_run.players==start);
            assert(online_run.stage==(page==BROWSE_MAIN?ON_MAIN:ON_SELECT)&&trigger==(page==BROWSE_MAP));
            if(page==BROWSE_MAP)assert(last_x==60&&last_y==293);
            if(page==BROWSE_MAIN){
                menu_sample=0;sim_time+=400;online_play(460,0);
                assert(last_x==92&&last_y==118&&online_run.stage==ON_SELECT);
            }
            menu_sample=1;sim_time+=450;online_play(500,0);
            assert(last_x==80&&last_y==(private?158:118)&&online_run.stage==ON_MAP);
            menu_sample=0;sim_time+=450;online_play(540,0);
            assert(last_x==85&&last_y==78+40*map&&online_run.creating==!private);
            int before=trigger;menu_sample=2;guests_count=start?start-1:3;
            if(online_run.action){
                sim_time+=500;online_play(600,0);assert(before==trigger);
                sim_time+=1800;online_play(800,0);
            }
            assert(trigger==before+(start>0));
            if(start)assert(last_x==game_width-80&&last_y==295);
        }
    }
    puts("96 public/private menu requests, maps and start thresholds passed");
    clear();desktop_rooms=&box;box.operation=ROOMS_PICKER;box.direct=1;launcher=1;
    assert(online_request(ON_JOIN,3,0,L" TestHost "));
    assert(launcher_start()==0&&box.action==ON_JOIN&&!wcscmp(box.target,L"TestHost"));
    clear();desktop_rooms=&box;box.operation=ROOMS_PICKER;confirmation=IDNO;
    assert(!allow_session_switch(1)&&!allow_session_switch(0)&&answers==2&&!quit);
    room_browser();assert(box.next==VIEW_BROWSER&&!launcher_start()&&!box.ready);
    clear();desktop_rooms=&box;box.operation=ROOMS_PICKER;confirmation=IDYES;
    assert(allow_session_switch(1)&&online_request(ON_PUBLIC,2,4,L""));
    assert(launcher_start()==1&&desktop_rooms==0&&room_handoff==&box&&!box.ready);
    assert(!accept_room_handoff(130)&&!box.ready&&!quit);
    assert(accept_room_handoff(180)&&box.ready&&!quit);
    clear();room_handoff=&box;online_run.action=ON_HOST;verified=0;
    assert(!accept_room_handoff(180)&&!box.ready&&box.status==ACCOUNT_NEEDED&&quit);
    verified=1;
    clear();room_handoff=&box;room.active=1;assert(accept_room_handoff(130)&&box.ready);
    clear();room_handoff=&box;online_run.action=ON_PUBLIC;network_ready=0;
    assert(!accept_room_handoff(180)&&!box.ready&&box.status==ACCOUNT_OFFLINE&&quit);
    network_ready=1;
    clear();pending_view=VIEW_ROOMS;network_match=1;browse_in_game(400,0);
    box.status=ACCOUNT_NEEDED;fresh_result=WAIT_OBJECT_0;browse_in_game(410,0);
    assert(!quit&&pending_view==VIEW_PROFILE&&!browsing_match);
    clear();pending_view=VIEW_ROOMS;network_match=1;browse_in_game(400,0);
    for(int i=0;i<100;i++){browse_in_game(410+i,0);assert(browsing_match&&!quit&&!enabled);}
    box.ready=1;browse_in_game(600,0);assert(quit&&reason==0x463cc);
    clear();failed=1;pending_view=VIEW_ROOMS;browse_in_game(401,0);
    assert(!quit&&!browsing_match&&enabled&&last_status==-1);
    clear();pending_view=VIEW_ROOMS;page=BROWSE_MAIN;browse_in_game(401,0);
    page=0;fresh_result=0;box.action=ON_HOST;browse_in_game(402,0);
    assert(!quit&&!online_run.action&&pending_view==VIEW_ROOMS);
    clear();page=BROWSE_MAIN;profile_generation=2;
    assert(!direct_room_page());
    clear();pending_view=VIEW_BROWSER;network_match=1;connected=1;browse_in_game(400,0);
    assert(live_query&&browsing_match&&request_type==-1&&!quit);
    browser_go(VIEW_SETTINGS);browse_in_game(401,0);
    assert(!live_query&&!browsing_match&&pending_view==VIEW_SETTINGS&&!quit);
    clear();online_run.action=ON_PUBLIC;online_run.stage=ON_WAIT;pending_view=VIEW_BROWSER;
    browse_in_game(501,0);assert(request_type==-1&&live_query&&browsing_match);
    browser_go(VIEW_NONE);browse_in_game(502,0);
    assert(online_run.action==ON_PUBLIC&&online_run.stage==ON_WAIT&&!quit&&!browsing_match);
    clear();pending_view=VIEW_BROWSER;phase=0;playing=1;browse_in_game(401,modal_solo());
    assert(!quit&&!browsing_match&&!suspend&&enabled);
    clear();pending_view=VIEW_PROFILE;browse_in_game(400,0);
    assert(request_type==ACCOUNT_EDIT);
    box.status=ACCOUNT_SAVED;fresh_result=WAIT_OBJECT_0;browse_in_game(401,0);
    assert(account_status==ACCOUNT_SAVED&&pending_view==VIEW_SETTINGS&&!quit);
    puts("Confirmed switch, cancel, foreground readiness, failed open, changed menu/profile and co-op browser passed");
}
'''
assert 'should_restart' not in sec('pc','case WM_KEYDOWN:', 'case WM_KEYUP:')
assert 'quit=1' not in sec('pc','case WM_KEYDOWN:', 'if(key==VK_F10)')
assert 'if(!entry)choice(L"Host / Join"' in src('panel')
assert 'if(msg.wParam==VK_F5){if(!window_lobby)room_browser();}' in src('room_ui')
assert 'SERVER_BROWSER' in src('panel')
assert 'if(!allow_session_switch(id==RS_CREATE))' in src('room_ui')
assert all(x not in code for x in ['CreateProcessW(', 'fopen(', 'LoadLibrary', 'socket(', 'CreateWindow'])
import tempfile
with tempfile.TemporaryDirectory() as tmp:
 source=Path(tmp)/'routing-tests.c'
 exe=source.with_suffix('.exe')
 source.write_text(code,encoding='utf-8')
 sp.run(['C:/Program Files/LLVM/bin/clang.exe','-std=c17','-fms-extensions','-D_CRT_SECURE_NO_WARNINGS',
         '-Wno-unused-value','-Wno-macro-redefined',source,'-o',exe],check=True,cwd=tmp)
 sp.run([exe],check=True,cwd=tmp,timeout=15)
