"""Bind BOZ motion to the single-cycle and per-insert WaW graphs."""
from utils import rec,find,uint,ushort,h,viewmodel,read_bo
from convert_all import put,add
from clips import ARM_SKEL,RELOAD_LOOP,_convert,_pose_track
import functools,struct,math

SHELLS={'stakeout','spas12','hs10'}
STROKE={'stakeout':(2,),'chinalake':(1,4),'raid':(2,),'chinabeach':(1,4)}
FIRE=(16,17,18,19,35,36,37,38)

def state(blob,i):
    bounds=find(blob,h('CIsAnimState'))
    return bytearray(blob[bounds[i]:bounds[i+1]])

def cycle(g,rows,pc):
    machines=rec(g,'CIsAnimStateMachine')
    single=machines[0x50f7973f].body
    inserts=machines[0x02b02f85].body
    p,_=read_bo('hires')
    read=functools.lru_cache(None)(p.read)
    try:
        for row in rows:
            slug=row['slug']
            if slug not in SHELLS|STROKE.keys():continue
            machine=machines[h(slug+'_asm')]
            raw=machine.body
            rig=viewmodel.Rig(read,row['level'],'0x%08x'%row['source'])
            def get(arms,name):
                bank,states=(rig.arm_anims,rig.arm_states) if arms else (rig.gun_anims,rig.gun_states)
                return rig._anim(bank,states,h(name) if isinstance(name,str) else name)
            def new(name,body):
                key=h(slug+'_v6_'+name)
                add(g,'CIwAnim',key,body)
                return key

            if slug in STROKE:
                # The BOZ arms already cycle. The imported item track
                # leaves the moving bones at rest, even during that motion.
                # Recover their travel from the same rig's reload exit.
                out=get(False,'reloading_loop_out')
                moving={}
                for j in STROKE[slug]:
                    z=[v[0][2] for v in _pose_track(out,j,rig.gun_bones[j])]
                    moving[j]=max(z)-min(z)
                    assert 1000<moving[j]<5000
                stroke={}
                for aim in (False,True):
                    arm=get(True,0x486908a if aim else 'firing_from_idle')
                    gun=get(False,'aim_shoot' if aim else 'shooting')
                    b=bytearray(_convert([gun],rig.gun_bones,h(slug),arm.duration))
                    bones=len(rig.gun_bones)
                    size=35+10*bones
                    track={}
                    for j in range(uint(b,12)):
                        frame=b[16+j*size:16+(j+1)*size]
                        track[uint(frame,8)]=frame
                    # Add the extrema to sparse tracks without changing
                    # the timing of other bones or their original keys.
                    times=(.30,.49,.56,.72) if len(moving)==1 else (.32,.49,.57,.74)
                    for t in times:
                        when=round(t*arm.duration)
                        if when not in track:
                            frame=bytearray(track[min(track,key=lambda k:abs(k-when))])
                            put(frame,8,when)
                            track[when]=frame
                    for when,frame in track.items():
                        x=when/arm.duration
                        a,b1,c,d=times
                        f=max(0,min(1,(x-a)/(b1-a),(d-x)/(d-c)))
                        for j,travel in moving.items():
                            z=29+4*(bones+1)+2*(1+j)
                            orig=struct.unpack_from('<h',frame,z)[0]
                            struct.pack_into('<h',frame,z,orig-round(travel*.15625*f*f*(3-2*f)))
                    put(b,12,len(track))
                    stroke[aim]=new('pump'+str(int(aim)),b[:16]+b''.join(track[k] for k in sorted(track))+b[-12:])

            if slug in SHELLS:
                profile=pc[slug]
                arms,items=[],[]
                for part in RELOAD_LOOP:
                    arm,gun=get(True,part),get(False,part)
                    arms.append((new(part+'_arms',_convert([arm],rig.arm_bones,ARM_SKEL,arm.duration)),arm.duration))
                    items.append(new(part+'_item',_convert([gun],rig.gun_bones,h(slug),arm.duration)))
                timing=[profile['reload_start_ms'],profile['reload_ms'],profile['reload_end_ms']]
                row['tune'].update(reload=timing[0]+timing[2],empty=sum(timing)+(row['tune']['clip']-2)*timing[1],
                                   shell_ms=timing[1])
            offsets=find(raw,h('CIsAnimState'))
            assert len(offsets)==53
            rebuilt=bytearray(raw[:offsets[0]])
            for i,o in enumerate(offsets[:-1]):
                src=state(raw,i)
                if i in FIRE:
                    # The Thompson graph exits to idle on the release
                    # edge. Use the native one-shot exit for both views.
                    one=state(single,i)
                    assert uint(src,4)==uint(one,4)
                    src[26]=one[26]
                    # Retain the original event lists. Transplant only the
                    # outgoing transitions. The stock shotgun spends its
                    # round on a different event than this imported graph.
                    def transitions(s):
                        e=32+8*uint(s,28)
                        return e+4+9*uint(s,e)
                    src[transitions(src):]=one[transitions(one):]
                    if slug in STROKE:
                        assert ushort(src,48)==20
                        put(src,50,stroke[i>=35])
                if slug in SHELLS and 20<=i<=31:
                    seg=(i-20)%3
                    s=state(inserts,i)
                    assert uint(s,4)==uint(src,4) and ushort(s,32)==20
                    key,duration=arms[seg]
                    put(s,8,key)
                    put(s,34,items[seg])
                    delay=round(timing[seg]*1.024/(2 if i>=26 else 1))
                    put(s,12,round(duration*1024/delay))
                    put(s,16,delay)
                    if seg==1:
                        assert ushort(s,48)==12 and uint(s,50)==1
                        struct.pack_into('<H',s,54,round(.86*delay))
                    if seg==0:
                        # The mobile opening pose seats the first shell.
                        # Event 12 transfers exactly one round from reserve.
                        assert uint(s,28)==1
                        put(s,28,2)
                        s[40:40]=struct.pack('<HIH',12,1,round(.91*delay))
                    src=s
                rebuilt+=src
            machine.body=bytes(rebuilt+raw[offsets[-1]:])
    finally:p.close()
