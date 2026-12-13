/* Offline replay of the Windows HUD draw ranges. No assets or GL context. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define GL_TRIANGLES 4
#define GL_UNSIGNED_SHORT 0x1403
static uint16_t drawn[192],indices[192];
static uint32_t coords[128],used;
static void glDrawElements(unsigned mode,unsigned n,unsigned type,const void *ptr){
    assert(mode==GL_TRIANGLES&&type==GL_UNSIGNED_SHORT&&n>0);
    assert(used+n<=sizeof drawn/sizeof *drawn);
    memcpy(drawn+used,ptr,n*sizeof *drawn);
    used+=n;
}
#include "../../src/windows/touch_hud.inc"

enum Sprite {RING,CENTER,FIRE,AIM,STRIP,MELEE,PAUSE,AMMO,RETICLE,FLASH};
static const uint16_t rects[][4]={
    {8,216,848,636},{16,4,432,212},{3128,1724,3784,2052},
    {1264,4,1624,184},{2792,644,4096,756},{696,1648,1224,1728},
    {2792,524,3000,628},{1112,1732,1424,1892},{3064,1828,3128,1860},
    {0,0,4096,4096}
};
static void quad(unsigned i,int sprite){
    const uint16_t *r=rects[sprite];
    unsigned q=4*i;
    const unsigned order[]={0,1,3,3,1,2};
    for(int j=0;j<6;j++)indices[i*6+j]=q+order[j];
    for(int j=0;j<4;j++)coords[q+j]=r[j>=2?2:0]|((uint32_t)r[(j==1||j==2)?3:1]<<16);
}
static void check(const int *sprites,unsigned count){
    used=0;
    for(unsigned i=0;i<count;i++)quad(i,sprites[i]);
    draw_pc_hud(indices,count*6,coords);
    unsigned kept=0;
    for(unsigned i=0;i<count;i++)if(sprites[i]>=AMMO){
        assert(!memcmp(drawn+kept,indices+6*i,6*sizeof *drawn));
        kept+=6;
    }
    assert(used==kept);
}
#define CHECK(...) do {const int s[]={__VA_ARGS__};check(s,sizeof s/sizeof *s);} while(0)
int main(void){
    CHECK(RING,CENTER,RING,CENTER,AIM,STRIP,MELEE,AMMO);
    CHECK(RING,CENTER,FIRE,AIM,STRIP,MELEE,AMMO);
    CHECK(RING,CENTER,FIRE,RING,CENTER,AIM,STRIP,MELEE,AMMO);
    CHECK(FLASH,FLASH,RING,CENTER,FIRE,AIM,STRIP,MELEE,AMMO,RETICLE);
    CHECK(PAUSE);
    CHECK(RETICLE,PAUSE,AMMO,MELEE,FLASH,AIM);
    CHECK(AMMO,RETICLE,FLASH);
    /* A shared corner, invalid second triangle or trailing triangle must survive. */
    used=0;quad(0,RING);quad(1,FIRE);quad(2,MELEE);
    coords[2]++;indices[9]=4;
    draw_pc_hud(indices,15,coords);
    assert(used==15&&!memcmp(drawn,indices,15*sizeof *drawn));
    puts("PASS desktop touch controls, alternate layouts, split batches, flashes and retained HUD");
}
