/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. https://mozilla.org/MPL/2.0/.
 * Controller, menu focus, jump/crouch, sprint speed and camera options.
 * Offset-based adaptation of the ARM32 port's gamepad.c, camera.c and
 * sprint.c (themselves adapted from codwawzpc). Engine calls go through
 * invoke(); every guest pointer is checked with layout_ptr. */
#include "motion.h"
void codz_remote_frame(const SoloMotion *,unsigned,int,int);
enum {PA=1,PB=2,PX=4,PY=8,LB=16,RB=32,LS=64,RS=128,START=256,UP=1024,DOWN=2048,LEFT=4096,RIGHT=8192};
typedef struct {float lx,ly,rx,ry,lt,rt;unsigned buttons,pressed,released;int active,reset,disconnected;} Input;
static Input pending_pad;
static pthread_mutex_t pad_lock=PTHREAD_MUTEX_INITIALIZER;
static atomic_uint sensitivity=240,aim_scale=50;
static atomic_uint horizontal_fov=110,ads_percent=100,no_assist,ads_dirty;
static atomic_uint pose_keys;
static SoloMotion pose={.speed=1.f};
void codz_pad_sensitivity(int degrees,int percent){
    atomic_store(&sensitivity,(unsigned)(degrees<90?90:degrees>540?540:degrees));
    atomic_store(&aim_scale,(unsigned)(percent<25?25:percent>100?100:percent));
}
void codz_optics(unsigned ads,int disabled){
    if(ads>=100&&ads<=150&&atomic_exchange(&ads_percent,ads)!=ads)atomic_store(&ads_dirty,1);
    atomic_store(&no_assist,(unsigned)!!disabled);
}
void codz_fov(unsigned degrees){if(!degrees||(degrees>=70&&degrees<=120))atomic_store(&horizontal_fov,degrees);}
void codz_pose_key(unsigned bit){atomic_fetch_or(&pose_keys,bit&3);}
void codz_pose_ui(int mode);
void codz_pad_focus(int x,int y,int width,int height);
static float clampf(float x,float low,float high){return isfinite(x)?fmaxf(low,fminf(high,x)):0;}
void codz_pad_state(float lx,float ly,float rx,float ry,float lt,float rt,unsigned buttons){
    pthread_mutex_lock(&pad_lock);
    pending_pad.pressed|=buttons&~pending_pad.buttons;pending_pad.released|=pending_pad.buttons&~buttons;
    pending_pad.buttons=buttons;pending_pad.lx=clampf(lx,-1,1);pending_pad.ly=clampf(ly,-1,1);
    pending_pad.rx=clampf(rx,-1,1);pending_pad.ry=clampf(ry,-1,1);pending_pad.lt=clampf(lt,0,1);pending_pad.rt=clampf(rt,0,1);
    pending_pad.active=1;
    pthread_mutex_unlock(&pad_lock);
}
void codz_pad_reset(int disconnected){
    pthread_mutex_lock(&pad_lock);
    int lost=pending_pad.disconnected||(disconnected&&pending_pad.active);
    pending_pad=(Input){.reset=1,.disconnected=lost};
    pthread_mutex_unlock(&pad_lock);
}
static int object(u32 p,u32 vtable,u32 length){return layout_ptr(p,length)&&word(p)==vtable;}
typedef struct {u32 local,controller;int ingame,playing,network;} Player;
static Player player(void){
    Player result={0};u32 game=rd(0xa15080);
    if(!object(game,0x2b4784,0x48)||rd(game+0x20)!=2)return result;
    // CGame's dynamic (id, wrapper*) vector is at +0x40/+0x44.
    u32 states=rd(game+0x40),count=rd(game+0x44);
    if(count>32||!layout_ptr(states,count*8))return result;
    for(u32 i=0;i<count;i++)if(rd(states+i*8)==2){
        u32 st=rd(rd(states+i*8+4)+4);
        if(object(st,0x2a9754,0x14)){result.ingame=1;result.playing=rd(st+0x10)==0;result.network=rd(st+0x10)==3;}
        break;
    }
    u32 level=rd(0xa1a54c),ent=rd(level+8);
    if(!object(ent,0x2b46dc,0xac))return result;
    u32 local=rd(ent+0x98),controller=rd(ent+0xa8);
    if(object(local,0x2a4c98,0xf4)&&object(controller,0x2b3204,0x28)){result.local=local;result.controller=controller;}
    else result.playing=0;
    return result;
}
/* Only the 1.5.0 multiplayer use handler calls from here, after the
 * engine has found a valid target. 1 ms queues the action as in solo.
 * Leave the property, remote players and ongoing action timers alone. */
uint32_t codz_interact_time(uint32_t caller,uint32_t actor,uint32_t duration){
    if(caller!=0x130b68||duration!=750||!actor)return duration;
    Player p=player();
    return p.playing&&p.local==actor?1:duration;
}
static void action(unsigned n){
    if(n!=4)fprintf(stderr,"PAD action=%u\n",n);
    invoke(0x15893c,0,n,0,0);
}
#include "../sprint_release.h"
static void movement(float x,float y){
    static u32 args;
    if(!args)args=bytes(16);
    float s=4096.f*pose.speed/fmaxf(1.f,hypotf(x,y));
    word(args)=2;
    ACCESS(int16_t,args+4)=(int16_t)lroundf(x*s);
    ACCESS(int16_t,args+6)=(int16_t)lroundf(y*s);
    invoke(0x158664,0,args,args+4,0);
}
static float remainder_x,remainder_y;
static void look(Player p,float x,float y,float dt,int aiming){
    float magnitude=fminf(1,hypotf(x,y));
    float rate=(float)atomic_load(&sensitivity)*(4096.f/360.f)*dt*(aiming?(float)atomic_load(&aim_scale)/100.f:1.f);
    u32 options=rd(0xa1a558);unsigned scheme=rd8(options+0x8d);if(scheme==3)scheme=2;
    int invert=scheme<3&&rd8(rd(options+0xa8)+scheme*10+8)!=0;
    float fx=remainder_x+x*magnitude*rate,fy=remainder_y-y*magnitude*rate*(invert?-1:1);
    int yaw=(int)fx,pitch=(int)fy;remainder_x=fx-yaw;remainder_y=fy-pitch;
    if(yaw)word(p.controller+0x24)+=(u32)yaw;
    if(!pitch)return;
    u32 cameras=rd(0xa1a5b4);unsigned st=rd(p.local+0xf0);if(st>16)st=16;
    u32 cam=rd(cameras+0x28+st*4),points=rd(cam+0x10);unsigned count=rd(cam+0x14);
    if(!count||count>16||!layout_ptr(points,count*8))return;
    int low=INT_MAX,high=INT_MIN;
    for(unsigned i=0;i<count;i++){int v=(int)rd(points+i*8+4);if(v<low)low=v;if(v>high)high=v;}
    int now=(int)word(p.controller+0x20);
    if((pitch>0&&now<high)||(pitch<0&&now>low)){
        int next=now+pitch;word(p.controller+0x20)=(u32)(next>high?high:next<low?low:next);
    }else remainder_y=0;
}
typedef struct {u32 ptr;int x,y,w,h,slider;} Region;
static Region regions[128];static unsigned region_count;static u32 focus;
static int touch_down,touch_x,touch_y;static double touch_until;
static void release_touch(void){if(touch_down)codz_touch(1,31,touch_x,touch_y);touch_down=0;}
static void tap(int x,int y,double now){if(touch_down)return;touch_x=x;touch_y=y;codz_touch(0,31,x,y);touch_down=1;touch_until=now+.06;}
void codz_coop_tap(int x,int y){tap(x,y,seconds());}
static void read_regions(void){
    region_count=0;u32 manager=rd(0xa1a56c),list=rd(manager+4);u32 count=rd(manager+8);
    if(count>1024||!layout_ptr(list,count*4))return;
    for(u32 i=0;i<count&&region_count<128;i++){
        u32 p=rd(list+i*4),type=rd(p);
        if((type!=0x2af4c8&&type!=0x2a7af0)||!layout_ptr(p,0x64)||!ACCESS(uint8_t,p+0x55))continue;
        int x=ACCESS(int16_t,p+0x40),y=ACCESS(int16_t,p+0x42),right=x+ACCESS(int16_t,p+0x44),bottom=y+ACCESS(int16_t,p+0x46);
        if(x<0)x=0;if(y<0)y=0;if(right>game_width)right=game_width;if(bottom>320)bottom=320;
        if(right<=x||bottom<=y)continue;
        regions[region_count++]=(Region){p,x,y,right-x,bottom-y,type==0x2a7af0};
    }
    // The title background is actionable only when it is alone.
    if(region_count>1)for(unsigned i=0;i<region_count;){if(regions[i].w>400&&regions[i].h>280)regions[i]=regions[--region_count];else i++;}
}
int codz_items(MenuItem *out){
    read_regions();
    for(unsigned i=0;i<region_count;i++)out[i]=(MenuItem){regions[i].x,regions[i].y,regions[i].w,regions[i].h};
    return (int)region_count;
}
static void show_focus(Region *r){
    static int old[4]={-1,-1,-1,-1};int now[4]={r?r->x:0,r?r->y:0,r?r->w:0,r?r->h:0};
    if(now[0]!=old[0]||now[1]!=old[1]||now[2]!=old[2]||now[3]!=old[3]){
        codz_pad_focus(now[0],now[1],now[2],now[3]);for(int i=0;i<4;i++)old[i]=now[i];
    }
}
static Region *first_region(void){
    Region *best=NULL;int score=INT_MAX;
    for(unsigned i=0;i<region_count;i++){
        Region *r=&regions[i];int s=r->y*1000+r->x;
        if(r->y<35||r->y>275)s+=400000;
        if(s<score){score=s;best=r;}
    }
    return best;
}
static int old_direction;static double repeat_at;
static void menu(Input in,Player p,double now){
    read_regions();Region *selected=NULL;
    for(unsigned i=0;i<region_count;i++)if(regions[i].ptr==focus)selected=&regions[i];
    if(!selected)selected=first_region();
    if(!selected){focus=0;show_focus(NULL);return;}
    int dx=(in.buttons&RIGHT?1:0)-(in.buttons&LEFT?1:0),dy=(in.buttons&DOWN?1:0)-(in.buttons&UP?1:0);
    if(!dx&&!dy){if(fabsf(in.lx)>.6f)dx=in.lx>0?1:-1;if(fabsf(in.ly)>.6f)dy=in.ly>0?1:-1;}
    if(dy)dx=0;
    int direction=dx?dx+2:dy?dy+5:0;
    if(direction&&(direction!=old_direction||now>=repeat_at)){
        repeat_at=now+(direction==old_direction?.13:.4);
        if(selected->slider&&dx&&!touch_down){
            u32 w=rd(selected->ptr+0x60);float value=(w&65535)/4096.f,thumb=(float)(w>>16);
            int x=selected->x+(int)(thumb/2+value*(selected->w-thumb)),y=selected->y+selected->h/2;
            tap(x,y,now);touch_x=selected->x+(int)(thumb/2+clampf(value+dx*.08f,0,1)*(selected->w-thumb));codz_touch(2,31,touch_x,y);
        }else{
            Region *best=NULL;float score=1e9f;
            for(unsigned i=0;i<region_count;i++){
                Region *r=&regions[i];if(r==selected)continue;
                float x=(r->x+r->w*.5f)-(selected->x+selected->w*.5f),y=(r->y+r->h*.5f)-(selected->y+selected->h*.5f);
                float along=x*dx+y*dy,across=fabsf(x*dy-y*dx);
                if(along<=1)continue;
                float s=along+across*3;if(s<score){best=r;score=s;}
            }
            if(best)selected=best;
        }
    }
    old_direction=direction;focus=selected->ptr;show_focus(selected);
    if(in.pressed&PA)tap(selected->x+selected->w/2,selected->y+selected->h/2,now);
    if(in.pressed&(PB|START)){
        Region *back=NULL;
        for(unsigned i=0;i<region_count;i++){
            Region *r=&regions[i];
            // Footer regions: OK on the right in control settings, Back elsewhere.
            if(r->y>=250&&r->y+r->h>=290&&(!back||r->x<back->x))back=r;
        }
        if(back)tap(back->x+back->w/2,back->y+back->h/2,now);
        else if(p.ingame){Region *first=first_region();if(first)tap(first->x+first->w/2,first->y+first->h/2,now);}
        else if(in.pressed&PB)tap(22,296,now);
        else tap(selected->x+selected->w/2,selected->y+selected->h/2,now);
    }
}
/* Forward speed 1.5x when sprinting, as on Win64 and the ARM32 build. */
static void sprint_settings(u32 controller){
    if(!object(controller,0x2b3204,0xe4))return;
    u32 walk=rd(controller+0x34),run=rd(controller+0x38);
    if(!layout_ptr(walk,20)||!layout_ptr(run,20)||walk==run||word(walk)!=word(run)||word(walk)<0x280000||word(walk)>=0x2c0000)return;
    if(word(walk+16)==POSE_WALK&&word(run+16)==POSE_WALK){
        word(run+16)=POSE_RUN;
        fprintf(stderr,"SPRINT forward speed %u -> %u (1.5x)\n",word(walk+16),word(run+16));
    }
}
static void pad_frame(void){
    static double previous;static int was_playing,was_active,aim,fire,sprint,interact,grenade;
    static unsigned old_player_state=~0u;
    double now=seconds();float dt=previous?clampf((float)(now-previous),0,.05f):0;previous=now;
    pthread_mutex_lock(&pad_lock);Input in=pending_pad;pending_pad.pressed=pending_pad.released=0;pending_pad.reset=pending_pad.disconnected=0;pthread_mutex_unlock(&pad_lock);
    Player p=player();
    static int coop;
    int previous_coop=coop;
    if(!p.ingame)coop=0;
    if(p.network||(p.ingame&&codz_room_active()))coop=1;
    if(previous_coop!=coop)codz_room_status(4,"","",coop);
    sprint_settings(p.controller);
    int local_controls=p.playing&&p.local;
    unsigned keys=atomic_exchange(&pose_keys,0);
    int jump=(keys&1)||(in.pressed&PA),duck=(keys&2)||(in.pressed&PB);
    static int ui_mode,pose_mark;
    unsigned ms=rd(rd(0xa15088)+28);
    pose_tick(&pose,local_controls?p.local:0,ms,jump,duck,-in.ly>.3f&&(in.pressed&LS));
    codz_remote_frame(&pose,ms,coop,p.ingame);
    int mode=local_controls?(1|(pose.low?2:0)|(in.active?4:0)):0;
    if(ui_mode!=mode){ui_mode=mode;codz_pose_ui(mode);}
    int mark=pose.flight?(pose.flight<245?1:pose.flight<=POSE_AIR?2:3):pose.low?(pose.blend<POSE_BLEND?4:5):0;
    if(mark!=pose_mark){pose_mark=mark;fprintf(stderr,"POSE phase=%d ms=%d y=%d speed=%d\n",mark,pose.flight,pose.height,(int)lroundf(pose.speed*100));}
    if(touch_down&&now>=touch_until)release_touch();
    static uint32_t released_player;
    if(in.reset||!in.active||!p.playing||!p.local)released_player=0;
    if(in.reset||(!p.playing&&was_playing)){
        if(p.local&&was_active){movement(0,0);if(interact)action(2);if(grenade)action(9);if(rd(p.local+0xf0)==2)action(5);}
        release_touch();aim=fire=sprint=interact=grenade=0;remainder_x=remainder_y=0;focus=0;old_direction=0;
        if(in.disconnected&&p.playing){tap(19,20,now);fprintf(stderr,"PAD disconnected: released controls and paused\n");}
    }
    codz_coop_frame(p.ingame,in.pressed!=0);
    if(in.pressed||in.released)fprintf(stderr,"PAD buttons down=%04x up=%04x playing=%d\n",in.pressed,in.released,p.playing);
    if(in.active&&p.playing){
        show_focus(NULL);focus=0;old_direction=0;
        unsigned st=rd(p.local+0xf0);
        if(st!=old_player_state){fprintf(stderr,"PAD player-state=%u\n",st);old_player_state=st;}
        int next_fire=in.rt>=(fire?.3f:.5f);aim=in.lt>=(aim?.3f:.5f);
        if(in.pressed&LS)sprint=1;
        if(pose.low||-in.ly<.3f||aim||next_fire||(in.pressed&(PX|PY|RB|PB|RS)))sprint=0;
        int running=sprint&&!pose.low&&!pose.blend&&-in.ly>.3f;
        if(sprint_release_due(&released_player,p.local,st,running))pad_finish_sprint(p.local);
        movement(in.lx,-in.ly);
        if(next_fire){if(!fire)action(3);else action(4);}
        fire=next_fire;
        if((aim&&st==0)||(!aim&&st==2))action(5);
        else if(running&&st==0&&rd8(p.local+0xd6)==1)action(6);
        if(in.pressed&UP){action(1);interact=1;}
        if(in.released&UP){action(2);interact=0;}
        if(in.pressed&PX)action(7);
        if(in.pressed&PY)action(12);
        if(in.pressed&RB){action(8);grenade=1;}
        if(in.released&RB){action(9);grenade=0;}
        if(in.pressed&LB)action(10);
        if(in.pressed&RS)action(11);
        look(p,in.rx,in.ry,dt,aim);
        if(in.pressed&START){movement(0,0);tap(19,20,now);}
    }else if(in.active){remainder_x=remainder_y=0;menu(in,p,now);}
    else show_focus(NULL);
    was_playing=p.playing;was_active=in.active;
}
/* ViewportFOV spans mean(width,height): convert the requested horizontal
 * angle, then let the original viewport rebuild projection and culling. */
static void camera_update(void){
    u32 viewport=rd(0xa1a52c);if(rd(viewport)!=0x2a39d0)return;
    u32 setting=rd(viewport+0xc0);if(rd(setting)!=0x2a9bd4)return;
    unsigned horizontal=atomic_load(&horizontal_fov);
    const double radians=3.14159265358979323846/180.0;
    unsigned desired=horizontal?(unsigned)lround(2*atan(tan(horizontal*radians/2)*((game_width+game_height)/(2.0*game_width)))/radians):50;
    int dirty=(int)atomic_exchange(&ads_dirty,0),changed=word(setting+16)!=desired;
    if(!changed&&!dirty)return;
    if(changed){
        fprintf(stderr,"FOV horizontal_target=%u engine=%u -> %u\n",horizontal,word(setting+16),desired);
        word(setting+16)=desired;
        invoke(0x119b84,viewport,setting,0,0);
    }
    u32 game=rd(0xa15080),level=rd(0xa1a54c);
    if(rd(game)!=0x2b4784||rd(game+32)!=2||!level)return;
    u32 ent=rd(level+8);if(rd(ent)!=0x2b46dc)return;
    u32 pl=rd(ent+0x98);if(rd(pl)!=0x2a4c98)return;
    if(changed||rd(pl+0xf0)==2)invoke(0x131240,pl,rd(pl+0xf0)==2,0,0);
}
static u32 local_entity(void){
    u32 e=rd(rd(0xa1a54c)+8);
    return rd(e)==0x2b46dc?e:0;
}
u32 local_ads_fov(u32 pl,u32 angle){
    u32 e=local_entity();
    if(!e||!pl||rd(e+0x98)!=pl||angle>=2048||!angle)return angle;
    unsigned scale=atomic_load(&ads_percent),next=(angle*scale+50)/100;
    fprintf(stderr,"ADS scale=%u original=%u target=%u\n",scale,angle,next);
    return next<2048?next:angle;
}
u32 filter_aim_target(u32 component,u32 selected){
    if(!atomic_load(&no_assist)||!component||!selected)return selected;
    u32 e=local_entity();
    if(!e||rd(e+0x94)!=component||rd(component)!=0x2b4f88)return selected;
    static unsigned logged;
    if(!logged++)fprintf(stderr,"AIM local assist disabled\n");
    return 0;
}
int solo_camera_y(u32 pl){return pl&&pl==pose.player?pose.height:0;}
