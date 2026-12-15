"""Build separate local animation controllers for the two attachment modes."""
from functools import lru_cache
import struct
from utils import find, group, rec, tab, h, uint, ushort, viewmodel
from clips import _convert, ARM_SKEL

def build_modes(g, archive, rows):
    bank=rec(g,'CIsAnimStateMachine')
    items=rec(g,'CItemGun')
    read=lru_cache(None)(archive.read)

    def put(buf,offset,value):
        struct.pack_into('<I',buf,offset,value)

    def add(kind,label,body):
        key=h(label)
        assert key not in rec(g,kind)
        t=tab(g,kind)
        t.resources.append(group.Resource(t.resources[0].name_hash,key,bytes(body)))
        return key

    for mode,parent in [('bo_master','aug50m3'),('bo_altgl','skullcrusher')]:
        row=next(r for r in rows if r['slug']==parent)
        rig=viewmodel.Rig(read,row['level'],'0x%08x'%row['source'])
        shells=mode=='bo_master'
        @lru_cache(None)
        def pair(state):
            arms=rig._anim(rig.arm_anims,rig.arm_states,state)
            item=rig._anim(rig.gun_anims,rig.gun_states,state)
            assert arms and item and arms.duration==item.duration
            label=f'{mode}_{state:x}'
            a=add('CIwAnim',label+'_arm',_convert([arms],rig.arm_bones,ARM_SKEL,arms.duration))
            b=add('CIwAnim',label+'_item',_convert([item],rig.gun_bones,h(parent),arms.duration))
            return a,b,arms.duration

        # Keep the parent draw, sprint and switch transitions. Reuse the
        # native single-shot exits and the per-insert inventory events.
        src=bank[h(parent+'_asm')].body
        graph=bank[h(('stakeout' if shells else 'chinalake')+'_asm')].body
        starts=find(src,h('CIsAnimState'))+[len(src)]
        other=find(graph,h('CIsAnimState'))+[len(graph)]
        assert len(starts)==len(other)==54
        result=bytearray(src[:starts[0]])
        for i in range(53):
            segment=bytearray(src[starts[i]:starts[i+1]])
            if i in (12,34):
                state=0x181b1607
                delay=0
            elif i in (16,17,18,19,35,36,37,38):
                state=0x76a49273
                delay=666 if shells else 1024
                segment=bytearray(graph[other[i]:other[i+1]])
            elif shells and 20<=i<=31:
                part=(i-20)%3
                state=(0x1b90b368,0xa1ce4292,0x8da73b49)[part]
                delay=(710,530,840)[part]//(2 if i>=26 else 1)
                segment=bytearray(graph[other[i]:other[i+1]])
            elif i in (21,24,27,30):
                state=0x88a89f39
                delay=2250//(2 if i>=26 else 1)
            else:
                result.extend(segment)
                continue
            assert uint(segment,4)==uint(src,starts[i]+4)
            arm,item,duration=pair(state)
            put(segment,8,arm)
            old=uint(segment,16)
            if delay:
                put(segment,12,round(duration*1024/delay))
                put(segment,16,delay)
            for j in range(uint(segment,28)):
                e=32+j*8
                if ushort(segment,e)==20:put(segment,e+2,item)
                if old and delay:
                    struct.pack_into('<H',segment,e+6,round(ushort(segment,e+6)*delay/old))
            result.extend(segment)
        key=add('CIsAnimStateMachine',mode+'_asm',result)
        entry=items[h(mode)]
        entry.body=struct.pack('<I',key)+entry.body[4:]
