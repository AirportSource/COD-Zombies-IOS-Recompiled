/* Worker-side serialization, separate from the renderer. The same state
 * machine is used on Windows and through Android JNI. */
#pragma once
#include <stdio.h>
#include "events.h"
typedef struct {
    unsigned generation,seq;
    char session[40],id[40],json[512];
    const char *path;
    HubUpdate event;
} HubWorker;
static HubWorker reporting;
static int hub_value(const char *text,const char *prefix,char *out,unsigned length){
    const char *s=strstr(text,prefix);
    if(!s)return 0;
    s+=strlen(prefix);
    if(strspn(s,hub_alphabet)!=length||s[length]!='"')return 0;
    memcpy(out,s,length);out[length]=0;return 1;
}
static int hub_job(HubWorker *w,HubUpdate event,const char *session){
    if(event.state==HUB_ACHIEVEMENTS){
        if(event.count>sizeof event.ids)return 0;
        w->event=event;w->path="/api/achievements";
        unsigned pos=snprintf(w->json,sizeof w->json,"{\"ids\":[");
        for(unsigned i=0;i<event.count;i++){
            unsigned id=event.ids[i];
            if(!id||id>108||id==17||id==67||(i&&id<=event.ids[i-1]))return 0;
            pos+=snprintf(w->json+pos,sizeof w->json-pos,"%s%u",i?",":"",id);
        }
        memcpy(w->json+pos,"]}",3);
        return 1;
    }
    if(event.solo&&(event.players!=1||event.state<HUB_PLAYING||event.state>HUB_ABANDONED||
                   !event.stats.valid||!event.stats.round||event.map>3))return 0;
    if(w->generation!=event.generation){
        *w=(HubWorker){.generation=event.generation};
        if(!session||strlen(session)!=36||strspn(session,hub_alphabet)!=36)return 0;
        memcpy(w->session,session,37);
    }
    w->event=event;
    w->path="/api/report";
    HubStats *s=&event.stats;
    char stats[160]="",revive[40]="",round[16]="null";
    if(s->has_revives)snprintf(revive,sizeof revive,",\"revives\":%u",s->revives);
    if(s->valid)snprintf(stats,sizeof stats,",\"stats\":{\"score\":%u,\"kills\":%u,\"headshots\":%u%s}",s->score,s->kills,s->headshots,revive);
    if(event.state==HUB_SEAT||event.state==HUB_RESULT){
        if(!*w->id)return 0;
        w->path=event.state==HUB_SEAT?"/api/seat":"/api/result";
        snprintf(w->json,sizeof w->json,"{\"id\":\"%s\"%s}",w->id,event.state==HUB_RESULT?stats:"");
    }else if(event.state==HUB_CLAIM){
        if(*w->id||strspn(event.seat,hub_alphabet)!=43)return 0;
        w->path="/api/participant";
        snprintf(w->json,sizeof w->json,"{\"code\":\"%s\"}",event.seat);
    }else{
        static const char *states[]={"","waiting","playing","finished","abandoned"};
        if(event.state<1||event.state>HUB_ABANDONED||(!w->seq&&event.state>=HUB_FINISHED))return 0;
        if(event.state==HUB_WAITING||s->round)snprintf(round,sizeof round,"%u",s->round);
        snprintf(w->json,sizeof w->json,
             "{\"session\":\"%s\",\"seq\":%u,\"state\":\"%s\",\"mode\":\"%s\","
             "\"map\":%u,\"capacity\":%u,\"players\":%u,\"round\":%s,\"assisted\":false,\"visibility\":\"public\"%s}",
             w->session,++w->seq,states[event.state],event.solo?"solo":"coop",
             event.map,event.solo?1u:4u,event.players,round,stats);
    }
    return 1;
}
static void hub_response(HubWorker *w,int status,const char *body){
    unsigned state=w->event.state;
    if(status==200&&(state==HUB_FINISHED||state==HUB_RESULT)){
        unsigned generation=w->event.generation;
        atomic_compare_exchange_strong(&hub_feed.finishing,&generation,0);
    }
    if(state==HUB_ACHIEVEMENTS){
        if(status==200&&w->event.account_epoch==atomic_load(&hub_epoch))
            atomic_store(&hub_feed.acknowledged,w->event.generation);
        return;
    }
    if(status==409&&state<=HUB_ABANDONED){w->generation=0;return;}
    if(status!=200)return;
    if(state==HUB_SEAT){
        if(!atomic_load(&hub_feed.available)&&hub_value(body,"\"code\":\"",hub_feed.invite,43))
            atomic_store(&hub_feed.available,w->generation);
    }else if(state!=HUB_RESULT&&hub_value(body,"\"id\":\"",w->id,36)){
        if(state==HUB_CLAIM)atomic_store(&hub_feed.joined,w->generation);
        if(state==HUB_PLAYING&&!w->event.solo)atomic_store(&hub_feed.announced,w->generation);
    }
}
