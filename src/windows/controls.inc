/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. https://mozilla.org/MPL/2.0/.
 * Controller and player layout from CODZombies-NativeARM32/gamepad.c. */
static u32 rd(u32 p){return layout_ptr(p,4)?word(p):0;}
typedef struct {u32 player,pad,phase;} Local;
static Local local_player(void){
    Local out={0,0,UINT32_MAX};
    u32 g=rd(0xa15080);
    if(rd(g)!=0x2b4784||rd(g+32)!=2)return out;
    u32 states=rd(g+64),n=rd(g+68);
    if(n>32||!layout_ptr(states,n*8))return out;
    for(u32 i=0;i<n;++i)if(rd(states+i*8)==2){
        u32 state=rd(rd(states+i*8+4)+4);
        if(rd(state)==0x2a9754)out.phase=rd(state+16);
        break;
    }
    u32 entity=rd(rd(0xa1a54c)+8);
    if(rd(entity)!=0x2b46dc)return out;
    u32 player=rd(entity+0x98),pad=rd(entity+0xa8);
    if(rd(player)==0x2a4c98&&rd(pad)==0x2b3204){out.player=player;out.pad=pad;}
    return out;
}
u32 local_interact_time(u32 player,u32 duration){
    /* 1 ms is the native solo value. Zero cancels the queued action. */
    if(playing&&network_match&&duration==750&&player&&player==local_player().player)
        return 1;
    return duration;
}
static void action(u32 code){
    if(!preview&&code!=4)fprintf(stderr,"EVENT frame=%u action=%u\n",frames,code);
    invoke(0x15893c,0,code,0,0);
}
/* The game's sprint release (0x207474) cancels the local event. Sending
 * neutral stick input in its place stalls walking for the entire animation. */
static void finish_sprint(Local loc){
    u32 owner=rd(loc.player+0x16c);
    if(rd(rd(loc.player)+0x94)!=0x12fbf0||!layout_ptr(owner,0x24)
        ||!layout_ptr(rd(owner+0x20),0x1f78))return;
    u32 id=ACCESS(uint16_t,loc.player+0x2e);
    u32 events=invoke(0x12fbf0,loc.player,0,0,0);
    invoke(0x150e08,events,id,UINT32_MAX,0);
    if(!preview)fprintf(stderr,"SPRINT release frame=%u\n",frames);
}
/* Only the current local CAutoAim instance. Never rewrite a saved setting. */
u32 filter_aim_target(u32 component,u32 selected){
    if(preview&&(!no_assist||!selected))return selected;
    u32 entity=rd(rd(0xa1a54c)+8);
    if(rd(entity)!=0x2b46dc||rd(entity+0x94)!=component||rd(component)!=0x2b4f88)return selected;
    if(!preview){
        static unsigned calls,found,blocked;
        found+=selected!=0;
        blocked+=no_assist&&selected;
        if(++calls%300==1||(selected&&found==1))
            fprintf(stderr,"AIM local=%u selected=%u blocked=%u off=%d\n",calls,found,blocked,no_assist);
    }
    return no_assist?0:selected;
}
#include "motion.h"
#define POSE_DRAW_TRACE(entity,y,bones) do { \
    if(!preview&&getenv("CODZ_TEST_POSE")){ \
        fprintf(stderr,"DRAWPOSE %u %u %d %d\n",frames,entity,y,bones); \
        fprintf(stderr,"DRAWXZ %u %u %d %d %d %d %d %d\n",frames,remote.now,remote.hosting,r->receipt.received, \
                (int)rd(matrix+36),(int)rd(matrix+44),m[9],m[11]); \
    } \
} while(0)
#include "remote_pose.h"
#undef POSE_DRAW_TRACE
#include "gameplay.h"
static SoloMotion pose={.speed=1.f};
int solo_camera_y(u32 player){
    return player==pose.player?pose.height:0;
}
static void movement(float x,float y){
    static u32 args;
    if(!args)args=bytes(16);
    float s=4096.f*pose.speed/fmaxf(1.f,hypotf(x,y));
    word(args)=2;
    ACCESS(int16_t,args+4)=(int16_t)lroundf(x*s);
    ACCESS(int16_t,args+6)=(int16_t)lroundf(y*s);
    invoke(0x158664,0,args,args+4,0);
}
static float subx,suby;
static void look(Local loc,float yaw,float pitch){
    subx+=yaw;suby+=pitch;int x=(int)subx,y=(int)suby;
    subx-=x;suby-=y;
    word(loc.pad+0x24)+=(u32)x;
    if(!y)return;
    u32 idx=rd(loc.player+0xf0);if(idx>16)idx=16;
    u32 view=rd(rd(0xa1a5b4)+0x28+idx*4),pts=rd(view+16),n=rd(view+20);
    if(!n||n>16||!layout_ptr(pts,n*8))return;
    int lo=INT_MAX,hi=INT_MIN;
    for(u32 i=0;i<n;i++){int v=(int)rd(pts+8*i+4);if(v<lo)lo=v;if(v>hi)hi=v;}
    int old=(int)rd(loc.pad+32),next=old+y;
    if((y>0&&old<hi)||(y<0&&old>lo))word(loc.pad+32)=(u32)(next>hi?hi:next<lo?lo:next);
    else suby=0;
}
/* Angles are in 1/4096 turns. Scale the original target once, never a
 * previously scaled value. Do not touch the camera of a remote player. */
u32 local_ads_fov(u32 player,u32 angle){
    if(!player||player!=local_player().player||!angle||angle>=2048)return angle;
    u32 target=(angle*ads_scale+50)/100;
    if(target>=2048)return angle;
    if(!preview)fprintf(stderr,"ADS scale=%u original=%u target=%u frame=%u\n",ads_scale,angle,target,frames);
    return target;
}
static void set_view(Local loc){
    u32 viewport=rd(0xa1a52c),setting=rd(viewport+0xc0);
    if(rd(viewport)==0x2a39d0&&rd(setting)==0x2a9bd4){
        const double rad=3.141592653589793/180.0;
        u32 desired=(u32)lround(2*atan(tan(fov*rad/2)*((game_width+320.)/(2.*game_width)))/rad);
        int changed=rd(setting+16)!=desired;
        int aiming=rd(loc.player+0xf0)==2;
        if(changed){
            fprintf(stderr,"FOV horizontal=%u engine=%u\n",fov,desired);
            word(setting+16)=desired;
            invoke(0x119b84,viewport,setting,0,0);
        }
        /* F1 / F2 can change just the ADS scale while the camera is zoomed. */
        if(changed||(view_dirty&&aiming))invoke(0x131240,loc.player,aiming,0,0);
        view_dirty=0;
    }
    u32 walk=rd(loc.pad+0x34),run=rd(loc.pad+0x38);
    if(walk&&run&&walk!=run&&rd(walk)==rd(run)&&rd(walk+16)==POSE_WALK&&rd(run+16)==POSE_WALK){
        word(run+16)=POSE_RUN;
    }
}
/* Spectator mode uses a separate world camera. The engine normally
 * skips the player lens update here. Keep the local base horizontal
 * angle, independent of the last ADS or the remote player's settings. */
static void spectator_view(void){
    u32 world=rd(0xa1a5bc);
    if(rd(world)!=0x2b4a2c||rd(world+0xf4)!=3)return;
    u32 camera=rd(world+0x60);
    if(!layout_ptr(camera,0x60)||rd(camera)!=0x2b5764)return;
    u32 focal=(u32)lround((double)game_width*.5/tan(fov*3.141592653589793/360.));
    if(focal&&rd(camera+0x58)!=focal)invoke(0x22165c,camera,focal,0,0);
}
static XINPUT_GAMEPAD pad;
static unsigned prevPad,pressedPad;
static int padConnected;
static void pad_pause(void){
    static ULONGLONG retry;
    if(!focused||live_options||browsing_match||pending_view){pressedPad=0;return;}
    if(!padConnected&&GetTickCount64()<retry)return;
    XINPUT_STATE state;
    int was=padConnected;
    padConnected=XInputGetState(0,&state)==ERROR_SUCCESS;
    if(padConnected)pad=state.Gamepad;
    else {
        memset(&pad,0,sizeof pad);retry=GetTickCount64()+750;
        if(was&&captured&&!network_match)toggle_pause();
    }
    pressedPad=pad.wButtons&~prevPad;prevPad=pad.wButtons;
    if(pressedPad&XINPUT_GAMEPAD_START){toggle_pause();reset_controls();}

}
static void stick(short sx,short sy,float zone,float *x,float *y){
    float mag=hypotf(sx,sy);
    if(mag<=zone){*x=*y=0;return;}
    float scale=fminf(1.f,(mag-zone)/(32767.f-zone))/mag;
    *x=sx*scale;*y=sy*scale;
}
static int down(unsigned k){return keys[k]||taps[k];}
#include "menu.inc"
#include "room_play.inc"
#include "../hub/events.h"
#include "hub.inc"
#include "online_play.inc"
#include "public_window.inc"
static void public_request(int map){online_request(ON_QUICK,map,0,L"");}
#include "public_flow.inc"
#include "match_browser.inc"
static void landing_sound(u32 player);
static void trial_inputs(u32 f);
/* Recognize the stock Solo / New Game / map list controls in the same
 * logical coordinate space as the game. Only enter a known menu once. */
static void custom_enter(u32 frame){
    static unsigned step,next;
    if(frame>1100)custom_fail("Could not open the solo map selector.");
    if(step>=3||frame<150||frame<next||touch_when)return;
    MenuItem items[128];
    int n=menu_items(items),row=-1,full=0;
    int y=step==0?60:step==1?100:100+40*(int)custom_map->slot;
    for(int i=0;i<n;i++){
        if(items[i].x||items[i].w!=game_width||items[i].h!=40)continue;
        full++;
        if(items[i].y==y)row=i;
    }
    if(row<0||n!=(step==0?5:step==1?3:6)||full!=(step==0?4:step==1?1:5))return;
    tap_menu(frame+1,92,items[row].y+18);
    next=frame+25;
    ++step;
}
static void play_frame(u32 frame){
    static int wasActive,fire,use,grenade,sprint;
    static u32 lastPhase=888,lastPlayer,releasePlayer;
    Local loc=local_player();
    int active=loc.player&&loc.phase==0;
    if(room_handoff&&!accept_room_handoff(frame))return;
    if(lastPhase!=loc.phase||lastPlayer!=loc.player){
        fprintf(stderr,"PLAYER frame=%u phase=%u player=%08x controller=%08x\n",frame,loc.phase,loc.player,loc.pad);
        lastPhase=loc.phase;lastPlayer=loc.player;
    }
    playing=active;
    if(custom_map){
        if(active&&!custom_started){
            if(custom_map->group_count>=32||custom_groups!=(1u<<custom_map->group_count)-1)custom_fail("Could not load the custom map. Please check your game files.");
            custom_started=1;
            fprintf(stderr,"CUSTOM playing %s frame=%u\n",custom_map->id,frame);
        }
        if(custom_started&&loc.phase==UINT32_MAX){should_restart=quit=1;reason=0x463cc;return;}
        if(!custom_started&&!room.active)custom_enter(frame);
    }else{
        hub_account_tick();
        hub_match_frame(active,network_match||online_run.action,
            room.active||(online_run.action&&online_run.action!=ON_PUBLIC),
            sandbox_game.god||(solo_unlocked&&solo_request),GetTickCount64());
    }
    if(loc.phase==3)network_match=1;
    if(loc.phase==UINT32_MAX)network_match=0;
    solo_enabled=active&&solo_available(loc.player,network_match);
    if(!loc.player||network_match||room.active)solo_unlocked=0;
    solo_tools(active?loc.player:0,network_match,loc.phase!=UINT32_MAX,solo_unlocked?solo_request:0);
    solo_request=0;solo_god=sandbox_game.god;
    walker_recovery(active?loc.player:0,active?rd(rd(0xa15088)+28):0,network_match);
    if(preview&&(pending_view||browsing_match)){
        browse_in_game(frame,modal_solo());
        if(quit)return;
    }
    if(!pub.phase&&online_run.action&&(back_request||menu_drag||touch_count||
          (pressedPad&(XINPUT_GAMEPAD_B|XINPUT_GAMEPAD_BACK|XINPUT_GAMEPAD_A|15))||
          taps[VK_RETURN]||taps[VK_SPACE]||taps[VK_UP]||taps[VK_DOWN]||taps[VK_RIGHT]||taps[VK_LEFT]))
        online_stop("manual control");
    if(online_run.action)online_play(frame,active);
    else if(room.active&&!room.complete)room_play(frame,active);
    else if(!active&&(!custom_map||custom_started)&&preview&&focused&&!pub.phase&&!live_options&&!browsing_match&&!pending_view)menu_controls(frame,loc.phase);
    if(pub.phase&&!live_query)public_tick(frame,active,GetTickCount64());
    back_request=0;
    if(!preview&&frame%180==0&&getenv("CODZ_TEST_ONLINE")){
        fprintf(stderr,"ONLINE UDP frame=%u playing=%d publicTX=%u publicRX=%u lan=%u shared=%u\n",
           frame,active,online_packets.remote[1],online_packets.remote[0],
           online_packets.local[0]+online_packets.local[1],online_packets.overlay[0]+online_packets.overlay[1]);
        fflush(stderr);
    }
    if(!preview&&active&&getenv("CODZ_LOOP")){
        static u32 begin;
        if(!begin)begin=frame;
        u32 n=frame-begin;
        if(n==320||n==750)capture_to(getenv("CODZ_SAMPLE"));
        if(!(n%180)){
            u32 tx=0,rx=0;
            for(int i=0;i<32;i++)if(sockets[i].serial){tx+=sockets[i].tx;rx+=sockets[i].rx;}
            fprintf(stderr,"EXCHANGE active=%u tx=%u rx=%u\n",n,tx,rx);
        }
        int runner=getenv("CODZ_RUNNER")!=NULL;
        if(runner){
            button('Z',n%270<78);
            button(VK_SHIFT,n%270>=10&&n%270<75);
            button('S',n%270>85&&n%270<195);
            if(n%270>212)dx=18;
        }else if(n>70&&n<105&&(!getenv("CODZ_TRIAL")||strncmp(getenv("CODZ_TRIAL"),"motion",6)))dx=-18;
    }
    if(!preview)trial_inputs(frame);
    if(preview&&(!focused||live_options||browsing_match)){memset(&pad,0,sizeof pad);pressedPad=0;}
    capture_mouse(active);
    if(!active){pose_tick(&pose,0,0,0,0,0);pose_sync(&pose,0);local_steps(&pose,0);}
    if(active){
        if(!wasActive||view_dirty)set_view(loc);
        if(network_match)spectator_view();
        u32 status=rd(loc.player+0xf0);
        float lx,ly,rx,ry;
        stick(pad.sThumbLX,pad.sThumbLY,7800,&lx,&ly);
        stick(pad.sThumbRX,pad.sThumbRY,8400,&rx,&ry);
        float x=lx+(down('D')||down(VK_RIGHT))-(down('A')||down('Q')||down(VK_LEFT));
        float y=ly+(down('W')||down('Z')||down(VK_UP))-(down('S')||down(VK_DOWN));
        int shoot=down(VK_LBUTTON)||pad.bRightTrigger>=(fire?70:120);
        int aim=down(VK_RBUTTON)||pad.bLeftTrigger>=95;
        int interact=down('E')||down('F')||(pad.wButtons&XINPUT_GAMEPAD_DPAD_UP);
        int frag=down('G')||(pad.wButtons&XINPUT_GAMEPAD_RIGHT_SHOULDER);
        int reload=taps['R']||(pressedPad&XINPUT_GAMEPAD_X);
        int change=taps['1']||taps['2']||scroll||(pressedPad&XINPUT_GAMEPAD_Y);
        int melee=taps['V']||taps[VK_MBUTTON]||(pressedPad&XINPUT_GAMEPAD_RIGHT_THUMB);
        u32 elapsed=rd(rd(0xa15088)+28);
        int jump=taps[VK_SPACE]||(pressedPad&XINPUT_GAMEPAD_A);
        int duck=taps[VK_CONTROL]||taps[VK_LCONTROL]||taps[VK_RCONTROL]||(pressedPad&XINPUT_GAMEPAD_B);
        /* flight is one-based. Detect the crossing, including a frame
         * which skips the recovery animation altogether. */
        int landed=pose.player==loc.player&&pose.flight>0&&pose.flight<=POSE_AIR&&
                   elapsed<=1000&&pose.flight+elapsed>POSE_AIR;
        pose_tick(&pose,loc.player,elapsed,jump,duck,y>.3f&&(taps[VK_SHIFT]||(pressedPad&XINPUT_GAMEPAD_LEFT_THUMB)));
        pose_sync(&pose,elapsed);local_steps(&pose,elapsed);
        if(landed&&rd(rd(0xa1a5bc)+0xf4)==0)landing_sound(loc.player);
        if(pressedPad&XINPUT_GAMEPAD_LEFT_THUMB)sprint=1;
        if(pose.low||y<.3f||aim||shoot||frag||reload||change||melee)sprint=0;
        int running=!pose.low&&!pose.blend&&(sprint||down(VK_SHIFT))&&y>.3f&&!aim&&!shoot&&!frag;
        if(status!=1||running)releasePlayer=0;
        else if(releasePlayer!=loc.player){
            finish_sprint(loc);
            releasePlayer=loc.player;
        }
        movement(x,y);
        if(shoot)action(fire?4:3);
        fire=shoot;
        if((aim&&status==0)||(!aim&&status==2))action(5);
        else if(running&&status==0&&ACCESS(uint8_t,loc.player+0xd6)==1)action(6);
        if(interact!=use){action(interact?1:2);use=interact;}
        if(reload)action(7);
        if(change)action(12);
        if(frag!=grenade){action(frag?8:9);grenade=frag;}
        if(taps['H']||(pressedPad&XINPUT_GAMEPAD_LEFT_SHOULDER))action(10);
        if(melee)action(11);
        float speed=240.f*(4096.f/360.f)*fminf(.05f,elapsed*.001f)*hypotf(rx,ry);
        float k=aim?.5f:1.f;
        look(loc,k*(dx*sensitivity+rx*speed),k*(-dy*sensitivity+ry*speed));
        if(frame%120==0)fprintf(stderr,"CONTROL %u move %.2f %.2f yaw %d pitch %d state %u ms %u\n",frame,x,y,(int)rd(loc.pad+36),(int)rd(loc.pad+32),status,elapsed);
    }else{
        subx=suby=0;fire=use=grenade=sprint=0;releasePlayer=0;
    }
    wasActive=active;
    memset(taps,0,sizeof taps);dx=dy=scroll=0;pressedPad=0;
}
