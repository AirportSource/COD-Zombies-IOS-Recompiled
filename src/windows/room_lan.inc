/* LAN invitations stay private unless the host opts into CZQ1 discovery. */
typedef struct {Wire wire;int active,joined;ULONGLONG since;} LanNode;
static struct {
    int active,port;
    SOCKET udp,tcp;
    u_short port_be;
    ULONGLONG next;
    LanNode nodes[4];
    unsigned char route[4][4];
    u32 serial[4][4];
} hub;
static void hub_drop(int i){
    LanNode *n=hub.nodes+i;
    if(!n->active)return;
    for(int j=0;j<4;j++)for(int k=0;k<4;k++){
        if(!hub.route[j][k]||(j!=i&&k!=i))continue;
        int other=j==i?k:j;
        unsigned char msg[8];wire_put(msg,j+1);wire_put(msg+4,hub.serial[j][k]);
        if(hub.nodes[other].joined)wire_frame(&hub.nodes[other].wire,9,msg,8);
        hub.route[j][k]=0;
    }
    closesocket(n->wire.s);memset(n,0,sizeof *n);
}
static void hub_clear(void){
    if(!hub.active)return;
    for(int i=0;i<4;i++)hub_drop(i);
    if(hub.udp!=INVALID_SOCKET)closesocket(hub.udp);
    if(hub.tcp!=INVALID_SOCKET)closesocket(hub.tcp);
    memset(&hub,0,sizeof hub);
}
static int hub_init(int port){
    hub.active=1;hub.port=port;hub.tcp=INVALID_SOCKET;
    hub.udp=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    u_long nb=1;BOOL yes=1;
    struct sockaddr_in where={.sin_family=AF_INET};int len=sizeof where;
    if(!preview)where.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(hub.udp==INVALID_SOCKET||ioctlsocket(hub.udp,FIONBIO,&nb)||
       setsockopt(hub.udp,SOL_SOCKET,SO_BROADCAST,(char*)&yes,sizeof yes))return 0;
    if(!room.host)return !bind(hub.udp,(struct sockaddr*)&where,len);
    where.sin_port=htons((u_short)port);
    if(bind(hub.udp,(struct sockaddr*)&where,len))return 0;
    where.sin_port=0;hub.tcp=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(!room_socket(hub.tcp)||bind(hub.tcp,(struct sockaddr*)&where,len)||
       getsockname(hub.tcp,(struct sockaddr*)&where,&len)||listen(hub.tcp,4))return 0;
    hub.port_be=where.sin_port;
    return waw_open(L"127.0.0.1",ntohs(hub.port_be));
}
static int hub_frame(int i,unsigned char tag,unsigned char *p,unsigned n){
    LanNode *node=hub.nodes+i;
    if(!node->joined){
        if(tag!=1||n!=36||memcmp(p,"WAW1",4)||memcmp(p+4,waw.namespace_id,32))return 0;
        node->joined=1;wire_put(p,i+1);
        return wire_frame(&node->wire,2,p,4);
    }
    if(tag==10)return wire_frame(&node->wire,10,NULL,0);
    if(tag==3&&n<=32){
        if(i==0){
            unsigned char ad[36];wire_put(ad,1);memcpy(ad+4,p,n);
            for(int j=1;j<4;j++)if(hub.nodes[j].joined&&!wire_frame(&hub.nodes[j].wire,4,ad,n+4))hub_drop(j);
        }
        return 1;
    }
    if(n<8)return 0;
    u32 peer=wire_num(p),sid=wire_num(p+4);
    if(!peer||peer>4)return 0;
    int j=(int)peer-1;
    if(tag==6){
        if(i==j||n!=8||!hub.nodes[j].joined||hub.route[i][j]||hub.route[j][i])return 0;
        hub.route[i][j]=1;hub.serial[i][j]=sid;wire_put(p,i+1);
    }else if(tag==8||tag==9){
        int k=0;
        for(;k<4;k++)if((i==j||i==k)&&hub.route[j][k]&&hub.serial[j][k]==sid)break;
        if(k==4)return 1;
        if(tag==9)hub.route[j][k]=0;
        if(j==i)j=k;
    }else return 0;
    if(!wire_frame(&hub.nodes[j].wire,tag,p,n))hub_drop(j);
    return 1;
}
static void hub_tick(void){
    if(!hub.active)return;
    ULONGLONG now=GetTickCount64();
    if(room.start&&hub.udp!=INVALID_SOCKET){
        closesocket(hub.udp);hub.udp=INVALID_SOCKET;
        if(hub.tcp!=INVALID_SOCKET){closesocket(hub.tcp);hub.tcp=INVALID_SOCKET;}
    }
    if(!room.start&&hub.udp!=INVALID_SOCKET){
        struct sockaddr_in from={.sin_family=AF_INET,.sin_port=htons((u_short)hub.port)};
        int len=sizeof from;
        unsigned char query[38]="CZL2";if(room.level==ROOM_WINDOW)memcpy(query,"COW1",4);
        else memcpy(query+4,waw.namespace_id,32);
        if(!room.host&&now>=hub.next){
            from.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
            sendto(hub.udp,(char*)query,sizeof query,0,(struct sockaddr*)&from,len);
            if(preview){
                if(room.level==ROOM_WINDOW)window_broadcast(hub.udp,from,query);
                from.sin_addr.s_addr=INADDR_BROADCAST;
                sendto(hub.udp,(char*)query,sizeof query,0,(struct sockaddr*)&from,len);
            }
            hub.next=now+800;
        }
        for(int i=0;i<12;i++){
            unsigned char buf[96];int n=recvfrom(hub.udp,(char*)buf,sizeof buf,0,(struct sockaddr*)&from,&len);
            if(n<0)break;
            if(room.host&&n==88&&!memcmp(buf,"CZQ1",4)){directory_reply(&from);continue;}
            if(n!=38||(room.level==ROOM_WINDOW?!window_discovery(buf):memcmp(buf,query,36)!=0))continue;
            if(room.host&&!buf[36]&&!buf[37]){
                memcpy(buf+36,&hub.port_be,2);
                sendto(hub.udp,(char*)buf,38,0,(struct sockaddr*)&from,len);
            }else if(!room.host&&!waw.enabled&&(buf[36]||buf[37])){
                wchar_t ip[16];InetNtopW(AF_INET,&from.sin_addr,ip,16);
                if(!waw_open(ip,buf[36]*256+buf[37]))room_error(L"Salon local inaccessible.");
                closesocket(hub.udp);hub.udp=INVALID_SOCKET;break;
            }
        }
        if(room.host){
            SOCKET s=accept(hub.tcp,NULL,NULL);
            if(s!=INVALID_SOCKET){
                int j=0;while(j<4&&hub.nodes[j].active)j++;
                if(j==4||!room_socket(s))closesocket(s);
                else{hub.nodes[j].wire.s=s;hub.nodes[j].since=now;hub.nodes[j].active=1;}
            }
        }
    }
    if(!room.host)return;
    for(int i=0;i<4;i++){
        LanNode *node=hub.nodes+i;
        if(!node->active)continue;
        if((!node->joined&&now-node->since>6000)||!wire_flush(&node->wire)){hub_drop(i);continue;}
        for(int j=0;j<48;j++){
            int n=wire_read(&node->wire);
            if(!n)break;
            if(n<0||!hub_frame(i,node->wire.input[4],node->wire.input+5,n-1)){hub_drop(i);break;}
        }
    }
}
