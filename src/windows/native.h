#pragma once
#include "host.h"
#include "third_party/iparecomp/arm32_context.h"
#undef ARC_LD8
#undef ARC_LD16
#undef ARC_LD32
#undef ARC_LD8S
#undef ARC_LD16S
#undef ARC_ST8
#undef ARC_ST16
#undef ARC_ST32
#define ARC_LD8(a) ACCESS(uint8_t,a)
#define ARC_LD16(a) ACCESS(uint16_t,a)
#define ARC_LD32(a) word(a)
#define ARC_LD8S(a) ((u32)(int32_t)ACCESS(int8_t,a))
#define ARC_LD16S(a) ((u32)(int32_t)ACCESS(int16_t,a))
#define ARC_ST8(a,v) (ARC_LD8(a)=(uint8_t)(v))
#define ARC_ST16(a,v) (ARC_LD16(a)=(uint16_t)(v))
#define ARC_ST32(a,v) (word(a)=(u32)(v))
#define arc_dispatch(c,v) ((c)->r[15]=(v))
typedef void (*Block)(Arm32Ctx *);
typedef struct { u32 pc; Block run; } Compiled;
extern const Compiled code[];
extern const size_t total;
