from maps import *
def sub(t,a,b):
 if a not in t:raise AssertionError(a)
 return t.replace(a,b)
def shared():
 digest=sha((data/'_main.dz').read_bytes())
 codes=[sha(('Arsenal10/1/'+digest+n+sha((data/f'_{names[min(i,3)]}.dz').read_bytes())).encode()) for i,n in enumerate(names)]
 size,bears=json.loads(read(x/'rules.json'))
 ids=','.join(str(h(n))+'u' for n in names[:4])
 tags=','.join('0x'+c[:8]+'u' for c in codes)
 lan=','.join('"'+c[:16]+'"' for c in codes)
 places=','.join('{'+','.join(map(str,p))+'}' for p in spots)
 save(x/'scene.h','''#pragma once
extern int ar_scene;
static inline int ar_slot(void){return ar_scene==4?3:ar_scene;}
static inline unsigned ar_native(void){static const unsigned ids[]={'''+ids+'''};return ids[ar_slot()];}
static inline unsigned ar_wire(void){static const unsigned tags[]={'''+tags+'''};return tags[ar_scene];}
static inline const char *ar_lan(void){static const char *keys[]={'''+lan+'''};return keys[ar_scene];}
static inline const char *ar_slug(void){static const char *names[]={"nacht","verruckt","shinonuma","derriese"};return names[ar_slot()];}
typedef struct {int x,y,z,nx,nz;} ArSpot;
static inline ArSpot ar_spot(void){static const ArSpot places[]={'''+places+'''};return places[ar_slot()];}
''')
 s=header()
 # The earlier courtyard moved this edge out for a freestanding machine.
 # Follow the wall instead. Keep clear of the Juggernog approach.
 s=sub(s,'map_word(c,floor_xyz+128*12,(unsigned)-1680);','''map_word(c,floor_xyz+126*12,(unsigned)-2170);
    map_word(c,floor_xyz+270*12,(unsigned)-2140);
    map_word(c,floor_xyz+316*12,(unsigned)-2140);
    map_word(c,floor_xyz+128*12,(unsigned)-2010);''')
 s='#include "scene.h"\n'+s
 s=sub(s,'static void custom_decode(','''static void ow_rules(MapChunk c){
 '''+' '.join('map_word(c,%d,%du);'%tuple(t) for t in bears)+'''
}
static const CustomGroup ow_console={'''+str(size)+''',"One Window box",ow_rules};
static void custom_decode(''')
 s=sub(s,'if(!stream->pos){','if(!stream->pos&&g!=&ow_console){')
 s=sub(s,'unsigned bit=1u<<','if(g==&ow_console){CUSTOM_PROGRESS(g->name);stream->group=NULL;return;}\n        unsigned bit=1u<<')
 s=sub(s,'if(custom_map&&custom_ready){','if(ar_scene==4&&size==ow_console.size)return (CustomStream){&ow_console,0};\n    if(custom_map&&custom_ready){')
 save(x/'challenge.h',s)
 return digest
def net(t):
 for a,b in [('3037181419u','ar_wire()'),('911915992u','ar_native()'),('int m=3;','int m=ar_slot();'),('online_run.level==3','online_run.level==ar_slot()'),('layout_ptr(name,11)','layout_ptr(name,3+strlen(ar_slug()))'),('name+2,9),"derriese",9','name+2,strlen(ar_slug())+1),ar_slug(),strlen(ar_slug())+1'),('"63623a03d47c90d6"','ar_lan()'),('ROOM_WINDOW?3:room.level','ROOM_WINDOW?ar_slot():room.level'),('salt.map=ROOM_WINDOW','salt.map=ar_wire()'),('0x5a520108','0x5a52010a'),('29865','29866'),('AOW8','AR10')]:
    t=t.replace(a,b)
 return t
def place(t):
 begin=t.index('    if(rd(root)==0x2a2954&&p.x>=-1900')
 end=t.index('    MkSlot a=',begin)
 t=t[:begin]+'''    ArSpot spot=ar_spot();
    if(rd(root)==0x2a2954&&layout_ptr(root,68))mk_solid(root,&p,spot);
    int sx=p.x-spot.x,sz=p.z-spot.z;
    int front=sx*spot.nx+sz*spot.nz,side=sz*spot.nx-sx*spot.nz;
    if(rd(root)==0x2a2954&&front>=90&&front<900&&abs(side)<390&&abs(p.y-spot.y)<380){
        float dx=(float)sx,dz=(float)-sz;
        mule.in_range=dx*(int)rd(root+28)+dz*(int)rd(root+52)>2400.f*sqrtf(dx*dx+dz*dz);
    }
'''+t[end:]
 return sub(t,'static void mk_update(u32 player',read(x/'solid.inc')+'\nstatic void mk_update(u32 player')
