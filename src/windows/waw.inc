/* WAW1 transport. All frame lengths, player IDs and stream IDs are BE.
 * A local socket pair gives S3E ordinary non-blocking TCP semantics. */
#define WAW_CHUNK 8192
#define WAW_LIMIT (256*1024)
typedef struct {
    SOCKET s;
    unsigned read,begin,end;
    unsigned char input[WAW_CHUNK+64],output[WAW_LIMIT];
} Wire;
typedef struct {Wire io; u32 owner,stream,remote; SOCKET app;} Tunnel;
static struct {
    int enabled,connecting,joined;
    u32 id,serial,host_id;
    ULONGLONG ping,announce;
    unsigned char namespace_id[32];
    Wire link;
    Tunnel channel[5];
} waw;
static u32 wire_num(const unsigned char *p){u32 v;memcpy(&v,p,4);return ntohl(v);}
static void wire_put(unsigned char *p,u32 v){v=htonl(v);memcpy(p,&v,4);}
static int wire_flush(Wire *q){
    while(q->begin<q->end){
        int n=send(q->s,(char*)q->output+q->begin,q->end-q->begin,0);
        if(n==SOCKET_ERROR&&WSAGetLastError()==WSAEWOULDBLOCK)return 1;
        if(n<=0)return 0;
        q->begin+=n;
    }
    q->begin=q->end=0;
    return 1;
}
static int wire_push(Wire *q,const unsigned char *data,unsigned len){
    if(q->end+len>WAW_LIMIT&&q->begin){
        memmove(q->output,q->output+q->begin,q->end-q->begin);
        q->end-=q->begin;q->begin=0;
    }
    if(len>WAW_LIMIT-q->end)return 0;
    memcpy(q->output+q->end,data,len);q->end+=len;
    return wire_flush(q);
}
static int wire_frame(Wire *q,unsigned char tag,const unsigned char *data,unsigned n){
    if(n>WAW_CHUNK+16)return 0;
    unsigned char bytes[WAW_CHUNK+24];wire_put(bytes,n+1);bytes[4]=tag;
    if(n)memcpy(bytes+5,data,n);
    return wire_push(q,bytes,n+5);
}
static int wire_read(Wire *q){
    for(;;){
        unsigned want=4;
        if(q->read>=4){
            unsigned len=wire_num(q->input);
            if(!len||len>sizeof(q->input)-4)return -1;
            want+=len;
            if(q->read==want){q->read=0;return (int)len;}
        }
        int n=recv(q->s,(char*)q->input+q->read,want-q->read,0);
        if(n==SOCKET_ERROR&&WSAGetLastError()==WSAEWOULDBLOCK)return 0;
        if(n<=0)return -1;
        q->read+=n;
    }
}
static void waw_release(Tunnel *t){
    if(!t->owner)return;
    if(t->app!=INVALID_SOCKET)closesocket(t->app);
    closesocket(t->io.s);memset(t,0,sizeof *t);
}
static void waw_clear(void){
    if(!waw.enabled)return;
    for(int i=0;i<5;i++)waw_release(waw.channel+i);
    if(waw.link.s!=INVALID_SOCKET)closesocket(waw.link.s);
    memset(&waw,0,sizeof waw);
}
static int waw_control(unsigned char tag,u32 a,u32 b){
    unsigned char data[8];wire_put(data,a);wire_put(data+4,b);
    return wire_frame(&waw.link,tag,data,8);
}
static Tunnel *waw_pair(u32 owner,u32 stream,u32 remote){
    Tunnel *t=NULL;
    for(int i=0;i<5;i++){
        Tunnel *c=waw.channel+i;
        if(c->owner==owner&&c->stream==stream)return NULL;
        if(!c->owner&&!t)t=c;
    }
    if(!owner||!t)return NULL;
    SOCKET local=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP),app=INVALID_SOCKET,pipe=INVALID_SOCKET;
    struct sockaddr_in addr={.sin_family=AF_INET};addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    int len=sizeof addr;
    if(local==INVALID_SOCKET||bind(local,(struct sockaddr*)&addr,len)||getsockname(local,(struct sockaddr*)&addr,&len)||listen(local,1))goto fail;
    app=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(app==INVALID_SOCKET||connect(app,(struct sockaddr*)&addr,len))goto fail;
    pipe=accept(local,NULL,NULL);
    if(!room_socket(pipe)||!room_socket(app))goto fail;
    closesocket(local);
    t->io.s=pipe;t->app=app;t->owner=owner;t->stream=stream;t->remote=remote;
    return t;
fail:
    if(local!=INVALID_SOCKET)closesocket(local);
    if(app!=INVALID_SOCKET)closesocket(app);
    if(pipe!=INVALID_SOCKET)closesocket(pipe);
    return NULL;
}
static SOCKET waw_take(Tunnel *t){
    SOCKET s=t->app;t->app=INVALID_SOCKET;return s;
}
static SOCKET waw_dial(u32 peer){
    if(!peer||peer==waw.id)return INVALID_SOCKET;
    Tunnel *t=waw_pair(waw.id,++waw.serial,peer);
    if(!t)return INVALID_SOCKET;
    if(!waw_control(6,peer,t->stream)){waw_release(t);return INVALID_SOCKET;}
    return waw_take(t);
}
static int waw_open(const wchar_t *address,int port){
    ADDRINFOW hints={.ai_family=AF_INET,.ai_socktype=SOCK_STREAM,.ai_protocol=IPPROTO_TCP},*list=NULL;
    wchar_t service[16];swprintf(service,16,L"%d",port);
    if(port<1||port>65535||GetAddrInfoW(address,service,&hints,&list)||!list)return 0;
    waw.enabled=1;waw.link.s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    int ok=room_socket(waw.link.s)&&(!connect(waw.link.s,list->ai_addr,(int)list->ai_addrlen)||WSAGetLastError()==WSAEWOULDBLOCK);
    FreeAddrInfoW(list);
    if(!ok){waw_clear();return 0;}
    waw.connecting=1;return 1;
}
static int waw_peer_index(u32 remote){
    for(int i=0;i<room.count;i++)if(room.ids[i]==remote)return i;
    return -1;
}
static int waw_handle(unsigned char tag,unsigned char *data,unsigned len){
    if(tag==2&&len==4&&!waw.joined){
        waw.id=wire_num(data);waw.joined=1;
        if(room.host)room.ids[0]=waw.id;
        return waw.id!=0;
    }
    if(!waw.joined)return 0;
    if(tag==4&&len==12&&!memcmp(data+6,"CZPC2H",6)&&!room.host&&!waw.host_id){
        waw.host_id=wire_num(data);
        RoomPeer *p=room.peer;
        p->s=waw_dial(waw.host_id);p->remote=waw.host_id;
        p->state=R_HELLO_WAIT;p->last=GetTickCount64();
        return p->s!=INVALID_SOCKET&&room_random(p->client);
    }
    if(tag==10||tag==4||tag==5||tag==7)return 1;
    if(len<8)return 0;
    u32 owner=wire_num(data),stream=wire_num(data+4);
    if(tag==6){
        int seat=waw_peer_index(owner);
        if(!owner||owner==waw.id||(room.start&&(room.host||seat<=0||seat==room.seat))||(!room.start&&!room.host))
            return waw_control(9,owner,stream);
        for(int i=0;i<3;i++)if(room.peer[i].state&&room.peer[i].remote==owner)return waw_control(9,owner,stream);
        Tunnel *t=waw_pair(owner,stream,owner);
        if(!t)return waw_control(9,owner,stream);
        for(int i=0;i<3;i++)if(!room.peer[i].state){
            RoomPeer *p=room.peer+i;
            p->s=waw_take(t);p->remote=owner;p->last=GetTickCount64();
            p->state=room.start?R_HANDOFF:R_JOIN_WAIT;
            if(!room.start&&(!room_random(p->challenge)||!room_send(p,R_HELLO)))room_drop(p);
            return 1;
        }
        waw_release(t);return waw_control(9,owner,stream);
    }
    for(int i=0;i<5;i++){
        Tunnel *t=waw.channel+i;
        if(!t->owner||owner!=t->owner||stream!=t->stream)continue;
        if(tag==9)waw_release(t);
        else if(tag==8&&!wire_push(&t->io,data+8,len-8)){
            waw_release(t);return waw_control(9,owner,stream);
        }
        return 1;
    }
    return 1;
}
static int waw_tick(void){
    if(!waw.enabled)return 1;
    if(waw.connecting){
        fd_set wr={0},err={0};FD_SET(waw.link.s,&wr);FD_SET(waw.link.s,&err);
        struct timeval zero={0};
        int n=select(0,NULL,&wr,&err,&zero);if(n<0||err.fd_count)return 0;
        if(!n)return 1;
        unsigned char intro[36];memcpy(intro,"WAW1",4);memcpy(intro+4,waw.namespace_id,32);
        if(!wire_frame(&waw.link,1,intro,sizeof intro))return 0;
        waw.connecting=0;
    }
    if(!wire_flush(&waw.link))return 0;
    for(int j=0;j<96;j++){
        int n=wire_read(&waw.link);
        if(n<0)return 0;
        if(!n)break;
        if(!waw_handle(waw.link.input[4],waw.link.input+5,n-1))return 0;
    }
    if(!waw.joined)return 1;
    ULONGLONG now=GetTickCount64();
    if(now>=waw.announce&&!room.start){
        unsigned char ad[]="\x74\xa8" "CZPC2H";
        waw.announce=now+1000;
        if(!wire_frame(&waw.link,3,ad,room.host?8:2))return 0;
    }
    if(now>=waw.ping){
        waw.ping=now+4000;if(!wire_frame(&waw.link,10,NULL,0))return 0;
    }
    for(int i=0;i<5;i++){
        Tunnel *t=waw.channel+i;
        if(!t->owner)continue;
        if(!wire_flush(&t->io)){waw_control(9,t->owner,t->stream);waw_release(t);continue;}
        unsigned char data[WAW_CHUNK+8];
        wire_put(data,t->owner);wire_put(data+4,t->stream);
        for(int j=0;j<12;j++){
            int n=recv(t->io.s,(char*)data+8,WAW_CHUNK,0);
            if(n==SOCKET_ERROR&&WSAGetLastError()==WSAEWOULDBLOCK)break;
            if(n<=0){waw_control(9,t->owner,t->stream);waw_release(t);break;}
            if(!wire_frame(&waw.link,8,data,n+8))return 0;
        }
    }
    return 1;
}
