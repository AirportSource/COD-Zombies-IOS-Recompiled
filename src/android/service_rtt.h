/* Called on the socket owner's game thread. The service and the gameplay
 * peer have different roles. Sample only an existing Online TCP connection.
 * No outbound probe, account data, DNS lookup or IP logging. */
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <stddef.h>
#include <stdint.h>

int codz_service_rtt(void){
    int result=-2;
    uint32_t youngest=UINT32_MAX;
    for(unsigned i=0;i<CODZ_RTT_COUNT;i++){
        if(!CODZ_RTT_LIVE(i))continue;
        int fd=CODZ_RTT_FD(i);
        struct sockaddr_in sa={0};
        socklen_t len=sizeof sa;
        if(fd<0||getpeername(fd,(struct sockaddr*)&sa,&len)!=0||
           len!=sizeof sa||sa.sin_family!=AF_INET||ntohs(sa.sin_port)!=3074||
           ntohl(sa.sin_addr.s_addr)!=0xc30707c8u)continue;
        struct tcp_info info={0};
        len=sizeof info;
        if(getsockopt(fd,IPPROTO_TCP,TCP_INFO,&info,&len)!=0||
           len<(socklen_t)(offsetof(struct tcp_info,tcpi_rtt)+sizeof info.tcpi_rtt)||
           info.tcpi_state!=TCP_ESTABLISHED)continue;
        if(result==-2)result=-1;
        /* Login often stays idle while the lobby channel receives updates. */
        if(!info.tcpi_rtt||info.tcpi_last_data_recv>=youngest)continue;
        youngest=info.tcpi_last_data_recv;
        result=(int)(((uint64_t)info.tcpi_rtt+500)/1000);
        if(youngest>15000)result|=0x10000000;
    }
    return result;
}
#undef CODZ_RTT_COUNT
#undef CODZ_RTT_LIVE
#undef CODZ_RTT_FD
