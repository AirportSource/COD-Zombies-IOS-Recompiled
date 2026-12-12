/* Interface between the ARM64 host (host64.c, pad.inc, jni64.c) and the
 * co-op module (coop64.c). Same roles as the ARM32 coop.h. */
#pragma once
#include <stdint.h>
#include <netinet/in.h>
typedef struct {int x,y,w,h;} MenuItem;
/* Provided by the host (host64.c / pad.inc / jni64.c). */
int codz_items(MenuItem *);
void codz_coop_tap(int x,int y);
int codz_game_width(void);
uint32_t codz_guest_bytes(uint32_t n);
uint32_t codz_guest_copy(const char *s);
char *codz_guest_str(uint32_t a);
int codz_hmac(const unsigned char*,const void *,unsigned,unsigned char*);
void codz_room_status(int kind,const char *info,const char *code,int flags);
/* Provided by coop64.c. */
void codz_coop_frame(int active,int input);
void codz_coop_cancel_nav(void);
const char *codz_coop_name(int password);
void codz_room_command(int action,int map,int players,const char *name,const char *code,const char *relay,int port);
int codz_room_active(void);
void codz_net_pump(void);
int codz_net_call(uint32_t t,uint32_t *r,uint32_t *out);
uint32_t codz_lan_call(uint32_t index,uint32_t *r);
