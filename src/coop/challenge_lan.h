/* One Window uses slot 3 only inside the original game. Its LAN identity
 * and discovery revision must match on both peers, including during HELLO.
 * COW1 advertises an open room to the local network, never a private code. */
#pragma once
static int room_slot(void){return room.level==ROOM_WINDOW?3:room.level;}
static int room_namespace(void){
    RoomMsg salt={.version=0x5a520102};
    if(room.level==ROOM_WINDOW)salt.map=ROOM_WINDOW;
    if(!room_sign(&salt,salt.mac))return 0;
    for(int i=0;i<16;i++){
        room.invite[i]=room.key[i];
        waw.namespace_id[i*2]="0123456789abcdef"[salt.mac[i]>>4];
        waw.namespace_id[i*2+1]="0123456789abcdef"[salt.mac[i]&15];
    }
    return 1;
}
static int window_discovery(unsigned char *packet){
    if(memcmp(packet,"COW1",4)||room.level!=ROOM_WINDOW||room.start)return 0;
    if(room.host){
        if(packet[36]||packet[37]||room.count>=4)return 0;
        memcpy(packet+4,room.key,16);
        return 1;
    }
    if(waw.enabled||(!packet[36]&&!packet[37]))return 0;
    for(int i=4;i<20;i++)
        if(!packet[i]||!strchr("ABCDEFGHJKLMNPQRSTUVWXYZ23456789",packet[i]))return 0;
    memcpy(room.key,packet+4,16);
    return room_namespace();
}

/* Limited broadcasts may follow a VPN or virtual adapter on multihomed PCs.
 * Send a directed broadcast on each local IPv4 broadcast interface as well. */
#ifdef _WIN32
#include <ws2ipdef.h>
#include <mstcpip.h>
typedef SOCKET ChallengeSocket;
#else
#include <ifaddrs.h>
#include <net/if.h>
typedef int ChallengeSocket;
#endif
static void window_broadcast(ChallengeSocket sock,struct sockaddr_in target,const unsigned char query[38]){
#ifdef _WIN32
    INTERFACE_INFO addresses[64];
    DWORD bytes=0;
    if(WSAIoctl(sock,SIO_GET_INTERFACE_LIST,NULL,0,addresses,sizeof addresses,&bytes,NULL,NULL))return;
    for(unsigned k=0;k<bytes/sizeof(*addresses);k++){
        INTERFACE_INFO *it=addresses+k;
        unsigned flags=it->iiFlags;
        unsigned ip=it->iiAddress.AddressIn.sin_addr.s_addr;
        unsigned mask=it->iiNetmask.AddressIn.sin_addr.s_addr;
#else
    struct ifaddrs *addresses=NULL;
    if(getifaddrs(&addresses))return;
    for(struct ifaddrs *it=addresses;it;it=it->ifa_next){
        if(!it->ifa_addr||it->ifa_addr->sa_family!=AF_INET||!it->ifa_netmask)continue;
        unsigned flags=it->ifa_flags;
        unsigned ip=((struct sockaddr_in*)it->ifa_addr)->sin_addr.s_addr;
        unsigned mask=((struct sockaddr_in*)it->ifa_netmask)->sin_addr.s_addr;
#endif
        if(!(flags&IFF_UP)||!(flags&IFF_BROADCAST)||(flags&IFF_LOOPBACK)||!mask||ntohl(~mask)<3)continue;
        target.sin_addr.s_addr=ip|~mask;
        sendto(sock,(const char*)query,38,0,(struct sockaddr*)&target,sizeof target);
    }
#ifndef _WIN32
    freeifaddrs(addresses);
#endif
}
