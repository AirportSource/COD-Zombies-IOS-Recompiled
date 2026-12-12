/* Temporary Android-only test fixture. No game, files, persistence or
 * privileges. Accept at most 25 tagged messages from one test peer.
 * Arguments: local IPv4, authorized peer IPv4, random channel, udp|usb. */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
int main(int argc,char **argv){
    if(argc!=5)return 2;
    alarm(22);
    struct sockaddr_in local={.sin_family=AF_INET},allowed={0},from={0};
    socklen_t len=sizeof local;
    int stream=!strcmp(argv[4],"usb");
    uint32_t token=strtoul(argv[3],NULL,10);
    if(!token||inet_pton(AF_INET,argv[1],&local.sin_addr)!=1||
       inet_pton(AF_INET,argv[2],&allowed.sin_addr)!=1)return 3;
    if(stream&&(local.sin_addr.s_addr!=htonl(INADDR_LOOPBACK)||
               allowed.sin_addr.s_addr!=htonl(INADDR_LOOPBACK)))return 4;
    int sock=socket(AF_INET,stream?SOCK_STREAM:SOCK_DGRAM,0);
    if(sock<0||bind(sock,(struct sockaddr *)&local,len)||getsockname(sock,(struct sockaddr *)&local,&len))return 5;
    if(stream&&listen(sock,1))return 6;
    printf("%u\n",ntohs(local.sin_port));fflush(stdout);
    if(stream){
        int fd=accept(sock,(struct sockaddr *)&from,&len);
        close(sock);sock=fd;
        if(fd<0||from.sin_addr.s_addr!=allowed.sin_addr.s_addr)return 7;
    }
    const int delay[]={0,80,160,320,40};
    for(uint32_t i=1;i<=25;){
        unsigned char msg[64],ack[19]={0};
        ssize_t n=stream?recv(sock,msg,63,MSG_WAITALL):recvfrom(sock,msg,sizeof msg,0,(struct sockaddr *)&from,&len);
        if(n<=0)return 8;
        if(n!=63||from.sin_addr.s_addr!=allowed.sin_addr.s_addr||memcmp(msg,&token,4))continue;
        uint32_t be;memcpy(&be,msg+9,4);
        if(ntohl(be)!=i||msg[4]!=6)return 9;
        ack[4]=4;memcpy(ack+5,msg+9,4);
        usleep(1000*delay[(i-1)/5]);
        n=stream?send(sock,ack,sizeof ack,0):sendto(sock,ack,sizeof ack,0,(struct sockaddr *)&from,len);
        if(n!=sizeof ack)return 10;
        i++;
    }
    close(sock);return 0;
}
