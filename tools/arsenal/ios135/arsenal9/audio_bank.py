"""Compile the user-supplied sound index into the private stereo resource."""
from pathlib import Path
import functools,hashlib,json,struct,sys,wave
import numpy as np
from runner import base,data
from utils import h,read_bo,group,rec,sound,find,uint,derbh
from convert import PLAYER
from cycles import SHELLS
from sound_profiles import CUES,STATES

rate=48000
zero='{0,0}'
material=bytearray()
seen={}
sources=set()
mobile=set()
plans={}

def stereo(x,hz):
    if hz!=rate:
        r=hz/rate
        t=np.arange(round(len(x)/r))*r
        x=np.stack([np.interp(t,np.arange(len(x)),v) for v in x.T],axis=1)
    return np.broadcast_to(x.astype(np.float32),(len(x),2))

@functools.lru_cache(96)
def read(path):
    f=(bank/path).resolve(strict=True)
    assert f.is_relative_to(bank) and f.suffix.lower()=='.wav'
    with wave.open(str(f),'rb') as w:
        c=w.getnchannels()
        assert c in (1,2) and w.getsampwidth()==2
        x=np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,c).astype(np.float32)/32768
        sources.add(f.relative_to(bank).as_posix())
        return stereo(x,w.getframerate())

def write(layers,peak,limit):
    end=min(round(limit*rate),max(s+len(x) for s,x in layers))
    mix=np.zeros((end,2),np.float32)
    for s,x in layers:
        assert 0<=s<end,(slug,s,end,limit)
        n=min(end-s,len(x))
        mix[s:s+n]+=x[:n]
    fade=min(3600 if peak>.55 else 720,end//4)
    mix[-fade:]*=np.linspace(1,0,fade)[:,None]
    top=np.max(np.abs(mix))
    assert top>.0001 and np.isfinite(mix).all(),(slug,peak,limit)
    b=np.rint(mix*(peak*32767/top)).astype('<i2').tobytes()
    k=hashlib.sha256(b).digest()
    if k not in seen:
        seen[k]='{%d,%d}'%(len(material)//4,end)
        material.extend(b)
    return seen[k]

def steps(q):
    for step in q.get('steps') or [q]:
        for layer in step.get('layers',[]):
            if layer.get('game_files'):
                yield step.get('time_s',0),layer

def roles(v):
    return {q['role']:q for q in v.get('sounds',[]) if any(steps(q))}

def indexes(idx):
    rows={}
    for v in idx['weapons']:
        origin=rows[v['id']]=roles(v)
        pap=v.get('pack_a_punch')
        if not pap:continue
        updates=roles(pap)
        merged=origin|updates
        if 'reload' in updates:
            for role in ('reload start','reload end','reload empty'):
                if role not in updates:merged.pop(role,None)
        # Some entries contain just the upgrade overlay.
        if 'fire' in updates and 'fire' in origin and all('pap' in l['alias'] for _,l in steps(updates['fire'])):
            merged['fire']={'layers':updates['fire']['layers']+origin['fire']['layers']}
        rows[pap['id']]=merged
        for sub in pap.get('sub_weapons',[]):
            rows[sub['id']]={k:q for k,q in merged.items() if k in ('raise','first raise')}|roles(sub)
    return rows

def import_mobile():
    p,_=read_bo('hires')
    try:
        gs=[group.parse(p.read(n)) for n in ('ingame/ingame.group.bin','levels/callofthedead/callofthedead_statics.group.bin')]
        def resources(kind):
            return {r.in_group_hash:r for g in gs for t in g.types() if t.class_hash==kind for r in t.resources}
        return tuple(map(resources,[sound.DATA,sound.SPEC,sound.SEQUENCE]))
    finally:p.close()

def sample(key):
    if key not in sd:key=sound.decode_spec(sp[key].body).data
    obj=sound.decode_data(sd[key].body)
    mobile.add('%08x'%key)
    return stereo(np.array(sound.samples(obj),np.float32)[:,None]/32768,obj.rate)

def mobile_sequence(key,duration=None):
    ops=sound.decode_sequence(seq[key].body)
    events=[]
    t=0
    # When the mobile stream gives only an initial delay, space its parts
    # by their recorded durations. Preserve explicit delays otherwise.
    space=sum(op=='delay' for op,x in ops)<=1
    for op,val in ops:
        if op=='delay':t+=val/1000
        else:
            assert op=='play'
            x=sample(val)
            events.append((t,x))
            if space:t+=len(x)/rate
    scale=duration*.81/max(events[-1][0],.01) if duration else 1
    return [(round(t*scale*rate),x) for t,x in events]

def layers(q,variant=0,*,duration=None,offset=0,gain=1,shot=False):
    out=[]
    scale=duration/q['animation_length_s'] if duration and q.get('animation_length_s') else 1
    for j,(t,l) in enumerate(steps(q)):
        alias=l['alias'].lower()
        files=l['game_files']
        f=files[(variant+j)%len(files)]
        volume=.32 if 'gear_' in alias else 1
        when=offset+t*scale
        if shot:
            if 'shell_' in alias:
                # The in/out reflections are environmental alternatives.
                if ('_out_' in alias)!=(variant%2==0):continue
                volume=.14
                when+=.15
            elif 'bass' in alias or 'lfe' in alias:volume=.23
            elif 'flux' in alias:volume=.26
            elif 'ring' in alias or 'rear' in alias:volume=.27
            elif 'pap' in alias:volume=.72
        x=read(f)
        if 'flux' in alias:
            if '_l_' in alias or 'left' in alias:x=x*[1,.18]
            if '_r_' in alias or 'right' in alias:x=x*[.18,1]
        out.append((round(when*rate),x*(volume*gain)))
        used.add(f.replace('\\','/'))
    return out

def fire(r,spec,cycle):
    if slug=='minigun':
        common=layers(r['fire loop'],shot=True)+layers(r['spin loop'],gain=.26)
        common+=layers(r['fire loop end'],gain=.45,offset=.09,shot=True)+layers(r['spin down'],gain=.42,offset=.11)
        return [write(common+layers(r['spin up'],gain=.7),.72,.86),write(common,.68,.86)],zero
    if 'fire' not in r:
        return [write(mobile_sequence(spec['fireSoundSequence']),.77,1.65)],zero
    def render(q,v):
        events=layers(q,v,shot=True)
        special=slug in ('thundergun','zeuscannon','bo_raygun','bo_rayx2','crossbow','bo_awful','bo_altgl')
        cap=1.45 if special else max(.58,min(1.35,cycle+.18))
        if 'rechamber' in r:
            length=max(cycle,.54)
            events+=layers(r['rechamber'],v,duration=length,gain=.65)
            cap=max(cap,length+.16)
        return write(events,.76,cap)
    variants=max(len(l['game_files']) for _,l in steps(r['fire']))
    assert 1<=variants<=5
    last=render(r['fire last shot'],0) if 'fire last shot' in r else zero
    return [render(r['fire'],v) for v in range(variants)],last

def join(parts,duration,variant=0):
    lengths=[q.get('animation_length_s') or 1 for q in parts]
    pos=0
    events=[]
    for q,size in zip(parts,lengths):
        span=duration*size/sum(lengths)
        events+=layers(q,variant,duration=span,offset=pos)
        pos+=span
    return write(events,.48,duration+.16)

def reloads(r,spec,length):
    if slug=='minigun':return [zero]*4,[zero]*2,[zero]*2,[zero]*4
    repeat=slug in SHELLS
    intro=[];end=[];clips=[];variations=[]
    for state in (20,26):
        intro.append(join([r['reload start']],length(state)) if repeat else zero)
        end.append(join([r['reload end']],length(state+2)) if repeat else zero)
    for i,state in enumerate(STATES):
        span=length(state)
        if 'reload' not in r:
            key=spec['reloadSoundSequence' if i%2 else 'reloadPartialSequence']
            clips.append(write(mobile_sequence(key,span),.48,span+.16))
        else:
            role='reload'+(' quick' if i>=2 and 'reload quick' in r else '')
            mid=r.get(role+' empty',r[role]) if i%2 else r[role]
            parts=[mid]
            if not repeat:
                if 'reload start' in r:parts.insert(0,r['reload start'])
                if 'reload end' in r:parts.append(r['reload end'])
            clips.append(join(parts,span,i%2 if repeat else 0))
            if repeat and i%2==0:
                variations.extend(join(parts,span,v) for v in (2,3))
    return clips,intro,end,variations or [zero]*4

def resource(n,size):return struct.pack('<IIHHHHIHHII',size,32,65535,10 if n else 0,65535,n,0,0x30 if n else 0,0,0,0)
def array(clips):return '{'+','.join(clips)+'}'

if __name__=='__main__':
    root=Path(sys.argv[1]) if len(sys.argv)>1 else Path.home()/'Desktop/bo1_weapon_sounds'
    bank=(root/'all_weapon_sound_files').resolve(strict=True)
    records=indexes(json.loads((root/'weapon_sounds_index.json').read_text(encoding='utf-8-sig')))
    manifest=json.loads((base/'cache/manifest.json').read_text())
    order=json.loads((base/'order.json').read_text())+json.loads((base/'packed.json').read_text())['modes']
    mode_id={'bo_master':'mk_aug_upgraded_zm','bo_altgl':'gl_m16_upgraded_zm'}
    sd,sp,seq=import_mobile()
    pack=derbh.Pack(data/'_main.dz')
    try:machines=rec(group.parse(pack.read(PLAYER)),'CIsAnimStateMachine')
    finally:pack.close()
    out=['static const u32 ar_keys[]={'+','.join('0x%08xu'%c for c in CUES)+'};',
         'static const ArSounds ar_sounds[AR_TOTAL]={']
    for i,item in enumerate(order):
        slug=item['slug']
        used=set()
        parent=item.get('parent_item') or slug
        b=machines[h(parent+'_asm')].body
        offsets=find(b,h('CIsAnimState'))
        def seconds(state):return uint(b,offsets[state]+16)/1024
        spec=manifest[parent]['spec']
        key=mode_id.get(slug,item.get('tune',{}).get('pc'))
        r=records[key] if key else {}
        assert bool(r)==(slug not in ('humangun','lazarus','bo_wunder')),slug
        shots,last=fire(r,spec,seconds(16))
        clips,intro,end,repeats=reloads(r,spec,seconds)
        dry=zero
        if slug!='minigun':
            clicks=layers(r['dry fire']) if 'dry fire' in r else [(0,sample(spec['fireEmptySound']))]
            dry=write(clicks,.41,.5)
        equip=[]
        for first in (False,True):
            role='first raise' if first and 'first raise' in r else 'raise'
            q=r.get(role,records['m16_zm']['raise'])
            parts=layers(q,int(first))
            if role+' anim' in r:
                parts+=layers(r[role+' anim'],duration=seconds(11),gain=.55)
            equip.append(write(parts,.34,max(.35,seconds(11)+.12)))
        fields=[array(shots),array(clips),dry,last,array(intro),array(end),array(equip),array(repeats)]
        out.append('[%d]={0x%08xu,%d,%d,%s}, // %s'%(i,h(slug),len(shots),int(slug=='minigun'),','.join(fields),slug))
        plans[slug]=dict(index=i,id=key,source='PC' if r else 'BOZ iOS',shots=len(shots),last=last!=zero,
                         inserts=slug in SHELLS,files=sorted(used),clips=fields)
    out+=['};','#define AR_BANK_SIZE %d'%len(material)]
    assert len(plans)==len(order)==60
    (base/'audio_bank.h').write_text('\n'.join(out)+'\n')
    (base/'audio.res').write_bytes(resource(0,0)+resource(6101,len(material))+material)
    (base/'audio_report.json').write_text(json.dumps(dict(sources=sorted(sources),mobile=sorted(mobile),
        plans=plans,tracks=len(seen),bank_bytes=len(material)),indent=2))
    print(len(sources),'source WAVs,',len(mobile),'mobile samples,',len(seen),'stereo tracks,',len(material),'bytes')
