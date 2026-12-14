"""Retarget donor view animations into WaW's 53-state first-person controller.

No donor sound objects are read or emitted. Arm clips are shared by binary
content. The item track always refers to its own model's converted skeleton.
"""
from utils import anim, rec, find, uint, ushort, chunk, h
from bisect import bisect_left
import hashlib
import math
import struct

ARM_SKEL = 0xf2700b67
CONTROLLER = 0x52a60faf
RELOAD_LOOP = ('reloading_loop_in', 'reloading_loop', 'reloading_loop_out')


def _pose_track(a, i, bone):
    """Fill sparse bone tracks on the source time line before rescaling."""
    # A rotation-only key doesn't cancel a keyed translation, or vice versa.
    # Resolve the two channels separately, on the donor's own time axis.
    def channel(k,default):
        keys=[(f.time,f.keys[i][k]) for f in a.keyframes if i in f.keys and f.keys[i][k] is not None]
        if not keys:return [default]*len(a.keyframes)
        times,values=zip(*keys)
        result=[]
        for frame in a.keyframes:
            j=bisect_left(times,frame.time)
            if not j or j==len(times) or times[j]==frame.time:
                result.append(values[min(j,len(times)-1)])
                continue
            left,right=values[j-1:j+1]
            t=(frame.time-times[j-1])/(times[j]-times[j-1])
            if k and sum(x*y for x,y in zip(left,right))<0:right=tuple(-x for x in right)
            v=tuple(x+(y-x)*t for x,y in zip(left,right))
            if k:
                length=math.hypot(*v)
                v=tuple(x/length for x in v)
            result.append(v)
        return result
    return list(zip(channel(0,bone.position),channel(1,bone.rotation)))


def _convert(parts, bones, skeleton, duration):
    """Target format has a 32-bit mask and dense, fixed-point keyframes."""
    n = len(bones)
    if not (0 < n < 32) or any(a.bone_count != n or not a.keyframes for a in parts):
        raise ValueError(f'Incompatible skeleton or animation for {skeleton:08x}')
    mask = (1 << n) - 1
    total = sum(a.duration for a in parts)
    elapsed = 0
    frames = {}
    for a in parts:
        tracks = [_pose_track(a, i, bone) for i,bone in enumerate(bones)]
        for j,frame in enumerate(a.keyframes):
            when = round((elapsed + frame.time) * duration / total) if total else 0
            # Shared end points of a multi-section reload are single keys.
            frames[when] = [track[j] for track in tracks]
        elapsed += a.duration
    if 0 not in frames:
        frames[0] = frames[min(frames)]
    if duration not in frames:
        frames[duration] = frames[max(frames)]
    b = bytearray(struct.pack('<IIII',skeleton,n,mask,len(frames)))
    for when, poses in sorted(frames.items()):
        if not 0 <= when <= duration:
            raise ValueError(f'Invalid frame time {when} of {duration}')
        b += struct.pack('<IIIB6xBIIB',h('CIwAnimKeyFrame'),0,when,2,1,mask,n,1)
        for axis in range(3):
            b += struct.pack('<'+'h'*(n+1),0,*[round(p[axis]*.15625) for p,q in poses])
        for p,q in poses:
            b += chunk(anim.compress_quat(*q))
    b += struct.pack('<III',duration,40960,0)
    assert len(b)==28+(35+10*n)*len(frames)
    return bytes(b)


def machine(g, bo, rig, r, add, log):
    """Create an animation controller for one equipable entry in the catalog."""
    slug = r['slug']
    if not rig.gun_bones or h('idle') not in rig.arm_states[0]:
        raise ValueError(f'{slug}: no standard first-person rig')
    asm = bytearray(rec(g,'CIsAnimStateMachine')[CONTROLLER].body)
    offsets = find(asm,h('CIsAnimState'))
    assert len(offsets)==53 and uint(asm,offsets[12]+4)==h('idle')
    existing = rec(g,'CIwAnim')
    cache = {}
    clips = log['clips'] = {}
    warnings = log['animation_adaptations'] = []

    def get(arm, state):
        bank, states = ((rig.arm_anims,rig.arm_states) if arm else
                        (rig.gun_anims,rig.gun_states))
        name = state if isinstance(state,int) else h(state)
        return rig._anim(bank,states,name)

    def source(arm,state):
        a = get(arm,state)
        if a is not None:
            return [a]
        if state=='sprint_in' and arm:
            import copy
            entry=copy.deepcopy(get(True,'sprint_out'))
            entry.keyframes.reverse()
            for frame in entry.keyframes:frame.time=entry.duration-frame.time
            warnings.append('Sprint entry from reversed sprint exit')
            return [entry]
        if state in ('reloading','reloading_partial'):
            parts = [get(arm,k) for k in RELOAD_LOOP]
            if all(parts):
                msg = 'Reload in, one loop and out joined into a single WaW reload'
                if msg not in warnings:
                    warnings.append(msg)
                return parts
        raise ValueError(f'{slug}: missing {"arm" if arm else "item"} state {state}')

    def put(o,value):
        struct.pack_into('<I',asm,o,value)

    def register(arm,state,length=None):
        sig = (arm,state,length)
        if sig in cache:
            return cache[sig]
        parts = source(arm,state)
        duration = sum(part.duration for part in parts) if length is None else length
        body = _convert(parts,rig.arm_bones if arm else rig.gun_bones,
                        ARM_SKEL if arm else h(r.get('rig_slug',slug)),duration)
        digest = hashlib.sha256(body).hexdigest()
        # Collisions are resolved deterministically without replacing stock resources.
        key = int(digest[:8],16)
        while not key or (key in existing and existing[key].body != body):
            key = (key + 1) & 0xffffffff
        if key not in existing:
            add(g,'CIwAnim',key,body)
            existing[key] = rec(g,'CIwAnim')[key]
        cache[sig] = key
        name = 'aim_fire' if isinstance(state,int) else state
        label = ('arms/' if arm else 'item/')+name
        if state=='idle' and duration:
            label += '@'+str(duration)
        clips[label] = [f'{key:08x}',uint(body,12),duration]
        return key

    for i,o in enumerate(offsets):
        arm = gun = length = None
        original = uint(asm,o+8)
        if i in (11,51):
            arm = 'raising' if i==11 else 'lowering'
            gun = 'idle'
            length = uint(existing[original].body,-12)
        elif i==12:
            arm = gun = 'idle'
        elif i in (13,14,15):
            arm = ('sprint_in','sprinting','sprint_out')[i-13]
            moving = get(False,arm)
            gun = arm if moving and moving.duration else 'idle'
            # Keep the WaW state-machine clock in sync with the visible poses.
            length = uint(existing[original].body,-12)
            if i==14 and not get(True,arm).duration:
                warnings.append('Static donor sprint with runtime carry animation')
        elif i in (16,17,18,19):
            arm,gun = 'firing_from_idle','shooting'
        elif i in (21,24,27,30):
            arm = gun = 'reloading' if i in (24,30) else 'reloading_partial'
            length = sum(a.duration for a in source(True,arm))
            if length==0:
                # No native reload on a timed power-up. Keep the controller's
                # original transition time and hold the supplied static pose.
                length = uint(existing[original].body,-12)
                if i==21:
                    warnings.append('Static reload held for the original WaW transition time')
            quick = i in (27,30)
            put(o+12,8192 if quick else 4096)
            delay = length//(8 if quick else 4)
            put(o+16,delay)
            assert ushort(asm,o+48)==12
            struct.pack_into('<H',asm,o+54,delay)
        elif i in (32,33,34):
            arm = gun = ('aim_up','aim_down','aim_idle')[i-32]
            length = uint(existing[original].body,-12)
        elif i in (35,36,37,38):
            arm,gun = 0x486908a,'aim_shoot'
            if not get(True,arm).duration:
                length = uint(existing[original].body,-12)
                if i==35:
                    warnings.append('Static ADS action held for the original WaW transition time')
        if arm is not None:
            put(o+8,register(True,arm,length))
        for j in range(uint(asm,o+28)):
            e = o+32+8*j
            # Type 20 links the model pose. Do not replace 24 (sound sequence).
            if ushort(asm,e)==20:
                assert gun is not None
                put(e+2,register(False,gun,length))
    add(g,'CIsAnimStateMachine',h(slug+'_asm'),asm)
