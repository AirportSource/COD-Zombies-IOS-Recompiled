// Private One Window mixer extension. Samples live in a read-only PE resource.
// Each sidecar is attached to a real S3E voice and follows its lifetime.
typedef struct {u32 start,count;} ArClip;
typedef struct {u32 hash,variants,rotary;ArClip shot[5],reload[4],dry,last,intro[2],end[2],equip[2],repeat[4];} ArSounds;
#include "audio_bank.h"
typedef struct {
    const int16_t *data;
    int owner,kind,fade;
    u32 actor;
} ArStream;
static ArStream ar_streams[N_CH];
static const int16_t *ar_pcm;
static int ar_dry_request;
// BOZ A/V v8. At channel acquisition the 1.5.0 remote playback path
// saves the remote controller and equipped resource in its caller frame.
// Bind once per channel. Subsequent callbacks can outlive the animation.
typedef struct {u32 actor,item,ammo;} ArSpeaker;
static ArSpeaker ar_speakers[N_CH];
static void ar_speaker(int i,u32 sp){
    ar_speakers[i]=(ArSpeaker){0};
    if((!ar_online&&(!ar_room()||!room.complete))||!layout_ptr(sp,192)||rd(sp+47*4)!=0x1a0838)return;
    u32 player=rd(sp+42*4),item=rd(sp+43*4),entity=rd(player+0x118);
    ar_speakers[i].actor=UINT32_MAX;
    if(!pose_remote_player(entity)||rd(entity+0x98)!=player||rd(item)!=0x2b515c)return;
    u32 inv=rd(entity+0xac);
    if(rd(inv)!=0x2a268c||rd(inv+0x14)!=item)return;
    ar_speakers[i]=(ArSpeaker){entity,rd(item+4),rd(inv+0x18)};
}
static void ar_click(u32 player){
    if(!ar_pcm||!sound_on||!master||!custom_started||!ar_lane()||!mule.visible||
        ar_index<0||ar_index>=AR_TOTAL||!ar_sounds[ar_index].dry.count)return;
    u32 inv=mule.inventory;
    if(!layout_ptr(inv,0x2c)||rd(inv+0x18)||rd(inv+0x1c))return;
    // No native dry-fire event is emitted in this build. Request an effects
    // channel via the same synchronous player sound call used for landings.
    // Only the temporary decoded voice is redirected, never the game bank.
    u32 mgr=rd(0xa1a568),bank=rd(player+0x120),n=rd(player+0x124);
    if(rd(mgr)!=0x2a8bcc||!ACCESS(uint8_t,mgr+0x49)||!n||n>32||
       !layout_ptr(bank,n*4)||rd(player)!=0x2a4c98)return;
    u32 clip=rd(bank);
    if(rd(clip)!=0x2ab3ec)return;
    ar_dry_request=1;
    play_landing_clip(mgr,clip);
    ar_dry_request=0;
}
static void ar_init_audio(void){
    HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(6101),MAKEINTRESOURCEW(10));
    if(!res||SizeofResource(NULL,res)!=AR_BANK_SIZE)return;
    HGLOBAL mem=LoadResource(NULL,res);
    ar_pcm=mem?(const int16_t*)LockResource(mem):NULL;
}
static int ar_output(int v){
    if(v>32767)return 32767;
    if(v< -32768)return -32768;
    return v;
}
static void ar_route(u32 i,Voice *v){
    ArStream *stream=ar_streams+i;
    *stream=(ArStream){0};
    if(!ar_pcm||!custom_started||!ar_lane()||!v->user||
       !layout_ptr(v->user,32)||word(v->user)!=0x002ab334u)return;
    u32 key=word(v->user+4);
    ArSpeaker peer=ar_speakers[i];
    ar_speakers[i]=(ArSpeaker){0};
    if(peer.actor&&peer.item&&ar_lookup(peer.item)>=0)key=0x52a8a7e2u;
    int marker=-1;
    for(int j=0;j<9;j++)if(key==ar_keys[j])marker=j;
    if(marker<0&&!ar_dry_request&&key!=0x52a8a7e2u)return;
    // The native draw event can run before the next input poll.
    int owner=ar_index;
    u32 inv=mule.inventory;
    if(layout_ptr(inv,0x2c)){
        u32 item=rd(inv+0x14);
        if(layout_ptr(item,8))owner=ar_lookup(rd(item+4));
    }
    if(peer.actor){
        if(!peer.item||key!=0x52a8a7e2u)return;
        owner=ar_lookup(peer.item);
    }
    if((!peer.actor&&!mule.visible)||owner<0||owner>=AR_TOTAL){
        if(marker>=0){v->pcm[0]=0;v->count=1;}
        return;
    }
    const ArSounds *snd=&ar_sounds[owner];
    if(!snd->variants||snd->hash!=ar_list[owner].hash)return;
    ArClip c={0};
    int kind=0,pick=0;
    if(ar_dry_request){
        c=snd->dry;kind=4;
    }else if(key==0x52a8a7e2u){
        kind=1;
        if(snd->rotary){
            static uint64_t rotary[4];
            int slot=0;
            for(int j=0;j<3;j++)if(peer.actor&&remote.slot[j].entity==peer.actor)slot=j+1;
            uint64_t last=rotary[slot];
            pick=last&&mixed>=last&&mixed-last<HZ/5;
            rotary[slot]=mixed;
        }else if(snd->last.count&&(peer.actor?peer.ammo:ar_loaded)==1){
            pick=5;
        }else if(snd->variants>1){
            // Keep the game's own random stream untouched.
            static uint32_t seed=0xe85c23d9;
            static unsigned previous[AR_TOTAL];
            seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
            pick=seed%(snd->variants-1);
            if(pick>=previous[owner])pick++;
            previous[owner]=pick;
        }
        c=pick==5?snd->last:snd->shot[pick];
    }else if(marker==8){
        static unsigned char drawn[AR_TOTAL];
        kind=3;pick=!drawn[owner];drawn[owner]=1;
        c=snd->equip[pick];
    }else if(marker>=6){
        kind=6;pick=marker-6;c=snd->end[pick];
    }else if(marker>=4){
        kind=5;pick=marker-4;c=snd->intro[pick];
    }else{
        kind=2;pick=marker;c=snd->reload[pick];
        if(snd->repeat[0].count){
            static unsigned phase[AR_TOTAL];
            int variant=phase[owner]++%4;
            if(variant<2){pick=(marker&2)+variant;c=snd->reload[pick];}
            else{pick=4+(marker&2)+variant-2;c=snd->repeat[pick-4];}
        }
    }
    if(!c.count||c.start>=AR_BANK_SIZE/4||c.count>AR_BANK_SIZE/4-c.start){
        if(marker>=0){v->pcm[0]=0;v->count=1;}
        return;
    }
    for(int j=0;j<N_CH;j++){
        ArStream *prev=&ar_streams[j];
        if(j==i||prev->owner!=owner||prev->actor!=peer.actor||prev->fade||!prev->data)continue;
        if((prev->kind!=1&&kind!=4)||(snd->rotary&&kind==1))prev->fade=480;
    }
    stream->data=ar_pcm+c.start*2;
    stream->owner=owner;
    stream->actor=peer.actor;
    stream->kind=kind;
    v->count=c.count;
    v->generated=1;
    v->initial=v->rate?v->rate:HZ;
#ifdef AR_AUDIO_TEST
    if(ar_room()||ar_online)fprintf(stderr,"SOURCE %d %s %d %d\n",ar_frame,peer.actor?"peer":"self",owner,kind);
    fprintf(stderr,"AUDIO %d %d %d %d %u %llu %u %u\n",ar_frame,owner,kind,pick,v->count,(unsigned long long)mixed,v->volume,i);
#endif
}
static void ar_mix(u32 i,Voice *v,u32 n,int *left,int *right){
    ArStream *s=ar_streams+i;
    if(s->kind!=1&&s->owner!=ar_index&&!s->fade)s->fade=480;
    int gain=(int)v->volume;
    if(s->fade){
        gain=gain*s->fade/480;
        if(!--s->fade)v->done=1;
    }
    const int16_t *p=s->data+2*n;
    int l=p[0],r=p[1];
    if(s->actor)gain=gain*3/5;
    if(n+1<v->count&&v->pos!=n){
        l+=(int)((p[2]-l)*(v->pos-n));
        r+=(int)((p[3]-r)*(v->pos-n));
    }
    *left+=l*gain/256;*right+=r*gain/256;
    v->pos+=(double)v->rate/v->initial;
}
