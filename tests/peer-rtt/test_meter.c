/* Standalone meter tests. No game code, assets, profiles or external peers.
 * Synthetic roster and accepted ACK state, real ping.inc and Windows sockets. */
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mstcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <wchar.h>
#include <math.h>
#include <stddef.h>
#pragma comment(lib,"ws2_32.lib")
typedef uint32_t u32;
static int checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"%s:%d %s\n",__FILE__,__LINE__,#x);exit(1);}}while(0)
typedef struct {SOCKET s;u32 serial,connecting,tx,rx,udp,room_listener,online_service;} NetSlot;
static NetSlot sockets[32];
static int show_ping=1,network_ready=1,network_match=1,playing=1,preview=1;
static double tick=10;
static double wall(void){return tick;}
static double real_time(void){
    LARGE_INTEGER n,f;QueryPerformanceCounter(&n);QueryPerformanceFrequency(&f);
    return (double)n.QuadPart/f.QuadPart;
}
enum { NET=0x10000, LIST=0x11000, BASE=0x12000, END=0x20000 };
static u32 ram[END/4];
#define W(p) ram[(p)/4]
static int layout_ptr(u32 p,u32 n){return p>=NET&&!(p&3)&&p<END&&n<=END-p;}
static u32 rd(u32 p){return p==0xa1513c?NET:layout_ptr(p,4)?W(p):0;}
/* No worker can actually run, even on an accidental solo fallback. */
static int service_calls;
static HANDLE no_worker(LPSECURITY_ATTRIBUTES a,SIZE_T b,LPTHREAD_START_ROUTINE c,LPVOID d,DWORD e,LPDWORD f){
    (void)a;(void)b;(void)c;(void)d;(void)e;(void)f;service_calls++;return NULL;
}
/* Keep the real loopback socket for SIO_TCP_INFO. Substitute only its
 * observed address to test the community endpoint without contacting it. */
static SOCKET service_socket=INVALID_SOCKET;
static int observed_peer(SOCKET fd,struct sockaddr *addr,int *length){
    int status=getpeername(fd,addr,length);
    if(!status&&fd==service_socket&&addr->sa_family==AF_INET){
        struct sockaddr_in *v=(struct sockaddr_in*)addr;
        v->sin_addr.s_addr=htonl(0xc30707c8u);v->sin_port=htons(3074);
    }
    return status;
}
#define getpeername observed_peer
#define CreateThread no_worker
#include "ping.inc"
#undef getpeername
#undef CreateThread
static u32 player(int i){return BASE+0x1000*i;}
static u32 link_of(int i){return player(i)+0x200;}
static void expect(const wchar_t *s){
    const wchar_t *actual=ping_readout();
    if(wcscmp(s,actual)){fprintf(stderr,"wanted [%ls] got [%ls]\n",s,actual);exit(1);}
    checks++;
}
static struct sockaddr_in endpoint(int i){
    struct sockaddr_in v={0};v.sin_family=AF_INET;
    v.sin_addr.s_addr=htonl(rd(link_of(i)+0x24));
    v.sin_port=htons((unsigned short)rd(link_of(i)+0x28));return v;
}
static void roster(int n,int self,int host){
    network_match=playing=0;expect(L"");
    network_match=playing=1;
    memset(ram,0,sizeof ram);memset(sockets,0,sizeof sockets);
    W(NET)=0x2b27e0;W(NET+0x104)=LIST;W(NET+0x108)=n;
    for(int i=0;i<n;i++){
        u32 p=player(i),s=link_of(i);
        W(LIST+4*i)=p;W(p)=0x2aca90;W(p+0x10)=i;
        W(p+0xe0)=(i==self?0x200:0)|(i==host?0x100:0);
        W(p+4)=i==self?0:s;W(s)=RTT_UDP;W(s+4)=1;
        W(s+0x24)=0x64400001;W(s+0x28)=49000+i;
        W(s+0x38)=0xabcdef01;W(s+0x64)=1;
    }
    sockets[5]=(NetSlot){.serial=8,.tx=8,.rx=9,.online_service=1};
    sockets[6]=(NetSlot){.serial=9,.tx=99,.rx=99};
    ping_text();CHECK(rtt_count==(self==host?n-1:1));
}
static void encode(char *b,int n,int flags,u32 channel,u32 seq,u32 ack){
    memset(b,0,n);memcpy(b,&channel,4);b[4]=(char)flags;
    u32 be=htonl(ack);memcpy(b+5,&be,4);be=htonl(seq);memcpy(b+9,&be,4);
    unsigned short length=htons((unsigned short)(n-19));memcpy(b+13,&length,2);
}
static void send_seq(int i,u32 seq){
    char b[39];u32 s=link_of(i);
    if(seq>=W(s+0x64))W(s+0x64)=seq+1;
    encode(b,sizeof b,6,rd(s+0x38),seq,4);
    ping_datagram(endpoint(i),1,b,sizeof b);
}
static void receive_ack(int i,u32 seq,int accepted){
    char b[19];u32 s=link_of(i);
    encode(b,sizeof b,4,0x44332211,0,seq);
    ping_datagram(endpoint(i),0,b,sizeof b);
    if(accepted&&seq<rd(s+0x64)&&seq>rd(s+0x6c))W(s+0x6c)=seq;
}
static void step(int i,u32 seq,int ms){
    send_seq(i,seq);tick+=ms*.001;receive_ack(i,seq,1);ping_text();
}
static void deterministic(void){
    roster(4,1,2);expect(L"Host --");
    send_seq(0,1);send_seq(3,1);tick+=.004;
    receive_ack(0,1,1);receive_ack(3,1,1);expect(L"Host --");
    send_seq(2,1);tick+=.078;receive_ack(2,1,0);expect(L"Host --");
    tick+=.012;W(link_of(2)+0x6c)=1;expect(L"Host 78 ms");
    /* An engine-accepted ACK without the receive hint uses frame time. */
    send_seq(2,2);tick+=.082;W(link_of(2)+0x6c)=2;expect(L"Host 82 ms");
    step(2,3,179);expect(L"Host 82 ms");
    step(2,4,180);expect(L"Host 179 ms");
    step(2,5,39);step(2,6,38);expect(L"Host 39 ms");
    tick+=3.1;receive_ack(2,6,1);expect(L"Host --");
    step(2,7,300);expect(L"Host 300 ms");
    /* Timeouts, host departure, no service fallback until the menu. */
    W(NET+0x108)=1;expect(L"Peer --");network_match=0;expect(L"Peer --");
    CHECK(!service_calls);
    roster(4,0,0);expect(L"Peers --/--/-- ms");
    send_seq(1,1);send_seq(2,1);send_seq(3,1);
    tick+=.014;receive_ack(2,1,1);tick+=.039;receive_ack(1,1,1);
    tick+=.054;receive_ack(3,1,1);expect(L"Peers 53/14/107 ms");
    W(player(2)+0xe4)=0;expect(L"Peers 53/14/107 ms");
    W(player(2)+0x10)++;expect(L"Peers 53/--/107 ms");
    W(player(3)+0xe0)=0x100;expect(L"Peer --");
    W(player(0)+0xe0)=0x200;expect(L"Host --");
    step(3,2,70);expect(L"Host 70 ms");
    W(player(3)+0xe0)=0;expect(L"Peer --");
    puts("PASS roles, shared IP, different ports, spectator, host switch, solo isolation, median, timeout");

    roster(2,1,0);send_seq(0,1);tick+=.03;send_seq(0,1);
    tick+=.03;receive_ack(0,1,1);expect(L"Host --");
    send_seq(0,2);tick+=.01;send_seq(0,3);tick+=.1;receive_ack(0,3,1);
    expect(L"Host 100 ms");tick+=.07;receive_ack(0,2,1);expect(L"Host 100 ms");
    show_ping=0;expect(L"");show_ping=1;expect(L"Host --");
    send_seq(0,4);tick+=3.1;receive_ack(0,4,1);expect(L"Host --");
    send_seq(0,5);send_seq(0,5+RTT_RING);tick+=.030;
    receive_ack(0,5,1);expect(L"Host --");receive_ack(0,5+RTT_RING,1);expect(L"Host 30 ms");
    W(link_of(0)+0x64)=1;W(link_of(0)+0x6c)=0;expect(L"Host --");
    step(0,1,0);expect(L"Host <1 ms");W(link_of(0)+0x38)++;expect(L"Host --");
    W(link_of(0)+4)=0;expect(L"Host --");W(link_of(0)+4)=1;expect(L"Host --");
    W(player(0)+4)=0xffffffff;expect(L"Host --");
    W(NET+0x104)=END-4;expect(L"Peer --");
    roster(2,1,0);network_match=0;step(0,1,41);expect(L"Host 41 ms");
    network_ready=0;expect(L"");network_ready=1;expect(L"Host --");
    puts("PASS retransmit, reorder, late ACK, ring overwrite, F4, reset, invalid pointers, missed intro");
}
/* Multiple datagrams can be in flight while rendering. Drive a 50 Hz
 * sender and one cumulative response for every three sends. Lose every
 * fifth response and leave both accounts on the same virtual subnet. */
static void stream(int fps){
    roster(3,2,1);
    const int one_stage=2400;
    int delay[]={22,110,265,50};
    double start=tick;
    int previous=-1,frames=0,drops=0,replies=0;
    for(int stage=0;stage<4;stage++){
        int next_packet=0,send_count=0,ack_index=3,checks_in_stage=0;
        int target=delay[stage],base=stage*120;
        for(int frame=0;frame<fps*one_stage/1000;frame++){
            double to=(frame+1)*1000.0/fps;
            for(;;){
                int arrival=(ack_index-1)*20+target;
                if(ack_index>120)arrival=100000;
                int event=min(next_packet,arrival);
                if(event>to||event>=one_stage)break;
                tick=start+(stage*one_stage+event)*.001;
                if(event==next_packet){
                    send_seq(1,base+(++send_count));
                    /* Faster unrelated guest must not win. */
                    send_seq(0,base+send_count);receive_ack(0,base+send_count,1);
                    next_packet+=20;
                }else{
                    if(ack_index%15){receive_ack(1,base+ack_index,1);replies++;}
                    else drops++;
                    ack_index+=3;
                }
            }
            tick=start+(stage*one_stage+to)*.001;
            const wchar_t *label=ping_text();frames++;
            if(to>target+250){
                int shown=-1;
                CHECK(swscanf(label,L"Host %d ms",&shown)==1&&shown==target);
                checks_in_stage++;previous=shown;
            }
        }
        CHECK(checks_in_stage>0&&previous==target);
    }
    for(int i=1;i<=170;i++){tick+=.020;send_seq(1,480+i);ping_text();}
    expect(L"Host --");
    step(1,651,36);expect(L"Host 36 ms");
    printf("PASS %3d fps | %d frames, %d ACKs, %d lost | 22 -> 110 -> 265 -> 50 -> -- -> 36 ms\n",fps,frames,replies,drops);
}

static void badge(void){
    roster(2,1,0);CHECK(!wcscmp(ping_text(),L"Host --"));
    step(0,1,10);CHECK(!wcscmp(ping_text(),L"Host 10 ms"));
    step(0,2,24);CHECK(!wcscmp(ping_text(),L"Host 10 ms"));
    tick+=.105;CHECK(!wcscmp(ping_text(),L"Host 24 ms"));
    show_ping=0;CHECK(!*ping_text());show_ping=1;
    CHECK(!wcscmp(ping_text(),L"Host --"));
    step(0,3,7);CHECK(!wcscmp(ping_text(),L"Host 7 ms"));
    W(NET+0x108)=1;CHECK(!wcscmp(ping_text(),L"Peer --"));
    puts("PASS badge refresh cap, F4, peer departure");
}
static void malformed(void){
    roster(2,1,0);
    char b[49];u32 s=link_of(0);W(s+0x64)=3;
    encode(b,sizeof b,2,rd(s+0x38),1,0);
    for(int n=0;n<49;n++)ping_datagram(endpoint(0),1,b,n);
    b[4]=8;ping_datagram(endpoint(0),1,b,49);
    b[4]=6;b[1]^=1;ping_datagram(endpoint(0),1,b,49);b[1]^=1;
    ping_datagram(endpoint(1),1,b,49);
    tick+=.011;receive_ack(0,1,1);expect(L"Host --");
    send_seq(0,2);tick+=.040;receive_ack(0,2,1);expect(L"Host 40 ms");
    puts("PASS truncated, malformed, control and unrelated datagrams");
}
static SOCKET open_local(int kind,struct sockaddr_in *v){
    SOCKET s=socket(AF_INET,kind,0);CHECK(s!=INVALID_SOCKET);
    *v=(struct sockaddr_in){.sin_family=AF_INET};v->sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    int len=sizeof *v;CHECK(!bind(s,(struct sockaddr *)v,len));
    CHECK(!getsockname(s,(struct sockaddr *)v,&len));
    DWORD wait=1500;CHECK(!setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(char*)&wait,sizeof wait));return s;
}
static void tcp_local(void){
    struct sockaddr_in v,c;
    SOCKET server=open_local(SOCK_STREAM,&v),client=open_local(SOCK_STREAM,&c);
    CHECK(!listen(server,1));CHECK(!connect(client,(struct sockaddr*)&v,sizeof v));
    SOCKET peer=accept(server,NULL,NULL);CHECK(peer!=INVALID_SOCKET);
    roster(2,1,0);u32 s=link_of(0);
    W(s)=RTT_TCP;W(s+0x444)=3001;sockets[1]=(NetSlot){.s=client,.serial=3};
    expect(L"Host --");
    char b=0;
    CHECK(send(client,"a",1,0)==1&&recv(peer,&b,1,0)==1);
    CHECK(send(peer,"b",1,0)==1&&recv(client,&b,1,0)==1&&b=='b');
    sockets[1].tx++;sockets[1].rx++;tick+=.21;
    const wchar_t *label=ping_text();CHECK(wcsstr(label,L"Host ")&&!wcsstr(label,L"--"));
    printf("PASS real TCP loopback, SIO_TCP_INFO -> %ls\n",label);
    tick+=3.1;sockets[1].tx++;expect(L"Host --");
    sockets[1].rx++;ping_text();CHECK(rtt_peers[0].ms>=0);
    sockets[1].serial++;expect(L"Host --");
    sockets[1].online_service=1;sockets[1].tx++;sockets[1].rx++;expect(L"Host --");
    service_socket=client;sockets[1].serial++;tick+=.3;
    label=ping_text();
    CHECK(wcsstr(label,L"Host --   |   Server ")&&wcsstr(label,L" ms"));
    tick+=16;CHECK(wcsstr(ping_text(),L"Host --   |   Last server ")!=NULL);
    sockets[2]=sockets[1];sockets[2].serial++;tick+=.3;
    CHECK(wcsstr(ping_text(),L"Host --   |   Server ")!=NULL);
    sockets[2].serial=0;tick+=.3;CHECK(wcsstr(ping_text(),L"Last server ")!=NULL);
    sockets[1].rx++;tick+=.3;CHECK(wcsstr(ping_text(),L"Host --   |   Server ")!=NULL);
    service_socket=INVALID_SOCKET;sockets[1].serial++;expect(L"Host --");
    closesocket(client);closesocket(peer);closesocket(server);
    puts("PASS TCP disconnect, socket reuse, matchmaking exclusion");
}
static void udp_test(char **path){
    struct sockaddr_in host,client,from;
    SOCKET a,b=INVALID_SOCKET;
    if(path){
        a=socket(AF_INET,SOCK_DGRAM,0);CHECK(a!=INVALID_SOCKET);
        DWORD wait=2500;CHECK(!setsockopt(a,SOL_SOCKET,SO_RCVTIMEO,(char*)&wait,sizeof wait));
        host=(struct sockaddr_in){.sin_family=AF_INET,.sin_port=htons((unsigned short)atoi(path[1]))};
        CHECK(inet_pton(AF_INET,path[0],&host.sin_addr)==1);
    }else{
        a=open_local(SOCK_DGRAM,&client);b=open_local(SOCK_DGRAM,&host);
    }
    int len=sizeof from;
    roster(2,1,0);u32 s=link_of(0);
    W(s+0x24)=ntohl(host.sin_addr.s_addr);W(s+0x28)=ntohs(host.sin_port);
    u32 seq=0;
    int delay[]={20,80,160,320,40};
    if(path){delay[0]=0;W(s+0x38)=strtoul(path[2],NULL,10);ping_text();}
    for(int stage=0;stage<5;stage++){
        double observed[5],ended[5];int values[5];
        for(int j=0;j<5;j++){
            char message[63],wire[100],reply[19];
            encode(message,sizeof message,6,rd(s+0x38),++seq,45);
            W(s+0x64)=seq+1;
            double start;
            CHECK(sendto(a,message,sizeof message,0,(struct sockaddr*)&host,sizeof host)==sizeof message);
            start=tick=real_time();ping_datagram(host,1,message,sizeof message);
            if(!path){
                Sleep(delay[stage]/2);
                CHECK(recvfrom(b,wire,sizeof wire,0,(struct sockaddr*)&from,&len)==sizeof message);
                u32 seen;memcpy(&seen,wire+9,4);CHECK(ntohl(seen)==seq);
                encode(reply,sizeof reply,4,0x76543210,0,ntohl(seen));
                CHECK(sendto(b,reply,sizeof reply,0,(struct sockaddr*)&from,sizeof from)==sizeof reply);
                Sleep(delay[stage]/2);
            }
            CHECK(recvfrom(a,wire,sizeof wire,0,(struct sockaddr*)&from,&len)==sizeof reply);
            tick=real_time();ended[j]=tick;observed[j]=(tick-start)*1000;
            ping_datagram(from,0,wire,sizeof reply);
            u32 ack;memcpy(&ack,wire+5,4);CHECK(ntohl(ack)==seq);
            /* Simulate game acceptance. Inject additional render lag AFTER receive. */
            W(s+0x6c)=ntohl(ack);Sleep(8);tick=real_time();
            const wchar_t *line=ping_readout();
            ping_text();
            if(!wcscmp(line,L"Host <1 ms"))values[j]=0;
            else CHECK(swscanf(line,L"Host %d ms",&values[j])==1);
            RttPeer *m=&rtt_peers[0];int raw=m->history[(m->pos+2)%3];
            CHECK(fabs(raw-observed[j])<=3.0);
            if(j>=2&&ended[j]-ended[j-2]<=.5){
                int lo=1000000,hi=0,total=0;
                for(int k=j-2;k<=j;k++){int ms=(int)(observed[k]+.5);lo=min(lo,ms);hi=max(hi,ms);total+=ms;}
                CHECK(abs(values[j]-(total-lo-hi))<=3);
            }else if(j>=2)CHECK(values[j]==raw);
        }
        Sleep(110);tick=real_time();
        const wchar_t *hud=ping_text();
        CHECK(!wcscmp(hud,ping_readout()));
        printf("UDP added %3d ms | measured %5.1f %5.1f %5.1f %5.1f %5.1f | filtered %3d %3d %3d %3d %3d | %ls\n",
               delay[stage],observed[0],observed[1],observed[2],observed[3],observed[4],
               values[0],values[1],values[2],values[3],values[4],hud);
    }
    closesocket(a);if(b!=INVALID_SOCKET)closesocket(b);
    tick+=3.01;CHECK(!wcscmp(ping_text(),L"Host --"));puts("PASS UDP test end -> Host --");
}
int main(int argc,char **argv){
    WSADATA ws;CHECK(!WSAStartup(MAKEWORD(2,2),&ws));
    if(argc==4){
        udp_test(argv+1);CHECK(!service_calls);WSACleanup();return 0;
    }
    deterministic();badge();malformed();
    stream(30);stream(60);stream(90);stream(120);stream(240);
    tcp_local();udp_test(NULL);
    CHECK(service_calls==0);puts("PASS zero service and ICMP requests in co-op");
    network_match=playing=0;expect(L"");
    W(NET+0x108)=0;playing=1;
    sockets[5].serial=0;expect(L"Server -- ms");CHECK(service_calls==1);
    WSACleanup();printf("PASS %d checks\n",checks);
    return 0;
}
