#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MEM_SIZE 0xc000000u
#define STACK 0xbfff000u
#define ENTRY 0x65f00u
#define FINISH 0x3000000u
/* Guest memory sits at a fixed host address, inside a reservation of
 * 4 GiB plus a guard. A 32-bit guest address cannot leave it, so lifted
 * loads and stores need neither a bounds check nor a load of the base. */
#ifdef CODZ_IMPORT_ARM64
/* The local translator keeps the base in x19. Let Android choose a free
 * range on each launch, also on 16 KiB systems. */
extern uintptr_t local_guest_base;
#define GUEST_BASE local_guest_base
#else
#define GUEST_BASE 0x2000000000ull
#endif
#define GUEST_RESERVE 0x100010000ull
#define mem ((unsigned char *)GUEST_BASE)
extern uint32_t current, reason, calls;
typedef uint32_t u32;
static inline void *span(u32 a, uint64_t len){(void)len;return mem+a;}
/* AArch64 allows unaligned normal loads and stores; the packed view tells
 * the compiler not to assume alignment of guest data. */
#define ACCESS(T,A) (((struct __attribute__((packed,may_alias)) {T v;} *)(mem+(u32)(A)))->v)
#define word(a) ACCESS(uint32_t,a)
u32 invoke(u32 pc,u32 a,u32 b,u32 d,u32 e);
int service(u32 target,u32 *r);
