#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MEM_SIZE 0xc000000u
#define STACK 0xbfff000u
#define ENTRY 0x65f00u
#define FINISH 0x3000000u
extern unsigned char *mem;
extern uint32_t current, reason, calls;
typedef uint32_t u32;
static inline void *span(u32 a, uint64_t len){
    if (a<0x1000 || a>=MEM_SIZE || len>MEM_SIZE-a) {
        fprintf(stderr,"Bad memory %08x length %llu at %08x\n",a,(unsigned long long)len,current);
        exit(6);
    }
    return mem+a;
}
#define ACCESS(T,A) (*(T __unaligned *)span((u32)(A),sizeof(T)))
#define word(a) ACCESS(uint32_t,a)
u32 invoke(u32 pc,u32 a,u32 b,u32 d,u32 e);
void start(unsigned char *memory,const char *file);
int service(u32 target,u32 *r);
