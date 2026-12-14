"""Per-item adaptation of local PC Zombies data to the One Window animation graph."""
import json,struct
from runner import base
from utils import h,rec,find,uint,ushort
from convert_all import put
PC=json.loads((base/'pc_profiles.json').read_text())['stats']
CONE={'olympia','hades','spas12','spas24','hs10','typhoid','stakeout','raid'}
# These run custom game effects. Their PC damage fields can be placeholders.
FX={'chinalake','chinabeach','thundergun','zeuscannon','bo_wunder','bo_raygun','bo_rayx2','mustang'}
def adapt(row,item):
    slug=row['slug']
    if slug not in PC:return
    p=PC[slug]
    fire=p['fire_type']
    assert fire in ('single_shot','full_auto','burst_3','minigun')
    # The PC data reports single-hand capacity for Mustang & Sally.
    cap=p['clip_size']*(2 if slug=='mustang' else 1)
    reserve=p['reserve_ammo']
    assert 1<=cap<=1000 and 0<=reserve<=1000
    put(item,151,cap);put(item,155,reserve)
    item[137]=int(fire!='single_shot')
    ms=p['shot_cycle_ms']
    # Use the complete mobile cycle where the PC data would cut the
    # return stroke short. Preserve the rapid upgraded SPAS-24 controller.
    ms={'spas12':333,'stakeout':1400,'chinalake':2933,'chinabeach':2400}.get(slug,ms)
    assert 40<=ms<=3100
    partial,empty=p['reload_ms'],p['reload_empty_ms']
    if p['segmented_reload']:
        # Approximate combined clips. The three base per-insert controllers
        # are bound separately in cycles.py after the shared timing pass.
        loops=1 if p['reload_ammo_add']>=cap else 2
        ends=p['reload_start_ms']+p['reload_end_ms']
        partial+=ends
        empty=ends+loops*p['reload_ms']
    if slug=='minigun':partial=empty=1967 # timed pickup on the original mobile build
    if slug in ('bo_wunder','bo_raygun','bo_rayx2','thundergun','zeuscannon'):
        # PC empty values include placeholder timings for a different rig.
        empty=max(empty,partial)
    if slug=='bo_wunder':partial=empty=6000
    if slug in CONE:
        # One WaW cone hit per actor instead of individual PC pellet traces.
        # Keep the local damage scale while preserving the upgrade ratio.
        power=round(p['damage']*p['shot_count']*.75)
        put(item,159,power)
    elif slug not in FX and not p['damage_is_placeholder']:
        put(item,159,p['damage'])
        # The six groups used by the mobile item are head, two arms,
        # torso and two legs. Use the central entry of each PC group.
        assert uint(item,227)==6
        factors=p['loc_multipliers']
        for i,j in enumerate((2,6,7,4,12,13)):
            assert uint(item,231+8*i)==i
            put(item,235+8*i,round(4096*factors[j]))
        # Native minimum / maximum hip dispersion, in turn units.
        # Keep the ADS channel and the animated sight alignment unchanged.
        low,high=(round(p[k]*4096/360) for k in ('hip_spread_min','hip_spread_max'))
        for off,v in [(167,high),(171,low),(179,high)]:put(item,off,v)
    row['tune']=dict(pc=p['id'],mode=fire,ms=ms,clip=cap,reserve=reserve,
        move=p['move_speed_scale'],enter=p['ads_in_ms'] or 116,exit=p['ads_out_ms'] or 233,
        spin=p['spin_up_ms'] if fire=='minigun' else 0,
        reload=partial,empty=empty,damage=uint(item,159) if slug not in FX else None)
def retime(g,rows):
    machines=rec(g,'CIsAnimStateMachine')
    clips=rec(g,'CIwAnim')
    for r in rows:
        t=r.get('tune')
        if not t:continue
        machine=machines[h(r['slug']+'_asm')]
        b=bytearray(machine.body)
        for i,o in enumerate(find(b,h('CIsAnimState'))):
            if i in (16,17,18,19,35,36,37,38):
                ms=t['ms']*(.75 if i in (18,19,37,38) else 1)
            elif i in (21,24,27,30):
                ms=t['empty' if i in (24,30) else 'reload']*(.5 if i>=27 else 1)
            elif i in (32,33) and r['slug']!='tokyo':
                ms=t['enter' if i==32 else 'exit']
            else:continue
            duration=uint(clips[uint(b,o+8)].body,-12)
            old=uint(b,o+16)
            assert 0<ms<15000 and old and duration,(r['slug'],i,duration,old,ms)
            delay=round(ms*1.024)
            put(b,o+12,round(duration*1024/delay))
            put(b,o+16,delay)
            for j in range(uint(b,o+28)):
                e=o+32+8*j
                at=ushort(b,e+6)
                if at:
                    assert at<=old,(r['slug'],i,j,at,old)
                    struct.pack_into('<H',b,e+6,round(at*delay/old))
        machine.body=bytes(b)
    from cycles import cycle
    cycle(g,rows,PC)
def write_profiles(rows):
    from cycles import SHELLS,STROKE
    lines=['static const ArProfile ar_profiles[AR_TOTAL]={']
    for i,r in enumerate(rows):
        a=r.get('tune')
        if not a:
            # Two mobile-only items and both attachment modes have
            # independent limits even though they lack PC data rows.
            ms={'humangun':733,'lazarus':733,'bo_master':650,'bo_altgl':1000}[r['slug']]
            lines.append('[%d]={0x%08xu,0,0,%d,1000,145,145,1,0}, // %s'%(i,h(r['slug']),ms,r['slug']))
            continue
        lines.append('[%d]={0x%08xu,%d,%d,%d,%d,%d,%d,%d,%d}, // %s'%(i,h(r['slug']),
            3 if a['mode']=='burst_3' else 0,a['spin'],a['ms'],round(a['move']*1000),a['enter'],a['exit'],int(a['mode']=='single_shot'),int(r['slug'] in SHELLS or r['slug'] in STROKE),r['slug']))
    lines.append('};')
    (base/'profiles.h').write_text('\n'.join(lines)+'\n')
