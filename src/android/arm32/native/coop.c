/* Android Wi-Fi, native Online menus and WAW1 launcher rooms.
 * All sockets and all engine state are owned by the game thread. */
#include "coop.h"
#include "display.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <pthread.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <time.h>
typedef uint32_t u32;
static uint64_t room_time(void){
    struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);
    return (uint64_t)t.tv_sec*1000+t.tv_nsec/1000000;
}
static void wipe(void *dst,size_t n){volatile unsigned char *p=dst;while(n--)*p++=0;}
static int fill_random(unsigned char *p){
    int fd=open("/dev/urandom",O_RDONLY|O_CLOEXEC);
    if(fd<0)return 0;
    int success=read(fd,p,16)==16;close(fd);return success;
}
#ifdef CODZ_CLI
int codz_hmac(const unsigned char *k,const void *d,unsigned n,unsigned char *o){(void)k;(void)d;(void)n;(void)o;return 0;}
void codz_room_status(int k,const char *i,const char *c,int f){(void)k;(void)i;(void)c;(void)f;}
#endif
#include "room.inc"
#define ACCESS(type,addr) (*(type*)(uintptr_t)(addr))
#define word(a) ACCESS(u32,a)
#define span(a,n) ((void*)(uintptr_t)(a))
#define invoke(fn,a,b,c,d) ((void(*)(u32,u32,u32,u32))(fn))(a,b,c,d)
#include "lan.inc"
static void clear_session(void){
    close_lan();free((void*)lan.packet);memset(&lan,0,sizeof lan);lan.s=-1;
    memset(peers,0,sizeof peers);room_clear();
}
void codz_lan_pump(void){
    if(room.active&&room.start&&!room.error[0]){
        hub_tick();
        if(!waw_tick())room_error("Lost connection to the relay.");
    }
    if(lan.found||lan.port)lan_pump();
}
int codz_room_active(void){return room.active&&room.start;}
uint32_t codz_room_ip(void){return room_address(room.seat);}
int codz_room_incoming(void){
    if(!codz_room_active()||room.connected>=room.count-1)return 0;
    for(int i=0;i<3;i++){
        RoomPeer *p=room.peer+i;
        if(p->state!=R_HANDOFF||p->s<0)continue;
        struct pollfd fd={.fd=p->s,.events=POLLIN};
        if(poll(&fd,1,0)>0)return i+1;
    }
    return 0;
}
int codz_room_accept(struct sockaddr_in *ip){
    int idx=codz_room_incoming();
    if(!idx){errno=EAGAIN;return -1;}
    RoomPeer *p=room.peer+idx-1;
    int s=p->s;p->s=-1;
    ip->sin_family=AF_INET;ip->sin_addr.s_addr=room_address(waw_peer_index(p->remote));
    ip->sin_port=htons(ROOM_PORT+idx);room.connected++;
    fprintf(stderr,"ROOM accepted %d/%d\n",room.connected,room.count-1);
    return s;
}
int codz_room_connect(struct sockaddr_in *ip){
    if(room.host||room.stage!=4||room.connected>=room.count-1)return -1;
    int fd=-1;
    if(!room.connected&&room.peer[0].state==R_HANDOFF&&ip->sin_addr.s_addr==peers[0].ip&&ntohs(ip->sin_port)==peers[0].port){
        fd=room.peer[0].s;room.peer[0].s=-1;
    }else if(room.connected){
        for(int i=1;i<room.count;i++)if(i!=room.seat&&room_address(i)==ip->sin_addr.s_addr){fd=waw_dial(room.ids[i]);break;}
    }
    if(fd>=0){room.connected++;fprintf(stderr,"ROOM outgoing %d/%d\n",room.connected,room.count-1);}
    return fd;
}

typedef struct {
    int cmd,level,players,port;
    char name[32],code[32],server[64];
} Request;
static pthread_mutex_t command_lock=PTHREAD_MUTEX_INITIALIZER;
static Request pending;
static atomic_int command_ready;
static atomic_int cancel_nav,solo_request;
int challenge_mode;
unsigned challenge_loaded;
static int challenge_playing;
void codz_room_command(int cmd,int map,int players,const char *name,const char *code,const char *ip,int port){
    if(cmd==30&&map>=1&&map<=3){challenge_mode=map;return;}
    if(cmd==21){
        if(players==1945&&map>0&&map<=15)atomic_store(&solo_request,map);
        return;
    }
    Request r={.cmd=cmd,.level=map,.players=players,.port=port};
    strlcpy(r.name,name,sizeof r.name);strlcpy(r.code,code,sizeof r.code);strlcpy(r.server,ip,sizeof r.server);
    pthread_mutex_lock(&command_lock);pending=r;atomic_store(&command_ready,1);pthread_mutex_unlock(&command_lock);
}
void codz_coop_cancel_nav(void){atomic_store(&cancel_nav,1);}
static int title_pending,local_mode,network_session;
static uint64_t last_status;
extern int codz_memory_has(const void*,unsigned);
static u32 rd(u32 p){return codz_memory_has((void*)p,4)?word(p):0;}
static int layout_ptr(u32 p,unsigned len){return codz_memory_has((void*)p,len);}
#include "remote_pose.h"
#include "gameplay.h"
static int hub_networked,hub_tools;
void codz_remote_frame(const SoloMotion *local,unsigned elapsed,int online,int in_level){
    challenge_playing=local->player!=0;
    pose_sync(local,elapsed);local_steps(local,elapsed);
    walker_recovery(local->player,elapsed,online);
    int actions=atomic_exchange(&solo_request,0);
    solo_tools(local->player,online,in_level,actions);
    hub_networked=online;hub_tools=actions||sandbox_game.god;
    static int lastTools;
    int tools=(!online&&in_level)?1|(sandbox_game.god?2:0):0;
    if(lastTools!=tools||actions){
        lastTools=tools;codz_room_status(22,"","",tools);
    }
}
static int pose_flag(u32 cmd){
    if(codz_pose_receive(cmd))return 1;
    return ((int(*)(u32))0x1d4004)(cmd);
}
static void pose_render(u32 model,u32 entity){
    int changed=codz_pose_begin(entity);
    ((void(*)(u32,u32))0x19c4a4)(model,entity);
    if(changed)codz_pose_end();
}
static int pose_distance(u32 component,u32 delta){
    uintptr_t caller=(uintptr_t)__builtin_return_address(0);
    int idle=((int(*)(u32,u32))0x1a08ac)(component,delta);
    return caller==0x1a1b08?codz_pose_at_rest(component-0x16c,idle):idle;
}
int codz_pose_patch(void){
    if(word(0x2b13d8)!=0x1d4004||word(0x2ac87c)!=0x19c4a4)return 0;
    if(word(0x2b5bb4)!=0x1a08ac)return 0;
    extern void codz_stride_clock(void);
    if(word(0x112db8)!=0xe1a01000||word(0x112dbc)!=0xe2850004||word(0x112dc0)!=0xfa00b25c)return 0;
    word(0x112db8)=0xe51ff004;
    word(0x112dbc)=(uintptr_t)codz_stride_clock;
    word(0x2b5bb4)=(uintptr_t)pose_distance;
    word(0x2b13d8)=(uintptr_t)pose_flag;
    word(0x2ac87c)=(uintptr_t)pose_render;
    return 1;
}
static void tap_menu(u32 frame,int x,int y){(void)frame;codz_coop_tap(x,y);}
#define menu_items codz_items
#define CODZ_PUBLIC
#include "community.h"
#include "../../../hub/events.h"
#include "../../hub_jni.h"
#include "online_play.inc"
static void public_request(int map){
    online_run.action=ON_QUICK;online_run.prev_mode=-1;online_run.level=map;
}
static void public_ui_update(void){
    char entries[3200]={0};size_t len=0;
    for(int i=0;i<pub.n;i++){
        PublicRoom *r=&pub.rows[i];
        int n=snprintf(entries+len,sizeof entries-len,"%d|%d|%d|%s\n",r->map,r->count,r->limit,r->name);
        if(n<0||(size_t)n>=sizeof entries-len)break;
        len+=n;
    }
    codz_room_status(5,public_status(),entries,pub.phase==PUB_IDLE&&!pub.cancel?pub.revision:0);
}
static void public_ui_close(void){codz_room_status(6,"","",0);}
static void start_menu(uint64_t now);
#include "public_flow.inc"
static void hosted_lobby(u32 front){
    u32 context=codz_lobby_begin(front);
    ((void(*)(u32))0x1f0db0)(front);
    codz_lobby_end(context);
}
int codz_public_patch(void){
    if(word(0x2b3be0)!=0x1f0db0)return 0;
    extern void codz_wait_text(void);
    if(word(0x1f1458)!=0xe5950008||word(0x1f145c)!=0xe3500007||word(0x1f1460)!=0x13500006)return 0;
    word(0x1f1458)=0xe51ff004;
    word(0x1f145c)=(uintptr_t)codz_wait_text;
    word(0x2b3be0)=(uintptr_t)hosted_lobby;
    extern void codz_public_bridge(void),codz_create_bridge(void);
    uint32_t *done=(void*)0x1bb378,*host=(void*)0x1c89f4;
    if(done[0]!=0xe92d43f0||done[1]!=0xe1a08000||host[0]!=0xe92d4ff0||host[1]!=0xe1a05000)return 0;
    done[0]=host[0]=0xe51ff004;
    done[1]=(uintptr_t)codz_public_bridge;host[1]=(uintptr_t)codz_create_bridge;
    return 1;
}


const char *codz_coop_name(int password){
    if(online_run.action!=ON_JOIN||online_run.stage!=ON_READING||password==1||atomic_load(&cancel_nav))return NULL;
    online_run.stage=ON_CONFIRM;
    online_run.next_time=room_time()+400;
    return online_run.target;
}
static void report_room(void){
    char label[320];
    size_t off=snprintf(label,sizeof label,"%s\n",((const char*[]){"Nacht der Untoten","Zombie Verrückt","Shi No Numa","Der Riese","One Window"})[room.level]);
    if(!room.count)strlcat(label,"Looking for room…",sizeof label);
    for(int i=0;i<room.count;i++){
        off+=snprintf(label+off,sizeof label-off,"%s  ·  %s\n",room.names[i],!i?"Host":room.ready_mask&(1u<<i)?"Ready":"Waiting");
    }
    codz_room_status(1,label,room.invite,(room.host?1:0)|(room_can_start()?2:0)|(room.ready?4:0)|(room.count>=2?8:0));
}
static int is_main(MenuItem *a,int n){
    int mask=0,back=0;
    for(int i=0;i<n;i++){
        if(a[i].x==0&&a[i].w>=400&&a[i].y>=60&&a[i].y<=180&&(a[i].y-60)%40==0)mask|=1<<((a[i].y-60)/40);
        if(a[i].x==0&&a[i].y==272&&a[i].w==120)back=1;
    }
    return n==5&&mask==15&&back;
}
static int valid_launch(void){
    MenuItem a[128];int n=menu_items(a);
    fprintf(stderr,"COOP initial regions=%d\n",n);
    for(int i=0;i<n&&i<12;i++)fprintf(stderr,"COOP item %d %d %d %d\n",a[i].x,a[i].y,a[i].w,a[i].h);
    title_pending=(n==1&&a[0].w>=400&&a[0].h>=260);
    return title_pending||is_main(a,n);
}
static void start_menu(uint64_t now){
    if(title_pending){codz_coop_tap(codz_game_width()/2,220);title_pending=0;}
    online_run.next_time=room.step_time=now+600;room.until=now+75000;
    codz_room_status(2,"Opening Co-op…","",0);
}
static void handle_command(Request r,int active,uint64_t now){
    if(r.cmd==11||r.cmd==12||r.cmd==13){
        if(!pub.phase)return;
        if(r.cmd==11&&pub.phase==PUB_IDLE)pub.refresh=1;
        if(r.cmd==12)public_select(r.level,r.players);
        if(r.cmd==13)pub.cancel=1;
        return;
    }
    if(pub.phase)return;
    if(r.cmd==8){
        if(!room.complete)clear_session();
        online_stop("manual");return;
    }
    if(r.cmd==6){if(room.active&&!room.start&&!room.host){room.ready=!room.ready;room.dirty=1;last_status=0;}return;}
    if(r.cmd==7){if(room.active&&!room.start)room_launch();return;}
    if(r.cmd==10&&!active&&public_at_selector(1)){
        local_mode=0;public_open(now);pub.origin=5;
        return;
    }
    int from_selector=!active&&(r.cmd==ON_PUBLIC||r.cmd==ON_HOST||r.cmd==ON_JOIN||r.cmd==ON_QUICK)&&public_at_selector(0);
    if(active||room.start||r.level<0||r.level>3||(!from_selector&&!valid_launch())){
        codz_room_status(3,"Return to the title screen or main menu before starting a room.","",0);return;
    }
    clear_session();online_stop("request");
    network_session=0;local_mode=r.cmd==9;last_status=0;
    if(r.cmd==4||r.cmd==5){
        if(!room_relay(r.name,r.server[0]?r.server:NULL,r.server[0]?r.port:ROOM_PORT,r.level,r.cmd==5?r.code:NULL)){
            codz_room_status(3,room.error[0]?room.error:"Room unavailable.","",0);clear_session();
        }
    }else{
        if(r.cmd==10){public_open(now);return;}
        online_run.action=local_mode?ON_QUICK:r.cmd;online_run.prev_mode=-1;
        online_run.level=r.level;online_run.players=(r.cmd==ON_HOST||r.cmd==ON_PUBLIC)?r.players:0;
        strlcpy(online_run.target,r.name,sizeof online_run.target);
        if(from_selector){online_run.stage=ON_SELECT;online_run.next_time=now+350;}
        else start_menu(now);
    }
}

static void play_room(unsigned frame,uint64_t now){
    if(now>room.until){room_error("Match start timed out.");return;}
    if(room.stage>=4||now<room.step_time)return;
    MenuItem a[128];int n=menu_items(a),selector=0,rows=0;
    for(int i=0;i<n;i++){
        if(a[i].y==60&&a[i].x>100)selector=1;
        if(!a[i].x&&a[i].w>=400&&a[i].y>=60&&a[i].y<=180)rows++;
    }
    if(n==1&&a[0].y==272){room_error("Check your profile or network connection.");return;}
    if(!room.stage&&is_main(a,n))tap_menu(frame+1,92,118);
    else if(room.stage==1&&selector&&rows>=2){
        u32 manager=rd(0xa1a584);if(!manager)return;
        unsigned mode=rd(manager+12);
        if(mode>2)return;
        if(mode!=0){
            if(online_run.changes++>=2){room_error("Select Local (Wi-Fi) in the game.");return;}
            tap_menu(frame+1,320,78);room.step_time=now+470;return;
        }
        tap_menu(frame+1,80,118);
    }else if(room.stage==2&&is_main(a,n)){
        if(!room.host){
            if(!room_send(room.peer,R_MENU))room_error("Lost connection to the room.");
            room.peer[0].state=R_MAP;
        }
    }else if(room.stage==3&&is_main(a,n)){
        if(room.host){
            for(int i=0;i<3;i++)if(room.peer[i].state&&room.peer[i].state!=R_MAP)return;
        }else if(!room.service_len)return;
        tap_menu(frame+1,85,78+room_slot()*40);
    }else return;
    room.stage++;room.step_time=now+450;
    fprintf(stderr,"ROOM step=%d\n",room.stage);
}
#include "../../challenge_flow.inc"
#include "../../service_status.h"
void codz_coop_frame(int active,int input){
    report_service_rtt(active,room_time());
    static unsigned frame;
    ++frame;
    if(challenge_mode){
        if(challenge_frame(active,frame))return;
    }else{
        hub_account_tick();
        hub_match_frame(active,hub_networked||online_run.action,
            room.active||(online_run.action&&online_run.action!=ON_PUBLIC),hub_tools,room_time());
    }
    if(!pub.phase&&!room.active&&!online_run.action&&!atomic_load(&command_ready))return;
    Request r={0};
    if(atomic_load(&command_ready)){
        pthread_mutex_lock(&command_lock);r=pending;wipe(&pending,sizeof pending);
        atomic_store(&command_ready,0);pthread_mutex_unlock(&command_lock);
    }
    if((atomic_exchange(&cancel_nav,0)||input)&&!r.cmd&&!pub.phase){
        if(online_run.action)online_stop("manual");
        if(room.active&&room.start&&!room.complete&&!active)room_error("Launch canceled.");
    }
    if(!r.cmd&&!pub.phase&&!room.active&&!online_run.action)return;
    uint64_t now=room_time();
    if(r.cmd&&(!challenge_mode||r.cmd==6||r.cmd==7))handle_command(r,active,now);
    if(online_run.action)online_play(frame,active);
    if(pub.phase)public_tick(frame,active,now);
    if(!room.active)return;
    if(room.complete&&!active){clear_session();return;}
    if(!room.complete){
        if(!room.start||(!room.service_len&&room.stage<4))room_pump();
        if(room.start&&!network_session){
            network_session=1;start_menu(now);
        }
        if(!room.start&&now>=last_status){report_room();last_status=now+350;}
        if(active&&room.connected==room.count-1){
            room.complete=1;wipe(room.key,sizeof room.key);wipe(room.invite,sizeof room.invite);
            fprintf(stderr,"ROOM live players=%d map=%d\n",room.count,room.level);
        }else if(room.start)play_room(frame,now);
    }
    if(room.error[0]){
        codz_room_status(3,challenge_mode?(room.host?"One Window connection lost.":"No One Window host found. Check your Wi-Fi."):room.error,"",0);
        if(!challenge_mode)clear_session();else room.error[0]=0;
    }
}
