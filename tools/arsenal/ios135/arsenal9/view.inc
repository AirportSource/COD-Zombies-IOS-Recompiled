typedef struct {u32 hash;const wchar_t *name;float dx,dy,tx,ty;int aperture,wind,primary,alt;} ArsenalEntry;
#include "sights.h"
#define AR_TOTAL ((int)(sizeof(ar_list)/sizeof(*ar_list)))
static int ar_index=-1,ar_timer,ar_near,ar_frame;
static float ar_blend,ar_run,ar_phase;
typedef struct {int ms,wind;float q,aim;unsigned seed;} ArFX;
static ArFX ar_fx;
static unsigned ar_seed;
static u32 ar_last_item;
static u32 ar_loaded;
static int ar_hide_tick(unsigned texture,unsigned mode,unsigned count,unsigned type){
    // Death Machine uses 999 rounds. Condense only its consecutive untextured UI tick run.
    static unsigned streak;
    if(ar_index<0||ar_list[ar_index].hash!=0xc73b067cu||texture||mode!=GL_TRIANGLES||count!=6||type!=GL_UNSIGNED_SHORT){
        streak=0;return 0;
    }
    return ++streak>(ar_loaded+9)/10;
}
static int ar_lookup(u32 id){
    for(int i=0;i<AR_TOTAL;++i)if(ar_list[i].hash==id)return i;
    return -1;
}
static void ar_depth(double lo,double hi){
    glDepthRange(lo,hi);
    ar_near=lo==0&&hi>.832&&hi<.835;
}
static void ar_adjust(float *v,unsigned count){
    // The independent viewmodel pass uses [0, 5/6], with Z as perspective divisor.
    if(!ar_near||ar_index<0)return;
    const ArsenalEntry *e=&ar_list[ar_index];
    // The heavy pickup only has a static BOZ run pose. Apply the same
    // rigid camera-space gait to the rig and both hands, in game time.
    if(e->hash==0xc73b067cu&&ar_run>0.f){
        float t=ar_run*ar_run*(3.f-2.f*ar_run);
        float step=sinf(ar_phase),lift=cosf(2.f*ar_phase);
        float a=t*(.106f+.033f*step),cs=cosf(a),sn=sinf(a);
        float b=t*(.055f+.025f*lift),cb=cosf(b),sb=sinf(b);
        float c=t*(-.099f+.043f*step),cc=cosf(c),sc=sinf(c);
        for(unsigned i=0;i<count;i++,v+=3){
            float x=v[0]*cs-v[1]*sn,y=v[1]*cs+v[0]*sn;
            float z=v[2]*cb-y*sb;
            v[1]=y*cb+v[2]*sb;
            v[0]=x*cc+z*sc;v[2]=z*cc-x*sc;
        }
        return;
    }
    if(ar_blend<=0.f)return;
    float x=e->dx*ar_blend/65536.f,y=e->dy*ar_blend/65536.f;
    float tx=e->tx*ar_blend,ty=e->ty*ar_blend;
    for(unsigned i=0;i<count;i++,v+=3){v[0]+=x+v[2]*tx;v[1]+=y+v[2]*ty;}
}
