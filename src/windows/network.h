// Native adapter for the COD Zombies 1.5.0 S3E ABI (older than BOZ).
#pragma once
#include <stdint.h>
#include <stddef.h>
typedef int32_t (*s3e_callback_fn)(void *,void *);
typedef int32_t (*s3e_socket_callback_fn)(void *,void *,void *);
enum s3e_socket_domain {
    S3E_SOCKET_UNSPEC = 0,
    S3E_SOCKET_LOCAL = 1,
    S3E_SOCKET_INET = 2,
    S3E_SOCKET_INET6 = 30,
};

enum s3e_socket_error {
    S3E_SOCKET_ERR_NONE = 0,
    S3E_SOCKET_ERR_PARAM = 1,
    S3E_SOCKET_ERR_TOO_MANY = 2,
    S3E_SOCKET_ERR_ALREADY_REG = 3,
    S3E_SOCKET_ERR_NOT_FOUND = 4,
    S3E_SOCKET_ERR_UNAVAIL = 5,
    S3E_SOCKET_ERR_UNSUPPORTED = 7,
    S3E_SOCKET_ERR_WOULDBLOCK = 1000,
    S3E_SOCKET_ERR_INPROGRESS = 1001,
    S3E_SOCKET_ERR_ALREADY = 1002,
    S3E_SOCKET_ERR_NOTSOCK = 1003,
    S3E_SOCKET_ERR_MSGSIZE = 1004,
    S3E_SOCKET_ERR_ADDRINUSE = 1005,
    S3E_SOCKET_ERR_NETDOWN = 1006,
    S3E_SOCKET_ERR_CONNRESET = 1007,
    S3E_SOCKET_ERR_ISCONN = 1008,
    S3E_SOCKET_ERR_NOTCONN = 1009,
    S3E_SOCKET_ERR_SHUTDOWN = 1010,
    S3E_SOCKET_ERR_TIMEDOUT = 1011,
    S3E_SOCKET_ERR_CONNREFUSED = 1012,
    S3E_SOCKET_ERR_UNKNOWN_HOST = 1013,
    S3E_SOCKET_ERR_NOTPERM = 1014,
};

enum s3e_socket_type {
    S3E_SOCKET_TCP = 0,
    S3E_SOCKET_UDP = 1,
    S3E_SOCKET_RAW = 2,
};

enum s3e_socket_property {
    S3E_SOCKET_MAX_SOCKETS = 0,
    S3E_SOCKET_NETWORK_AVAILABLE = 1,
    S3E_SOCKET_NETWORK_TYPE = 2,
    S3E_SOCKET_DOMAINNAME = 3,
    S3E_SOCKET_HOSTNAME = 4,
    S3E_SOCKET_HTTP_PROXY = 5,
    S3E_SOCKET_UDP_AVAILABLE = 6,
};


struct s3e_inet_address {
    uint8_t local;
    char local_address[128];
    uint8_t abstract;
    uint8_t padding[2];
    uint32_t ip_address;
    uint16_t port;
    char string[128];
    uint8_t padding_end[2];
};
_Static_assert(offsetof(struct s3e_inet_address,ip_address)==0x84,"IPv4 ABI");
_Static_assert(offsetof(struct s3e_inet_address,port)==0x88,"port ABI");
_Static_assert(sizeof(struct s3e_inet_address)==0x10c,"S3E 1.5.0 address ABI");
uint32_t s3eInetHtonl(uint32_t value);
uint32_t s3eInetNtohl(uint32_t value);
uint16_t s3eInetHtons(uint16_t value);
uint16_t s3eInetNtohs(uint16_t value);
int32_t s3eInetAton(uint32_t *out, const char *address);
char *s3eInetNtoa(uint32_t address, char *buffer, int32_t length);
const char *s3eInetToString(const struct s3e_inet_address *address, int32_t include_port);
int32_t s3eInetLookup(const char *hostname, struct s3e_inet_address *address, void *callback,
                      void *user_data);
void s3eInetLookupCancel(void);
void *s3eSocketCreate(uint32_t type, int32_t domain);
int32_t s3eSocketClose(void *socket);
int32_t s3eSocketBind(void *socket, const struct s3e_inet_address *address, uint8_t reuse_address);
int32_t s3eSocketListen(void *socket, uint16_t backlog);
void *s3eSocketAccept(void *socket, struct s3e_inet_address *address,
                      s3e_socket_callback_fn callback, void *user_data);
int32_t s3eSocketConnect(void *socket, const struct s3e_inet_address *address,
                         s3e_socket_callback_fn callback, void *user_data);
int32_t s3eSocketSend(void *socket, const char *buffer, uint32_t length, int32_t flags);
int32_t s3eSocketSendTo(void *socket, const char *buffer, uint32_t length, int32_t flags,
                        const struct s3e_inet_address *address);
int32_t s3eSocketRecv(void *socket, char *buffer, uint32_t length, int32_t flags);
int32_t s3eSocketRecvFrom(void *socket, char *buffer, uint32_t length, int32_t flags,
                          struct s3e_inet_address *address);
int32_t s3eSocketReadable(void *socket, s3e_socket_callback_fn callback, void *user_data);
int32_t s3eSocketWritable(void *socket, s3e_socket_callback_fn callback, void *user_data);
int32_t s3eSocketGetInt(uint32_t key);
int32_t s3eSocketGetError(void);
const char *s3eSocketGetString(uint32_t key);
int32_t s3eSocketGetLocalName(void *socket, struct s3e_inet_address *address);
int32_t s3eSocketGetPeerName(void *socket, struct s3e_inet_address *address);


void s3e_socket_pump(void);
void s3e_socket_shutdown(void);
int codz_network_dispatch(uint32_t,const uint32_t *,uint32_t *);
