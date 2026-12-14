/* Native reporter test, no IPA, game client or online account required. */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
typedef uint32_t u32;
static u32 mem[0x4000/4];
static int layout_ptr(u32 p,u32 n){return p>=0x1000&&p<sizeof mem&&n<=sizeof mem-p&&p%4==0;}
static u32 rd(u32 p){
    if(p==0xa17d5c)return 0x3400;
    if(p==0xa17d64)return 9;
    if(p==0xa15080)return 0x1000;
    if(p==0xa1513c)return 0x2000;
    if(p==0xa1a54c)return 0x1500;
    if(p==0xa1a58c)return 0x1600;
    if(p==0xa1a558)return 0x3000;
    return layout_ptr(p,4)?mem[p/4]:0;
}
static unsigned sent;
static void pose_publish(unsigned code){sent=code;}
#include "../../src/hub/reporter.h"
#define cell(a) mem[(a)/4]
static HubUpdate event(uint64_t t,unsigned state,unsigned players){
    HubUpdate u={0};
    assert(hub_take(&u,t));
    assert(u.state==state&&u.players==players&&u.map==2);
    return u;
}
static const char session[]="ff6eb661-d549-41b6-9aa4-68f762c22d20";
static const char ok[]="{\"id\":\"0cd02992-68d9-4bab-9f4b-318d05bc83cf\"}";
static void stats_and_guests(void){
    HubUpdate u;
    const unsigned host=0x2300,guest=0x2400;
    cell(0x2108)=2;
    cell(0x1500)=0x2a6a68;cell(0x1508)=0x1700;cell(0x1548)=3692239767u;
    cell(0x1600)=0x2ac9f4;cell(0x1644)=4;
    cell(0x1700)=0x2b46dc;cell(0x179c)=0x1800;
    cell(0x1800)=0x2a4da0;cell(0x1818)=0x1700;
    cell(0x181c)=30;cell(0x1820)=1550;cell(0x1824)=1;cell(0x1828)=3;
    cell(0x3000)=0x2a4e1c;cell(0x3400)=0x3500;cell(0x3404)=1;
    cell(0x3500)=0x33fd6;cell(0x3524)=0x3600;cell(0x3528)=1;
    cell(0x3600)=0x89c906eb;cell(0x3624)=41;
    cell(host+0xe4)=0x1700;
    atomic_store(&hub_feed.enabled,1);
    hub_game_frame(1,70000); /* Private game. */
    assert(!hub_take(&u,70001));
    hub_public_window(71000);hub_game_frame(1,71000);
    u=event(71000,HUB_PLAYING,2);
    assert(u.stats.score==1550&&u.stats.kills==3&&u.stats.headshots==1);
    assert(u.stats.round==4&&u.stats.has_revives&&!u.stats.revives);
    assert(hub_job(&reporting,u,session)&&strstr(reporting.json,"\"score\":1550"));
    hub_response(&reporting,200,ok);
    hub_game_frame(1,71001);assert(sent==0xf2);
    assert(!hub_peer_mark(guest,0xd1)&&hub_peer_mark(guest,0xf4));
    hub_game_frame(1,71100);assert(hub_take(&u,71100)&&u.state==HUB_SEAT);
    assert(hub_job(&reporting,u,session)&&!strcmp(reporting.path,"/api/seat"));
    hub_response(&reporting,200,"{\"code\":\"truncated\"}");
    assert(!atomic_load(&hub_feed.available));
    hub_response(&reporting,200,"{\"code\":\"abcdefghijklmnopqrstuvwxyz0123456789ABCDEFG\"}");
    unsigned codes[44];
    for(unsigned i=0;i<44;i++){hub_game_frame(1,71200+i*40);codes[i]=sent;}
    assert(codes[0]==0xf5);
    cell(0x3624)=43;cell(0x1644)=5;cell(0x1828)=10;cell(0x1820)=2400;
    hub_game_frame(1,74000);assert(!hub_take(&u,74000));
    hub_game_frame(1,75000);u=event(75000,HUB_PLAYING,2);
    assert(u.stats.revives==2&&u.stats.kills==10&&u.stats.round==5);
    cell(0x1820)=50;cell(0x1828)=1;cell(0x1644)=1;cell(0x3624)=0;
    cell(0x1310)=2;hub_game_frame(0,75100);u=event(75100,HUB_FINISHED,2);
    assert(u.stats.score==2400&&u.stats.kills==10&&u.stats.round==5&&u.stats.revives==2);
    cell(0x1310)=0;cell(host+0xe0)=0x100;cell(guest+0xe0)=0x200;
    cell(guest+0xe4)=0x1700;
    hub_public_window(76000);hub_game_frame(1,76001);hub_peer_mark(host,0xf2);
    assert(!hub_feed.guest); /* Linked, guest sharing off. */
    atomic_store(&hub_feed.guest_opt,1);
    hub_depart(76002);hub_game_frame(1,76003);hub_peer_mark(host,0xf2);
    assert(!hub_feed.guest); /* Private even if the host offers. */
    hub_public_window(76100);hub_game_frame(1,76101);
    hub_peer_mark(guest,0xf2);hub_peer_mark(host,0xf1);
    assert(!hub_feed.guest); /* Self and wrong map. */
    hub_peer_mark(host,0xf2);hub_game_frame(1,76102);
    assert(hub_feed.guest&&sent==0xf4);
    for(unsigned i=0;i<44;i++)if(i!=13)hub_peer_mark(host,codes[i]);
    assert(!hub_take(&u,76103)); /* Packet lost. */
    for(unsigned i=0;i<44;i++)hub_peer_mark(host,codes[i]);
    assert(hub_take(&u,76104)&&u.state==HUB_CLAIM);
    assert(hub_job(&reporting,u,session)&&!strcmp(reporting.path,"/api/participant"));
    assert(strstr(reporting.json,"abcdefghijklmnopqrstuvwxyz0123456789ABCDEFG"));
    hub_response(&reporting,403,"");assert(atomic_load(&hub_feed.joined)!=u.generation);
    hub_response(&reporting,200,ok);assert(atomic_load(&hub_feed.joined)==u.generation);
    cell(0x1820)=990;cell(0x1828)=7;cell(0x1824)=2;cell(0x3624)=1;
    hub_game_frame(1,77000);cell(0x1310)=2;hub_game_frame(0,77500);
    u=event(77500,HUB_RESULT,0);
    assert(hub_job(&reporting,u,session)&&!strcmp(reporting.path,"/api/result"));
    assert(strstr(reporting.json,"0cd02992-")&&strstr(reporting.json,"\"score\":990"));
    assert(u.stats.revives==1&&u.stats.headshots==2&&u.stats.kills==7);
    hub_game_frame(0,78000);assert(!hub_take(&u,78000));
    cell(0x1310)=0;hub_public_window(80000);hub_game_frame(1,80001);
    hub_peer_mark(host,0xf2);hub_depart(80002);
    assert(!hub_take(&u,80002)); /* Guest left without a result. */
    puts("PASS public Quick Game, score vs cash, revive delta, counter reset, guest consent, seat recovery and personal result");
}
static void solo_scores(void){
    HubUpdate u;
    unsigned rev=atomic_load(&hub_epoch);
    HubWorker worker={0};
    cell(0x2108)=0;cell(0x1310)=0;
    cell(0x1644)=1;cell(0x1820)=500;cell(0x1828)=cell(0x1824)=0;
    assert(hub_authorize(rev,1,0));
    hub_match_frame(1,0,0,0,81000);
    assert(!hub_take(&u,81000)); /* Guest sharing does not imply solo consent. */
    assert(hub_authorize(rev,0,1));
    cell(0x1644)=0;hub_match_frame(1,0,0,0,81250);assert(!hub_take(&u,81250));
    cell(0x1644)=1;hub_match_frame(1,0,0,0,81500);
    u=event(81500,HUB_PLAYING,1);assert(u.solo&&!u.stats.has_revives);
    assert(hub_job(&worker,u,session)&&!strcmp(worker.path,"/api/report"));
    assert(strstr(worker.json,"\"mode\":\"solo\"")&&strstr(worker.json,"\"capacity\":1"));
    assert(!strstr(worker.json,"revives")&&u.stats.score==500);
    hub_response(&worker,200,ok);
    assert(hub_peer_mark(0x2400,0xf4)&&!hub_feed.asked);
    cell(0x1310)=1;hub_match_frame(0,0,0,0,98000); /* Paused. */
    u=event(98000,HUB_PLAYING,1);assert(hub_job(&worker,u,session));
    cell(0x1310)=0;cell(0x1644)=4;cell(0x1820)=2150;cell(0x1828)=19;cell(0x1824)=7;
    hub_match_frame(1,0,0,0,98400);
    cell(0x1310)=2;cell(0x1820)=0;cell(0x1828)=0;cell(0x1824)=0;
    hub_match_frame(0,0,0,0,98600);
    u=event(98600,HUB_FINISHED,1);
    assert(u.solo&&u.stats.score==2150&&u.stats.kills==19&&u.stats.headshots==7&&u.stats.round==4);
    assert(hub_job(&worker,u,session)&&worker.seq==3&&strstr(worker.json,"\"state\":\"finished\""));
    hub_match_frame(0,0,0,0,98700);assert(!hub_take(&u,98700));
    /* Network transitions and private runs must never become solo reports. */
    for(unsigned k=0;k<4;k++){
        cell(0x1310)=0;cell(0x2108)=k==3?1:0;
        hub_match_frame(1,k==0,k==1,k==2,99000);
        cell(0x2108)=0;hub_match_frame(1,0,0,0,99100);
        cell(0x1310)=2;hub_match_frame(0,0,0,0,99200);
        assert(!hub_take(&u,99200));
    }
    for(unsigned k=0;k<4;k++){
        cell(0x1310)=0;hub_match_frame(1,0,0,0,100000);
        u=event(100000,HUB_PLAYING,1);assert(u.solo);
        if(k==0)cell(0x1020)=0; /* exited to menu */
        if(k==1)cell(0x1548)=911915992u; /* different map */
        if(k==2)cell(0x2108)=1; /* network roster appears */
        hub_match_frame(1,0,0,k==3,100100);
        u=event(100100,HUB_ABANDONED,1);assert(u.solo);
        cell(0x2108)=0;cell(0x1020)=2;cell(0x1548)=3692239767u;
        cell(0x1310)=2;hub_match_frame(0,0,0,0,100200);
        assert(!hub_take(&u,100200));
    }
    cell(0x1310)=0;hub_match_frame(1,0,0,0,101000);
    assert(hub_authorize(rev,0,0));hub_match_frame(1,0,0,0,101100);
    assert(!hub_take(&u,101100)); /* Consent withdrawn before delivery. */
    assert(hub_authorize(rev,0,1));
    cell(0x1310)=2;hub_match_frame(0,0,0,0,101200);
    assert(!hub_take(&u,101200));
    cell(0x1310)=0;hub_match_frame(1,0,0,0,102000);
    event(102000,HUB_PLAYING,1);
    hub_select_account("NewPlayer");assert(!hub_solo_enabled());
    assert(hub_authorize(atomic_load(&hub_epoch),0,1));
    hub_match_frame(1,0,0,0,102100);
    cell(0x1310)=2;hub_match_frame(0,0,0,0,102200);
    assert(!hub_take(&u,102200));
    hub_select_account("");cell(0x1310)=0;
    puts("PASS solo consent, scoreboard, pause, game over, abandonment, tools, network and profile isolation");
}
static void account_switches(void){
    HubUpdate item;
    char user[32]={0};
    uint8_t *profile=(uint8_t*)mem+0x3000;
    memset(profile,0,0x310);
    strcpy((char*)profile+0x2d5,"Primary");
    cell(0x3400)=0x2a3e20;cell(0x3938)=1;cell(0x3940)=0x3a00;cell(0x3a58)=0x3b00;
    hub_account_tick();hub_snapshot(user);assert(!*user);
    profile[0x2f7]=1;hub_account_tick();hub_snapshot(user);assert(!*user);
    hub_account_refresh(1);hub_snapshot(user);
    assert(!strcmp(user,"Primary")&&!hub_enabled()&&!hub_solo_enabled());
    profile[0x2f7]=0;hub_account_refresh(1);hub_snapshot(user);assert(!*user);
    profile[0x2f7]=1;
    cell(0x3b24)=2;hub_account_tick();
    unsigned first=hub_snapshot(user);assert(first&&!strcmp(user,"Primary"));
    assert(!hub_enabled());
    hub_registered(2,99000);
    assert(!hub_take(&item,99010));
    assert(hub_authorize(first,1,0));
    hub_game_frame(0,99100);
    assert(event(99100,HUB_WAITING,1).account_epoch==first);
    hub_depart(99150);event(99150,HUB_ABANDONED,1);
    hub_registered(2,100000);
    strcpy((char*)profile+0x2d5,"Second");
    hub_account_tick();
    unsigned next=hub_snapshot(user);
    assert(!strcmp(user,"Second")&&next!=first&&!hub_enabled());
    assert(!hub_authorize(first,1,0)&&!hub_take(&item,100001));
    assert(hub_authorize(next,0,0)&&!atomic_load(&hub_feed.guest_opt));
    hub_registered(2,100002);
    item=event(100003,HUB_WAITING,1);assert(item.account_epoch==next);
    profile[0x2f7]=0;hub_account_tick();
    hub_snapshot(user);assert(!*user&&!hub_enabled());
    strcpy((char*)profile+0x2d5,"Primary");profile[0x2f7]=1;
    hub_account_tick();
    unsigned back=hub_snapshot(user);
    assert(back!=first&&!strcmp(user,"Primary")&&!hub_enabled());
    assert(!hub_authorize(next,1,0)&&!hub_authorize(first,1,0));
    assert(hub_authorize(back,1,0));
    strcpy((char*)profile+0x2d5,"With spaces");
    hub_account_tick();hub_snapshot(user);
    assert(!strncmp(user,"Player_",7)&&strlen(user)==23&&!hub_enabled());
    puts("PASS authenticated account selection, A/B/A, delayed jobs, opt-in isolation and logout");
}
static void achievements(void){
    const unsigned rev=atomic_load(&hub_epoch);
    assert(hub_authorize(rev,0,0));
    HubUpdate u;
    HubWorker worker={.generation=19,.seq=3};
    strcpy(worker.session,session);
    cell(0x3000)=0x2a4e1c;cell(0x3478)=0x3800;cell(0x347c)=0;
    hub_achievements(200000);assert(!hub_take(&u,200000));
    atomic_store(&hub_feed.achievement_opt,rev);
    hub_achievements(202000);assert(hub_take(&u,202000)&&u.state==HUB_ACHIEVEMENTS);
    assert(hub_job(&worker,u,NULL)&&!strcmp(worker.json,"{\"ids\":[]}"));
    assert(!strcmp(worker.path,"/api/achievements"));
    hub_response(&worker,200,"{}");assert(worker.generation==19&&worker.seq==3&&!strcmp(worker.session,session));
    cell(0x347c)=2;cell(0x3800)=108;cell(0x3804)=1;
    hub_achievements(204000);assert(hub_take(&u,204000));
    assert(hub_job(&worker,u,NULL)&&!strcmp(worker.json,"{\"ids\":[1,108]}"));
    hub_response(&worker,503,"");hub_achievements(206000);assert(!hub_take(&u,206000));
    hub_achievements(265000);assert(hub_take(&u,265000));
    assert(hub_job(&worker,u,NULL));hub_response(&worker,200,"{}");
    cell(0x3800)=1;cell(0x3804)=108;hub_achievements(330000);assert(!hub_take(&u,330000));
    cell(0x3804)=17;hub_achievements(332000);assert(!hub_take(&u,332000));
    cell(0x3804)=1;hub_achievements(335000);assert(!hub_take(&u,335000));
    cell(0x347c)=107;hub_achievements(338000);assert(!hub_take(&u,338000));
    cell(0x347c)=2;cell(0x3478)=0x3ffc;hub_achievements(340000);assert(!hub_take(&u,340000));
    cell(0x3478)=0x3800;cell(0x347c)=106;
    for(unsigned i=1,n=0;i<=108;i++)if(i!=17&&i!=67)cell(0x3800+4*n++)=i;
    hub_achievements(343000);assert(hub_take(&u,343000)&&u.count==106);
    assert(hub_job(&worker,u,NULL)&&strstr(worker.json,",107,108]}")&&strlen(worker.json)<sizeof worker.json);
    cell(0x347c)=103;hub_achievements(346000);
    atomic_store(&hub_feed.achievement_opt,0);assert(!hub_take(&u,346000));
    atomic_store(&hub_feed.achievement_opt,rev);cell(0x347c)=98;hub_achievements(349000);
    hub_select_account("DifferentAccount");assert(!hub_take(&u,349000)&&!atomic_load(&hub_feed.achievement_opt));
    puts("PASS achievement opt-in, valid IDs, canonical upload, retries, full list and account isolation");
}
int main(void){
    HubUpdate u;
    cell(0x1000)=0x2b4784;cell(0x1020)=2;
    cell(0x1040)=0x1100;cell(0x1044)=1;
    cell(0x1100)=2;cell(0x1104)=0x1200;
    cell(0x1204)=0x1300;cell(0x1300)=0x2a9754;cell(0x1310)=0;
    cell(0x2000)=0x2b27e0;cell(0x2108)=2;cell(0x2104)=0x2200;
    cell(0x2200)=0x2300;cell(0x2204)=0x2400;
    cell(0x2300)=cell(0x2400)=0x2aca90;
    cell(0x23e0)=0x300;
    hub_registered(2,100);
    atomic_store(&hub_feed.enabled,1);
    hub_registered(4,110);hub_game_frame(1,120);
    assert(!hub_take(&u,121));
    hub_registered(2,200);
    unsigned generation=event(200,HUB_WAITING,1).generation;
    hub_feed.guests=3;hub_game_frame(0,250);event(250,HUB_WAITING,4);
    hub_feed.guests=1;hub_game_frame(0,260);event(260,HUB_WAITING,2);
    cell(0x23e0)=0x100;cell(0x24e0)=0x200; /* host is remote */
    hub_game_frame(1,300);
    assert(!hub_take(&u,301));
    cell(0x23e0)=0x300;cell(0x24e0)=0;
    hub_game_frame(1,400);
    assert(event(400,HUB_PLAYING,2).generation==generation);
    for(unsigned i=401;i<15400;i+=100)hub_game_frame(1,i);
    assert(!hub_take(&u,15399));
    hub_game_frame(1,15400);event(15400,HUB_PLAYING,2);
    cell(0x1310)=2;hub_game_frame(0,15500);event(15500,HUB_FINISHED,2);
    hub_game_frame(0,15600);assert(!hub_take(&u,15600));
    cell(0x1310)=0;
    hub_registered(2,16000);event(16000,HUB_WAITING,1);
    hub_depart(16200);event(16200,HUB_ABANDONED,1);
    hub_game_frame(1,16300);assert(!hub_take(&u,16300));
    hub_registered(2,17000);event(17000,HUB_WAITING,1);
    hub_game_frame(1,30000);event(30000,HUB_ABANDONED,1);
    hub_registered(2,31000);event(31000,HUB_WAITING,1);
    hub_game_frame(1,32000);event(32000,HUB_PLAYING,2);
    cell(0x2108)=99;hub_game_frame(1,37001);event(37001,HUB_ABANDONED,2);
    cell(0x2108)=2;
    hub_host_lobby(2,37100);event(37100,HUB_WAITING,1);
    hub_game_frame(1,37200);event(37200,HUB_PLAYING,2);
    cell(0x1310)=1;hub_game_frame(0,53000);event(53000,HUB_PLAYING,2);
    cell(0x1310)=2;hub_game_frame(0,61100);event(61100,HUB_FINISHED,2);
    cell(0x1310)=0;
    hub_registered(2,62000);event(62000,HUB_WAITING,1);
    atomic_store(&hub_feed.enabled,0);
    hub_game_frame(1,68000);assert(!hub_take(&u,68000));
    puts("PASS opt-in, lobby, seats, host role, heartbeat, results, exit and expiry");
    stats_and_guests();
    solo_scores();
    account_switches();
    achievements();
    return 0;
}
