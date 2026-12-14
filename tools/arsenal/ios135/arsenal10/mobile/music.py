from __main__ import v,read,put,sub
def audio(d,big):
    f=d/('sound.inc' if big else 'audio.c')
    t=read(f)
    s=read(v/'stereo.inc')
    s=s[:s.index('static void ar_speaker(')]+r'''
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <stdatomic.h>
extern _Atomic int ar_index;
extern int ar_current_hash(void),ar_count_loaded(void);
extern u32 ar_read(u32 addr);
extern int ar_speaker_info(u32 sp,u32* actor,u32* item,u32* ammo);
static int slots[N_CH];
static void ar_speaker(int i,u32 sp){
    ArSpeaker *p=&ar_speakers[i];*p=(ArSpeaker){0};
    slots[i]=ar_speaker_info(sp,&p->actor,&p->item,&p->ammo);
}
static int ar_lookup(u32 hash){
    for(int j=0;j<AR_TOTAL;j++)if(ar_sounds[j].hash==hash)return j;
    return -1;
}
static void ar_init_audio(void){
    int fd=open("arsenal.pcm",O_RDONLY|O_CLOEXEC);
    if(fd<0)return;
    struct stat st;
    if(!fstat(fd,&st)&&st.st_size==AR_BANK_SIZE){
        void *data=mmap(NULL,AR_BANK_SIZE,PROT_READ,MAP_PRIVATE,fd,0);
        if(data!=MAP_FAILED)ar_pcm=data;
    }
    close(fd);
}
'''+s[s.index('static int ar_output('):]
    s=s[:s.index('    if(!ar_pcm||!custom_started')]+r'''    ArSpeaker peer=ar_speakers[i];
    ar_speakers[i]=(ArSpeaker){0};
    if(!ar_pcm||!v->user||ar_read((u32)v->user)!=0x002ab334u)return;
    u32 key=ar_read((u32)v->user+4);
    if(peer.actor&&peer.item&&ar_lookup(peer.item)>=0)key=0x52a8a7e2u;
    int marker=-1;
    for(int j=0;j<9;j++)if(key==ar_keys[j])marker=j;
    if(marker<0&&key!=0x52a8a7e2u)return;
    int owner=ar_lookup(peer.actor?peer.item:(u32)ar_current_hash());
    if(owner<0||owner>=AR_TOTAL){
        if(marker>=0&&v->pcm){v->pcm[0]=0;v->count=1;}
        return;
    }
    const ArSounds *snd=ar_sounds+owner;
    if(!snd->variants)return;
'''+s[s.index('    ArClip c={0};'):]
    s=s[:s.index('            int slot=0;')]+'            int slot=slots[i];\n'+s[s.index('            uint64_t last=rotary'):]
    s=s.replace('peer.ammo:ar_loaded','peer.ammo:ar_count_loaded()').replace('#include "audio_bank.h"',read(v/'audio_bank.h'))
    s='#define AR_TOTAL 60\n'+s+'\n#undef AR_TOTAL\n'
    s=s.replace('// Private One Window mixer extension. Samples live in a read-only PE resource.','// Private One Window mixer extension. The verified stereo bank is mapped read-only.')
    if big:
        t=sub(t,'static void sound_init(void){',s+'\nstatic void sound_init(void){')
        t=sub(t,'    sound_ready=1;','    sound_ready=1;ar_init_audio();')
        t=sub(t,'v->initial=v->rate;v->pos=0;','v->initial=v->rate;v->pos=0;ar_route(i,v);')
        t=sub(t,'        int acc=0;','        int acc=0,left=0,right=0;')
        t=sub(t,'            int value=v->pcm[n];','            if(ar_streams[i].data){ar_mix(i,v,n,&left,&right);continue;}\n            int value=v->pcm[n];')
        t=sub(t,'        out[2*f]=out[2*f+1]=(int16_t)acc;',r'''        out[2*f]=ar_output(acc+left*(int)master/256);
        out[2*f+1]=ar_output(acc+right*(int)master/256);''')
        t=sub(t,'if(!voices[i].playing)return (u32)i;','if(!voices[i].playing){ar_speaker(i,r[13]);return (u32)i;}')
    else:
        s='typedef uint32_t u32;\ntypedef struct sound_channel Voice;\nenum{N_CH=CHANNELS,HZ=48000};\n'+s
        s=s.replace('v->pos','v->position').replace('v->initial','v->decoded_rate').replace('v->count','v->length').replace('v->done=1','v->position=v->length').replace('mixed','mixed_frames')
        t=sub(t,'static aaudio_data_callback_result_t mix(',s+'\nstatic aaudio_data_callback_result_t mix(')
        t=sub(t,'initialized=1;','initialized=1;ar_init_audio();')
        t=sub(t,'        int value=0;','        int value=0,left=0,right=0;')
        t=sub(t,'            int sample=c->pcm[index];','            if(ar_streams[i].data){ar_mix(i,c,index,&left,&right);continue;}\n            int sample=c->pcm[index];')
        t=sub(t,'out[f*2]=out[f*2+1]=value;','out[f*2]=ar_output(value+left*master/256);out[f*2+1]=ar_output(value+right*master/256);')
        t=sub(t,'if(!channels[i].playing){pthread_mutex_unlock(&lock);return i;}','if(!channels[i].playing){ar_speaker(i,(u32)(r+14));pthread_mutex_unlock(&lock);return i;}')
        t=sub(t,'c->generated=!!c->callback[1].function;c->decoded_rate=c->rate;','c->generated=!!c->callback[1].function;c->decoded_rate=c->rate;ar_route(index,c);')
        t=sub(t,'c->source_length=info[3];c->decoded_rate=c->rate;','c->source_length=info[3];c->decoded_rate=c->rate;ar_route(i,c);')
    put(f,t.replace('if(pick>=previous[owner])','if((unsigned)pick>=previous[owner])').replace('if(j==i||prev->owner','if((u32)j==i||prev->owner'))
