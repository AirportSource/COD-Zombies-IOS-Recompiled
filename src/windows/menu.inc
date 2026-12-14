/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. https://mozilla.org/MPL/2.0/.
 * Read live control regions as in the Android adapter. The Win32 cursor
 * indicates focus. All actions go through the game's pointer callbacks. */
typedef struct {int x,y,w,h,slider;u32 obj;} MenuItem;
static int menu_items(MenuItem *out){
    u32 root=rd(0xa1a56c),list=rd(root+4),size=rd(root+8);
    if(size>1024||!layout_ptr(list,4*size))return 0;
    int n=0;
    for(u32 i=0;i<size&&n<128;i++){
        u32 p=rd(list+4*i),vt=rd(p);
        if((vt!=0x2af4c8&&vt!=0x2a7af0)||!layout_ptr(p,100)||!ACCESS(uint8_t,p+0x55))continue;
        int x=ACCESS(int16_t,p+64),y=ACCESS(int16_t,p+66);
        int right=x+ACCESS(int16_t,p+68),bottom=y+ACCESS(int16_t,p+70);
        if(x<0)x=0;if(y<0)y=0;if(right>game_width)right=game_width;if(bottom>320)bottom=320;
        if(right<=x||bottom<=y||(size>1&&right-x>400&&bottom-y>280))continue;
        out[n++]=(MenuItem){x,y,right-x,bottom-y,vt==0x2a7af0,p};
    }
    return n;
}
static void menu_controls(u32 frame,u32 phase){
    static u32 focus;
    static int held;
    static ULONGLONG repeat;
    int vx=down(VK_RIGHT)-down(VK_LEFT),vy=down(VK_DOWN)-down(VK_UP);
    if(!vx)vx=!!(pad.wButtons&XINPUT_GAMEPAD_DPAD_RIGHT)-!!(pad.wButtons&XINPUT_GAMEPAD_DPAD_LEFT);
    if(!vy)vy=!!(pad.wButtons&XINPUT_GAMEPAD_DPAD_DOWN)-!!(pad.wButtons&XINPUT_GAMEPAD_DPAD_UP);
    if(!vx)vx=(pad.sThumbLX>20000)-(pad.sThumbLX<-20000);
    if(!vy)vy=(pad.sThumbLY<-20000)-(pad.sThumbLY>20000);
    if(vy)vx=0;
    int dir=vx+vy*2;
    ULONGLONG now=GetTickCount64();
    int nav=dir&&(dir!=held||now>=repeat);
    if(nav)repeat=now+(dir==held?150:390);
    held=dir;
    int ok=taps[VK_RETURN]||taps[VK_SPACE]||(pressedPad&XINPUT_GAMEPAD_A);
    int back=back_request||(pressedPad&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_BACK));
    if((!nav&&!ok&&!back)||menu_drag||touch_count||touch_when)return;
    MenuItem items[128],*item=NULL,*first=NULL,*footer=NULL;
    int n=menu_items(items),best=INT_MAX;
    for(int i=0;i<n;i++){
        MenuItem *r=&items[i];
        if(focus==r->obj)item=r;
        int score=r->y*1000+r->x+(r->y<35||r->y>275?400000:0);
        if(score<best){best=score;first=r;}
        if(r->y>=250&&r->y+r->h>=290&&(!footer||r->x<footer->x))footer=r;
    }
    if(back){
        if(!footer&&phase!=UINT32_MAX)footer=first;
        tap_menu(frame+1,footer?footer->x+footer->w/2:35,footer?footer->y+footer->h/2:294);
        focus=0;return;
    }
#ifdef HOST_ROSTER_VISIBLE
    if(!item&&HOST_ROSTER_VISIBLE){
        for(int i=0;i<n;++i)if(items[i].y==272&&items[i].w==220)item=&items[i];
        if(!item)return;
    }
#endif
    if(!item)item=first;
    if(!item){if(ok)tap_menu(frame+1,phase==2?42:285,phase==2?294:216);return;}
    if(nav&&item->slider&&vx){
        u32 val=rd(item->obj+96);
        int thumb=val>>16,y=item->y+item->h/2;
        float f=(val&65535)/4096.f;
        int start=item->x+thumb/2,end=item->x+item->w-thumb/2;
        int next=start+(int)((end-start)*fminf(1,fmaxf(0,f+vx*.08f)));
        queue_pointer(1,start+(int)((end-start)*f),y);
        queue_pointer(2,next,y);queue_pointer(0,next,y);
        cursor_game(next,y);return;
    }
    if(nav){
        best=INT_MAX;MenuItem *dest=item;
        for(int i=0;i<n;i++){
            MenuItem *r=&items[i];
            int x=r->x+r->w/2-item->x-item->w/2,y=r->y+r->h/2-item->y-item->h/2;
            int along=x*vx+y*vy,score=along+abs(x*vy-y*vx)*3;
            if(along>1&&score<best){best=score;dest=r;}
        }
        item=dest;
    }
    focus=item->obj;
    int x=item->x+item->w/2,y=item->y+item->h/2;
    if(nav)cursor_game(x,y);
    if(ok){tap_menu(frame+1,x,y);focus=0;}
}
