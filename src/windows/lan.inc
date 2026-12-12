/* IPv4 DNS-SD discovery for the original Wi-Fi mode. The game itself
   handles the join, match rules and gameplay over the regular sockets. */
#include "third_party/mdns_wire.c"
#define SEARCH_ID 4001
#define PUBLISH_ID 4002
static const char lan_type[]="_CODWAW_IPHONE._tcp";
static struct {
    SOCKET s;
    struct sockaddr_in dst;
    struct in_addr ip;
    char name[64],host[64],txt[8][256];
    u32 count,found,update,lost,user,packet;
    unsigned short port;
    ULONGLONG send_at,query_at,poll_at;
} lan={.s=INVALID_SOCKET};
static struct Peer {u32 ip;unsigned short port;ULONGLONG expires;unsigned hash;} peers[16];
static void announce(int goodbye);
static void close_lan(void){
    if(lan.s!=INVALID_SOCKET){
        if(lan.port)announce(1);
        closesocket(lan.s);lan.s=INVALID_SOCKET;
    }
}
static int open_lan(void){
    if(room.active){
        if(room.complete)return 0;
        strcpy(lan.host,"codz-room");
        lan.ip.s_addr=htonl(INADDR_LOOPBACK);
        return 1;
    }
    if(lan.s!=INVALID_SOCKET)return 1;
    int loop=!preview&&getenv("CODZ_LOOP");
    lan.dst.sin_family=AF_INET;
    lan.dst.sin_port=htons(loop?15353:5353);
    lan.dst.sin_addr.s_addr=htonl(0xe00000fb);
    lan.ip.s_addr=htonl(INADDR_LOOPBACK);
    if(!loop){
        SOCKET probe=socket(AF_INET,SOCK_DGRAM,0);
        struct sockaddr_in local={0};int size=sizeof local;
        if(!connect(probe,(struct sockaddr*)&lan.dst,sizeof lan.dst)&&
            !getsockname(probe,(struct sockaddr*)&local,&size))lan.ip=local.sin_addr;
        closesocket(probe);
    }
    SOCKET s=socket(AF_INET,SOCK_DGRAM,0);
    if(s==INVALID_SOCKET)return 0;
    BOOL yes=1;u_long nb=1;DWORD ttl=1;
    setsockopt(s,SOL_SOCKET,SO_REUSEADDR,(char*)&yes,sizeof yes);
    struct sockaddr_in addr=lan.dst;addr.sin_addr.s_addr=INADDR_ANY;
    struct ip_mreq membership={.imr_multiaddr=lan.dst.sin_addr,.imr_interface=lan.ip};
    if(bind(s,(struct sockaddr*)&addr,sizeof addr)||ioctlsocket(s,FIONBIO,&nb)||
       setsockopt(s,IPPROTO_IP,IP_ADD_MEMBERSHIP,(char*)&membership,sizeof membership)||
       setsockopt(s,IPPROTO_IP,IP_MULTICAST_IF,(char*)&lan.ip,sizeof lan.ip)){
        fprintf(stderr,"LAN setup error=%d\n",WSAGetLastError());closesocket(s);return 0;
    }
    setsockopt(s,IPPROTO_IP,IP_MULTICAST_TTL,(char*)&ttl,sizeof ttl);
    setsockopt(s,IPPROTO_IP,IP_MULTICAST_LOOP,(char*)&yes,sizeof yes);
    snprintf(lan.host,sizeof lan.host,"codz-%.10s",pc_id);
    lan.s=s;atexit(close_lan);return 1;
}
static void lan_send(unsigned char *buf,size_t n){
    if(sendto(lan.s,(char*)buf,(int)n,0,(struct sockaddr*)&lan.dst,sizeof lan.dst)<0)
        fprintf(stderr,"LAN announce error=%d\n",WSAGetLastError());
}
static void announce(int goodbye){
    struct mdns_wire_txt_string txt[8];
    for(u32 i=0;i<lan.count;i++)txt[i]=(struct mdns_wire_txt_string){(unsigned char*)lan.txt[i],strlen(lan.txt[i])};
    struct mdns_wire_service msg={.service_type=lan_type,.domain="local",.instance=lan.name,.host=lan.host,
        .port=lan.port,.txt=txt,.txt_count=lan.count};
    memcpy(msg.ipv4,&lan.ip,4);
    struct mdns_wire_response_options options={MDNS_WIRE_RESPONSE_FLAGS,6,!goodbye,goodbye!=0};
    unsigned char buf[4096];size_t n=0;
    if(!mdns_wire_build_service_response(buf,sizeof buf,&msg,&options,&n)){
        if(!room.active)lan_send(buf,n);
        else if(room.host&&!goodbye&&!room.service_len){
            if(!n||n>sizeof room.service){room_error(L"Invalid match listing.");return;}
            memcpy(room.service,buf,n);room.service_len=(u32)n;
            for(int i=0;i<3;i++){
                RoomPeer *p=room.peer+i;
                if(p->state!=R_MAP)continue;
                if(!room_send(p,R_SERVICE)){room_error(L"A player left the room.");return;}
                p->state=R_HANDOFF;
            }
            fprintf(stderr,"ROOM sent service %u bytes\n",room.service_len);
        }
    }else if(room.active)room_error(L"Could not list the match.");
    lan.send_at=GetTickCount64()+1250;
}
static void lan_text(u32 count,u32 pointers){
    lan.count=pointers&&count<=8?count:0;
    for(u32 i=0;i<lan.count;i++){
        u32 value=word(pointers+4*i);
        snprintf(lan.txt[i],sizeof(lan.txt[i]),"%.255s",value?str(value):"");
    }
}
static u32 lan_call(u32 index,u32 *r){
    u32 a=r[0],b=r[1],c=r[2],d=r[3],e=word(r[13]),f=word(r[13]+4);
    switch(index){
    case 0:
        if(!a||_stricmp(str(a),lan_type)||!open_lan())return 0;
        memset(peers,0,sizeof peers);
        lan.found=c;lan.update=d;lan.lost=e;lan.user=f;lan.query_at=0;
        fprintf(stderr,"LAN searching\n");return SEARCH_ID;
    case 1:lan.found=lan.update=lan.lost=0;return 0;
    case 2:
        if(room.active&&(!room.host||room.complete)){
            room_error(L"Could not find the host's match.");return 0;
        }
        if(!a||!b||!c||_stricmp(str(c),lan_type)||!open_lan())return 0;
        snprintf(lan.name,sizeof lan.name,"%.63s",str(b));
        lan.port=ntohs((u_short)a);lan_text(e,f);
        fprintf(stderr,"LAN publishing port=%u txt=%u\n",lan.port,lan.count);
        announce(0);return PUBLISH_ID;
    case 3:if(!lan.port)return 1;lan_text(b,c);announce(0);return 0;
    case 4:if(lan.port)announce(1);lan.port=0;return 0;
    }
    return 1;
}
static void forget_peer(int slot){
    peers[slot]=(struct Peer){0};
    if(lan.lost)invoke(lan.lost,SEARCH_ID,4100+slot,lan.user,0);
}
static void lan_response(struct mdns_wire_packet *msg,u32 ip,ULONGLONG time){
    const struct mdns_wire_record *srv=NULL,*txt=NULL;
    const char suffix[]="._CODWAW_IPHONE._tcp.local";
    size_t namesize=0;
    for(unsigned i=0;i<msg->record_count;++i){
        const struct mdns_wire_record *r=msg->records+i;
        size_t len=strlen(r->owner);
        if(len<=sizeof suffix-1||len>=sizeof suffix+63)continue;
        if(_stricmp(r->owner+len-(sizeof suffix-1),suffix))continue;
        if(r->data_kind==MDNS_WIRE_RDATA_SRV){srv=r;namesize=len-(sizeof suffix-1);}
        if(r->data_kind==MDNS_WIRE_RDATA_TXT)txt=r;
    }
    if(!srv||!txt||_stricmp(srv->owner,txt->owner)||!srv->data.srv.port||!namesize||namesize>32)return;
    if(ip==lan.ip.s_addr&&srv->data.srv.port==lan.port)return;
    int slot=-1;
    for(int i=0;i<16;++i){
        if(!peers[i].ip&&slot<0)slot=i;
        if(peers[i].ip==ip&&peers[i].port==srv->data.srv.port){slot=i;break;}
    }
    if(slot<0)return;
    struct Peer *p=peers+slot;
    if(!srv->ttl){if(p->ip)forget_peer(slot);return;}
    u32 count=txt->data.txt.string_count;
    if(!count||count>8)return;
    if(!lan.packet)lan.packet=bytes(2624);
    u32 data=lan.packet,items=data+448,hash=1;
    memset(span(data,2624),0,2624);
    for(u32 i=0;i<count;i++){
        size_t n;const uint8_t *value;
        if(!mdns_wire_txt_at(txt,i,&value,&n)||n>255)return;
        for(size_t j=0;j<n;j++)hash=hash*31+value[j];
        u32 dest=items+32+i*256;word(items+i*4)=dest;
        memcpy(span(dest,n),value,n);
    }
    p->expires=time+6500;
    if(p->ip&&hash==p->hash)return;
    int first=!p->ip;
    p->ip=ip;p->port=srv->data.srv.port;p->hash=hash;
    word(data)=4100+slot;
    if(!first){
        ACCESS(uint16_t,data+6)=count;word(data+8)=items;
        if(lan.update)invoke(lan.update,SEARCH_ID,data,lan.user,0);return;
    }
    word(data+8)=data+64;memcpy(span(data+64,namesize),srv->owner,namesize);
    word(data+12)=data+128;strcpy(span(data+128,48),lan_type);
    word(data+16)=data+176;strcpy(span(data+176,16),"local");
    word(data+20)=data+192;snprintf(span(data+192,256),256,"%s",srv->data.srv.target);
    ACCESS(uint16_t,data+24)=htons(p->port);ACCESS(uint16_t,data+26)=count;
    word(data+28)=items;word(data+32)=ip;
    fprintf(stderr,"LAN discovered port=%u txt=%u\n",p->port,count);
    invoke(lan.found,SEARCH_ID,data,lan.user,0);
}
static void lan_pump(void){
    if(room.active){
        if(!room.host&&room.service_len&&lan.found&&room.stage==4&&!room.connected){
            static struct mdns_wire_packet response;
            u32 size=room.service_len;room.service_len=0;
            if(mdns_wire_parse_packet(room.service,size,&response)||!(response.flags&MDNS_WIRE_FLAG_QR)){
                room_error(L"Invalid room listing.");return;
            }
            lan_response(&response,room.endpoint.sin_addr.s_addr,GetTickCount64());
        }
        return;
    }
    if(lan.s==INVALID_SOCKET||(!lan.found&&!lan.port))return;
    ULONGLONG t=GetTickCount64();if(t<lan.poll_at)return;lan.poll_at=t+12;
    unsigned char buf[4096];size_t n;
    if(lan.port&&t>=lan.send_at)announce(0);
    if(lan.found&&t>=lan.query_at){
        if(!mdns_wire_build_ptr_query(buf,sizeof buf,lan_type,"local",false,&n))lan_send(buf,n);
        lan.query_at=t+1000;
    }
    static struct mdns_wire_packet msg;
    for(int i=0;i<24;i++){
        struct sockaddr_in from={0};int len=sizeof from;
        int got=recvfrom(lan.s,(char*)buf,sizeof buf,0,(struct sockaddr*)&from,&len);
        if(got<0)break;
        if(!lan.found||!from.sin_addr.s_addr||mdns_wire_parse_packet(buf,got,&msg))continue;
        if(msg.flags&MDNS_WIRE_FLAG_QR)lan_response(&msg,from.sin_addr.s_addr,t);
    }
    for(int i=0;i<16;i++)if(peers[i].ip&&peers[i].expires<=t)forget_peer(i);
}
