/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. https://mozilla.org/MPL/2.0/.
 * Native Android adaptation of codwawzpc's native.rs and touch region layout.
 * Gameplay calls the original ARM engine's player events directly.
 */
#include "gamepad.h"
#include "motion.h"
#include <stdatomic.h>
extern void codz_remote_frame(const SoloMotion *,unsigned,int,int);
static SoloMotion pose={.speed=1.f};
static atomic_uint pose_keys;
void codz_pose_key(unsigned bit){atomic_fetch_or(&pose_keys,bit&3);}
__attribute__((weak)) void codz_pose_ui(int mode){(void)mode;}
int codz_pose_height(uint32_t player){return player==pose.player?pose.height:0;}
/* Touch can bypass the pad input event. Scale the local copy of the
 * movement vector, before rotation, leaving height and other players alone.
 * Retain fractional movement between ticks at high refresh rates. */
void codz_pose_axes(uint32_t player,int32_t *xy){
    static float carry[2];
    static uint32_t owner;
    if(player!=pose.player)return;
    if(owner!=player||pose.speed>=1.f){carry[0]=carry[1]=0;owner=player;}
    if(pose.speed>=1.f)return;
    for(int i=0;i<2;i++){
        int32_t *axis=xy+i*2;
        if(!*axis){carry[i]=0;continue;}
        float scaled=*axis*pose.speed+carry[i];
        *axis=(int32_t)lroundf(scaled);
        carry[i]=scaled-*axis;
    }
}
#include "display.h"
#include "sprint.h"
#include "coop.h"
#include <stdint.h>
#include <pthread.h>
#include <math.h>
#include <time.h>
#include <stdio.h>
#include <limits.h>
#include <stdatomic.h>

extern int codz_memory_has(const void*,unsigned);
extern void codz_touch(int,int,int,int);
enum {A=1,B=2,X=4,Y=8,LB=16,RB=32,LS=64,RS=128,START=256,UP=1024,DOWN=2048,LEFT=4096,RIGHT=8192};
typedef struct {float lx,ly,rx,ry,lt,rt;unsigned buttons,pressed,released;int active,reset,disconnected;} Input;
static Input pending;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
static atomic_uint sensitivity=240,aim_scale=50;
void codz_pad_sensitivity(int degrees,int percent){
    atomic_store(&sensitivity,degrees<90?90:degrees>540?540:degrees);
    atomic_store(&aim_scale,percent<25?25:percent>100?100:percent);
}
static float clamp(float x,float low,float high){return isfinite(x)?fmaxf(low,fminf(high,x)):0;}
void codz_pad_state(float lx,float ly,float rx,float ry,float lt,float rt,unsigned buttons){
    pthread_mutex_lock(&lock);
    pending.pressed|=buttons&~pending.buttons;pending.released|=pending.buttons&~buttons;
    pending.buttons=buttons;pending.lx=clamp(lx,-1,1);pending.ly=clamp(ly,-1,1);
    pending.rx=clamp(rx,-1,1);pending.ry=clamp(ry,-1,1);pending.lt=clamp(lt,0,1);pending.rt=clamp(rt,0,1);pending.active=1;
    pthread_mutex_unlock(&lock);
}
void codz_pad_reset(int disconnected){
    pthread_mutex_lock(&lock);int was_active=pending.active;
    int lost=pending.disconnected||(disconnected&&was_active);
    pending=(Input){.reset=1,.disconnected=lost};pthread_mutex_unlock(&lock);
}
__attribute__((weak)) void codz_pad_focus(int x,int y,int width,int height){(void)x;(void)y;(void)width;(void)height;}
static uint32_t read32(uintptr_t p){return codz_memory_has((void*)p,4)?*(uint32_t*)p:0;}
static unsigned read8(uintptr_t p){return codz_memory_has((void*)(p&~3u),4)?*(uint8_t*)p:0;}
static int object(uintptr_t p,uint32_t vtable,unsigned length){return codz_memory_has((void*)p,length)&&read32(p)==vtable;}
static double seconds(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
typedef struct {uintptr_t local,controller;int ingame,playing,network;} Player;
static Player player(void){
    Player result={0};uintptr_t game=read32(0xa15080);
    if(!object(game,0x2b4784,0x48)||read32(game+0x20)!=2)return result;
    // CGame's dynamic (id, wrapper*) vector is at +0x40/+0x44.
    // Follow its pointer rather than assuming an emulator heap allocation is
    // adjacent to CGame. Wrapper +4 points to the actual state object.
    uintptr_t states=read32(game+0x40);unsigned count=read32(game+0x44);
    if(count>32||!codz_memory_has((void*)states,count*8))return result;
    for(unsigned i=0;i<count;i++)if(read32(states+i*8)==2){
        uintptr_t state=read32(read32(states+i*8+4)+4);
        if(object(state,0x2a9754,0x14)){result.ingame=1;result.playing=read32(state+0x10)==0;result.network=read32(state+0x10)==3;}break;
    }
    uintptr_t level=read32(0xa1a54c),ent=read32(level+8);
    if(!object(ent,0x2b46dc,0xac))return result;
    uintptr_t local=read32(ent+0x98),controller=read32(ent+0xa8);
    if(object(local,0x2a4c98,0xf4)&&object(controller,0x2b3204,0x28)){result.local=local;result.controller=controller;}
    else result.playing=0;
    return result;
}
/* Only the 1.5.0 multiplayer use handler calls from here, after the
 * engine has found a valid target. 1 ms queues the action as in solo.
 * Leave the property, remote players and ongoing action timers alone. */
static uint32_t codz_interact_time(uint32_t caller,uint32_t actor,uint32_t duration){
    if(caller!=0x130b68||duration!=750||!actor)return duration;
    Player p=player();
    return p.playing&&p.local==actor?1:duration;
}
static __attribute__((noinline)) uint32_t interaction_property(uint32_t actor){
    uint32_t caller=(uintptr_t)__builtin_return_address(0);
    uint32_t property=*(uint32_t*)(actor+0xa8);
    return codz_interact_time(caller,actor,*(uint32_t*)(property+16));
}
int codz_interaction_patch(void){
    /* 1.5.0 leaf getter. The absolute jump retains the original link
     * register for the same caller check as the translated runtimes. */
    uint32_t *entry=(uint32_t*)0x2385f4;
    if(entry[0]!=0xe59000a8||entry[1]!=0xe5900010||entry[2]!=0xe12fff1e||
       *(uint32_t*)0x130b64!=0xeb041ea2||*(uint32_t*)0x130b68!=0xe1a05000)return 0;
    entry[0]=0xe51ff004;
    entry[1]=(uintptr_t)interaction_property;
    return 1;
}
static void action(unsigned n){
    if(n!=4)fprintf(stderr,"PAD action=%u\n",n);
    ((void(*)(unsigned,unsigned))0x15893c)(0,n);
}
#include "../../sprint_release.h"
static void movement(float x,float y){
    float scale=4096/fmaxf(1,hypotf(x,y));int state=2;int16_t vector[2]={(int16_t)lroundf(x*scale),(int16_t)lroundf(y*scale)};
    ((void(*)(unsigned,const int*,const int16_t*,int))0x158664)(0,&state,vector,0);
}
static float remainder_x,remainder_y;
static void look(Player p,float x,float y,float dt,int aiming){
    float magnitude=fminf(1,hypotf(x,y));
    float rate=atomic_load(&sensitivity)*(4096.f/360.f)*dt*(aiming?atomic_load(&aim_scale)/100.f:1.f);
    uintptr_t options=read32(0xa1a558);unsigned scheme=read8(options+0x8d);if(scheme==3)scheme=2;
    int invert=scheme<3 && read8(read32(options+0xa8)+scheme*10+8)!=0;
    float fx=remainder_x+x*magnitude*rate,fy=remainder_y-y*magnitude*rate*(invert?-1:1);
    int yaw=(int)fx,pitch=(int)fy;remainder_x=fx-yaw;remainder_y=fy-pitch;
    if(yaw)*(uint32_t*)(p.controller+0x24)+=(uint32_t)yaw;
    if(!pitch)return;
    uintptr_t cameras=read32(0xa1a5b4);unsigned state=read32(p.local+0xf0);if(state>16)state=16;
    uintptr_t camera=read32(cameras+0x28+state*4),points=read32(camera+0x10);unsigned count=read32(camera+0x14);
    if(!count||count>16||!codz_memory_has((void*)points,count*8))return;
    int low=INT_MAX,high=INT_MIN;
    for(unsigned i=0;i<count;i++){int v=(int)read32(points+i*8+4);if(v<low)low=v;if(v>high)high=v;}
    int current=*(int*)(p.controller+0x20);
    if((pitch>0&&current<high)||(pitch<0&&current>low))*(int*)(p.controller+0x20)=(int)clamp(current+pitch,low,high);
    else remainder_y=0;
}

typedef struct {uintptr_t ptr;int x,y,w,h,slider;} Region;
static Region regions[128];static unsigned region_count;static uintptr_t focus;
static int touch_down,touch_x,touch_y;static double touch_until;
static void release_touch(void){if(touch_down)codz_touch(1,31,touch_x,touch_y);touch_down=0;}
static void tap(int x,int y,double now){if(touch_down)return;touch_x=x;touch_y=y;codz_touch(0,31,x,y);touch_down=1;touch_until=now+.06;}
static void read_regions(void){
    region_count=0;uintptr_t manager=read32(0xa1a56c),list=read32(manager+4);unsigned count=read32(manager+8);
    if(count>1024||!codz_memory_has((void*)list,count*4))return;
    for(unsigned i=0;i<count&&region_count<128;i++){
        uintptr_t p=read32(list+i*4);uint32_t type=read32(p);
        if((type!=0x2af4c8&&type!=0x2a7af0)||!codz_memory_has((void*)p,0x64)||!read8(p+0x55))continue;
        int16_t *r=(int16_t*)(p+0x40);int x=r[0],y=r[1],right=x+r[2],bottom=y+r[3];
        if(x<0)x=0;if(y<0)y=0;if(right>(int)codz_game_width())right=codz_game_width();if(bottom>320)bottom=320;
        if(right<=x||bottom<=y)continue;
        regions[region_count++]=(Region){p,x,y,right-x,bottom-y,type==0x2a7af0};
    }
    // Title-screen background is an actionable region only when it is alone.
    if(region_count>1)for(unsigned i=0;i<region_count;){if(regions[i].w>400&&regions[i].h>280)regions[i]=regions[--region_count];else i++;}
}
int codz_items(MenuItem *out){
    read_regions();
    for(unsigned i=0;i<region_count;i++)out[i]=(MenuItem){regions[i].x,regions[i].y,regions[i].w,regions[i].h};
    return region_count;
}
void codz_coop_tap(int x,int y){tap(x,y,seconds());}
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
    }return best;
}
static int old_direction;static double repeat_at;
static void menu(Input in,Player p,double now){
    read_regions();Region *selected=NULL;
    for(unsigned i=0;i<region_count;i++)if(regions[i].ptr==focus)selected=&regions[i];
    if(!selected)selected=first_region();
    if(!selected){focus=0;show_focus(NULL);return;}
    int dx=(in.buttons&RIGHT?1:0)-(in.buttons&LEFT?1:0),dy=(in.buttons&DOWN?1:0)-(in.buttons&UP?1:0);
    if(!dx&&!dy){if(fabsf(in.lx)>.6f)dx=in.lx>0?1:-1;if(fabsf(in.ly)>.6f)dy=in.ly>0?1:-1;}
    if(dy)dx=0;int direction=dx?dx+2:dy?dy+5:0;
    if(direction && (direction!=old_direction||now>=repeat_at)){
        repeat_at=now+(direction==old_direction?.13:.4);
        if(selected->slider && dx && !touch_down){
            unsigned word=read32(selected->ptr+0x60);float value=(word&65535)/4096.f,thumb=word>>16;
            int x=selected->x+thumb/2+value*(selected->w-thumb),y=selected->y+selected->h/2;
            tap(x,y,now);touch_x=selected->x+thumb/2+clamp(value+dx*.08f,0,1)*(selected->w-thumb);codz_touch(2,31,touch_x,y);
        }else{
            Region *best=NULL;float score=1e9f;
            for(unsigned i=0;i<region_count;i++){
                Region *r=&regions[i];if(r==selected)continue;
                float x=(r->x+r->w*.5f)-(selected->x+selected->w*.5f),y=(r->y+r->h*.5f)-(selected->y+selected->h*.5f);
                float along=x*dx+y*dy,across=fabsf(x*dy-y*dx);
                if(along<=1)continue;float s=along+across*3;if(s<score){best=r;score=s;}
            }if(best)selected=best;
        }
    }
    old_direction=direction;focus=selected->ptr;show_focus(selected);
    if(in.pressed&A)tap(selected->x+selected->w/2,selected->y+selected->h/2,now);
    if(in.pressed&(B|START)){
        Region *back=NULL;
        for(unsigned i=0;i<region_count;i++){
            Region *r=&regions[i];
            // Footer regions start above the text baseline. Control settings
            // use an OK button on the right, while other screens use Back.
            if(r->y>=250 && r->y+r->h>=290 && (!back||r->x<back->x))back=r;
        }
        if(back)tap(back->x+back->w/2,back->y+back->h/2,now);
        else if(p.ingame){Region *first=first_region();if(first)tap(first->x+first->w/2,first->y+first->h/2,now);}
        else if(in.pressed&B)tap(22,296,now);
        else tap(selected->x+selected->w/2,selected->y+selected->h/2,now);
    }
}

void codz_pad_frame(void){
    static double previous;static int was_playing,was_active,aim,fire,sprint,interact,grenade;
    static unsigned old_player_state=~0u;
    double now=seconds();float dt=previous?clamp(now-previous,0,.05f):0;previous=now;
    pthread_mutex_lock(&lock);Input in=pending;pending.pressed=pending.released=0;pending.reset=pending.disconnected=0;pthread_mutex_unlock(&lock);
    Player p=player();
    static int coop;
    int previous_coop=coop;
    if(!p.ingame)coop=0;
    if(p.network||(p.ingame&&codz_room_active()))coop=1;
    if(previous_coop!=coop)codz_room_status(4,"","",coop);
    codz_sprint_settings(p.controller,coop);
    int localControls=p.playing&&p.local;
    unsigned keys=atomic_exchange(&pose_keys,0);
    int jump=(keys&1)||(in.pressed&A),duck=(keys&2)||(in.pressed&B);
    static int ui_mode,pose_mark;
    unsigned ms=read32(read32(0xa15088)+28);
    pose_tick(&pose,localControls?p.local:0,ms,jump,duck,-in.ly>.3f&&(in.pressed&LS));
    codz_remote_frame(&pose,ms,coop,p.ingame);
    int mode=localControls?(1|(pose.low?2:0)|(in.active?4:0)):0;
    if(ui_mode!=mode){ui_mode=mode;codz_pose_ui(mode);}
    int mark=pose.flight?(pose.flight<245?1:pose.flight<=POSE_AIR?2:3):pose.low?(pose.blend<POSE_BLEND?4:5):0;
    if(mark!=pose_mark){
        pose_mark=mark;
        fprintf(stderr,"POSE phase=%d ms=%d y=%d speed=%d\n",mark,pose.flight,pose.height,(int)lroundf(pose.speed*100));
    }
    static unsigned old_speed,old_aim;
    unsigned speed=atomic_load(&sensitivity),scale=atomic_load(&aim_scale);
    if(old_speed!=speed||old_aim!=scale){fprintf(stderr,"PAD sensitivity=%u deg/s aim=%u%%\n",speed,scale);old_speed=speed;old_aim=scale;}
    if(touch_down&&now>=touch_until)release_touch();
    static uint32_t released_player;
    if(in.reset||!in.active||!p.playing||!p.local)released_player=0;
    if(in.reset||(!p.playing&&was_playing)){
        if(p.local && was_active){movement(0,0);if(interact)action(2);if(grenade)action(9);if(read32(p.local+0xf0)==2)action(5);}
        release_touch();aim=fire=sprint=interact=grenade=0;remainder_x=remainder_y=0;focus=0;old_direction=0;
        if(in.disconnected&&p.playing){tap(19,20,now);fprintf(stderr,"PAD disconnected: released controls and paused\n");}
    }
    codz_coop_frame(p.ingame,in.pressed!=0);
    if(in.pressed||in.released)fprintf(stderr,"PAD buttons down=%04x up=%04x playing=%d\n",in.pressed,in.released,p.playing);
    if(in.active&&p.playing){
        show_focus(NULL);focus=0;old_direction=0;
        unsigned state=read32(p.local+0xf0);
        if(state!=old_player_state){fprintf(stderr,"PAD player-state=%u\n",state);old_player_state=state;}
        int next_fire=in.rt>=(fire?.3f:.5f);aim=in.lt>=(aim?.3f:.5f);
        if(in.pressed&LS)sprint=1;
        if(pose.low||-in.ly<.3f||aim||next_fire||(in.pressed&(X|Y|RB|B|RS)))sprint=0;
        int running=sprint&&!pose.low&&!pose.blend&&-in.ly>.3f;
        if(sprint_release_due(&released_player,p.local,state,running))pad_finish_sprint(p.local);
        movement(in.lx,-in.ly);
        if(next_fire){if(!fire)action(3);else action(4);}fire=next_fire;
        if((aim&&state==0)||(!aim&&state==2))action(5);
        else if(running&&state==0&&read8(p.local+0xd6)==1)action(6);
        unsigned use=UP;
        if(in.pressed&use){action(1);interact=1;}if(in.released&use){action(2);interact=0;}
        if(in.pressed&X)action(7);if(in.pressed&Y)action(12);
        if(in.pressed&RB){action(8);grenade=1;}if(in.released&RB){action(9);grenade=0;}
        if(in.pressed&LB)action(10);if(in.pressed&RS)action(11);
        look(p,in.rx,in.ry,dt,aim);
        static double logged;static int had_axes;int has_axes=in.lx!=0||in.ly!=0||in.rx!=0||in.ry!=0||aim||fire;
        if((has_axes&&now-logged>1)||(had_axes&&!has_axes)){
            fprintf(stderr,"PAD axes move=%.2f,%.2f look=%.2f,%.2f triggers=%.2f,%.2f pitch=%d\n",in.lx,in.ly,in.rx,in.ry,in.lt,in.rt,*(int*)(p.controller+0x20));logged=now;
        }had_axes=has_axes;
        if(in.pressed&START){movement(0,0);tap(19,20,now);}
    }else if(in.active){remainder_x=remainder_y=0;menu(in,p,now);}
    else show_focus(NULL);
    was_playing=p.playing;was_active=in.active;
}
