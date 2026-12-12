/* Winsock implementation of the game's 1.5.0 S3E ABI. All callbacks run
   on the game thread, with guest offsets for handles, results and strings. */
#include "network.h"
#include <mstcpip.h>
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR,12)
#endif
#pragma comment(lib,"ws2_32.lib")
typedef struct s3e_inet_address NetAddr;
typedef struct {u32 fn,arg;} NetCallback;
typedef struct {
    SOCKET s;
    u32 serial,connecting,tx,rx,udp,room_listener,online_service;
    NetCallback connect,read,write,accept;
} NetSlot;
static NetSlot sockets[32];
#include "ping.inc"
static int online_service_active(void){
    for(int i=0;i<32;++i){
        NetSlot *s=sockets+i;
        if(s->online_service&&s->s&&s->s!=INVALID_SOCKET&&!s->connecting&&s->tx>=2&&s->rx>=2)return 1;
    }
    return 0;
}
static u32 generation,net_error;
/* Only count our own successful online game datagrams in the hidden test.
 * Never log a player's address, username, tokens or packet contents. */
static struct {u32 remote[2],local[2],overlay[2];} online_packets;
static void online_count(struct sockaddr_in v,int outgoing){
    u32 a=ntohl(v.sin_addr.s_addr);
    if(!a||a>=0xe0000000||a==0xc30707c8||ntohs(v.sin_port)==5351)return;
    if((a>>22)==0x191)online_packets.overlay[outgoing]++;
    else if((a>>24)==10||(a>>24)==127||(a>>16)==0xc0a8||(a>>20)==0xac1||
            (a>>16)==0xa9fe)online_packets.local[outgoing]++;
    else online_packets.remote[outgoing]++;
}
static NetCallback dns;
static u32 dns_dest,dns_ip;
static void net_shutdown(void){
    for(int i=0;i<32;++i)if(sockets[i].serial)closesocket(sockets[i].s);
    WSACleanup();
}
static int net_start(void){
    WSADATA data;
    if(WSAStartup(MAKEWORD(2,2),&data))return 0;
    atexit(net_shutdown);
    return 1;
}
static u32 net_code(int code){
    switch(code){
    case 0:return 0;
    case WSAEINVAL:case WSAEFAULT:return 1;
    case WSAEMFILE:return 2;
    case WSAEAFNOSUPPORT:case WSAEOPNOTSUPP:return 7;
    case WSAEWOULDBLOCK:return 1000;
    case WSAEINPROGRESS:return 1001;
    case WSAEALREADY:return 1002;
    case WSAENOTSOCK:return 1003;
    case WSAEMSGSIZE:return 1004;
    case WSAEADDRINUSE:return 1005;
    case WSAENETDOWN:case WSAENETUNREACH:case WSAEHOSTUNREACH:return 1006;
    case WSAECONNABORTED:case WSAECONNRESET:return 1007;
    case WSAEISCONN:return 1008;
    case WSAENOTCONN:return 1009;
    case WSAESHUTDOWN:return 1010;
    case WSAETIMEDOUT:return 1011;
    case WSAECONNREFUSED:return 1012;
    case WSAEACCES:return 1014;
    default:return 5;
    }
}
static u32 wrap_socket(SOCKET sock,int datagram){
    if(sock==INVALID_SOCKET){net_error=net_code(WSAGetLastError());return 0;}
    u_long nonblock=1;
    if(ioctlsocket(sock,FIONBIO,&nonblock)){
        net_error=net_code(WSAGetLastError());closesocket(sock);return 0;
    }
    BOOL yes=TRUE,no=FALSE;
    if(datagram){
        DWORD returned;
        WSAIoctl(sock,SIO_UDP_CONNRESET,&no,sizeof(no),NULL,0,&returned,NULL,NULL);
        setsockopt(sock,SOL_SOCKET,SO_BROADCAST,(char*)&yes,sizeof(yes));
    }else setsockopt(sock,IPPROTO_TCP,TCP_NODELAY,(char*)&yes,sizeof(yes));
    for(unsigned i=0;i<32;++i)if(!sockets[i].serial){
        sockets[i]=(NetSlot){.s=sock,.serial=++generation,.udp=datagram};return i+3000;
    }
    net_error=2;closesocket(sock);return 0;
}
static int from_guest(u32 p,struct sockaddr_in *v){
    memset(v,0,sizeof(*v));v->sin_family=AF_INET;
    if(!p)return 1;
    NetAddr *a=span(p,sizeof(NetAddr));
    if(a->local){net_error=7;return 0;}
    v->sin_addr.s_addr=a->ip_address;v->sin_port=a->port;return 1;
}
static void to_guest(u32 p,struct sockaddr_in *v){
    if(!p)return;
    NetAddr *a=span(p,sizeof(NetAddr));memset(a,0,sizeof(*a));
    a->ip_address=v->sin_addr.s_addr;a->port=v->sin_port;
    inet_ntop(AF_INET,&v->sin_addr,a->string,sizeof a->string);
}
static void fire_net(NetCallback *cb,u32 handle,u32 param){
    NetCallback snapshot=*cb;*cb=(NetCallback){0};
    if(snapshot.fn)invoke(snapshot.fn,handle,param,snapshot.arg,0);
}
/* Only sockets admitted in the lobby can enter the game's accept queue.
 * Wait for the first game bytes without consuming them. */
static RoomPeer *incoming_room_peer(void){
    for(int i=0;i<3;i++){
        RoomPeer *p=room.peer+i;
        if(p->state!=R_HANDOFF||p->s==INVALID_SOCKET)continue;
        fd_set read={0};FD_SET(p->s,&read);
        struct timeval zero={0};
        if(select(0,&read,NULL,NULL,&zero)>0)return p;
    }
    return NULL;
}
static void network_pump(void){
    static int busy;
    static u32 result;
    if(!network_ready||busy)return;
    busy=1;
    if(hub.active)hub_tick();
    if(waw.enabled&&!room.error[0]&&!waw_tick()){
        room_error(L"Lost connection to the relay.");
        if(room.complete)waw_clear();
    }
    lan_pump();
    if(room.active&&room.connected<room.count-1){
        for(int i=0;i<32;i++){
            NetSlot *z=sockets+i;
            if(z->serial&&z->room_listener&&z->accept.fn&&incoming_room_peer()){
                net_error=0;fire_net(&z->accept,i+3000,0);
            }
        }
    }
    if(dns.fn){
        NetCallback cb=dns;dns=(NetCallback){0};
        struct sockaddr_in v={.sin_family=AF_INET};v.sin_addr.s_addr=dns_ip;
        if(dns_ip)to_guest(dns_dest,&v);
        net_error=dns_ip?0:1013;
        invoke(cb.fn,dns_ip?dns_dest:0,cb.arg,0,0);
    }
    fd_set readers={0},writers={0},errors={0};
    u32 version[32]={0};
    for(int i=0;i<32;i++){
        NetSlot *z=sockets+i;
        if(!z->serial)continue;
        if(!z->room_listener&&(z->read.fn||z->accept.fn))FD_SET(z->s,&readers);
        if(z->write.fn||z->connecting)FD_SET(z->s,&writers);
        if(z->connecting)FD_SET(z->s,&errors);
        version[i]=z->serial;
    }
    struct timeval zero={0};
    if((readers.fd_count||writers.fd_count)&&select(0,&readers,&writers,&errors,&zero)>0){
        for(int i=0;i<32;i++){
            NetSlot *z=sockets+i;u32 ver=version[i],id=i+3000;
            if(!ver||z->serial!=ver)continue;
            int wr=FD_ISSET(z->s,&writers),rr=FD_ISSET(z->s,&readers);
            if(z->connecting&&(wr||FD_ISSET(z->s,&errors))){
                int err=0,len=sizeof(err);
                if(getsockopt(z->s,SOL_SOCKET,SO_ERROR,(char*)&err,&len))err=WSAGetLastError();
                z->connecting=0;net_error=net_code(err);
                if(!result)result=bytes(4);
                word(result)=err!=0;
                fprintf(stderr,"NET %s completed error=%d\n",z->udp?"UDP":"TCP",err);
                fire_net(&z->connect,id,result);
            }
            if(z->serial!=ver)continue;
            if(rr&&z->accept.fn){net_error=0;fire_net(&z->accept,id,0);}
            else if(rr&&z->read.fn){net_error=0;fire_net(&z->read,id,0);}
            if(z->serial==ver&&wr&&z->write.fn){net_error=0;fire_net(&z->write,id,0);}
        }
    }
    busy=0;
}
static u32 resolve_service(const char *name){
    static const char *names[]={"codzombies-iphone-live.auth.mmp3.demonware.net",
       "codzombies-iphone-live.lsg.mmp3.demonware.net","codzombies-iphone.stun.demonware.net"};
    for(int i=0;i<3;i++)if(!_stricmp(names[i],name)){
        if(room.active||(!preview&&getenv("CODZ_LOOP")))return 0;
        fprintf(stderr,"NET community %s\n",i==0?"auth":i==1?"lobby":"STUN");
        return htonl(0xc30707c8u); /* 195.7.7.200 */
    }
    struct in_addr ip;
    if(inet_pton(AF_INET,name,&ip)==1)return ip.s_addr;
    if(!_stricmp(name,"localhost"))return htonl(INADDR_LOOPBACK);
    return 0;
}
static u32 net_call(u32 t,u32 *r){
    u32 a=r[0],b=r[1],c=r[2],d=r[3];
    struct sockaddr_in v={.sin_family=AF_INET};struct sockaddr *sa=(struct sockaddr*)&v;
    int len=sizeof(v),n=0;
    static u32 textbuf,hostbuf,errbuf;
    if(t==0x20794)return net_error;
    if(t==0x20ac0){if(!errbuf)errbuf=copy_string("Network error");return errbuf;}
    net_error=0;
    switch(t){
    case 0x30b98:case 0x30bc4:return htonl(a);
    case 0x30c0c:case 0x30bf0:return htons((u_short)a);
    case 0x30c28:if(a&&b&&inet_pton(AF_INET,str(b),span(a,4))==1)return 0;net_error=1;return 1;
    case 0x30c38:
        if(!b){if(!textbuf)textbuf=bytes(160);b=textbuf;c=160;}
        if(c&&inet_ntop(AF_INET,&a,span(b,c),c))return b;
        net_error=1;return 0;
    case 0x30c48:{
        if(!a||!from_guest(a,&v))return 0;
        if(!textbuf)textbuf=bytes(160);
        char ip[16];inet_ntop(AF_INET,&v.sin_addr,ip,sizeof(ip));
        snprintf(span(textbuf,160),160,"%s:%u",ip,ntohs(v.sin_port));return textbuf;
    }
    case 0x30c58:{
        if(!a||!b){net_error=1;return 1;}
        u32 ip=resolve_service(str(a));
        if(c&&dns.fn){net_error=1002;return 1;}
        if(c){dns=(NetCallback){c,d};dns_dest=b;dns_ip=ip;return 0;}
        if(!ip){net_error=1013;return 1;}
        v.sin_addr.s_addr=ip;to_guest(b,&v);return 0;
    }
    case 0x30d24:dns=(NetCallback){0};return 0;
    case 0x30d88:
        if(!a)return 32;if(a==1||a==6)return 1;if(a==2)return 3;net_error=1;return UINT32_MAX;
    case 0x30dd8:
        if(!hostbuf)hostbuf=copy_string("CODZ-PC");
        return a==4?hostbuf:hostbuf+7;
    case 0x30e20:
        if(a>1||(b&&b!=2)){net_error=7;return 0;}
        return wrap_socket(socket(AF_INET,a?SOCK_DGRAM:SOCK_STREAM,0),a);
    }
    int io=t==0x312c4||t==0x3139c||t==0x31464||t==0x3153c;
    if(a-3000>=32||!sockets[a-3000].serial){net_error=1;return io?UINT32_MAX:t==0x31604?0:1;}
    NetSlot *z=sockets+(a-3000);SOCKET s=z->s;
    switch(t){
    case 0x31a00:closesocket(s);*z=(NetSlot){0};return 0;
    case 0x30ed8:z->write=(NetCallback){b,c};return 0;
    case 0x31090:z->read=(NetCallback){b,c};return 0;
    case 0x31164:case 0x31214:
        n=t==0x31164?getsockname(s,sa,&len):getpeername(s,sa,&len);
        if(!n&&waw.enabled&&t==0x31164)v.sin_addr.s_addr=room_address(room.seat);
        if(!n)to_guest(b,&v);break;
    case 0x31800:{
        if(!from_guest(b,&v))return 1;
        BOOL reuse=TRUE;
        if(c)setsockopt(s,SOL_SOCKET,SO_REUSEADDR,(char*)&reuse,sizeof(reuse));
        if(room.active){
            v.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
            if(!z->udp)v.sin_port=0;
        }
        n=bind(s,sa,len);
        if(!n)fprintf(stderr,"NET bind port=%u\n",ntohs(v.sin_port));
        break;
    }
    case 0x31750:
        if(room.active){z->room_listener=1;return 0;}
        n=listen(s,(int)b);break;
    case 0x31604:{
        SOCKET newfd;
        if(z->room_listener){
            RoomPeer *p=incoming_room_peer();
            if(!p){
                net_error=1000;
                if(c){z->accept=(NetCallback){c,d};z->read=(NetCallback){0};}
                return 0;
            }
            newfd=p->s;p->s=INVALID_SOCKET;
            getpeername(newfd,sa,&len);
            if(waw.enabled)v.sin_addr.s_addr=room_address(waw_peer_index(p->remote));
            room.connected++;
            fprintf(stderr,"ROOM accepted %d/%d\n",room.connected,room.count-1);
        }else newfd=accept(s,sa,&len);
        if(newfd==INVALID_SOCKET){
            net_error=net_code(WSAGetLastError());
            if(net_error==1000&&c){z->accept=(NetCallback){c,d};z->read=(NetCallback){0};}
            return 0;
        }
        z->accept=(NetCallback){0};to_guest(b,&v);return wrap_socket(newfd,0);
    }
    case 0x318d4:{
        if(!b||!from_guest(b,&v))return 1;
        if(room.active&&!room.host&&!room.connected&&!z->udp&&room.stage==4&&room.peer[0].state==R_HANDOFF&&
           peers[0].ip==v.sin_addr.s_addr&&ntohs(v.sin_port)==peers[0].port){
            closesocket(s);z->s=room.peer[0].s;room.peer[0].s=INVALID_SOCKET;
            room.connected=1;
            z->connecting=1;z->connect=(NetCallback){c,d};net_error=1001;
            fprintf(stderr,"ROOM guest connected\n");return 1;
        }
        if(waw.enabled&&!room.host&&room.stage==4&&room.connected&&!z->udp&&room.connected<room.count-1){
            for(int i=1;i<room.count;i++)if(i!=room.seat&&v.sin_addr.s_addr==room_address(i)){
                SOCKET peer=waw_dial(room.ids[i]);
                if(peer==INVALID_SOCKET)break;
                closesocket(s);z->s=peer;room.connected++;
                z->connecting=1;z->connect=(NetCallback){c,d};net_error=1001;
                fprintf(stderr,"ROOM mesh %d -> %d\n",room.seat,i);return 1;
            }
            fprintf(stderr,"ROOM unmatched peer %08lx\n",ntohl(v.sin_addr.s_addr));
        }
        if(room.active&&!z->udp){net_error=1006;return 1;}
        if(room.active&&z->udp)v.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        z->online_service=!z->udp&&ntohs(v.sin_port)==3074;
        n=connect(s,sa,len);int err=n?WSAGetLastError():0;
        fprintf(stderr,"NET %s connect port=%u result=%d\n",z->udp?"UDP":"TCP",ntohs(v.sin_port),err);
        if(err==WSAEISCONN)return 0;
        if(err&&err!=WSAEWOULDBLOCK&&err!=WSAEINPROGRESS&&err!=WSAEALREADY){net_error=net_code(err);return 1;}
        z->connecting=n||c;z->connect=(NetCallback){c,d};net_error=n?1001:0;return n!=0;
    }
    case 0x312c4:case 0x3139c:case 0x31464:case 0x3153c:{
        if(!b||c>INT_MAX){net_error=1;return UINT32_MAX;}
        char *buf=span(b,c);
        /* Rooms carry the entire game over WAW1. Never send the old
         * automatic router mapping requests or LAN probes in this mode. */
        if(room.active&&z->udp&&(t==0x31464||t==0x3139c))return c;
        if(t==0x31464){
            if(!from_guest(word(r[13]),&v))return UINT32_MAX;
            n=sendto(s,buf,c,0,sa,len);
        }else if(t==0x312c4){
            n=recvfrom(s,buf,c,0,sa,&len);
            if(n>=0)to_guest(word(r[13]),&v);
        }else n=t==0x3153c?recv(s,buf,c,0):send(s,buf,c,0);
        if(n>0){
            int tx=t==0x31464||t==0x3139c;
            if(z->udp&&(t==0x31464||t==0x312c4))ping_datagram(v,tx,buf,n);
            if(!preview&&z->udp&&(t==0x31464||t==0x312c4)&&getenv("CODZ_TEST_ONLINE"))
                online_count(v,tx);
            if((tx?z->tx++:z->rx++)<2)fprintf(stderr,"NET %s %s bytes=%d\n",z->udp?"UDP":"TCP",tx?"TX":"RX",n);
        }
        break;
    }
    default:reason=t;return 0;
    }
    if(n!=SOCKET_ERROR)return (u32)n;
    net_error=net_code(WSAGetLastError());
    return io?UINT32_MAX:1;
}
