#include "host.h"
#include <ctype.h>
#include <time.h>
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
unsigned char *mem;
u32 current,reason,calls;
#include "config.inc"
static u32 top=0x3100000, pixels, fmt, heap;
static u32 seen[0x60000/4];
static int fixed;
static unsigned rate=90,fov=110;
/* Hundredths keep both the trackbar and the ini file independent of locale. */
static unsigned ads_scale=125;
static int show_fps=1,show_ping=1,no_assist;
static double wall(void);
static void hub_start(void);
static unsigned hub_snapshot(char name[32]);
static void hub_welcome(const char *alias);
static int preview,network_ready,network_match,playing;
#include "custom_maps.inc"
static int view_dirty=1;
static u32 touch_when,touch_x,touch_y;
static void tap_menu(u32 frame,u32 x,u32 y){
    if(touch_when)return;
    touch_when=frame;touch_x=x;touch_y=y;
}
static void network_pump(void);
static void sync_time(void);
static double elapsed_origin;

static int settings(int live);
static void save_options(void);
static void suspend_sound(int enable);
static char *str(u32 a){
    char *s=span(a,1);
    if(!memchr(s,0,MEM_SIZE-a)){fprintf(stderr,"Invalid string\n");exit(7);}
    return s;
}
static u32 bytes(u32 n){
    uint64_t need=((uint64_t)n+31)&~15ull;
    if(need>0xb000000-top){fprintf(stderr,"Out of space (%u)\n",n);exit(8);}
    u32 a=top+16; top+=(u32)need; word(a-4)=n;
    return a;
}
#include "heap.inc"
#include "community.h"
#define CODZ_PUBLIC
#include "room.inc"
static const wchar_t *ping_text(void);
#include "graphics.inc"
#include "desktop_rooms.inc"
#include "files.inc"
#include "room_trial.inc"
#include "profile.inc"
#include "panel.inc"
#include "lan.inc"
#include "net.inc"
void start(unsigned char *memory,const char *file){
    if(strlen(file)>=sizeof datadir)exit(4);
    strcpy(datadir,file);char *end=strrchr(datadir,'\\');if(!end)exit(4);end[1]=0;
    preview=getenv("CODZ_TEST_CLOCK")?0:1;
    atexit(close_display);mem=memory;fixed=1;
    if(!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))SetProcessDPIAware();
    prepare_options();
    if(!preview&&getenv("CODZ_NO_AIM"))no_assist=atoi(getenv("CODZ_NO_AIM"))!=0;
    if(!preview&&getenv("CODZ_SHOW_FPS"))show_fps=atoi(getenv("CODZ_SHOW_FPS"))!=0;
    if(preview&&!launcher_start())exit(0);
    if(!preview&&getenv("CODZ_CUSTOM_MAP")){
        for(unsigned i=0;i<CUSTOM_COUNT;i++)
            if(!strcmp(getenv("CODZ_CUSTOM_MAP"),custom_catalog[i].id))custom_map=custom_catalog+i;
        if(!custom_map)custom_fail("Unknown custom map.");
    }
    if(preview&&!desktop_rooms&&!custom_map)hub_start();
    display_init();
    if(!preview&&getenv("CODZ_TEST_ROOM"))room_trial();
    if(!preview&&!custom_map&&getenv("CODZ_ONLINE")&&getenv("CODZ_TEST_ONLINE")&&!getenv("CODZ_LOOP")){
        int act=atoi(getenv("CODZ_TEST_ONLINE"));
        const char *map=getenv("CODZ_TEST_MAP"),*players=getenv("CODZ_TEST_COUNT");
        wchar_t target[64]={0};
        DWORD n=GetEnvironmentVariableW(L"CODZ_TEST_HOST",target,64);
        if(n>=64||!online_request(act,map?atoi(map):0,players?atoi(players):0,target))exit(19);
    }
    if(!preview&&getenv("CODZ_TEST_BROWSER")&&online_run.action==ON_QUICK){online_stop("browser");public_open(GetTickCount64());}
    if(getenv("CODZ_60"))rate=60;
    network_ready=room.active||(!custom_map&&(preview||getenv("CODZ_ONLINE")||getenv("CODZ_LOOP")));
    if(getenv("CODZ_FPS"))rate=atoi(getenv("CODZ_FPS"));
    if(getenv("CODZ_FOV"))fov=atoi(getenv("CODZ_FOV"));
    if(rate_index(rate)<0)rate=90;
    if(fov<70||fov>120)fov=110;
    if(network_ready){
        init_device();read_profile();
        network_ready=net_start();
        if(!network_ready)fprintf(stderr,"Winsock unavailable, offline mode\n");
    }
    FILE *f=fopen(file,"rb");
    if(!f){perror(file);exit(4);}
    unsigned char *img=malloc(3026624);
    if(!img||fread(img,1,3026624,f)!=3026624||fgetc(f)!=EOF)exit(4);
    fclose(f);
    u32 *hdr=(u32*)img;
    if(hdr[0]!=0xfeedface || hdr[1]!=12 || hdr[4]>128)exit(4);
    u32 off=28;
    for(u32 i=0;i<hdr[4];i++){
        if(off>3026624-56)exit(4);
        u32 *v=(u32*)(img+off);
        if(v[1]<8||v[1]>3026624-off)exit(4);
        if(v[0]==1&&v[6]&&v[9]){
            if(v[8]>3026624||v[9]>3026624-v[8]||v[9]>v[7])exit(4);
            memcpy(span(v[6],v[9]),img+v[8],v[9]);
        }
        off+=v[1];
    }
    free(img);
    if(room.active&&word(0x17f3b8)==0x282384){
        /* Fresh LAN profiles normally get Player%d from a time seed. Multiple
         * simultaneous boots can generate the same name and be rejected.
         * Use a format-safe label unique to the assigned seat. */
        char label[17];int n=0;
        for(int i=0;room.name[i]&&n<13;i++){
            wchar_t ch=room.name[i];
            label[n++]=(ch>32&&ch<127&&ch!='%')?(char)ch:'_';
        }
        label[n++]='-';label[n++]=(char)('1'+room.seat);label[n]=0;
        word(0x17f3b8)=copy_string(label);
    }
}
struct event {uint64_t when;u32 fn,arg;};
static struct event pending[64];
static uint64_t tick=1234567;
static uint64_t now(void){if(elapsed_origin)sync_time();return fixed?tick:GetTickCount64();}
static void pump(void){
    if(network_ready)network_pump();
    for(int i=0;i<64;i++)if(pending[i].fn&&pending[i].when<=now()){
        struct event e=pending[i];pending[i].fn=0;invoke(e.fn,0,e.arg,0,0);
    }
}
static u32 cb[128][4],count,buttons,mx,my;
static void pointer_event(unsigned button,u32 x,u32 y){
    static u32 data;
    if(!data)data=bytes(16);
    mx=x;my=y;word(data)=1;
    if(button==2){
        word(data+4)=x;word(data+8)=y;
    }else{
        buttons=button?3:4;
        word(data+4)=button;word(data+8)=x;word(data+12)=y;
    }
    for(int i=0;i<count;i++)if(cb[i][0]==0x2fe2c&&cb[i][1]==(button==2?3:2))
        invoke(cb[i][2],data,cb[i][3],0,0);
}
static void input(void){
    static u32 last=UINT32_MAX;
    if(last==frames)return;
    last=frames;buttons&=1;
    // Dismiss only the splash screen. The game owns navigation from here.
    if((!desktop_rooms||desktop_rooms->operation==ACCOUNT_EDIT)&&frames==120&&!touch_when&&!touch_count)tap_menu(frames,game_width/2,216);
    if(!preview&&!custom_map&&getenv("CODZ_CLICKS")){
        const char *seq=getenv("CODZ_CLICKS");unsigned f,x,y;
        while(seq&&sscanf(seq,"%u,%u,%u",&f,&x,&y)==3){
            if(frames==f)tap_menu(f,x,y);
            seq=strchr(seq,'/');if(seq)seq++;
        }
    }
    static int held;
    if(touch_when){
        if(!held&&frames>=touch_when){held=1;touch_when=frames;pointer_event(1,touch_x,touch_y);}
        else if(held&&frames>=touch_when+3){held=0;touch_when=0;pointer_event(0,touch_x,touch_y);}
        return;
    }
    if(!touch_count)return;
    MenuTouch step=touches[touch_first];
    touch_first=(touch_first+1)%64;--touch_count;
    pointer_event(step.button,step.x,step.y);
}
#include "controls.inc"
#include "trials.inc"
#include "pace.inc"
#include "account_client.inc"
#include "desktop_client.inc"
#include "sound.inc"
static int wakeup;
static uint64_t dispatch(u32 t,u32 *r){
    u32 a=r[0], b=r[1], d=r[2];
    if(t==0x2c45dc)return ask_input(a,b);
    if(t>=0x2c45c8&&t<0x2c45dc)return lan_call((t-0x2c45c8)/4,r);
    if(network_ready&&((t>=0x30b98&&t<=0x31a00)||t==0x20794||t==0x20ac0))return net_call(t,r);
    if(t>=0x24000&&t<0x2a000)return file_service(t,r);
    if(t==0x189b0||t==0x18638||t==0x18424)return decompress(t,r);
    if(t>=0x34778&&t<=0x35d70)return sound_service(t,r);
    if(t>=0x46000){
        if(desktop_rooms)return desktop_graphics(t,r);
        if(t==0x463cc&&fixed)step_clock();
        return graphics(t,r);
    }
    switch(t){

    case 0x2fdb8:return a==0||a==4?1:a==1?2:0;
    case 0x3a964:return a==0?1:UINT32_MAX;
    case 0x3a954:return 0;
    case 0x30c28:{
        unsigned v[4];char tail;
        if(sscanf(str(b),"%u.%u.%u.%u%c",v,v+1,v+2,v+3,&tail)!=4)return 1;
        for(int i=0;i<4;i++){if(v[i]>255)return 1;ACCESS(uint8_t,a+i)=v[i];}return 0;
    }
    case 0x30e20:return 0; // no network socket in offline builds
    case 0x20794:return 1;
    case 0x318d4:case 0x31800:case 0x31164:case 0x31a00:case 0x30ed8:case 0x31090:return 1;
    case 0x31464:case 0x312c4:return UINT32_MAX;
    case 0x30c0c:case 0x30bf0:return ((a&255)<<8)|((a>>8)&255);
    case 0x30bc4:case 0x30bec:return _byteswap_ulong(a);
    // 1.5.0 fallback for unsupported extension notices is MOV r0,#0; BX lr.
    case 0x1dea8:case 0x1deb0:return 0;
    case 0x1f2dc:wakeup=1;return 0;
    case 0x30c58:return 1; // offline
    case 0x1ece0:case 0x2bd38:case 0x2bae8:case 0x2ba58:case 0x1161c:return 0;
    case 0x2f7a8:input();pump();sound_pump();return 0;
    case 0x2f838:return a?0:buttons;
    case 0x2f874:return my;
    case 0x2f8c0:return mx;
    case 0x3ac5c:for(int i=0;i<64;i++)if(!pending[i].fn){pending[i]=(struct event){now()+a,b,d};return 0;}return 1;
    case 0x3aaf4:for(int i=0;i<64;i++)if(pending[i].fn==a&&pending[i].arg==b){pending[i].fn=0;return 0;}return 1;
    case 0x1f068:
        if(elapsed_origin){
            if(network_ready&&a&&a<5000){
                uint64_t end=now()+a;wakeup=0;
                do {pump();if(now()>=end||reason||wakeup)break;Sleep(1);}while(1);
            }else {pump();SwitchToThread();}
            return now();
        }
        if(fixed)tick+=a&&a<5000?a:1;else if(a&&a<5000)Sleep(a);pump();return now();
    case 0x1fd7c:
        return copy_string(a==0?"iPhone":a==2?"iPhone3,1":a==8?"ARMv7":a==13?"4.2":a==20?"en_US":a==25?(network_ready?pc_id:"Win64OfflineTest"):"");
    case 0x2ab4c:return 10;
    case 0x21c98:
        if(network_ready&&b&&d==20&&!strcmp(str(a),"s3eExtZeroConf")){
            for(int i=0;i<5;i++)word(b+i*4)=0x2c45c8+i*4;
            return 0;
        }
        if(b&&d==4&&!strcmp(str(a),"s3eOSReadString")){word(b)=0x2c45dc;return 0;}
        fprintf(stderr,"Optional service %s size=%u\n",str(a),d);return 1;
    case 0x2e718: return a&&(!word(a)||!word(a+4)||!word(a+8));
    case 0x2ed9c: return alloc_game(a);
    case 0x2f16c: return resize(a,b?b:1);
    case 0x2e098: release_game(a);return 0;
    case 0x3a974: return fixed&&!network_ready?1797033600000ULL:(uint64_t)time(NULL)*1000;
    case 0x3ae20: return now();
    case 0x19b10: return config_get(str(a),str(b),span(d,128));
    case 0x19cb0: {
        char s[128];if(config_get(str(a),str(b),s))return 1;
        return config_number(s,0,span(d,4));
    }
    case 0x2e4b8: return a==0?heap:a==3?0:128*1024*1024;
    case 0x2e9cc: return a>=8;
    case 0x2e20c: if(!a&&b<8){heap=b;return 0;}return 1;
    case 0x170fc: case 0x17138: case 0x17174: case 0x171b0: case 0x171ec: case 0x45b54: case 0x2fe2c:{

        if(!b||count==128)return 1;
        cb[count][0]=t;memcpy(cb[count++]+1,r,12);return 0;
    }
    case 0x398bc:
        switch(a){case 0:case 4:case 12:return game_width;case 1:case 5:case 13:return 320;
            case 2:return game_width*4;case 3:return fmt;case 10:return 1;default:return 0;}
    case 0x39c3c: if(!pixels)pixels=bytes(game_width*320*4);return pixels;
    case 0x39c6c: fmt=a;return 0;
    case 0x1ed28: return a==0?3:a==10?0x41901:a==19?0x40300:UINT32_MAX;
    case 0x2aafc: return a==0?0x101:a==1?0x103:UINT32_MAX;
    case 0x1e068: if(!network_ready)fprintf(stderr,"Engine error %s\n",str(b));break;
    }
    reason=t;return 0;
}
int service(u32 target,u32 *r){
    calls++;
    if(!network_ready&&(target>=0x60000 || ++seen[target/4]<=3))
        fprintf(stderr,"HOST %05x lr=%08x args=%08x %08x %08x %08x\n",target,r[14],r[0],r[1],r[2],r[3]);
    uint64_t out=dispatch(target,r);
    if(reason){fprintf(stderr,"STOP %05x lr=%08x after %u host calls\n",target,r[14],calls);return 1;}
    r[0]=(u32)out;r[1]=(u32)(out>>32);return 0;
}


int restart_requested(void){return should_restart&&preview;}

static void suspend_sound(int enable){if(wave){if(enable)waveOutPause(wave);else waveOutRestart(wave);}}
