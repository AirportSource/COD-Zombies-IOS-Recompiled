/* Private launcher rooms. Both local and WAW1 gameplay use the same streams
 * as the handshake. No global directory or mDNS broadcast in this mode. */
#define ROOM_PORT 29864
enum {R_HELLO=1,R_JOIN,R_LIST,R_READY,R_START,R_MENU,R_SERVICE};
enum {R_EMPTY,R_HELLO_WAIT,R_JOIN_WAIT,R_JOINED,R_MAP,R_HANDOFF};
typedef struct {
    u32 version,kind,seq,map,count,ready,size;
    unsigned char challenge[16],client[16];
    uint16_t names[4][21];
    unsigned char data[1024],mac[32];
} RoomMsg;
typedef struct {
    int s;
    int state,ready,got;
    u32 tx,rx,remote;
    uint64_t last;
    char name[21];
    unsigned char challenge[16],client[16];
    RoomMsg in;
} RoomPeer;
static struct {
    int active,host,start,seat,level,ready,count,stage,complete,connected,dirty;
    u32 ready_mask,service_len,step_frame,ids[4];
    uint64_t beat,until,step_time;
    RoomPeer peer[3];
    unsigned char key[16],service[1024];
    char name[21],names[4][21],invite[112],error[180];
    struct sockaddr_in endpoint;
} room;

static void room_error(const char *s){
    if(!room.error[0])strlcpy(room.error,s,180);
}
static void room_drop(RoomPeer *p){
    if(p->state&&p->s!=-1)close(p->s);
    wipe(p,sizeof *p);p->s=-1;
    room.dirty=1;
}
static void waw_clear(void);
static void hub_clear(void);
static void room_clear(void){
    hub_clear();waw_clear();
    for(int i=0;i<3;i++)room_drop(room.peer+i);
    wipe(&room,sizeof room);
}

_Static_assert(sizeof(RoomMsg)==1284 && offsetof(RoomMsg,mac)==1252,"PC room ABI");
static int room_init(void){room_clear();return 1;}
static int room_random(unsigned char *dst){
    return fill_random(dst);
}
static int room_sign(RoomMsg *m,unsigned char mac[32]){
    return codz_hmac(room.key,m,offsetof(RoomMsg,mac),mac);
}
static int room_socket(int s){
    int nb=1,yes=1;
    return s>=0&&!ioctl(s,FIONBIO,&nb)&&!setsockopt(s,IPPROTO_TCP,TCP_NODELAY,&yes,sizeof yes);
}
static void pack_name(uint16_t *out,const char *in){
    int i=0;for(;i<20&&in[i];++i)out[i]=(unsigned char)in[i];out[i]=0;
}
static void unpack_name(char *out,const uint16_t *in){
    int i=0;for(;i<20&&in[i];++i)out[i]=in[i]<127?(char)in[i]:'_';out[i]=0;
}
static int room_send(RoomPeer *p,int kind){
    RoomMsg m={.version=0x5a520102,.kind=kind,.seq=++p->tx,.map=room.level};
    memcpy(m.challenge,p->challenge,16);memcpy(m.client,p->client,16);
    if(kind==R_JOIN)pack_name(m.names[0],room.name);
    if(kind==R_READY)m.ready=room.ready;
    if(kind==R_LIST||kind==R_START){
        for(int i=0;i<4;i++)pack_name(m.names[i],room.names[i]);
        m.count=room.count;m.ready=room.ready_mask;
        memcpy(m.data,room.ids,sizeof room.ids);
        for(RoomPeer *q=room.peer;q<=p;++q)if(q->state==R_JOINED)m.size++;
    }
    if(kind==R_SERVICE){
        m.size=room.service_len;
        memcpy(m.data,room.service,m.size);
    }
    if(kind!=R_HELLO&&!room_sign(&m,m.mac))return 0;
    /* A partial control message must never become part of the game stream. */
    for(unsigned sent=0;sent<sizeof m;){
        int n=send(p->s,(const char*)&m+sent,sizeof m-sent,MSG_NOSIGNAL);
        if(n<=0)return 0;
        sent+=n;
    }
    return 1;
}
static int room_receive(RoomPeer *p){
    RoomMsg *m=&p->in;
    int n=recv(p->s,(char*)m+p->got,sizeof(*m)-p->got,0);
    if(n==-1&&errno==EWOULDBLOCK)return 0;
    if(n<=0)return -1;
    p->got+=n;
    if(p->got!=sizeof(*m))return 0;
    p->got=0;
    if(m->version!=0x5a520102||m->seq!=++p->rx||m->map>=4)return -1;
    if(p->state==R_HELLO_WAIT){
        if(m->kind!=R_HELLO)return -1;
        memcpy(p->challenge,m->challenge,16);
    }else{
        unsigned char mac[32],bad=0;
        if(!room_sign(m,mac))return -1;
        for(int i=0;i<32;i++)bad|=mac[i]^m->mac[i];
        if(bad||memcmp(m->challenge,p->challenge,16))return -1;
        if(room.host&&p->state==R_JOIN_WAIT)memcpy(p->client,m->client,16);
        else if(memcmp(m->client,p->client,16))return -1;
    }
    for(int i=0;i<4;i++){
        m->names[i][20]=0;
        for(int j=0;m->names[i][j];j++)if(m->names[i][j]<32)return -1;
    }
    p->last=room_time();
    return (int)m->kind;
}
static void room_roster(void){
    room.count=1;room.ready_mask=1;
    memset(room.names,0,sizeof room.names);
    strlcpy(room.names[0],room.name,21);
    for(int i=0;i<3;i++){
        RoomPeer *p=room.peer+i;
        if(p->state!=R_JOINED)continue;
        if(p->ready)room.ready_mask|=1u<<room.count;
        room.ids[room.count]=p->remote;
        strlcpy(room.names[room.count++],p->name,21);
    }
}
static int room_can_start(void){
    if(!room.host||room.count<2||room.ready_mask!=(1u<<room.count)-1)return 0;
    for(int i=0;i<3;i++)if(room.peer[i].state&&room.peer[i].state!=R_JOINED)return 0;
    return 1;
}
#include "room_wire.inc"
#include "room_lan.inc"
static u32 room_address(int seat){return htonl(0x0afd2a01u+(unsigned)seat);}
static int room_relay(const char *name,const char *address,int port,int map,const char *code){
    if(!room_init())return 0;
    if(map<0||map>3)return 0;
    room.host=code==NULL;
    unsigned char random[16];
    if(room.host){
        if(!room_random(random))return 0;
        for(int i=0;i<16;i++)room.key[i]="ABCDEFGHJKLMNPQRSTUVWXYZ23456789"[random[i]&31];
    }else{
        if(strlen(code)!=16){room_error("Room codes must be 16 characters long.");return 0;}
        for(int i=0;i<16;i++){
            char ch=(char)toupper((unsigned char)code[i]);
            if(!strchr("ABCDEFGHJKLMNPQRSTUVWXYZ23456789",ch)){room_error("Invalid room code.");return 0;}
            room.key[i]=(unsigned char)ch;
        }
    }
    RoomMsg salt={.version=0x5a520102};
    if(!room_sign(&salt,salt.mac))return 0;
    room.active=1;room.level=map;room.dirty=1;room.until=room_time()+15000;
    if(address?(!address[0]||!waw_open(address,port)):!hub_init(port)){
        room_error(address?"WAW relay unavailable. Check the server and port.":"Local room unavailable. Check your network.");return 0;
    }
    for(int i=0;i<16;i++){
        room.invite[i]=room.key[i];
        waw.namespace_id[i*2]="0123456789abcdef"[salt.mac[i]>>4];
        waw.namespace_id[i*2+1]="0123456789abcdef"[salt.mac[i]&15];
    }
    room.endpoint.sin_addr.s_addr=room_address(0);
    strlcpy(room.name,name,21);
    if(room.host)room_roster();
    return 1;
}
static int room_inbox(RoomPeer *p,int msg){
    RoomMsg *m=&p->in;
    if(room.host){
        if(p->state==R_JOIN_WAIT&&msg==R_JOIN&&m->names[0][0]){
            unpack_name(p->name,m->names[0]);p->state=R_JOINED;room.dirty=1;return 1;
        }
        if(p->state==R_JOINED&&msg==R_READY){
            if(p->ready!=(int)!!m->ready)room.dirty=1;
            p->ready=!!m->ready;return 1;
        }
        if(room.start&&p->state==R_JOINED&&msg==R_MENU){p->state=R_MAP;return 1;}
    }else{
        if(p->state==R_HELLO_WAIT&&msg==R_HELLO){
            p->state=R_JOIN_WAIT;return room_send(p,R_JOIN);
        }
        if((p->state==R_JOIN_WAIT||p->state==R_JOINED)&&(msg==R_LIST||msg==R_START)&&m->count>=2&&m->count<=4){
            if(msg==R_START&&(!room.ready||m->ready!=(1u<<m->count)-1))return 0;
            for(int i=0;i<4;i++)unpack_name(room.names[i],m->names[i]);
            if(!m->size||m->size>=m->count)return 0;
            room.seat=(int)m->size;
            memcpy(room.ids,m->data,sizeof room.ids);
            room.count=m->count;room.level=m->map;room.ready_mask=m->ready;p->state=R_JOINED;
            if(msg==R_START){room.start=1;room.until=0;}
            return 1;
        }
        if(p->state==R_MAP&&msg==R_SERVICE&&m->size&&m->size<=sizeof room.service){
            memcpy(room.service,m->data,m->size);room.service_len=m->size;p->state=R_HANDOFF;return 1;
        }
    }
    return 0;
}
static void room_pump(void){
    if(!room.active||room.error[0]||room.complete)return;
    uint64_t now=room_time();
    hub_tick();
    if(!waw_tick()){room_error("Lost connection to the WAW relay.");return;}
    if(!room.start&&now>room.until&&(!waw.joined||(!room.host&&!room.count))){
        room_error("Relay or room not found. Check the code.");return;
    }
    for(int i=0;i<3;i++){
        RoomPeer *p=room.peer+i;
        if(!p->state||p->state==R_HANDOFF)continue;
        int ok=1;
        for(int j=0;j<6&&ok;j++){
            int k=room_receive(p);
            if(!k)break;
            ok=k>0&&room_inbox(p,k);
            if(p->state==R_HANDOFF||k==R_START)break;
        }
        if(!room.start&&now>=p->last&&now-p->last>12000)ok=0;
        if(!ok){
            room_drop(p);
            if(!room.host||room.start){
                room_error("Room closed or unreachable. Check the code and network.");return;
            }
        }
    }
    if(room.start)return;
    if(room.host)room_roster();
    if(now>=room.beat||room.dirty){
        room.beat=now+1200;room.dirty=0;
        for(int i=0;i<3;i++){
            RoomPeer *p=room.peer+i;
            if(p->state==R_JOINED&&!room_send(p,room.host?R_LIST:R_READY)){
                room_drop(p);
                if(!room.host)room_error("The host left the room.");
            }
        }
        if(room.host)room_roster();
    }
}
static int room_launch(void){
    room_pump();
    if(!room_can_start()||room.error[0])return 0;
    for(int i=0;i<3;i++)if(room.peer[i].state&&!room_send(room.peer+i,R_START)){
        room_error("A player disconnected. Create the room again.");return 0;
    }
    room.until=0;room.start=1;
    /* Flush Start before either launcher begins loading the engine. */
    if(!waw_tick()){room_error("The relay could not start the match.");return 0;}
    hub_tick();return 1;
}
