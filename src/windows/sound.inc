/* WinMM backend for S3E. Channel semantics and generator ABI adapted from the local
   NativeARM32 audio.c and cod-boz-port. See third_party/LICENSE-cod-boz-port.txt. */
enum { N_CH=16, SAMPLES=480, PAGES=6, HZ=48000 };
typedef struct {u32 fn,arg;} Callback;
typedef struct {
    int16_t *pcm;
    u32 count,source,repeat,loop,rate,initial,scale,user,volume;
    int playing,paused,done,decoding,generated;
    double pos;
    Callback cb[4];
} Voice;
static Voice voices[N_CH];
static HWAVEOUT wave;
static WAVEHDR pages[PAGES];
static int16_t samples[PAGES][SAMPLES*2];
static u32 master=256,hz=22050,page,plays,peak;
static int sound_on,sound_ready,landing_request;
void play_landing_clip(u32 manager,u32 clip);
/* Use an imported footstep through the original effects manager. The
 * landing never needs movement input and does not advance the walk cycle. */
static void landing_sound(u32 player){
    u32 mgr=rd(0xa1a568),bank=rd(player+0x120),n=rd(player+0x124);
    if(!sound_on||!master||rd(mgr)!=0x2a8bcc||!ACCESS(uint8_t,mgr+0x49)||
       !n||n>32||!layout_ptr(bank,n*4)||rd(player)!=0x2a4c98)return;
    u32 clip=rd(bank+4*(rd(player+0x11c)%n));
    if(rd(clip)!=0x2ab3ec)return;
    landing_request=1;
    play_landing_clip(mgr,clip);
    landing_request=0;
}
/* Work on this voice's decoded copy only. A second boot lands 34 ms
 * later over a short low-frequency impact. The game still owns volume,
 * channel priority, muting and pause. */
static void weight_landing(int16_t *pcm,u32 n,unsigned rate){
    if(rate<8000||rate>192000||!n)return;
    unsigned gap=rate*34/1000;
    for(u32 i=n;i-- >0;){
        float v=pcm[i]+(i>=gap ? .52f*pcm[i-gap] : 0.f);
        if(i<rate/6){
            float t=(float)i/rate;
            float body=(1.f-6.f*t);
            v+=11000.f*body*body*body*sinf(6.2831853f*t*(101.f-170.f*t));
        }
        /* Leave a soft knee for coincident transients. */
        float excess=fabsf(v)-24576.f;
        if(excess>0)v=copysignf(24576.f+8191.f*excess/(8191.f+excess),v);
        pcm[i]=(int16_t)v;
    }
}
static uint64_t mixed;
static void sound_close(void){
    if(wave){
        waveOutReset(wave);
        for(int i=0;i<PAGES;i++)waveOutUnprepareHeader(wave,pages+i,sizeof(WAVEHDR));
        waveOutClose(wave);wave=NULL;
    }
    for(int i=0;i<N_CH;i++){free(voices[i].pcm);voices[i].pcm=NULL;}
    fprintf(stderr,"MIX %u play requests, %llu samples, peak %u\n",plays,mixed,peak);
}
static void sound_init(void){
    if(sound_ready)return;
    sound_ready=1;
    for(int i=0;i<N_CH;i++){
        voices[i].rate=hz;voices[i].volume=256;voices[i].scale=65536;
    }
    atexit(sound_close);
    if(desktop_rooms||getenv("CODZ_MUTE"))return;
    if(!preview&&!getenv("CODZ_WAVETEST")){sound_on=1;return;}
    WAVEFORMATEX fmt={WAVE_FORMAT_PCM,2,HZ,HZ*4,4,16,0};
    MMRESULT e=waveOutOpen(&wave,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL);
    if(e){fprintf(stderr,"WaveOut unavailable %u\n",e);wave=NULL;return;}
    for(int i=0;i<PAGES;i++){
        pages[i].lpData=(LPSTR)samples[i];
        pages[i].dwBufferLength=sizeof(samples[i]);
        if(waveOutPrepareHeader(wave,&pages[i],sizeof(WAVEHDR)))return;
    }
    sound_on=1;fprintf(stderr,"WaveOut stereo %d Hz\n",HZ);
}
static int sound_call(Callback cb,u32 args){return cb.fn?(int)invoke(cb.fn,args,cb.arg,0,0):0;}
static int decode_voice(u32 i,u32 src,u32 len){
    if(!src||!len||len>8388608)return 0;
    Voice *v=voices+i;
    u32 n=0;
    int16_t *pcm=NULL;
    if(!v->cb[1].fn){
        pcm=malloc(len*2);if(!pcm)return 0;
        memcpy(pcm,span(src,2ull*len),2*len);n=len;
    }else{
        u32 scratch=alloc_game(8192+32),buf=scratch+32,cap=0;
        while(!reason&&n<16777216){
            u32 args[8]={i,buf,4096,0,src,len,0,0};
            memcpy(span(scratch,32),args,32);v->decoding=1;
            int k=sound_call(v->cb[1],scratch);
            v->decoding=0;
            u32 end=word(scratch+28);
            if(k<0||k>4096||(!k&&!end)){fprintf(stderr,"Invalid S3E audio count %d\n",k);n=0;break;}
            if(n+(u32)k>cap){
                cap=cap?cap*2:4096;
                int16_t *more=realloc(pcm,cap*2);if(!more){n=0;break;}pcm=more;
            }
            if(k)memcpy(pcm+n,span(buf,2*k),2*k);
            n+=k;if(end)break;
        }
        release_game(scratch);
        if(!n){free(pcm);return 0;}
    }
    free(v->pcm);v->pcm=pcm;v->source=len;v->count=n;v->generated=!!v->cb[1].fn;
    v->initial=v->rate;v->pos=0;
    if(landing_request)weight_landing(pcm,n,v->generated?HZ:v->rate);
    return 1;
}
static void finish_voice(u32 i,int stop){
    Voice *v=voices+i;
    if(!v->playing&&!v->done)return;
    u32 info=alloc_game(16);
    if(!stop&&v->repeat)v->repeat--;
    word(info)=i;word(info+4)=v->repeat;word(info+8)=0;word(info+12)=v->source;
    v->done=0;
    int again=!stop&&sound_call(v->cb[0],info);
    if(again&&word(info+8))again=decode_voice(i,word(info+8),word(info+12));
    v->pos=0;v->playing=again;
    if(!again){free(v->pcm);v->pcm=NULL;v->count=0;sound_call(v->cb[2],info);}
    release_game(info);
}
static void mix_page(int16_t *out,unsigned frames_to_mix){
    for(u32 f=0;f<frames_to_mix;f++){
        int acc=0;
        for(int i=0;i<N_CH;i++){
            Voice *v=voices+i;
            if(!v->playing||v->paused||v->done||!v->count)continue;
            if(v->pos>=v->count){
                if(v->cb[0].fn||v->repeat==1){v->done=1;continue;}
                if(v->repeat)v->repeat--;
                v->pos=v->loop<v->count?v->loop:0;
            }
            u32 n=(u32)v->pos;
            int value=v->pcm[n];
            if(n+1<v->count)value+=(int)((v->pcm[n+1]-value)*(v->pos-n));
            acc+=value*(int)v->volume/256;
            v->pos+=(double)v->rate/(v->generated&&v->initial?v->initial:HZ);
        }
        acc=acc*(int)master/256;if(acc>32767)acc=32767;if(acc< -32768)acc=-32768;
        if(abs(acc)>peak)peak=abs(acc);
        out[2*f]=out[2*f+1]=(int16_t)acc;
    }
    mixed+=frames_to_mix;
}
static void sound_pump(void){
    if(!sound_on)return;
    for(u32 i=0;i<N_CH;i++)if(voices[i].done)finish_voice(i,0);
    if(!wave){
        static uint64_t last;
        u32 count=(u32)(tick-last)*48;last=tick;if(count>4800)count=4800;
        while(count){u32 n=count>SAMPLES?SAMPLES:count;mix_page(samples[0],n);count-=n;}
        return;
    }
    for(int k=0;k<PAGES;k++){
        WAVEHDR *hdr=&pages[page];
        if(hdr->dwFlags&WHDR_INQUEUE)break;
        mix_page(samples[page],SAMPLES);
        if(!preview)memset(samples[page],0,sizeof(samples[page]));
        if(waveOutWrite(wave,hdr,sizeof(*hdr)))break;
        page=(page+1)%PAGES;
    }
}
static u32 sound_service(u32 service_id,u32 *r){
    sound_init();
    u32 a=r[0],b=r[1],d=r[2];
    Voice *v=a<N_CH?voices+a:NULL;
    switch(service_id){
    case 0x34a20:
        switch(a){
        case 0:return master;case 1:return HZ;case 2:return hz;case 3:return sound_on?N_CH:0;
        case 4:{u32 mask=0;for(int i=0;i<N_CH;i++)if(voices[i].playing)mask|=1u<<i;return mask;}
        case 5:return sound_on;case 6:return 256;case 7:return 0;default:return UINT32_MAX;
        }
    case 0x34928:if(a==0)master=b>256?256:b;else if(a==2)hz=b;else return 1;return 0;
    case 0x348ec:if(sound_on)for(int i=0;i<N_CH;i++)if(!voices[i].playing)return i;return UINT32_MAX;
    case 0x35a14:if(!v||b>=3||!d)return 1;v->cb[b]=(Callback){d,r[3]};return 0;
    case 0x35834:
        if(a==UINT32_MAX){for(int i=0;i<N_CH;i++)memset(voices[i].cb,0,sizeof(voices[i].cb));}
        else if(v&&b==UINT32_MAX)memset(v->cb,0,sizeof v->cb);
        else if(v&&b<4)v->cb[b]=(Callback){0};else return 1;return 0;
    case 0x34c14:
        if(!v||b>3)return 1;
        switch(b){case 0:v->scale=d;v->rate=(uint64_t)hz*d/65536;break;case 1:v->rate=d;break;
        case 2:v->user=d;break;case 3:v->volume=d>256?256:d;break;}return 0;
    case 0x34d94:
        if(!v)return UINT32_MAX;
        switch(b){case 0:return v->scale;case 1:return v->rate;case 2:return v->user;case 3:return v->decoding?256:v->volume;
        case 4:return v->playing;case 5:return v->paused;default:return UINT32_MAX;}
    case 0x35ba8:
        if(!v||!sound_on||!decode_voice(a,b,d))return 1;
        v->repeat=r[3];v->loop=word(r[13]);v->paused=v->done=0;v->playing=1;
        if(++plays<=8)fprintf(stderr,"Sound %u length %u rate %u\n",a,v->count,v->rate);return 0;
    case 0x34778:if(!v)return 1;finish_voice(a,1);return 0;
    case 0x34828:for(u32 i=0;i<N_CH;i++)finish_voice(i,1);return 0;
    case 0x35cc0:case 0x35d70:if(!v)return 1;v->paused=service_id==0x35d70;return 0;
    case 0x34864:case 0x34898:for(int i=0;i<N_CH;i++)voices[i].paused=service_id==0x34898;return 0;
    default:reason=service_id;return 1;
    }
}
