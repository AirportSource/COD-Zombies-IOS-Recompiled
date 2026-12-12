#pragma once
#include <stdint.h>
#include <netinet/in.h>
typedef struct {int x,y,w,h;} MenuItem;
int codz_items(MenuItem *);
void codz_coop_frame(int active,int input);
void codz_coop_tap(int x,int y);
void codz_coop_cancel_nav(void);
const char *codz_coop_name(int password);
void codz_room_command(int action,int map,int players,const char *name,const char *code,const char *relay,int port);
void codz_lan_extension(uint32_t *p);
void codz_lan_pump(void);
int codz_room_active(void);
int codz_room_incoming(void);
int codz_room_accept(struct sockaddr_in *);
int codz_room_connect(struct sockaddr_in *);
uint32_t codz_room_ip(void);
int codz_hmac(const unsigned char*,const void *,unsigned,unsigned char*);
void codz_room_status(int kind,const char *info,const char *code,int flags);
