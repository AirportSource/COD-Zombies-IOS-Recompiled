"""Add private sound markers to the imported animations only."""
from utils import h,rec,find,ushort,uint,group
from convert_all import add,put
from cycles import SHELLS
from runner import base
import struct,json
SFX='ingame/sound/sfx.group.bin'
CUES=[h('ar7_snd_'+str(i)) for i in range(9)]
STATES=[21,24,27,30]

def mark_reloads(player,raw):
    g=group.parse(raw)
    original=0xb778bbe0
    for key in CUES:
        # Native type 15 uses the regular effects bus, even for the short
        # insert states. No polling, timers or delayed callbacks on cancel.
        add(g,'CIwSoundData',key,rec(g,'CIwSoundData')[original].body)
        spec=bytearray(rec(g,'CIwSoundSpec')[original].body)
        assert uint(spec,39)==original
        put(spec,39,key)
        add(g,'CIwSoundSpec',key,spec)
    machines=rec(player,'CIsAnimStateMachine')
    for row in json.loads((base/'catalog.json').read_text()):
        name=row['slug']
        if row['kind']=='other' or h(name+'_asm') not in machines:continue
        obj=machines[h(name+'_asm')]
        b=bytearray(obj.body)
        offsets=find(b,h('CIsAnimState'))
        cues={11:8}
        if name!='minigun':
            for i,state in enumerate(STATES):
                cues[state]=i
                if name in SHELLS:
                    cues[state-1]=4+i//2
                    cues[state+1]=6+i//2
        # Insert from the end. Keep hand/item animations, ammo events and
        # transitions byte-for-byte intact, including the first shell.
        for state,i in sorted(cues.items(),reverse=True):
            p=offsets[state]
            event=struct.pack('<HIH',15,CUES[i],0)
            n=uint(b,p+28)
            if i in (4,5,8):
                assert n and ushort(b,p+32)==20
                # Events are consumed in order. Start sound before the
                # delayed round transfer or the first insert is inaudible.
                end=p+40
                b[end:end]=event
                put(b,p+28,n+1)
            else:
                assert n>=2 and ushort(b,p+40) in (15,24),(name,state)
                b[p+40:p+48]=event
        obj.body=bytes(b)
    return group.encode(g)
