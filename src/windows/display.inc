/* Game layout is in points. Keep input, raster and the game's own FOV in
 * that same coordinate system. Never allocate a new guest surface mid-game. */
static HWND wnd;
static int w,h,game_width,display_dirty;
static RECT desktop;
static HMONITOR launch_monitor;
typedef struct {int x,y,w,h;} GameRect;
static GameRect canvas,guest_view,guest_clip;
static void display_init(void){
    MONITORINFO m={.cbSize=sizeof m};
    if(launch_monitor&&GetMonitorInfoW(launch_monitor,&m))desktop=m.rcMonitor;
    else desktop=(RECT){0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
    if(!preview&&getenv("CODZ_TEST_SIZE")){
        int x=0,y=0;
        if(sscanf(getenv("CODZ_TEST_SIZE"),"%dx%d",&x,&y)==2&&x>=320&&x<=8192&&y>=240&&y<=4320)
            desktop=(RECT){0,0,x,y};
    }
    w=desktop.right-desktop.left;h=desktop.bottom-desktop.top;
    if(w<=0||h<=0)exit(9);
    game_width=max(400,min(1280,MulDiv(w,320,h)));
    guest_view=guest_clip=(GameRect){0,0,game_width,320};
}
static void fit_display(int width,int height){
    if(width<1||height<1)return;
    w=width;h=height;
    int cw=w,ch=h;
    if(abs(w*320-h*game_width)>h){
        if(w*320>h*game_width)cw=max(1,MulDiv(h,game_width,320));
        else ch=max(1,MulDiv(w,320,game_width));
    }
    canvas=(GameRect){(w-cw)/2,(h-ch)/2,cw,ch};
    fprintf(stderr,"DISPLAY pixels=%dx%d logical=%dx320 canvas=%d,%d %dx%d\n",w,h,game_width,canvas.x,canvas.y,cw,ch);
}
static GameRect raster(GameRect g){
    int l=MulDiv(g.x,canvas.w,game_width),b=MulDiv(g.y,canvas.h,320);
    return (GameRect){canvas.x+l,canvas.y+b,MulDiv(g.x+g.w,canvas.w,game_width)-l,MulDiv(g.y+g.h,canvas.h,320)-b};
}
static void game_raster(GameRect g,int clip){
    GameRect p=raster(g);
    if(clip){guest_clip=g;glScissor(p.x,p.y,p.w,p.h);}
    else{guest_view=g;glViewport(p.x,p.y,p.w,p.h);}
}
static int canvas_top(void){return h-canvas.y-canvas.h;}
static void cursor_client(int x,int y){
    POINT pt={x,y};ClientToScreen(wnd,&pt);SetCursorPos(pt.x,pt.y);
}
static POINT position_game(int x,int y){
    return (POINT){canvas.x+MulDiv(2*x+1,canvas.w,2*game_width),canvas_top()+MulDiv(2*y+1,canvas.h,640)};
}
static void cursor_game(int x,int y){
    POINT pt=position_game(x,y);cursor_client(pt.x,pt.y);
}
static int pointer_game(int x,int y,POINT *pt){
    int left=x-canvas.x,top=y-canvas_top();
    pt->x=(int)((int64_t)left*game_width/canvas.w);
    pt->y=(int)((int64_t)top*320/canvas.h);
    return left>=0&&top>=0&&left<canvas.w&&top<canvas.h;
}
static void verify_screen(void){
    if(preview||!getenv("CODZ_TEST_SIZE"))return;
    if(canvas.w>=game_width*2&&canvas.h>=640){
        for(int i=0;i<game_width;i++){
            int y=i%320;POINT p=position_game(i,y),back;
            if(!pointer_game(p.x,p.y,&back)||back.x!=i||back.y!=y)exit(55);
        }
    }
    GameRect a=raster((GameRect){0,0,game_width/2,320});
    GameRect b=raster((GameRect){game_width/2,0,game_width-game_width/2,320});
    if(a.x+a.w!=b.x||a.w+b.w!=canvas.w||a.h!=canvas.h)exit(56);
    fprintf(stderr,"DISPLAY verified %dx%d\n",w,h);
}
static void confine_mouse(void){
    RECT r;GetClientRect(wnd,&r);MapWindowPoints(wnd,NULL,(POINT*)&r,2);ClipCursor(&r);
}
static void display_update(int resize){
    if(!wnd||IsIconic(wnd))return;
    if(resize){
        HMONITOR monitor=MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST);
        MONITORINFO m={.cbSize=sizeof m};
        RECT now;GetWindowRect(wnd,&now);
        if(GetMonitorInfoW(monitor,&m)&&!EqualRect(&now,&m.rcMonitor)){
            RECT r=m.rcMonitor;
            SetWindowPos(wnd,NULL,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);
        }
    }
    RECT r;GetClientRect(wnd,&r);
    if(r.right>0&&r.bottom>0&&(r.right!=w||r.bottom!=h)){
        fit_display(r.right,r.bottom);
        if(wglGetCurrentContext()){game_raster(guest_view,0);game_raster(guest_clip,1);}
    }
    display_dirty=0;
}
