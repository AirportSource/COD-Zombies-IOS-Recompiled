/* 1.5.0 co-op RTT. Observe existing gameplay sends and only credit a
 * cumulative ACK accepted by the game's own reliable UDP socket. No peer
 * probes, service fallback, payload writes or changes to the protocol. */
#include <iphlpapi.h>
#include <icmpapi.h>
#pragma comment(lib,"iphlpapi.lib")
#define ONLINE_SERVICE_V4 0xc30707c8u
static u32 rd(u32 p);

enum { RTT_UDP=0x2aedc8, RTT_TCP=0x2ad8c8, RTT_RING=1024 };
#define RTT_TIMEOUT 3.0
typedef struct {
    u32 seq;
    int retry;
    double sent,reply;
} RttFlight;
typedef struct {
    u32 player,id,sock,type,channel,serial;
    u32 tx,rx,ack;
    double last_tx,last_rx,updated,poll;
    int ms,history[3],pos;
    double stamp[3];
    RttFlight flight[RTT_RING];
} RttPeer;
static RttPeer rtt_peers[3];
static int rtt_count,rtt_host;
static unsigned rtt_revision;
static u32 rtt_manager,rtt_self;
static void rtt_clear(void){
    if(rtt_count){memset(rtt_peers,0,sizeof rtt_peers);rtt_revision++;}
    rtt_count=rtt_host=0;rtt_manager=rtt_self=0;
}

/* Host = bit 0 and local = bit 1 of player+0xe1. The first entry
 * need not be the host. Player entities can change while spectating. */
static int rtt_roster(void){
    u32 net=rd(0xa1513c),self=0,host=0,peers[4];
    if(!layout_ptr(net,0x10c))return 0;
    u32 n=rd(net+0x108),list=rd(net+0x104);
    if(n<2||n>4||!layout_ptr(list,4*n))return 0;
    for(u32 i=0;i<n;i++){
        u32 p=peers[i]=rd(list+4*i);
        if(!layout_ptr(p,0xe4)||rd(p)!=0x2aca90)return 0;
        for(u32 j=0;j<i;j++)if(p==peers[j])return 0;
        u32 flags=rd(p+0xe0);
        if(flags&0x200){if(self)return 0;self=p;}
        if(flags&0x100){if(host)return 0;host=p;}
    }
    if(!self||!host)return 0;
    if(rtt_manager!=net||rtt_self!=self||rtt_host!=(host==self))rtt_clear();
    rtt_manager=net;rtt_self=self;rtt_host=host==self;
    int count=0;
    for(u32 i=0;i<n;i++){
        u32 p=peers[i];
        if(p==self||(!rtt_host&&p!=host))continue;
        RttPeer *m=&rtt_peers[count++];
        u32 sock=rd(p+4),type=rd(sock),id=rd(p+0x10),channel=0,serial=0;
        if(!layout_ptr(sock,8)||!(rd(sock+4)&255))type=0;
        if(type==RTT_UDP&&layout_ptr(sock,0x70))channel=rd(sock+0x38);
        else if(type==RTT_TCP&&layout_ptr(sock,0x448)){
            channel=rd(sock+0x444)-3000;
            if(channel<32)serial=sockets[channel].serial;
            if(!serial)type=0;
        }else type=0;
        if(m->player!=p||m->id!=id||m->sock!=sock||m->type!=type||
           m->channel!=channel||m->serial!=serial){
            rtt_revision++;
            memset(m,0,sizeof *m);
            m->player=p;m->id=id;m->sock=sock;m->type=type;
            m->channel=channel;m->serial=serial;m->ms=-1;
            if(type==RTT_UDP)m->ack=rd(sock+0x6c);
            if(type==RTT_TCP){m->tx=sockets[channel].tx;m->rx=sockets[channel].rx;}
        }
    }
    for(int i=count;i<rtt_count;i++)memset(&rtt_peers[i],0,sizeof rtt_peers[i]);
    if(count!=rtt_count)rtt_revision++;
    rtt_count=count;
    return count;
}

/* Called on successful S3E datagram I/O on the game thread. The destination
 * is the one the game sees, before any NAT or VPN translation. Disambiguate
 * players behind a shared IP with port, channel and sequence. A receive
 * timestamp is only a hint until the engine advances its ACK watermark. */
static void ping_datagram(struct sockaddr_in v,int tx,const char *buf,int n){
    if(!show_ping||!rtt_count||n<19)return;
    const unsigned char *b=(const unsigned char *)buf;
    if(n!=19+((int)b[13]<<8)+b[14]||(b[4]&~0x1e))return;
    if(tx?!(b[4]&2):!(b[4]&4))return;
    u32 channel,number;
    memcpy(&channel,b,4);memcpy(&number,b+(tx?9:5),4);
    u32 seq=ntohl(number);
    if(!seq)return; /* initial ACK watermark is zero */
    for(int i=0;i<rtt_count;i++){
        RttPeer *m=rtt_peers+i;
        u32 s=m->sock;
        if(m->type!=RTT_UDP||rd(m->player+4)!=s||rd(s)!=RTT_UDP||
           rd(s+0x24)!=ntohl(v.sin_addr.s_addr)||(rd(s+0x28)&65535)!=ntohs(v.sin_port))continue;
        RttFlight *f=m->flight+seq%RTT_RING;
        if(tx){
            if(channel!=m->channel||seq>=rd(s+0x64))continue;
            if(f->seq==seq)f->retry=1; /* ambiguous ACK after retransmission */
            else if(seq==rd(s+0x64)-1)*f=(RttFlight){.seq=seq,.sent=wall()};
        }else if(f->seq==seq&&rd(s+0x6c)<seq)f->reply=wall();
    }
}

static void rtt_udp(RttPeer *m,double now){
    u32 ack=rd(m->sock+0x6c),next=rd(m->sock+0x64);
    if(ack<m->ack||next<m->tx){
        memset(m->flight,0,sizeof m->flight);
        memset(m->stamp,0,sizeof m->stamp);
        m->ack=ack;m->ms=-1;
    }
    m->tx=next;
    if(!ack||ack<=m->ack||ack>=next)return;
    m->ack=ack;
    RttFlight *f=m->flight+ack%RTT_RING;
    if(f->seq!=ack||f->retry)return;
    double end=f->reply?f->reply:now,elapsed=end-f->sent;
    if(elapsed<0||elapsed>RTT_TIMEOUT||now-end>RTT_TIMEOUT)return;
    int ms=(int)(elapsed*1000+.5),i=m->pos;
    m->stamp[i]=end;m->history[i]=ms;m->pos=(i+1)%3;
    /* Short median rejects a single scheduling spike without masking a
     * sustained latency change. Do not mix samples across a long gap. */
    int a=m->pos,b=(m->pos+1)%3;
    if(m->stamp[a]&&end-m->stamp[a]<=.5){
        int lo=min(m->history[a],m->history[b]),hi=max(m->history[a],m->history[b]);
        ms=max(lo,min(hi,ms));
    }
    m->ms=ms;m->updated=end;
}

/* Active echo is restricted to solo. Co-op reads the existing TCP channel. */
typedef struct {
    HANDLE thread;
    u32 address;
    DWORD result;
    int success;
    u32 sample_address;
    int ms;
    uint64_t next,valid;
} PingTask;
static PingTask server_meter;
static DWORD WINAPI meter_worker(void *arg){
    PingTask *task=arg;
    HANDLE icmp=IcmpCreateFile();
    task->success=0;
    if(icmp!=INVALID_HANDLE_VALUE){
        unsigned char payload[8]={'C','O','D','Z',0,0,0,0};
        struct {ICMP_ECHO_REPLY echo;unsigned char extra[64];} reply={0};
        if(IcmpSendEcho(icmp,task->address,payload,sizeof payload,NULL,&reply,sizeof reply,850)>0&&
           reply.echo.Status==IP_SUCCESS&&reply.echo.Address==task->address){
            task->success=1;task->result=reply.echo.RoundTripTime;
        }
        IcmpCloseHandle(icmp);
    }
    return 0;
}
static int echo_sample(u32 address,uint64_t now){
    PingTask *m=&server_meter;
    if(m->thread&&WaitForSingleObject(m->thread,0)==WAIT_OBJECT_0){
        CloseHandle(m->thread);m->thread=NULL;
        if(m->success&&m->address==address){
            m->sample_address=address;m->ms=(int)m->result;m->valid=now+5400;
        }
    }
    if(!m->thread&&(now>=m->next||m->address!=address)){
        m->address=address;m->next=now+2200;
        m->thread=CreateThread(NULL,0,meter_worker,m,0,NULL);
    }
    return m->sample_address==address&&now<m->valid?m->ms:-1;
}
static int tcp_sample(SOCKET s){
#ifdef SIO_TCP_INFO
    TCP_INFO_v0 info={0};
    DWORD version=0,bytes=0;
    if(!WSAIoctl(s,SIO_TCP_INFO,&version,sizeof version,&info,sizeof info,&bytes,NULL,NULL)&&bytes>=offsetof(TCP_INFO_v0,MinRttUs))
        return (int)((info.RttUs+500)/1000);
#endif
    return -1;
}
static void ping_label(wchar_t *out,int cap,int ms){
    if(ms<0)lstrcpynW(out,L"--",cap);
    else if(!ms)lstrcpynW(out,L"<1",cap);
    else swprintf(out,cap,L"%d",ms);
}
/* Matchmaking RTT is independent from host/peer latency. Never use a
 * gameplay socket or send extra traffic. Login and lobby can both be open.
 * Prefer the one with the most recent response, and flag idle samples. */
static int service_rtt(double now,int *ms,int *idle){
    typedef struct {u32 generation,rx;int value,valid;double received,next;} ServiceSample;
    static ServiceSample samples[32];
    ServiceSample *best=NULL;
    for(int i=0;i<32;i++){
        NetSlot *s=sockets+i;ServiceSample *p=samples+i;
        if(!s->serial||!s->online_service||s->udp||s->room_listener||
           s->connecting||!s->rx||!s->tx){p->generation=0;continue;}
        if(p->generation!=s->serial){
            *p=(ServiceSample){.generation=s->serial,.value=-1};
            struct sockaddr_in peer={0};int size=sizeof peer;
            if(getpeername(s->s,(struct sockaddr*)&peer,&size)!=0){p->generation=0;continue;}
            p->valid=size==sizeof peer&&peer.sin_family==AF_INET&&
                     ntohs(peer.sin_port)==3074&&ntohl(peer.sin_addr.s_addr)==ONLINE_SERVICE_V4;
        }
        if(!p->valid)continue;
        if(p->rx!=s->rx){p->received=now;p->rx=s->rx;}
        if(now>=p->next){p->next=now+1;p->value=tcp_sample(s->s);}
        if(!best||best->value<0||(p->value>=0&&p->received>best->received))best=p;
    }
    if(!best)return 0;
    *ms=best->value;*idle=best->value>=0&&now-best->received>15;
    return 1;
}
/* S3E TCP sockets carry the guest handle at +0x444. Only query the
 * remote player's connection, never an arbitrary open TCP socket. */
static void rtt_tcp(RttPeer *m,double now){
    NetSlot *s=sockets+m->channel;
    if(s->online_service||s->room_listener||s->connecting||s->udp){
        m->ms=-1;m->last_rx=m->last_tx=0;return;
    }
    if(s->tx!=m->tx){m->tx=s->tx;m->last_tx=now;}
    if(s->rx!=m->rx){m->rx=s->rx;m->last_rx=now;}
    if(!m->last_rx||!m->last_tx||now-min(m->last_rx,m->last_tx)>RTT_TIMEOUT){
        m->ms=-1;return;
    }
    if(now>=m->poll){
        m->poll=now+.2;m->ms=tcp_sample(s->s);m->updated=now;
    }
}
static const wchar_t *ping_readout(void){
    static wchar_t line[80];
    static int coop;
    static double next_log,next_solo;
    if(!network_ready||(!network_match&&!playing)){
        rtt_clear();coop=0;next_solo=0;return L"";
    }
    if(network_match)coop=1;
    if(!show_ping){rtt_clear();return L"";}
    double now=wall();
    if(rtt_roster())coop=1;
    else rtt_clear();
    if(coop){
        next_solo=0;
        wchar_t labels[3][16]={L"--"};
        for(int i=0;i<rtt_count;i++){
            RttPeer *m=rtt_peers+i;
            if(m->type==RTT_UDP)rtt_udp(m,now);
            if(m->type==RTT_TCP)rtt_tcp(m,now);
            ping_label(labels[i],16,now-m->updated>RTT_TIMEOUT?-1:m->ms);
        }
        const wchar_t *role=!rtt_count?L"Peer":!rtt_host?L"Host":rtt_count>1?L"Peers":L"Peer";
        if(rtt_count<=1&&labels[0][0]==L'-')swprintf(line,80,L"%ls --",role);
        else swprintf(line,80,L"%ls %ls%ls%ls%ls%ls ms",role,labels[0],
                      rtt_count>=2?L"/":L"",labels[1],rtt_count>=3?L"/":L"",labels[2]);
        int service,idle;
        if(service_rtt(now,&service,&idle)){
            wchar_t label[16];ping_label(label,16,service);
            size_t used=wcslen(line);
            swprintf(line+used,80-used,L"   |   %ls %ls%ls",idle?L"Last server":L"Server",label,service<0?L"":L" ms");
        }
    }else if(now>=next_solo){
        next_solo=now+.35;
        int ms=echo_sample(htonl(ONLINE_SERVICE_V4),GetTickCount64());
        if(ms<0)for(int i=0;i<32;i++)if(sockets[i].serial&&sockets[i].online_service&&sockets[i].rx){
            ms=tcp_sample(sockets[i].s);if(ms>=0)break;
        }
        wchar_t label[16];ping_label(label,16,ms);
        swprintf(line,80,L"Server %ls ms",label);
    }
    if(!preview&&now>=next_log&&getenv("CODZ_PING_TEST")){
        fprintf(stderr,"METER %ls\n",line);next_log=now+.2;
    }
    return line;
}

/* Sample every frame. Limit expensive GDI / GL texture updates to 10 Hz.
 * Show role changes, lost/found connections and F4 immediately. */
static const wchar_t *ping_text(void){
    static wchar_t shown[80];
    static unsigned revision,missing;
    static double refresh;
    const wchar_t *latest=ping_readout();
    if(!*latest){shown[0]=0;return shown;}
    double now=wall();
    unsigned gaps=0;
    for(int i=0;i<rtt_count;i++)
        if(rtt_peers[i].ms<0||now-rtt_peers[i].updated>RTT_TIMEOUT)gaps|=1u<<i;
    if(shown[0]!=latest[0]||now>=refresh||revision!=rtt_revision||missing!=gaps){
        lstrcpynW(shown,latest,80);
        revision=rtt_revision;missing=gaps;refresh=now+.10;
    }
    return shown;
}
