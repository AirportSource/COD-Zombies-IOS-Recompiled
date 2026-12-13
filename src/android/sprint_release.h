/* Cancel the current local sprint once. Do not mask the stick while the
 * engine transitions through the last frames of the sprint animation. */
#include <stdint.h>
static inline int sprint_release_due(uint32_t *sent,uint32_t player,unsigned state,int running){
    if (!player || state!=1 || running) { *sent=0; return 0; }
    if (*sent==player) return 0;
    *sent=player;
    return 1;
}
#if defined(__arm__) || defined(__aarch64__)
static void pad_finish_sprint(uint32_t player){
#if defined(__arm__)
    uint32_t owner=read32(player+0x16c);
    if(read32(read32(player)+0x94)!=0x12fbf0 ||
       !codz_memory_has((void*)owner,0x24) ||
       !codz_memory_has((void*)read32(owner+0x20),0x1f78))return;
    uint32_t id=read32(player+0x2c)>>16;
    uint32_t events=((uint32_t(*)(uint32_t))0x12fbf0)(player);
    if(events)((void(*)(uint32_t,uint32_t,uint32_t,uint32_t))0x150e08)(events,id,UINT32_MAX,0);
#else
    uint32_t owner=rd(player+0x16c);
    if(rd(rd(player)+0x94)!=0x12fbf0 || !layout_ptr(owner,0x24) ||
       !layout_ptr(rd(owner+0x20),0x1f78))return;
    uint32_t id=ACCESS(uint16_t,player+0x2e);
    uint32_t events=invoke(0x12fbf0,player,0,0,0);
    if(events)invoke(0x150e08,events,id,UINT32_MAX,0);
#endif
}
#endif
