/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. https://mozilla.org/MPL/2.0/.
 * Win32 input using the gamepad adapter from the local ARM32 port. */
#include <xinput.h>
#include <math.h>
#pragma comment(lib,"xinput9_1_0.lib")
typedef struct {u32 button,x,y;} MenuTouch;
static MenuTouch touches[64];
static unsigned touch_first,touch_count;
static int menu_drag;
static void queue_pointer(unsigned kind,int x,int y){
    if(x<0)x=0;if(x>=game_width)x=game_width-1;
    if(y<0)y=0;if(y>=320)y=319;
    if(kind==2&&touch_count&&touches[(touch_first+touch_count-1)%64].button==2)--touch_count;
    if(touch_count>=64||(touch_count>=63&&kind!=0))return;
    touches[(touch_first+touch_count++)%64]=(MenuTouch){kind,x,y};
}
static void end_drag(void){
    if(menu_drag){
        menu_drag=0;queue_pointer(0,-1,-1);
        if(GetCapture()==wnd)ReleaseCapture();
    }
}
static int quit,paused,focused,captured,should_restart,mobile_hud;
static unsigned frame_id;
static int dx,dy,scroll,rawOK,live_options;
static int live_options_message(MSG *msg);
static void close_live_options(void);
static void cycle_rate(void);
enum MenuView {VIEW_NONE, VIEW_SETTINGS, VIEW_BROWSER, VIEW_ROOMS, VIEW_PROFILE};
static enum MenuView pending_view;
static int back_request,browsing_match;
static int modal_solo(void);
static enum MenuView shortcut_view(unsigned key){
    if(key==VK_F1||key==VK_F2)return VIEW_SETTINGS;
    if(key==VK_F5&&!custom_map)return VIEW_BROWSER;
    return VIEW_NONE;
}
static void toggle_pause(void){
    if(playing)tap_menu(frame_id+1,23,20);
    else back_request=1;
}
static void relative_mouse(const RAWMOUSE *mouse){
    if(!(mouse->usFlags&MOUSE_MOVE_ABSOLUTE)){dx+=mouse->lLastX;dy+=mouse->lLastY;}
}
static unsigned char keys[256],taps[256];
static int mouse_percent=100,solo_unlocked,solo_request,solo_enabled,solo_god;
static float sensitivity=1.05f;
static void set_mouse_percent(int value){
    mouse_percent=value<10?10:value>480?480:value;
    sensitivity=1.05f*((float)mouse_percent/100.f);
}
static void capture_mouse(int on){
    on=on&&focused&&preview&&!paused&&!live_options&&!browsing_match;
    if(on==captured)return;
    captured=on;
    if(on){
        end_drag();
        confine_mouse();
        if(!rawOK)cursor_client(w/2,h/2);
        SetCursor(NULL);
    }else{
        ClipCursor(NULL);SetCursor(LoadCursor(NULL,IDC_ARROW));
    }
    dx=dy=0;
}
static void reset_controls(void){
    memset(keys,0,sizeof keys);memset(taps,0,sizeof taps);
    dx=dy=scroll=0;capture_mouse(0);
}
static void button(unsigned k,int down){
    if(k>=256)return;
    if(down&&!keys[k])taps[k]=1;
    keys[k]=down;
}
static LRESULT CALLBACK procedure(HWND win,UINT msg,WPARAM key,LPARAM xy){
    switch(msg){
    case WM_DISPLAYCHANGE:case WM_DPICHANGED:display_dirty=2;return 0;
    case WM_MOVE:display_dirty=2;break;
    case WM_SIZE:
        if(display_dirty<1)display_dirty=1;
        break;
    case WM_CLOSE:quit=1;return 0;
    case WM_SETFOCUS:focused=1;return 0;
    case WM_KILLFOCUS:
        if(preview&&playing&&!network_match&&!room.active&&!pending_view&&!paused&&!live_options&&!browsing_match)toggle_pause();
        focused=0;end_drag();reset_controls();return 0;
    case WM_CAPTURECHANGED:if(menu_drag)end_drag();return 0;
    case WM_SETCURSOR:if(captured){SetCursor(NULL);return 1;}break;
    case WM_KEYDOWN:
        if(shortcut_view((unsigned)key)){
            if(!(xy&(1u<<30))&&!browsing_match&&!live_options&&!paused)
                pending_view=shortcut_view((unsigned)key);
            return 0;
        }
        if(!(xy&(1u<<30))){
            if(key==VK_F3){show_fps=!show_fps;if(preview)save_options();return 0;}
            if(key==VK_F4){show_ping=!show_ping;if(preview)save_options();return 0;}
            if(key==VK_F8){mobile_hud=!mobile_hud;return 0;}
            if(key==VK_F9){cycle_rate();return 0;}
            if(key==VK_F10){quit=1;return 0;}
            if(key==VK_ESCAPE||key=='P'||key==VK_BACK){toggle_pause();reset_controls();return 0;}
            if(key==VK_F7||key==VK_ADD||key==VK_OEM_PLUS||key==VK_OEM_6){set_mouse_percent(mouse_percent+5);if(preview)save_options();}
            if(key==VK_F6||key==VK_SUBTRACT||key==VK_OEM_MINUS||key==VK_OEM_4){set_mouse_percent(mouse_percent-5);if(preview)save_options();}
        }
        button((unsigned)key,1);return 0;
    case WM_KEYUP:button((unsigned)key,0);return 0;
    case WM_MOUSEMOVE:
        if(!menu_drag)break;
    case WM_LBUTTONDOWN:case WM_LBUTTONUP:
        if((custom_map&&!custom_started)||(room.active&&!room.complete))return 0;
        if(preview&&!captured){
            POINT pos;
            int inside=pointer_game((short)LOWORD(xy),(short)HIWORD(xy),&pos);
            if(!inside&&msg==WM_LBUTTONDOWN)return 0;
            int x=pos.x,y=pos.y;
            if(msg==WM_LBUTTONDOWN&&!menu_drag&&!playing&&frame_id>124){
                online_stop("manual click");
                if(touch_count>=62)return 0;
                menu_drag=1;SetCapture(win);queue_pointer(1,x,y);
            }else if(menu_drag&&msg==WM_LBUTTONUP){
                menu_drag=0;queue_pointer(0,x,y);ReleaseCapture();
            }else if(menu_drag&&msg==WM_MOUSEMOVE)queue_pointer(2,x,y);
            return 0;
        }
        button(VK_LBUTTON,msg==WM_LBUTTONDOWN);return 0;
    case WM_RBUTTONDOWN:case WM_RBUTTONUP:button(VK_RBUTTON,msg==WM_RBUTTONDOWN);return 0;
    case WM_MBUTTONDOWN:case WM_MBUTTONUP:button(VK_MBUTTON,msg==WM_MBUTTONDOWN);return 0;
    case WM_MOUSEWHEEL:scroll+=(short)HIWORD(key);return 0;
    case WM_INPUT: {
        RAWINPUT raw;UINT size=sizeof raw;
        if(captured&&GetRawInputData((HRAWINPUT)xy,RID_INPUT,&raw,&size,sizeof(RAWINPUTHEADER))!=(UINT)-1
           &&size>=sizeof(RAWINPUTHEADER)+sizeof(RAWMOUSE)&&raw.header.dwType==RIM_TYPEMOUSE){
            relative_mouse(&raw.data.mouse);
        }
        break;
    }}
    return DefWindowProcA(win,msg,key,xy);
}
static int public_visible(void);
static int public_message(MSG *msg);
static void messages(void){
    MSG msg;
    while(PeekMessageA(&msg,NULL,0,0,PM_REMOVE)){
        if(msg.message==WM_QUIT){quit=1;break;}
        if(live_options&&live_options_message(&msg))continue;
        if(public_message(&msg))continue;
        TranslateMessage(&msg);DispatchMessageA(&msg);
    }
}
static void setup_window(void){
    RAWINPUTDEVICE mouse={1,2,0,wnd};
    rawOK=RegisterRawInputDevices(&mouse,1,sizeof mouse);
    ShowWindow(wnd,SW_SHOW);UpdateWindow(wnd);SetForegroundWindow(wnd);
    focused=GetForegroundWindow()==wnd;
}
static void pad_pause(void);
static void play_frame(u32 frame);
static void interact(u32 frame,u32 limit){
    frame_id=frame;
    if(preview){
        if(frame==1)setup_window();
        messages();
        if(display_dirty&&!IsIconic(wnd)){display_update(display_dirty==2);if(captured)confine_mouse();}
        pad_pause();
        if(live_options)close_live_options();
        if(pending_view==VIEW_SETTINGS&&!quit&&!live_options&&!browsing_match&&!public_visible()){
            int freeze=modal_solo();
            end_drag();reset_controls();back_request=0;
            if(freeze){paused=1;suspend_sound(1);}
            settings(1);
            if(pending_view==VIEW_SETTINGS)pending_view=VIEW_NONE;
            if(freeze){paused=0;elapsed_origin=0;suspend_sound(0);}
        }
        if(quit){capture_mouse(0);reason=0x463cc;return;}
        if(!rawOK&&captured){
            POINT p;GetCursorPos(&p);ScreenToClient(wnd,&p);dx=p.x-w/2;dy=p.y-h/2;cursor_client(w/2,h/2);
        }
    }
    if(frame>124)play_frame(frame);
}
