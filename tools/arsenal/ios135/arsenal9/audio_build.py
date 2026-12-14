def mix(s,base,lab,sub):
    s='static void ar_click(unsigned int player);\n'+s
    s=sub(s,'        if(shoot)action(fire?4:3);','        if(shoot&&!fire&&!change&&!reload&&(status==0||status==2))ar_click(loc.player);\n        if(shoot)action(fire?4:3);')
    marker='static int decode_voice(u32 i,u32 src,u32 len){'
    s=sub(s,marker,('#define AR_AUDIO_TEST\n' if lab else '')+'#include "stereo.inc"\n'+marker)
    s=sub(s,'static void sound_init(void){','static void ar_init_audio(void);\nstatic void sound_init(void){')
    s=sub(s,'    sound_ready=1;','    sound_ready=1;ar_init_audio();')
    s=sub(s,'    if(landing_request)weight_landing','    ar_route(i,v);\n    if(landing_request)weight_landing')
    s=sub(s,'        int acc=0;\n        for(int i=0;i<N_CH;i++){','        int acc=0,left=0,right=0;\n        for(int i=0;i<N_CH;i++){')
    s=sub(s,'            int value=v->pcm[n];','            if(ar_streams[i].data){ar_mix(i,v,n,&left,&right);continue;}\n            int value=v->pcm[n];')
    a=s.index('        acc=(acc+mk_chime())')
    b=s.index('    }\n    mixed+=frames_to_mix;',a)
    s=s[:a]+'''        acc+=mk_chime();
        left=ar_output((acc+left)*(int)master/256);
        right=ar_output((acc+right)*(int)master/256);
        if(abs(left)>peak)peak=abs(left);
        if(abs(right)>peak)peak=abs(right);
        out[2*f]=(int16_t)left;out[2*f+1]=(int16_t)right;
'''+s[b:]
    if lab:
        s=sub(s,'mix_page(samples[0],n);count-=n;',r'''mix_page(samples[0],n);
            if(getenv("AR_DIR")&&getenv("AR_TEST")&&strstr(getenv("AR_TEST"),"Tape")){
                static FILE *tape;
                if(!tape){char path[1024];snprintf(path,sizeof path,"%s/out.s16",getenv("AR_DIR"));tape=fopen(path,"wb");}
                if(tape)fwrite(samples[0],4,n,tape);
            }
            count-=n;''')
    return s
