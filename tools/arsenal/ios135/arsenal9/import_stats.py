"""Read just the gameplay numbers from the local PC Zombies reference."""
import hashlib,json,sys
from pathlib import Path
from runner import base

# Explicit aliases avoid accidental matches between PaP, dual and alternate forms.
IDS=dict(zip("""bo_colt45 m16 olympia ak74u aug commando famas fn_fal hk21 hs10 m14 bo_mp40 mp5k mpl pm63 stakeout python cz75 chinalake g11 spas12 spectre galil rpk bo_raygun thundergun crossbow minigun bo_wunder""".split(),
             """m1911 m16 rottweil72 ak74u aug_acog commando famas fnfal hk21 hs10 m14 mp40 mp5k mpl pm63 ithaca python cz75 china_lake g11_lps spas spectre galil rpk ray_gun thundergun crossbow_explosive minigun tesla_gun""".split(),strict=True))
KEYS="""fire_type fire_time_ms shot_cycle_ms spin_up_ms damage damage_is_placeholder clip_size reserve_ammo reload_ms reload_empty_ms reload_start_ms reload_end_ms reload_ammo_add segmented_reload move_speed_scale ads_in_ms ads_out_ms hip_spread_min hip_spread_max shot_count loc_multipliers dual_wield""".split()
def extract(src):
    raw=Path(src).read_bytes()
    doc=json.loads(raw)
    assert doc['meta']['units']['time']=='milliseconds'
    pc={v['id']:v for v in doc['weapons']}
    assert len(pc)==len(doc['weapons'])
    rows=json.loads((base/'catalog.json').read_text())
    result={}
    for row in rows:
        slug=row['slug']
        if slug not in IDS:continue
        w=pc[IDS[slug]+'_zm']
        for name,entry in [(slug,w),(row.get('upgrade'),w.get('pack_a_punch'))]:
            if not name:continue
            assert entry and name not in result
            stats=entry['stats']
            result[name]={'id':entry['id'],**{k:stats[k] for k in KEYS}}
    remaining={r['slug'] for r in rows if r['kind']!='other'}-set(result)
    assert len(result)==56 and remaining=={'lazarus','humangun'},(len(result),remaining)
    out={'sha256':hashlib.sha256(raw).hexdigest(),'stats':result}
    (base/'pc_profiles.json').write_text(json.dumps(out,indent=2))
    print(len(result),'matched base and PaP items. Mobile-only:',remaining)
if __name__=='__main__':extract(sys.argv[1])
