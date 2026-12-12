#include "native.h"
#include "motion.h"
#include <windows.h>
#include "session_config.h"
#include "session_guard.h"
static Block lookup[0x2c45e0];
static uint64_t count;
static FILE *trace;
static u32 buffer[65536],pos;
static Arm32Ctx state;

#ifdef SCOUT
#include "scout.inc"
#endif
static void extension(Arm32Ctx *c){
    u32 ret=c->r[14];
    service(c->r[15],c->r);
    c->r[15]=ret;
}
/* Shared acquire/retain return of CAutoAim in 1.5.0. Let the original
 * epilogue restore the caller before filtering its returned target. */
u32 filter_aim_target(u32 component,u32 selected);
static Block aim_return;
static void aim_result(Arm32Ctx *c){
    u32 component=c->r[4];
    aim_return(c);
    c->r[0]=filter_aim_target(component,c->r[0]);
}
/* Only the ADS branch of 0x131240 passes here. R2 holds the game's
 * per-item FOV target before the normal transition is scheduled. */
u32 local_ads_fov(u32 player,u32 angle);
static Block ads_transition;
static void scale_ads(Arm32Ctx *c){
    c->r[2]=local_ads_fov(c->r[4],c->r[2]);
    ads_transition(c);
}
/* Only the local eye transform on the stack, before visibility and projection. */
int solo_camera_y(u32 player);
static Block camera_position;
static void camera_motion(Arm32Ctx *c){
    word(c->r[13]+0x98)+=(u32)solo_camera_y(c->r[4]);
    camera_position(c);
}
/* The 1.5.0 local use handler reads InteractTime in co-op only.
 * Adjust this one return value, keeping all other calls and the actual
 * repair, revive and animation clocks under game control. */
u32 local_interact_time(u32 player,u32 duration);
static Block game_interact_time;
static void interaction_delay(Arm32Ctx *c){
    u32 player=c->r[0],caller=c->r[14];
    game_interact_time(c);
    if(caller==0x130b68)c->r[0]=local_interact_time(player,c->r[0]);
}
static void scaled(Arm32Ctx *c){
    u32 ret=c->r[14],value=word(c->r[0]+16);
    int result=(int)(value*invoke(0x10d038,0,0,0,0))>>12;
    if(ret==0x207d0c&&result>0){
        u32 clock=word(0xa15088),delta=clock?word(clock+28):0;
        unsigned step=pose_input_step(c->r[0],delta);
        if(step&&step<=200)result=(int)(((int64_t)result*step+11)/22);
    }
    c->r[0]=result;c->r[15]=ret;
}
void codz_public_result(u32 command);
int codz_public_stop_host(u32 command);
static Block game_results,game_create;
static void public_results(Arm32Ctx *c){
    codz_public_result(c->r[0]);game_results(c);
}
static void public_create(Arm32Ctx *c){
    if(codz_public_stop_host(c->r[0]))c->r[15]=c->r[14];
    else game_create(c);
}
static Block game_flag,game_draw,game_lobby,game_stride,game_clip,game_timer;
/* A guest cannot predict a manual start. Fall through to the native
 * waiting screen when the displayed countdown would reach zero. */
static void guest_timer(Arm32Ctx *c){
    u32 front=c->r[5];
    if(word(front+8)==6&&(int32_t)word(front+20)<1000){c->r[15]=0x1f14ac;return;}
    game_timer(c);
}
u32 codz_pose_time(u32 animator,u32 tick);
static void pose_clip(Arm32Ctx *c){
    static int trace_clip=-1;
    if(trace_clip<0)trace_clip=getenv("CODZ_TEST_CLIP")!=NULL;
    u32 tick=c->r[0];
    c->r[0]=codz_pose_time(c->r[4],tick);
    if(trace_clip&&c->r[0]!=tick)fprintf(stderr,"CLIP %x %x %u %u\n",c->r[4],word(c->r[4]),tick,c->r[0]);
    game_clip(c);
}
int codz_pose_at_rest(u32 player,int idle);
static void pose_stride(Arm32Ctx *c){
    c->r[0]=codz_pose_at_rest(c->r[5],c->r[0]);
    game_stride(c);
}
u32 codz_lobby_begin(u32 front);
void codz_lobby_end(u32 context);
int codz_pose_receive(u32 cmd);
int codz_pose_begin(u32 entity);
void codz_pose_end(void);
static void execute(void);
static void host_lobby(Arm32Ctx *c){
    u32 context=codz_lobby_begin(c->r[0]);
    if(!context){game_lobby(c);return;}
    u32 ret=c->r[14];
    c->r[14]=FINISH;
    game_lobby(c);
    execute();
    codz_lobby_end(context);
    c->r[15]=ret;
}
static void pose_flag(Arm32Ctx *c){
    if(!codz_pose_receive(c->r[0])){game_flag(c);return;}
    c->r[0]=1;c->r[15]=c->r[14];
}
static void pose_render(Arm32Ctx *c){
    if(!codz_pose_begin(c->r[1])){game_draw(c);return;}
    u32 ret=c->r[14];
    c->r[14]=FINISH;
    game_draw(c);
    execute();
    codz_pose_end();
    c->r[15]=ret;
}
static void execute(void){
    u32 last=0;
    while(!reason&&state.r[15]!=FINISH){
        current=state.r[15];
        if(trace){buffer[pos++]=current;if(pos==65536){fwrite(buffer,4,pos,trace);pos=0;}}
        ++count;
#ifdef SCOUT
        if(current>=ENTRY&&current<0x2c45e0&&!lookup[current]){scout();last=current;continue;}
#endif
        if(current>=0x2c45e0||!lookup[current]){
            fprintf(stderr,"Uncompiled target %08x from %08x lr=%08x\n",current,last,state.r[14]);exit(2);
        }
        lookup[current](&state);
        last=current;
    }
}
u32 invoke(u32 pc,u32 a,u32 b,u32 d,u32 e){
    if(reason)return 0;
    u32 prev=current;
    Arm32Ctx save=state;
    state.r[15]=pc;state.r[14]=FINISH;
    state.r[0]=a;state.r[1]=b;state.r[2]=d;state.r[3]=e;
    execute();
    u32 result=state.r[0];
    current=prev;state=save;return result;
}
/* The original local footstep call takes a fifth zero argument on the
 * ARM stack. Reserve an aligned outgoing argument area for this call. */
void play_landing_clip(u32 manager,u32 clip){
    u32 sp=state.r[13];
    if(sp<0x1010||sp>MEM_SIZE||!lookup[0x1686ec])return;
    state.r[13]=sp-8;
    word(sp-8)=0;
    invoke(0x1686ec,manager,clip,0,0);
    state.r[13]=sp;
}
int restart_requested(void);
int browser_arguments(int argc,char **argv);
int main(int argc,char **argv){
    if(!browser_arguments(argc,argv))return 4;
    if(!getenv("CODZ_TEST_CLOCK"))freopen("NUL","w",stderr);
    trace=NULL;
    unsigned char *ram=calloc(1,MEM_SIZE);
    if(!ram)return 5;
    HMODULE library=open_session();
    if(!library)return 7;
    typedef unsigned (*Bind)(Block*,unsigned char*,int (*)(u32,u32*));
    Bind bind=(Bind)GetProcAddress(library,"ZedBind");
    if(!bind||bind(lookup,ram,service)!=1)return 7;
    start(ram,"data\\kiwi.decoded");
    game_clip=lookup[0x112db8];
    if(!game_clip)return 2;
    lookup[0x112db8]=pose_clip;
    game_stride=lookup[0x1a1b08];
    if(!game_stride){fprintf(stderr,"Missing remote stride callback\n");return 2;}
    lookup[0x1a1b08]=pose_stride;
    game_timer=lookup[0x1f1468];
    if(!game_timer||!lookup[0x1f14ac])return 2;
    lookup[0x1f1468]=guest_timer;
    game_lobby=lookup[0x1f0db0];
    if(!game_lobby)return 2;
    lookup[0x1f0db0]=host_lobby;
    game_flag=lookup[0x1d4004];game_draw=lookup[0x19c4a4];
    if(!game_flag||!game_draw){fprintf(stderr,"Missing remote pose callbacks\n");return 2;}
    lookup[0x1d4004]=pose_flag;lookup[0x19c4a4]=pose_render;
    game_results=lookup[0x1bb378];game_create=lookup[0x1c89f4];
    if(!game_results||!game_create){fprintf(stderr,"Missing Online callbacks\n");return 2;}
    lookup[0x1bb378]=public_results;lookup[0x1c89f4]=public_create;
    camera_position=lookup[0x13014c];
    if(!camera_position){fprintf(stderr,"Missing camera block\n");return 2;}
    lookup[0x13014c]=camera_motion;
    lookup[0x10d100]=scaled;
    game_interact_time=lookup[0x2385f4];
    if(game_interact_time)lookup[0x2385f4]=interaction_delay;
    aim_return=lookup[0x211720];
    if(!aim_return){fprintf(stderr,"Missing CAutoAim return block\n");return 2;}
    lookup[0x211720]=aim_result;
    ads_transition=lookup[0x131290];
    if(!ads_transition){fprintf(stderr,"Missing ADS transition block\n");return 2;}
    lookup[0x131290]=scale_ads;
    for(u32 p=0x2c45c8;p<=0x2c45dc;p+=4)lookup[p]=extension;
    state.r[13]=STACK;state.r[14]=FINISH;state.r[15]=ENTRY;
    execute();
    if(trace){fwrite(buffer,4,pos,trace);fclose(trace);}
    printf("CODZ Win64 | %llu block visits | %u host calls | stopped at %05x\n",count,calls,reason);
    if(restart_requested()){
        wchar_t exe[4096];STARTUPINFOW si={.cb=sizeof(si)};PROCESS_INFORMATION pi;
        if(GetModuleFileNameW(NULL,exe,4096)&&CreateProcessW(exe,NULL,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi)){
            CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        }
    }
    free(ram);
    return reason==0x463cc?0:3;
}
