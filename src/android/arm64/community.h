/* 1.5.0 Quick Game search. Only the game thread owns these snapshots.
 * Keep account and network material inside the engine. A join always
 * rechecks the session on the chosen map before handing it to the game. */
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdio.h>
enum { PUBLIC_MAX=50, MATCH_SIZE=0x160 };
enum { PUB_OFF, PUB_NAV, PUB_QUERY, PUB_BACK, PUB_IDLE, PUB_ERROR, PUB_HANDOFF, PUB_DIRECT };
typedef struct {
    unsigned char id[8],owner[8];
    int map,count,limit;
    char name[33];
} PublicRoom;
static struct {
    PublicRoom rows[PUBLIC_MAX],target;
    int phase,n,joining,cancel,dirty,revision,error,refresh,origin;
    uint64_t deadline,next,auto_at;
} pub;
static int pub_serial;
static const char *public_status(void){
    if(pub.phase==PUB_ERROR)return "Check your Online profile and connection. Return to Co-op and try again.";
    if(pub.cancel)return "Closing browser...";
    if(pub.phase!=PUB_IDLE)return pub.joining?"Checking the selected room...":"Searching for public rooms...";
    if(pub.error==4)return "Validate your profile in Extras > Profile first.";
    if(pub.error==1)return "That room is no longer available. Choose another room.";
    if(pub.error==2)return "Could not join this room. Refresh and try again.";
    if(pub.error)return "Search failed. Check your connection and refresh.";
    if(!pub.n)return "No public rooms waiting. Refreshes every 20 seconds.";
    return "Select a room to join. Refreshes every 20 seconds.";
}
static int same_public(const PublicRoom *a,const PublicRoom *b){
    return a->map==b->map&&!memcmp(a->id,b->id,8)&&!memcmp(a->owner,b->owner,8)&&
        !strcmp(a->name,b->name);
}
static uint32_t public_word(const unsigned char *p){
    uint32_t x;memcpy(&x,p,4);return x;
}
static int public_parse(PublicRoom *r,const unsigned char *p){
    static const uint32_t maps[]={268200787u,3540139707u,3692239767u,911915992u};
    /* Bit 4 disables discovery. Private games use a different game ID. */
    if(public_word(p+0x15c)!=9)return 0;
    int m=0;
    while(m<4&&public_word(p+0x158)!=maps[m])m++;
    if(m==4)return 0;
    *r=(PublicRoom){.map=m};
    memcpy(r->id,p+4,8);memcpy(r->owner,p+0x128,8);
    unsigned count=public_word(p+0x120),limit=public_word(p+0x114);
    if(limit<2||limit>4)limit=4;
    if(count>=limit)return 0;
    r->limit=limit;r->count=count;
    for(int i=0;i<32&&p[0x130+i];i++){
        unsigned ch=p[0x130+i];
        r->name[i]=(ch>=32&&ch<127&&ch!='|'&&ch!='&')?(char)ch:'?';
    }
    if(!r->name[0])strcpy(r->name,"Public room");
    static const unsigned char zero[8]={0};
    return memcmp(r->id,zero,8)||memcmp(r->owner,zero,8)||strcmp(r->name,"Public room");
}
static void public_begin(uint64_t now){
    pub.phase=PUB_NAV;pub.deadline=now+18000;pub.dirty=1;
    pub.error=pub.refresh=0;pub.auto_at=0;
}
static void public_open(uint64_t now){
    memset(&pub,0,sizeof pub);public_begin(now);pub.phase=PUB_DIRECT;
}
static void public_select(int index,int revision){
    if(pub.phase!=PUB_IDLE||revision!=pub.revision||index<0||index>=pub.n||pub.cancel||pub.refresh)return;
    pub.target=pub.rows[index];pub.joining=pub.refresh=1;
}
static void public_retreat(int why){
    pub.error=why;pub.phase=PUB_BACK;pub.next=pub.deadline=0;
    pub.dirty=1;pub.joining=0;
}
/* Returns one only for an unambiguous, fresh match. */
static int public_collect(unsigned char *data,unsigned n){
    pub.n=0;
    if(n>PUBLIC_MAX||(n&&!data)){public_retreat(3);return 0;}
    int chosen=-1;
    for(unsigned i=0;i<n;i++){
        PublicRoom r;
        if(!public_parse(&r,data+i*MATCH_SIZE))continue;
        int j=0;while(j<pub.n&&!same_public(&pub.rows[j],&r))j++;
        if(j!=pub.n)continue;
        pub.rows[pub.n++]=r;
        if(pub.joining&&same_public(&r,&pub.target))chosen=(int)i;
    }
    if(++pub_serial>=1000000000)pub_serial=1;
    pub.revision=pub_serial;
    fprintf(stderr,"PUBLIC results=%d selected=%d\n",pub.n,chosen>=0);
    if(!pub.cancel&&chosen>=0){
        if(chosen)memcpy(data,data+chosen*MATCH_SIZE,MATCH_SIZE);
        pub.phase=PUB_HANDOFF;pub.dirty=1;
        return 1;
    }
    if(pub.phase==PUB_DIRECT)return 0;
    public_retreat(pub.joining?1:0);return 0;
}
