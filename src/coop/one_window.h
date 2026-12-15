/* Local challenge variants for the hash-verified iOS 1.5.0 archives.
 * Decoded offsets are relative to the group. Never mutate the source files
 * or the decoder dictionary. The owner provides custom_fail and progress. */
#pragma once
#include <string.h>
#include <stddef.h>
typedef struct { unsigned char *data; unsigned offset,count; } MapChunk;
typedef struct {
    unsigned size;
    const char *name;
    void (*apply)(MapChunk);
} CustomGroup;
typedef struct {
    const char *id, *archive, *digest;
    const wchar_t *name, *base, *brief, *gear;
    unsigned slot;
    const CustomGroup *groups;
    unsigned group_count;
} CustomMap;

static void map_put(MapChunk c,unsigned pos,const void *src,unsigned size){
    unsigned start=c.offset>pos?c.offset:pos;
    unsigned end=c.offset+c.count<pos+size?c.offset+c.count:pos+size;
    if(start<end)memcpy(c.data+(start-c.offset),(const unsigned char*)src+(start-pos),end-start);
}
static void map_word(MapChunk c,unsigned pos,unsigned value){
    map_put(c,pos,&value,4);
}
/* Lua 5.1, 32-bit little endian. Keep instruction counts, string table
 * sizes, jump targets outside edited blocks and register limits unchanged. */
static unsigned map_abc(unsigned op,unsigned a,unsigned b,unsigned k){
    return op|(a<<6)|(b<<23)|(k<<14);
}
static unsigned map_jump(int pc,int dest){return 22u|((unsigned)(131071+dest-pc-1)<<14);}
static unsigned map_string(MapChunk c,unsigned pos,const char *s){
    unsigned n=(unsigned)strlen(s)+1;
    unsigned char type=4;
    map_put(c,pos,&type,1);map_word(c,pos+1,n);map_put(c,pos+5,s,n);
    return pos+5+n;
}
static void one_window_level(MapChunk c){
    enum {setup=1373,begin=3904,power=17163,punch=22606,box=24741};
    /* The wave script checks for nil, not false, to disable dog rounds. */
    map_word(c,setup+4*1,map_abc(3,1,1,0));
    map_word(c,setup+4*2,map_abc(9,0,256+1,1));
    map_word(c,setup+4*12,map_abc(9,2,256+11,256+35));
    map_word(c,setup+4*56,map_abc(9,13,256+11,256+35));
    /* No door-close timer. At the end of Begin invoke the level's power
     * and upgrade sequences instead of initializing the two side quests. */
    map_word(c,begin+4*140,map_jump(140,145));
    unsigned p=map_string(c,6123,"TurnOnGenerator");
    p=map_string(c,p,"unused_01");
    map_string(c,p,"UpdatePackAPunch");
    map_word(c,begin+4*188,map_abc(0,0,0,0));
    map_word(c,begin+4*189,map_abc(28,0,1,1));
    /* Lock both exits in place. Keep perk activation and positional hum,
     * stop before opening the power courtyard and teleporter side rooms. */
    p=map_string(c,18188,"Link_sC_oGC_Trigger");
    p=map_string(c,p,"unused_constant_1");
    p=map_string(c,p,"Link_sC_oLC_Trigger");
    map_string(c,p,"unused_constant_02");
    map_word(c,power+4*20,map_abc(6,0,0,256+8));
    map_word(c,power+4*21,map_abc(1,1,0,13));
    map_word(c,power+4*24,map_abc(6,0,0,256+8));
    map_word(c,power+4*25,map_abc(1,1,0,15));
    map_word(c,power+4*27,map_jump(27,35));
    map_word(c,power+4*59,map_jump(59,77));
    map_word(c,power+4*93,map_abc(30,0,1,0));
    /* Unlock the mainframe collision, navigation, area and use trigger. */
    map_word(c,punch,map_jump(0,41));
    /* Reuse the first mystery box after a bear, including its map indicator. */
    map_word(c,box+4*0,map_abc(1,3,0,5));
    map_word(c,box+4*1,map_abc(5,4,0,2));
    map_word(c,box+4*2,map_abc(6,4,4,256+3));
    map_word(c,box+4*3,map_abc(6,1,4,256+10));
    map_word(c,box+4*4,map_abc(6,2,4,256+14));
    map_word(c,box+4*5,map_jump(5,79));
}
static void one_window_world(MapChunk c){
    /* Environment root transforms in native world units, Y up. Child
     * meshes and interaction volumes follow the parent. */
    static const struct {unsigned pos; int xyz[3];} moves[]={
        {11608036,{-2020,-22,-3800}}, /* Juggernog */
        {11607425,{-2020,-22,-2820}}, /* Speed Cola */
        {11607736,{-2020,-22,-1840}}, /* Double Tap */
        {11607114,{-2020,-22, -860}}, /* Quick Revive */
        {11625258,{-2020,630,-3800}},
        {11625409,{-2020,630,-2820}},
        {11625339,{-2020,630,-1840}},
        {11625490,{-2020,630, -860}},
        {11626848,{  940,-22,-3740}}, /* Mystery box */
        {11639012,{  586,-6000,4529}} /* Retract the mainframe gate. */
    };
    for(unsigned i=0;i<sizeof moves/sizeof *moves;i++)
        map_put(c,moves[i].pos,moves[i].xyz,12);
    /* Turn the machines towards the yard. Three have full fixed-point
     * quaternions. Double Tap and the box use cardinal orientation codes. */
    const int facing[4]={759250125,0,759250125,0};
    for(unsigned i=0;i<4;i++)if(i!=2)map_put(c,moves[i].pos+12,facing,16);
    map_put(c,11607736+16,"\x14",1);
    map_put(c,11626848+16,"\x10",1);
    /* The static courtyard floor carries the player collision edges.
     * Inset both walls to stop players walking through the new props. */
    enum {floor_xyz=11659872};
    static const unsigned left[]={0,126,270,309,310,311,312,314,315,316};
    for(unsigned i=0;i<sizeof left/sizeof *left;i++)
        map_word(c,floor_xyz+left[i]*12,(unsigned)-1830);
    map_word(c,floor_xyz+128*12,(unsigned)-1680);
    map_word(c,floor_xyz+313*12,(unsigned)-1500);
    map_word(c,floor_xyz+103*12,870);
    map_word(c,floor_xyz+125*12,870);
    map_word(c,floor_xyz+49*12,935);
}
static void one_window_waves(MapChunk c){
    /* WaveSpawnZombie and WaveSpawnZombieInitial share this branch.
     * Load slot 4 then go straight to AvailableSpawns/AvailableWindows.
     * Preserve the normal health, population and retry paths. */
    enum {waves=24501};
    map_word(c,waves+4*254,map_abc(1,3,0,29));
    map_word(c,waves+4*255,map_jump(255,276));
    /* Wave tables give each zombie a gait tier: 1-8 walk, 9 and up run.
     * Every zombie runs from wave 1. Remap the walking tiers to 9-12
     * (t%4+9) in the dead block left by the jump above. Running tiers and
     * a missing entry pass through unchanged. Constants: 20 nil, 23 one,
     * 29 four, 67 eight. */
    map_word(c,waves+4*289,map_jump(289,256));
    map_word(c,waves+4*256,map_abc(6,3,3,4));        /* AvailableZombies[n] */
    map_word(c,waves+4*257,map_abc(23,1,3,256+20));  /* nil: keep it */
    map_word(c,waves+4*258,map_jump(258,290));
    map_word(c,waves+4*259,map_abc(25,0,3,256+67));  /* above 8: keep it */
    map_word(c,waves+4*260,map_jump(260,290));
    map_word(c,waves+4*261,map_abc(16,3,3,256+29));
    map_word(c,waves+4*262,map_abc(12,3,3,256+67));
    map_word(c,waves+4*263,map_abc(12,3,3,256+23));
    map_word(c,waves+4*264,map_jump(264,290));
}
static const CustomGroup one_window_groups[]={
    {31227,"derriese",one_window_level},
    {63754,"derriese_shared",one_window_waves},
    {11841320,"environment",one_window_world}
};
static const CustomMap custom_catalog[]={
    {"one-window","_derriese.dz","5d82b999474420ad4788dfd2898379692f25aa98502d68e1f7176ed855e35f76",
     L"One Window",L"Der Riese   /   Starting courtyard",
     L"Defend the window downstairs by the box.",
     L"Four perks, Mystery Box and Pack-a-Punch.",3,
     one_window_groups,sizeof one_window_groups/sizeof *one_window_groups}
};
#define CUSTOM_COUNT (sizeof custom_catalog/sizeof *custom_catalog)
static const CustomMap *custom_map;
static unsigned custom_ready,custom_groups;
typedef struct { const CustomGroup *group; unsigned pos; } CustomStream;
static void custom_fail(const char *message);
/* Group headers start with a 14-byte preamble. The first resource read
 * in this engine contains the entire header. Ignore unrelated streams. */
static void custom_decode(CustomStream *stream,unsigned char *data,unsigned count){
    const CustomGroup *g=stream->group;
    if(!g||!count)return;
    if(!stream->pos){
        size_t n=strlen(g->name)+1;
        if(count<14+n||memcmp(data+14,g->name,n)){
            stream->group=NULL;
            return;
        }
    }
    if(count>g->size-stream->pos)custom_fail("Invalid custom map stream.");
    g->apply((MapChunk){data,stream->pos,count});
    stream->pos+=count;
    if(stream->pos==g->size){
        unsigned bit=1u<<(g-custom_map->groups);
        if(!(custom_groups&bit))CUSTOM_PROGRESS(g->name);
        custom_groups|=bit;
        stream->group=NULL;
    }
}
static CustomStream custom_stream(unsigned size){
    if(custom_map&&custom_ready){
        for(unsigned i=0;i<custom_map->group_count&&i<31;i++)
            if(custom_map->groups[i].size==size)return (CustomStream){custom_map->groups+i,0};
    }
    return (CustomStream){0};
}
