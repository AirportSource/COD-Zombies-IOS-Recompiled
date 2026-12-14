/* POSIX implementation of the game's 1.5.0 S3E socket ABI for the lifted
 * engine. Structure and guest-offset handling follow the Win64 net.inc;
 * room routing and error mapping follow the ARM32 network.c (adapted from
 * Producdevity/cod-boz-port src/s3e_socket.c, MIT, see
 * third_party/LICENSE-cod-boz-port.txt). Callbacks run on the game thread. */
#include "network.h"
typedef struct s3e_inet_address NetAddr;
typedef struct {u32 fn,arg;} NetCallback;
typedef struct {
    int s;
    u32 serial,connecting,tx,rx,udp,room_listener;
    NetCallback connect,read,write,accept;
} NetSlot;
static NetSlot sockets[32];
#define CODZ_RTT_COUNT 32
#define CODZ_RTT_LIVE(i) (sockets[i].serial&&!sockets[i].connecting&&!sockets[i].udp&&!sockets[i].room_listener&&sockets[i].rx&&sockets[i].tx)
#define CODZ_RTT_FD(i) sockets[i].s
#include "../service_rtt.h"
static u32 generation,net_error;
static NetCallback dns;
static u32 dns_dest,dns_ip;
static u32 net_code(int code){
    switch(code){
    case 0:return 0;
    case EPERM:case EACCES:return 1014;
    case EBADF:case EINVAL:case EADDRNOTAVAIL:case EFAULT:return 1;
    case EAGAIN:return 1000;
    case EPIPE:case ESHUTDOWN:return 1010;
    case ENOTSOCK:return 1003;
    case EMSGSIZE:return 1004;
    case EAFNOSUPPORT:case EPROTONOSUPPORT:case EOPNOTSUPP:return 7;
    case EADDRINUSE:return 1005;
    case ENETUNREACH:case ENETDOWN:case EHOSTUNREACH:return 1006;
    case ECONNABORTED:case ECONNRESET:return 1007;
    case EISCONN:return 1008;
    case ENOTCONN:return 1009;
    case ETIMEDOUT:return 1011;
    case ECONNREFUSED:return 1012;
    case EALREADY:return 1002;
    case EINPROGRESS:return 1001;
    case EMFILE:case ENFILE:return 2;
    default:return 5;
    }
}
static u32 wrap_socket(int fd,int datagram){
    if(fd<0){net_error=net_code(errno);return 0;}
    int on=1;
    if(ioctl(fd,FIONBIO,&on)){net_error=net_code(errno);close(fd);return 0;}
    fcntl(fd,F_SETFD,FD_CLOEXEC);
    if(datagram)setsockopt(fd,SOL_SOCKET,SO_BROADCAST,&on,sizeof on);
    else setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&on,sizeof on);
    for(unsigned i=0;i<32;++i)if(!sockets[i].serial){
        sockets[i]=(NetSlot){.s=fd,.serial=++generation,.udp=(u32)datagram};return i+3000;
    }
    net_error=2;close(fd);return 0;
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
void codz_net_pump(void){
    static int busy;
    static u32 result;
    if(busy)return;
    busy=1;
    codz_lan_pump();
    if(codz_room_active()){
        for(int i=0;i<32;i++){
            NetSlot *z=sockets+i;
            if(z->serial&&z->room_listener&&z->accept.fn&&codz_room_incoming()){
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
    struct pollfd fds[32];u32 slot[32],version[32];nfds_t count=0;
    for(int i=0;i<32;i++){
        NetSlot *z=sockets+i;
        if(!z->serial||z->room_listener)continue;
        short events=0;
        if(z->read.fn||z->accept.fn)events|=POLLIN;
        if(z->write.fn||z->connecting)events|=POLLOUT;
        if(!events)continue;
        fds[count]=(struct pollfd){.fd=z->s,.events=events};slot[count]=(u32)i;version[count]=z->serial;count++;
    }
    if(count&&poll(fds,count,0)>0){
        for(nfds_t k=0;k<count;k++){
            short ev=fds[k].revents;
            if(!ev)continue;
            NetSlot *z=sockets+slot[k];u32 ver=version[k],id=slot[k]+3000;
            if(z->serial!=ver)continue;
            int failed=(ev&(POLLERR|POLLHUP|POLLNVAL))!=0,wr=(ev&POLLOUT)||failed,rr=(ev&POLLIN)||failed;
            if(z->connecting&&wr){
                int err=0;socklen_t len=sizeof err;
                if(getsockopt(z->s,SOL_SOCKET,SO_ERROR,&err,&len))err=errno;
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
    for(int i=0;i<3;i++)if(!strcasecmp(names[i],name)){
        fprintf(stderr,"NET community %s\n",i==0?"auth":i==1?"lobby":"STUN");
        return htonl(0xc30707c8u); /* 195.7.7.200 */
    }
    struct in_addr ip;
    if(inet_pton(AF_INET,name,&ip)==1)return ip.s_addr;
    if(!strcasecmp(name,"localhost"))return htonl(INADDR_LOOPBACK);
    struct addrinfo hints={.ai_family=AF_INET},*list=NULL;
    u32 found=0;
    if(!getaddrinfo(name,NULL,&hints,&list)&&list&&list->ai_family==AF_INET)
        found=((struct sockaddr_in*)list->ai_addr)->sin_addr.s_addr;
    if(list)freeaddrinfo(list);
    return found;
}
/* Returns 1 and sets *out when t is a socket service. */
int codz_net_call(u32 t,u32 *r,u32 *out){
    if(!((t>=0x30b98&&t<=0x31a00)||t==0x20794||t==0x20ac0))return 0;
    *out=0;
    u32 a=r[0],b=r[1],c=r[2],d=r[3];
    struct sockaddr_in v={.sin_family=AF_INET};struct sockaddr *sa=(struct sockaddr*)&v;
    socklen_t len=sizeof(v);ssize_t n=0;
    static u32 textbuf,hostbuf,errbuf;
#define RET(x) do{*out=(u32)(x);return 1;}while(0)
    if(t==0x20794)RET(net_error);
    if(t==0x20ac0){if(!errbuf)errbuf=copy_string("Network error");RET(errbuf);}
    net_error=0;
    switch(t){
    case 0x30b98:case 0x30bc4:RET(htonl(a));
    case 0x30c0c:case 0x30bf0:RET(htons((uint16_t)a));
    case 0x30c28:if(a&&b&&inet_pton(AF_INET,str(b),span(a,4))==1)RET(0);net_error=1;RET(1);
    case 0x30c38:
        if(!b){if(!textbuf)textbuf=bytes(160);b=textbuf;c=160;}
        if(c&&inet_ntop(AF_INET,&a,span(b,c),c))RET(b);
        net_error=1;RET(0);
    case 0x30c48:{
        if(!a||!from_guest(a,&v))RET(0);
        if(!textbuf)textbuf=bytes(160);
        char ip[16];inet_ntop(AF_INET,&v.sin_addr,ip,sizeof(ip));
        snprintf(span(textbuf,160),160,"%s:%u",ip,ntohs(v.sin_port));RET(textbuf);
    }
    case 0x30c58:{
        if(!a||!b){net_error=1;RET(1);}
        if(c&&dns.fn){net_error=1002;RET(1);}
        u32 ip=resolve_service(str(a));
        if(c){dns=(NetCallback){c,d};dns_dest=b;dns_ip=ip;RET(0);}
        if(!ip){net_error=1013;RET(1);}
        v.sin_addr.s_addr=ip;to_guest(b,&v);RET(0);
    }
    case 0x30d24:dns=(NetCallback){0};RET(0);
    case 0x30d88:
        if(!a)RET(32);if(a==1||a==6)RET(1);if(a==2)RET(3);net_error=1;RET(UINT32_MAX);
    case 0x30dd8:
        if(!hostbuf)hostbuf=copy_string("localhost");
        RET(a==4?hostbuf:hostbuf+9);
    case 0x30e20:
        if(a>1||(b&&b!=2)){net_error=7;RET(0);}
        {u32 h=wrap_socket(socket(AF_INET,a?SOCK_DGRAM:SOCK_STREAM,0),(int)a);
        fprintf(stderr,"NET create %s handle=%u\n",a?"UDP":"TCP",h);RET(h);}
    }
    int io=t==0x312c4||t==0x3139c||t==0x31464||t==0x3153c;
    if(a-3000>=32||!sockets[a-3000].serial){net_error=1;RET(io?UINT32_MAX:t==0x31604?0:1);}
    NetSlot *z=sockets+(a-3000);int s=z->s;
    switch(t){
    case 0x31a00:close(s);*z=(NetSlot){0};RET(0);
    case 0x30ed8:z->write=(NetCallback){b,c};RET(0);
    case 0x31090:z->read=(NetCallback){b,c};z->accept=(NetCallback){0};RET(0);
    case 0x31164:case 0x31214:
        n=t==0x31164?getsockname(s,sa,&len):getpeername(s,sa,&len);
        if(!n&&t==0x31164&&codz_room_active()){v.sin_family=AF_INET;v.sin_addr.s_addr=codz_room_ip();}
        if(!n)to_guest(b,&v);break;
    case 0x31800:{
        if(!from_guest(b,&v))RET(1);
        int reuse=1;
        if(c)setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof(reuse));
        if(codz_room_active()){
            v.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
            if(!z->udp)v.sin_port=0;
        }
        n=bind(s,sa,sizeof v);
        if(!n)fprintf(stderr,"NET bind %s port=%u\n",z->udp?"UDP":"TCP",ntohs(v.sin_port));
        break;
    }
    case 0x31750:
        if(codz_room_active()){z->room_listener=1;RET(0);}
        n=listen(s,(int)b);break;
    case 0x31604:{
        int fd;
        if(z->room_listener)fd=codz_room_accept(&v);
        else fd=accept(s,sa,&len);
        if(fd<0){
            net_error=net_code(errno);
            if(net_error==1000&&c){z->accept=(NetCallback){c,d};z->read=(NetCallback){0};}
            RET(0);
        }
        z->accept=(NetCallback){0};to_guest(b,&v);RET(wrap_socket(fd,0));
    }
    case 0x318d4:{
        if(!b||!from_guest(b,&v))RET(1);
        if(codz_room_active()){
            if(!z->udp){
                int fd=codz_room_connect(&v);
                if(fd<0){net_error=1012;RET(1);}
                close(s);z->s=fd;
                int on=1;ioctl(fd,FIONBIO,&on);
                z->connecting=1;z->connect=(NetCallback){c,d};net_error=1001;RET(1);
            }
            v.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        }
        n=connect(s,sa,sizeof v);int err=n?errno:0;
        fprintf(stderr,"NET %s connect port=%u result=%d\n",z->udp?"UDP":"TCP",ntohs(v.sin_port),err);
        if(err==EISCONN)RET(0);
        if(err&&err!=EINPROGRESS&&err!=EALREADY&&err!=EAGAIN){net_error=net_code(err);RET(1);}
        z->connecting=n||c;z->connect=(NetCallback){c,d};net_error=n?1001:0;RET(n!=0);
    }
    case 0x312c4:case 0x3139c:case 0x31464:case 0x3153c:{
        if(!b||c>INT_MAX){net_error=1;RET(UINT32_MAX);}
        char *buf=span(b,c);
        /* Rooms carry the entire game over WAW1. Never send the old
         * automatic router mapping requests or LAN probes in this mode. */
        if(codz_room_active()&&z->udp&&(t==0x31464||t==0x3139c))RET(c);
        if(t==0x31464){
            if(!from_guest(word(r[13]),&v))RET(UINT32_MAX);
            n=sendto(s,buf,c,MSG_NOSIGNAL,sa,sizeof v);
        }else if(t==0x312c4){
            n=recvfrom(s,buf,c,0,sa,&len);
            if(n>=0)to_guest(word(r[13]),&v);
        }else n=t==0x3153c?recv(s,buf,c,0):send(s,buf,c,MSG_NOSIGNAL);
        if(n>0){
            int tx=t==0x31464||t==0x3139c;
            if((tx?z->tx++:z->rx++)<2)fprintf(stderr,"NET %s %s bytes=%zd\n",z->udp?"UDP":"TCP",tx?"TX":"RX",n);
        }
        break;
    }
    default:return 0;
    }
    if(n>=0)RET((u32)n);
    net_error=net_code(errno);
    RET(io?UINT32_MAX:1);
#undef RET
}
