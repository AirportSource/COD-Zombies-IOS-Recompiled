/* One game-thread producer, one HTTPS worker. Public co-op and explicitly opted-in solo games.
 * No account passwords, peer addresses, game session keys or save data. */
#pragma once
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
enum { HUB_WAITING=1,HUB_PLAYING,HUB_FINISHED,HUB_ABANDONED,HUB_SEAT,HUB_CLAIM,HUB_RESULT,HUB_ACHIEVEMENTS };
typedef struct {
    unsigned round,score,kills,headshots,revives;
    int valid,has_revives;
} HubStats;
typedef struct {
    unsigned generation,map,state,players,account_epoch,solo;
    uint64_t created;
    HubStats stats;
    char seat[44];
    uint8_t count,ids[106];
} HubUpdate;
static struct {
    atomic_uint enabled,guest_opt,solo_opt,write,read;
    atomic_uint achievement_opt,acknowledged;
    HubUpdate queue[32],current;
    uint64_t seen,lobby,public_until,now,offer,next_request,send_at,rx_until;
    HubStats published;
    uint64_t sample_at;
    unsigned serial,guests,guest,baseline,have_base,pending_map;
    unsigned attempts,sending,receiving,asked,owner,self;
    char outbound[44],inbound[44];
    /* Reverse direction. The worker publishes a temporary single-use seat.
     * A generation mismatch invalidates it on any game change. */
    atomic_uint available,joined,announced,finishing;
    char invite[44];
} hub_feed;
/* Every queued event belongs to the game identity that created it. A late
 * network reply or a token loaded for a previous login must never enable
 * reporting for the new account. Odd revisions indicate a stable snapshot. */
static atomic_uint hub_epoch=1;
static atomic_uchar hub_online[32];
static int hub_enabled(void){
    return atomic_load(&hub_feed.enabled)==atomic_load(&hub_epoch);
}
static unsigned hub_snapshot(char name[32]){
    unsigned rev=atomic_load(&hub_epoch);
    if(!(rev&1))return 0;
    for(int i=0;i<32;i++)name[i]=atomic_load(&hub_online[i]);
    return rev==atomic_load(&hub_epoch)?rev:0;
}
static int hub_solo_enabled(void){
    unsigned rev=atomic_load(&hub_epoch);
    return (rev&1)&&atomic_load(&hub_feed.enabled)==rev&&atomic_load(&hub_feed.solo_opt)==rev;
}
static int hub_authorize(unsigned rev,int guests,int solo){
    if(!rev||rev!=atomic_load(&hub_epoch))return 0;
    atomic_store(&hub_feed.guest_opt,guests);
    atomic_store(&hub_feed.solo_opt,solo?rev:0);
    atomic_store(&hub_feed.enabled,rev);
    return rev==atomic_load(&hub_epoch);
}
static const char hub_alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
static int hub_take(HubUpdate *out,uint64_t now){
    unsigned i=atomic_load(&hub_feed.read);
    while(i!=atomic_load(&hub_feed.write)){
        *out=hub_feed.queue[i];
        i=(i+1)%32;
        atomic_store(&hub_feed.read,i);
        if(out->account_epoch!=atomic_load(&hub_epoch)||(out->solo&&!hub_solo_enabled()))continue;
        if(out->state==HUB_ACHIEVEMENTS&&out->account_epoch!=atomic_load(&hub_feed.achievement_opt))continue;
        if(now>=out->created&&now-out->created<30000)return 1;
    }
    return 0;
}
static int hub_queue(HubUpdate u){
    unsigned w=atomic_load(&hub_feed.write),next=(w+1)%32;
    if(next==atomic_load(&hub_feed.read))return 0;
    u.account_epoch=atomic_load(&hub_epoch);
    if(u.state==HUB_FINISHED||u.state==HUB_RESULT)
        atomic_store(&hub_feed.finishing,u.generation);
    hub_feed.queue[w]=u;
    atomic_store(&hub_feed.write,next);
    return 1;
}
static void hub_feed_reset(void){
    hub_feed.current=(HubUpdate){0};
    hub_feed.pending_map=0;
    hub_feed.guest=hub_feed.have_base=0;
    hub_feed.sample_at=0;
    hub_feed.published=(HubStats){0};
    hub_feed.owner=hub_feed.self=hub_feed.sending=hub_feed.receiving=0;
    hub_feed.attempts=hub_feed.asked=0;
    hub_feed.next_request=hub_feed.offer=hub_feed.public_until=0;
    memset(hub_feed.inbound,0,sizeof hub_feed.inbound);
    memset(hub_feed.outbound,0,sizeof hub_feed.outbound);
    atomic_store(&hub_feed.available,0);
}
/* Only the game thread accesses the original profile and connection. The
 * worker sees a bounded Hub alias, never the adjacent password or game ID. */
static void hub_select_account(const char *alias){
    static char selected[32];
    if(!strcmp(selected,alias))return;
    atomic_fetch_add(&hub_epoch,1);
    atomic_store(&hub_feed.enabled,0);
    atomic_store(&hub_feed.finishing,0);
    atomic_store(&hub_feed.achievement_opt,0);
    hub_feed_reset();
    hub_feed.seen=hub_feed.lobby=hub_feed.rx_until=0;
    hub_feed.guests=0;
    memset(selected,0,sizeof selected);
    memcpy(selected,alias,strlen(alias));
    for(int i=0;i<32;i++)atomic_store(&hub_online[i],selected[i]);
    atomic_fetch_add(&hub_epoch,1);
}
static void hub_account_refresh(int allow_saved){
    u32 p=rd(0xa1a558),dw=rd(0xa17d5c);
    char name[34]={0},alias[32]={0};
    if(layout_ptr(p,0x310)&&(rd(p+0x2f4)>>24)){
        u32 value=0;
        for(unsigned i=0;i<32;i++){
            unsigned off=0x2d5+i;
            if(!i||!(off&3u))value=rd(p+(off&~3u));
            name[i]=(char)(value>>((off&3u)*8));
            if(!name[i])break;
        }
    }
    size_t n=strlen(name);
    if(n>=2&&n<=30&&strspn(name,hub_alphabet)==n)memcpy(alias,name,n);
    else if(n){
        /* The Hub accepts a narrower alphabet than the game. Offer the
         * same safe pseudonym on all three platforms for other names. */
        uint64_t h=14695981039346656037ULL;
        for(size_t i=0;i<n;i++)h=(h^(unsigned char)name[i])*1099511628211ULL;
        memcpy(alias,"Player_",7);
        for(int i=0;i<16;i++)alias[7+i]="0123456789abcdef"[(h>>(60-i*4))&15];
    }
    static char confirmed[32];
    if(!strcmp(confirmed,alias))return;
    if(*confirmed){confirmed[0]=0;hub_select_account("");}
    if(!*alias)return;
    /* A solo game never opens the matchmaking channel. A validated local
     * profile can select its own stored link. The worker must still load
     * that link and check the account's solo permission before reporting. */
    if(!allow_saved){
        if(!layout_ptr(dw,0x544)||rd(dw)!=0x2a3e20||rd(0xa17d64)!=9||!rd(dw+0x538))return;
        u32 service=rd(dw+0x540);
        if(!layout_ptr(service,0x5c))return;
        u32 channel=rd(service+0x58);
        if(!layout_ptr(channel,0x28)||rd(channel+0x24)!=2)return;
    }
    memcpy(confirmed,alias,sizeof alias);
    hub_select_account(alias);
}
static void hub_account_tick(void){hub_account_refresh(0);}
static void hub_emit(unsigned state,unsigned players,uint64_t now){
    HubUpdate *u=&hub_feed.current;
    if(state==u->state&&players==u->players&&now-u->created<15000){
        if(now-u->created<4000||!memcmp(&hub_feed.published,&u->stats,sizeof u->stats))return;
    }
    HubUpdate next=*u;
    next.state=state;next.players=players;next.created=now;
    if(hub_queue(next)){*u=next;hub_feed.published=next.stats;}
    if(state>=HUB_FINISHED)hub_feed_reset();
}
static void hub_depart(uint64_t now){
    HubUpdate *u=&hub_feed.current;
    if(u->state&&!hub_feed.guest)hub_emit(HUB_ABANDONED,u->players,now);
    else hub_feed_reset();
}
static void hub_registered(unsigned map,uint64_t now){
    if(map>3)return;
    /* The consent dialog may still be open when registration completes.
     * Keep only the current local map hint, never enqueue before opt-in. */
    if(!hub_enabled()){
        if(atomic_load(&hub_online[0])){
            hub_feed.pending_map=map+1;
            hub_feed.lobby=now;
        }
        return;
    }
    hub_depart(now);
    hub_feed.current=(HubUpdate){.generation=++hub_feed.serial,.map=map};
    hub_feed.seen=hub_feed.lobby=now;hub_feed.guests=0;
    hub_emit(HUB_WAITING,1,now);
}
/* The engine may publish the room before the account worker has finished
 * opening its link. Retry only from the actual registered host lobby. */
static void hub_host_lobby(unsigned map,uint64_t now){
    if(hub_enabled()&&!hub_feed.current.state){
        unsigned guests=hub_feed.guests;
        hub_registered(map,now);
        hub_feed.guests=guests;
    }
    hub_feed.lobby=now;
}
static unsigned hub_phase(void){
    u32 g=rd(0xa15080);
    if(rd(g)!=0x2b4784||rd(g+32)!=2)return UINT32_MAX;
    u32 list=rd(g+64),n=rd(g+68);
    if(n>32||!layout_ptr(list,n*8))return UINT32_MAX;
    for(u32 i=0;i<n;i++)if(rd(list+i*8)==2){
        u32 state=rd(rd(list+i*8+4)+4);
        return rd(state)==0x2a9754?rd(state+16):UINT32_MAX;
    }
    return UINT32_MAX;
}
static unsigned hub_roster(void){
    u32 net=rd(0xa1513c),n=rd(net+0x108),list=rd(net+0x104);
    if(rd(net)!=0x2b27e0||n<2||n>4||!layout_ptr(list,4*n))return 0;
    unsigned host=0,self=0;
    for(u32 j=0;j<n;j++){
        u32 p=rd(list+4*j);
        if(rd(p)!=0x2aca90)return 0;
        unsigned flags=rd(p+0xe0)&0x300u;
        if(flags&0x100){if(host)return 0;host=p;}
        if(flags&0x200){if(self)return 0;self=p;}
    }
    if(!host||!self)return 0;
    hub_feed.owner=host;hub_feed.self=self;
    return n;
}
/* Read only the local global/totalplayerrevived counter. The save manager
 * uses arrays of 52-byte groups containing 40-byte keyed integers. */
static int hub_revives(unsigned *value){
    u32 profile=rd(0xa1a558);
    if(rd(profile)!=0x2a4e1c)return 0;
    u32 a=rd(profile+0x400),n=rd(profile+0x404);
    if(!n||n>256||!layout_ptr(a,n*52))return 0;
    for(u32 j=0;j<n;j++,a+=52)if(rd(a)==0x33fd6){
        u32 b=rd(a+36),m=rd(a+40);
        if(!m||m>512||!layout_ptr(b,m*40))return 0;
        for(u32 k=0;k<m;k++,b+=40)if(rd(b)==0x89c906eb){
            *value=rd(b+36);return *value<=0x7fffffffu;
        }
        break;
    }
    return 0;
}
static void hub_baseline(void){
    if(!hub_feed.have_base&&hub_revives(&hub_feed.baseline))hub_feed.have_base=1;
}
static void hub_sample(void){
    HubStats *s=&hub_feed.current.stats;
    u32 wave=rd(0xa1a58c),level=rd(0xa1a54c);
    if(rd(wave)==0x2ac9f4){
        u32 number=rd(wave+0x44);
        if(number>=s->round&&number<=10000)s->round=number;
    }
    if(rd(level)!=0x2a6a68)return;
    u32 e=rd(level+8);
    if(rd(e)!=0x2b46dc)return;
    if(!hub_feed.current.solo&&(!hub_feed.self||rd(hub_feed.self+0xe4)!=e))return;
    u32 bank=rd(e+0x9c);
    if(rd(bank)!=0x2a4da0||rd(bank+24)!=e)return;
    /* Same fields as the 1.5.0 end screen. +28 is spendable cash. */
    u32 score=rd(bank+32),heads=rd(bank+36),kills=rd(bank+40);
    if(score>1000000000||kills>1000000||heads>kills)return;
    if(score>=s->score&&kills>=s->kills&&heads>=s->headshots){
        s->score=score;s->kills=kills;s->headshots=heads;s->valid=1;
    }
    if(hub_feed.current.solo)return;
    unsigned total;
    if(hub_feed.have_base&&hub_revives(&total)&&total>=hub_feed.baseline){
        unsigned diff=total-hub_feed.baseline;
        if(diff<=100000&&diff>=s->revives){s->revives=diff;s->has_revives=1;}
    }
}
static void hub_public_window(uint64_t now){
    if(hub_enabled()||atomic_load(&hub_online[0]))
        hub_feed.public_until=now+120000;
}
/* The running level carries the same hash as the public room listing.
 * A Quick Game may elect this client as host without launcher registration. */
static unsigned hub_level(void){
    static const u32 hashes[]={268200787u,3540139707u,3692239767u,911915992u};
    u32 level=rd(0xa1a54c);
    if(rd(level)==0x2a6a68){
        u32 hash=rd(level+0x48);
        for(unsigned i=0;i<4;i++)if(hash==hashes[i])return i;
    }
    return UINT32_MAX;
}
/* Use the existing nonzero render-flag extension. An offer is just one byte.
 * Only a linked, consenting participant can request an invite. No link code
 * or device token is ever put on the peer channel. */
static int hub_peer_mark(u32 peer,unsigned code){
    if(!((code>=0x40&&code<0xc0)||(code>=0xf0&&code<=0xf5)))return 0;
    if(!hub_enabled()||hub_feed.current.solo||!peer||peer==hub_feed.self)return 1;
    uint64_t now=hub_feed.now;
    HubUpdate *u=&hub_feed.current;
    if(!hub_feed.guest&&u->state==HUB_PLAYING&&hub_feed.owner==hub_feed.self){
        if(code==0xf4&&rd(peer)==0x2aca90&&!(rd(peer+0xe0)&0x300))
            hub_feed.asked=1;
        return 1;
    }
    if(!atomic_load(&hub_feed.guest_opt)||peer!=hub_feed.owner||
       !hub_feed.self||hub_feed.self==peer||!hub_feed.public_until||
       (!hub_feed.guest&&now>hub_feed.public_until))return 1;
    if(code>=0xf0&&code<=0xf3&&code-0xf0!=hub_level())return 1;
    if(code>=0xf0&&code<=0xf3&&!u->state){
        *u=(HubUpdate){.generation=++hub_feed.serial,.map=code-0xf0,.state=HUB_PLAYING};
        hub_feed.guest=1;hub_feed.seen=now;
    }
    if(!hub_feed.guest||atomic_load(&hub_feed.joined)==u->generation)return 1;
    if(code>=0xf0&&code<=0xf3){hub_feed.asked=1;return 1;}
    if(code==0xf5){hub_feed.receiving=1;hub_feed.rx_until=now+6000;return 1;}
    unsigned pos=hub_feed.receiving;
    if(!pos||now>hub_feed.rx_until||code/64!=1+((pos-1)&1)){
        hub_feed.receiving=0;return 1;
    }
    hub_feed.inbound[pos-1]=hub_alphabet[code&63];
    if(pos<43){++hub_feed.receiving;return 1;}
    hub_feed.receiving=0;
    HubUpdate claim={.state=HUB_CLAIM,.generation=u->generation,.created=now};
    memcpy(claim.seat,hub_feed.inbound,44);
    hub_queue(claim);
    return 1;
}
static void hub_wire(uint64_t now){
    HubUpdate *u=&hub_feed.current;
    if(hub_feed.guest){
        if(hub_feed.asked&&now>=hub_feed.next_request&&atomic_load(&hub_feed.joined)!=u->generation){
            hub_feed.asked=0;hub_feed.next_request=now+3500;pose_publish(0xf4);
        }
        return;
    }
    if(atomic_load(&hub_feed.announced)!=u->generation)return;
    unsigned ready=atomic_load(&hub_feed.available);
    if(ready){
        if(ready==u->generation){
            memcpy(hub_feed.outbound,hub_feed.invite,44);
            hub_feed.sending=1;hub_feed.send_at=now;
        }
        atomic_store(&hub_feed.available,0);
    }
    if(hub_feed.sending){
        if(now<hub_feed.send_at)return;
        unsigned index=hub_feed.sending-1;
        if(!index)pose_publish(0xf5);
        else {
            const char *p=strchr(hub_alphabet,hub_feed.outbound[index-1]);
            if(!p||!*p){hub_feed.sending=0;return;}
            pose_publish(0x40+((index-1)&1)*64+(unsigned)(p-hub_alphabet));
        }
        hub_feed.send_at=now+32;
        hub_feed.sending=index==43?0:hub_feed.sending+1;
    }else if(hub_feed.asked&&now>=hub_feed.next_request&&hub_feed.attempts<16){
        hub_feed.asked=0;hub_feed.next_request=now+6000;++hub_feed.attempts;
        hub_queue((HubUpdate){.generation=u->generation,.state=HUB_SEAT,.created=now});
    }else if(now>=hub_feed.offer&&hub_feed.attempts<16){
        pose_publish(0xf0+u->map);hub_feed.offer=now+7500;
    }
}
static void hub_game_frame(int active,uint64_t now){
    HubUpdate *u=&hub_feed.current;
    hub_feed.now=now;
    if(!hub_enabled()||(hub_feed.guest&&!atomic_load(&hub_feed.guest_opt))){
        if(u->state)hub_feed_reset();
        return;
    }
    if(!u->state&&hub_feed.pending_map){
        unsigned map=hub_feed.pending_map-1;
        hub_feed.pending_map=0;
        if(!active&&now-hub_feed.lobby<1500)hub_registered(map,now);
    }
    if(!u->state){
        if(!hub_feed.public_until)return;
        if(now>hub_feed.public_until){hub_feed_reset();return;}
        if(!active||now<hub_feed.sample_at||hub_phase()!=0||!hub_roster())return;
        hub_feed.sample_at=now+250;
        if(hub_feed.self!=hub_feed.owner){
            if(atomic_load(&hub_feed.guest_opt))hub_baseline();
            return;
        }
        unsigned map=hub_level();
        if(map>3)return;
        *u=(HubUpdate){.generation=++hub_feed.serial,.map=map};
        hub_feed.seen=now;hub_feed.sample_at=0;
    }
    unsigned phase=hub_phase();
    if(u->state==HUB_PLAYING&&phase==2){
        hub_sample();
        if(hub_feed.guest){
            if(u->stats.valid){
                HubUpdate end=*u;end.state=HUB_RESULT;end.created=now;hub_queue(end);
            }
            hub_feed_reset();
        }else hub_emit(HUB_FINISHED,u->players,now);
        return;
    }
    if(u->state==HUB_PLAYING&&phase==1){
        hub_feed.seen=now;
        if(!hub_feed.guest)hub_emit(HUB_PLAYING,u->players,now);
        return;
    }
    if(now-hub_feed.seen>(u->state==HUB_WAITING?12000u:5000u)){
        hub_depart(now);return;
    }
    if(active&&phase==0){
        unsigned n=hub_roster();
        if(n&&((hub_feed.owner!=hub_feed.self)==hub_feed.guest)){
            hub_feed.seen=now;
            if(now>=hub_feed.sample_at){
                hub_baseline();hub_sample();
                hub_feed.sample_at=now+250;
            }
            /* A claimed seat stays in the match history even if its owner
             * disconnects. Occupancy cannot drop below those participants. */
            if(!hub_feed.guest)hub_emit(HUB_PLAYING,u->state==HUB_PLAYING&&n<u->players?u->players:n,now);
            hub_wire(now);
            return;
        }
    }
    if(u->state==HUB_WAITING&&now-hub_feed.lobby<1500){
        hub_feed.seen=now;
        if(hub_feed.guests<4)hub_emit(HUB_WAITING,1+hub_feed.guests,now);
    }
}

/* Only the signed-in profile can opt in. Snapshots are canonical lists
 * of IDs from the loaded save, never arbitrary strings or local dates.
 * The first accepted snapshot may be empty. Retry lost acknowledgements
 * separately from co-op and solo match sequences. */
static void hub_achievements(uint64_t now){
    static unsigned account,serial;
    static uint64_t next,retry;
    static uint8_t prior[109];
    unsigned rev=atomic_load(&hub_epoch);
    if(!hub_enabled()||atomic_load(&hub_feed.achievement_opt)!=rev){
        account=0;return;
    }
    if(account==rev&&now<next)return;
    next=now+2000;
    u32 game=rd(0xa15080),save=rd(0xa1a558);
    if(rd(game)!=0x2b4784||(rd(game+32)!=1&&rd(game+32)!=2)||
       !layout_ptr(save,0x480)||rd(save)!=0x2a4e1c)return;
    u32 ids=rd(save+0x478),n=rd(save+0x47c);
    if(n>106||(n&&!layout_ptr(ids,n*4)))return;
    uint8_t seen[109]={0};
    for(unsigned i=0;i<n;i++){
        unsigned id=rd(ids+i*4);
        if(!id||id>108||id==17||id==67||seen[id])return;
        seen[id]=1;
    }
    if(account==rev&&!memcmp(prior,seen,sizeof seen)&&
       (atomic_load(&hub_feed.acknowledged)==serial||now<retry))return;
    HubUpdate event={.state=HUB_ACHIEVEMENTS,.generation=serial+1,.created=now};
    for(unsigned i=1;i<=108;i++)if(seen[i])event.ids[event.count++]=(uint8_t)i;
    if(hub_queue(event)){
        account=rev;serial=event.generation;retry=now+60000;
        memcpy(prior,seen,sizeof prior);
    }
}

/* Keep the eligibility latch outside hub_feed. An account switch, tool use
 * or a lost network roster must never turn the same run into a new solo score.
 * The game thread owns these fields. No save data is imported. */
static void hub_match_frame(int active,int networked,int restricted,int tools,uint64_t now){
    static unsigned revision,blocked;
    static u32 level,actor;
    hub_achievements(now);
    HubUpdate *u=&hub_feed.current;
    unsigned phase=hub_phase();
    if(phase==UINT32_MAX){
        revision=blocked=level=actor=0;
        if(u->solo){hub_depart(now);return;}
    }else{
        u32 net=rd(0xa1513c);
        if(networked||restricted||phase==3||tools||
           (net&&(rd(net)!=0x2b27e0||rd(net+0x108))))blocked=1;
        if(phase==0&&active&&!revision){
            revision=atomic_load(&hub_epoch);
            level=rd(0xa1a54c);actor=rd(level+8);
            if(rd(level)!=0x2a6a68||rd(actor)!=0x2b46dc)revision=level=actor=0;
        }
        if(revision&&(revision!=atomic_load(&hub_epoch)||level!=rd(0xa1a54c)||
                     actor!=rd(level+8)))blocked=1;
    }
    if(u->solo){
        if(!hub_solo_enabled()){blocked=1;hub_feed_reset();return;}
        if(blocked||hub_level()!=u->map){blocked=1;hub_depart(now);return;}
        if(phase==2){
            hub_sample();
            hub_emit(HUB_FINISHED,1,now);
            revision=level=actor=0;
            return;
        }
        if(phase==0&&active&&now>=hub_feed.sample_at){
            hub_sample();hub_feed.sample_at=now+250;
        }
        /* A pause is still part of the current run. */
        hub_emit(HUB_PLAYING,1,now);
        return;
    }
    if(phase==2)revision=blocked=level=actor=0;
    if(restricted){hub_depart(now);return;}
    if(!blocked&&revision&&phase==0&&active&&hub_solo_enabled()&&!u->state){
        unsigned map=hub_level();
        if(map>3)return;
        /* Wait for the first wave and a validated local scoreboard. */
        if(now<hub_feed.sample_at)return;
        hub_feed_reset();
        *u=(HubUpdate){.generation=++hub_feed.serial,.map=map,.solo=1};
        hub_sample();
        hub_feed.sample_at=now+250;
        if(!u->stats.round||!u->stats.valid){*u=(HubUpdate){0};return;}
        hub_emit(HUB_PLAYING,1,now);
        if(!u->state)*u=(HubUpdate){0};
        return;
    }
    hub_game_frame(active,now);
}
