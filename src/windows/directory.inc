/* Optional public directory. The private WAW1 stream is never used for
 * enumeration. Clients send a listing only after the host opts in. */
typedef struct {
    char magic[4];
    unsigned char kind,map,count,limit,key[16];
    wchar_t host[32];
} LobbyCard;
_Static_assert(sizeof(LobbyCard)==88,"CZB1 wire size");
enum { B_LAN=0,B_WAW=1,B_WEB=2,B_CAP=128 };
static wchar_t relay_host[256];
static int relay_port;
static struct {
    int browse,publish,status,dirty,lan_failed,n,lan_port;
    SOCKET udp;
    LobbyCard rows[B_CAP],out;
    ULONGLONG expiry[B_CAP],scan,beat,deadline;
    Wire io;
    int conn;
} directory;
static struct {
    volatile LONG state;
    wchar_t hostname[256];
    struct sockaddr_in addr;
    int port;
} listing_dns;
static DWORD WINAPI directory_lookup(void *unused){
    ADDRINFOW hints={.ai_family=AF_INET,.ai_socktype=SOCK_STREAM,.ai_protocol=IPPROTO_TCP},*list=NULL;
    int ok=!GetAddrInfoW(listing_dns.hostname,NULL,&hints,&list)&&list;
    if(ok){
        listing_dns.addr=*(struct sockaddr_in*)list->ai_addr;
        listing_dns.addr.sin_port=htons((unsigned short)listing_dns.port);
        FreeAddrInfoW(list);
    }
    InterlockedExchange(&listing_dns.state,ok?2:3);
    return 0;
}
static void directory_disconnect(void){
    if(directory.conn)closesocket(directory.io.s);
    directory.conn=0;directory.deadline=0;
    directory.io.read=directory.io.begin=directory.io.end=0;
}
static void directory_stop(void){
    if(directory.browse&&directory.udp!=INVALID_SOCKET)closesocket(directory.udp);
    directory_disconnect();
    SecureZeroMemory(&directory,sizeof directory);
}
static int same_card(const LobbyCard *a,const LobbyCard *b){
    return a->kind==b->kind&&(a->kind==B_WEB?!wcscmp(a->host,b->host):!memcmp(a->key,b->key,16));
}
static void directory_code(const LobbyCard *c,wchar_t *code){
    for(int i=0;i<16;++i)code[i]=c->key[i];
    code[16]=0;
}
static int valid_card(const LobbyCard *card,int lan_only){
    if(memcmp(card->magic,"CZB1",4)||card->kind>2||((card->kind==0)!=lan_only)||
        card->map>=4||!card->count||card->count>=card->limit||card->limit>4||
        card->host[31]||!card->host[0])return 0;
    for(int i=0;card->host[i];i++){
        wchar_t ch=card->host[i];
        if(ch<32||ch==127||(ch>=0x202a&&ch<=0x202e)||(ch>=0x2066&&ch<=0x2069))return 0;
    }
    int bytes=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,card->host,-1,NULL,0,NULL,NULL);
    if(bytes<=1||wcsspn(card->host,L" ")==wcslen(card->host))return 0;
    if(card->kind==B_WEB)return !iswspace(card->host[0])&&!iswspace(card->host[wcslen(card->host)-1])&&bytes<=32&&!memcmp(card->key,(unsigned char[16]){0},16);
    if(card->limit!=4||wcslen(card->host)>20)return 0;
    for(int i=0;i<16;i++)if(!card->key[i]||!strchr("ABCDEFGHJKLMNPQRSTUVWXYZ23456789",card->key[i]))return 0;
    return 1;
}
static void add_card(const unsigned char *src,int lan_only,ULONGLONG now){
    LobbyCard c;memcpy(&c,src,sizeof c);
    if(!valid_card(&c,lan_only))return;
    int i=0;
    while(i<directory.n&&!same_card(&c,directory.rows+i))++i;
    if(i==B_CAP)return;
    if(i==directory.n){directory.n++;directory.dirty=1;}
    if(memcmp(directory.rows+i,&c,sizeof c))directory.dirty=1;
    directory.rows[i]=c;directory.expiry[i]=now+(lan_only?3500:6500);
}
static void directory_prune(ULONGLONG now){
    int n=0;
    for(int i=0;i<directory.n;i++)if(directory.expiry[i]>now){
        directory.rows[n]=directory.rows[i];directory.expiry[n++]=directory.expiry[i];
    }
    if(n!=directory.n){directory.n=n;directory.dirty=1;}
}
static void room_card(LobbyCard *card){
    *card=(LobbyCard){.magic="CZB1",.kind=hub.active?B_LAN:B_WAW,.map=room.level,.count=room.count,.limit=4};
    memcpy(card->key,room.key,16);lstrcpynW(card->host,room.name,21);
}
static void directory_reply(const struct sockaddr_in *from){
    if(!directory.publish||!hub.active||!room.active||!room.host||room.start||!waw.joined||
       room.error[0]||room.count>=4)return;
    LobbyCard card;room_card(&card);
    sendto(hub.udp,(const char*)&card,sizeof card,0,(const struct sockaddr*)from,sizeof *from);
}
static void directory_begin(int port){
    directory_stop();
    directory.browse=1;directory.dirty=1;
    directory.udp=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    BOOL yes=1;u_long nb=1;
    struct sockaddr_in bindto={.sin_family=AF_INET,.sin_addr.s_addr=htonl(preview?INADDR_ANY:INADDR_LOOPBACK)};
    if(directory.udp==INVALID_SOCKET||ioctlsocket(directory.udp,FIONBIO,&nb)||
       setsockopt(directory.udp,SOL_SOCKET,SO_BROADCAST,(char*)&yes,sizeof yes)||
       bind(directory.udp,(struct sockaddr*)&bindto,sizeof bindto)){
        directory.lan_failed=1;
        if(directory.udp!=INVALID_SOCKET)closesocket(directory.udp);
        directory.udp=INVALID_SOCKET;
    }
    directory.lan_port=port;
}
static void directory_scan(ULONGLONG now){
    if(directory.udp==INVALID_SOCKET)return;
    if(now>=directory.scan){
        struct sockaddr_in to={.sin_family=AF_INET,.sin_port=htons(directory.lan_port)};
        char request[sizeof(LobbyCard)]="CZQ1";
        to.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
        sendto(directory.udp,request,sizeof request,0,(struct sockaddr*)&to,sizeof to);
        if(preview){
            to.sin_addr.s_addr=INADDR_BROADCAST;
            sendto(directory.udp,request,sizeof request,0,(struct sockaddr*)&to,sizeof to);
        }
        directory.scan=now+1000;
    }
    for(int i=0;i<40;i++){
        unsigned char buf[sizeof(LobbyCard)+1];
        int n=recvfrom(directory.udp,(char*)buf,sizeof buf,0,NULL,NULL);
        if(n==SOCKET_ERROR)break;
        if(n==sizeof(LobbyCard))add_card(buf,1,now);
    }
}
static int directory_connect(ULONGLONG now){
    LONG state=InterlockedCompareExchange(&listing_dns.state,0,0);
    if(state==1)return 1;
    if(state==3){InterlockedExchange(&listing_dns.state,0);return 0;}
    if(relay_port<1||relay_port>65535)return 0;
    if(state==0||wcscmp(listing_dns.hostname,relay_host)||listing_dns.port!=relay_port){
        lstrcpynW(listing_dns.hostname,relay_host,256);listing_dns.port=relay_port;
        InterlockedExchange(&listing_dns.state,1);
        HANDLE job=CreateThread(NULL,0,directory_lookup,NULL,0,NULL);
        if(job){CloseHandle(job);return 1;}
        InterlockedExchange(&listing_dns.state,0);return 0;
    }
    directory.io.s=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(directory.io.s==INVALID_SOCKET)return 0;
    directory.conn=1;directory.deadline=now+3500;
    if(!room_socket(directory.io.s))return 0;
    return !connect(directory.io.s,(struct sockaddr*)&listing_dns.addr,sizeof listing_dns.addr)||
           WSAGetLastError()==WSAEWOULDBLOCK;
}
static int directory_tcp(ULONGLONG now){
    Wire *q=&directory.io;
    if(!directory.conn){
        if(now<directory.beat)return 1;
        if(!directory_connect(now))return 0;
        if(!directory.conn)return 1;
    }
    if(directory.deadline&&now>=directory.deadline)return 0;
    if(directory.conn==1){
        fd_set wr={0},err={0};FD_SET(q->s,&wr);FD_SET(q->s,&err);
        struct timeval zero={0};
        int n=select(0,NULL,&wr,&err,&zero);if(n<0||err.fd_count)return 0;
        if(!n)return 1;
        directory.conn=2;
    }
    if(directory.conn==2&&now>=directory.beat){
        if(directory.browse){
            if(!wire_frame(q,13,(unsigned char*)"CZB1",4))return 0;
        }else if(!wire_frame(q,11,(unsigned char*)&directory.out,sizeof directory.out))return 0;
        directory.conn=3;directory.deadline=now+3200;
    }
    if(!wire_flush(q))return 0;
    int len=wire_read(q);
    if(!len)return 1;
    if(len<5||directory.conn!=3||memcmp(q->input+5,"CZB1",4))return 0;
    if(directory.browse){
        if(q->input[4]!=14||(len-5)%sizeof(LobbyCard))return 0;
        for(int i=0;i<directory.n;i++)if(directory.rows[i].kind)directory.expiry[i]=0;
        for(int pos=5;pos<len;pos+=sizeof(LobbyCard))add_card(q->input+4+pos,0,now);
        directory_disconnect();
    }else{
        if(q->input[4]!=12||len!=5)return 0;
        directory.conn=2;directory.deadline=0;
    }
    directory.beat=now+2000;
    if(directory.status!=1){directory.status=1;directory.dirty=1;}
    return 1;
}
static void directory_tick(void){
    if(!directory.browse&&!directory.publish)return;
    ULONGLONG now=GetTickCount64();
    if(directory.browse)directory_scan(now);
    else if(directory.out.kind!=B_WEB){
        if(!room.host||!room.active||room.start||room.error[0]){directory_stop();return;}
        if(!waw.joined)return;
        room_card(&directory.out);
        if(hub.active){directory.status=1;return;}
    }
    if(directory.publish&&directory.out.count>=directory.out.limit){
        directory_disconnect();directory.beat=0;directory.status=0;return;
    }
    if(relay_host[0]&&!directory_tcp(now)){
        directory_disconnect();directory.beat=now+4000;
        InterlockedCompareExchange(&listing_dns.state,0,2);
        if(directory.status!=-1){directory.status=-1;directory.dirty=1;}
    }
    if(directory.browse)directory_prune(now);
}
static void directory_visibility(int on){
    directory_stop();
    if(on&&room.active&&room.host&&!room.start){
        directory.publish=1;room_card(&directory.out);directory_tick();
    }
}
