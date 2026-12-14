"""Inventory of the user's BOZ 1.3.5 player item definitions, keyed by m_name."""
from utils import *
from pathlib import Path
from convert import BO_PACK
import json

# Names recovered from the donor localisation, rig names and upgrade relationships.
labels = """
f6e38840 bo_colt45 M1911
b03d9bd6 mustang Mustang & Sally
0b888919 m16 M16
68f85da0 olympia Olympia
0f8fdc2a hades Hades
0f15e6b1 ak74u AK74u
f1d2bd03 ak74u2 AK74fu2
0b885f02 aug AUG
46e1fa87 aug50m3 AUG-50M3
3fd6c233 commando Commando
12d14146 predator Predator
0f6bd0ed famas FAMAS
0b886f93 g16 G16-GL35
fdc9932b fn_fal FN FAL
0b886f5d epc EPC WN
7c97e4bb hk21 HK21
7c96ede4 h115 H115 Oscillator
7c9806a1 hs10 HS10
9a4ec79e typhoid Typhoid & Mary
0b888917 m14 M14
7c9ab826 bo_mp40 MP40
0e213222 mnesia Mnesia
42aaad05 bo_burner The Afterburner
7c9ab882 mp5k MP5K
9f8260bb mp115 MP115 Kollider
0b88916e mpl MPL
0e48e51f mpllf MPL-LF
7c9c50cb pm63 PM63
005979ab tokyo Tokyo & Rose
68b75f75 stakeout Stakeout
7c9d3d45 raid Raid
15efc547 python Python
0f3d080c cobra Cobra
7c95674b cz75 CZ75
934d4665 chinalake China Lake
fc43251b chinabeach China Beach
9406e96c skullcrusher Skullcrusher
06ffa259 calamity Calamity
0b886f8e g11 G11
7c966183 g115 G115 Generator
1c421dff spas12 SPAS-12
1c421e22 spas24 SPAZ-24
a4c69f7b spectre Spectre
aaec49fc phantom Phantom
0f7de62e galil Galil
aeb58d21 lamentation Lamentation
0b88a6b2 rpk RPK
7c9c69ae r115 R115 Resonator
18ea84db bo_raygun Ray Gun
fd9f3745 bo_rayx2 Porter's X2 Ray Gun
5b49c309 thundergun Thundergun
94576769 zeuscannon Zeus Cannon
2be609f7 crossbow Crossbow
bd907361 bo_awful Awful Lawton
c73b067c minigun Death Machine
aa2b3668 humangun V-R11
686c7687 lazarus V-R11 Lazarus
8acc7783 bo_wunder Wunderwaffe
9ada05ed bo_last M1911 (Last Stand)
527a0d03 bo_lastpap Mustang & Sally (Last Stand)
8d78eee1 bo_master Masterkey Shotgun
5886878d bo_altgl Skullcrusher launcher
0fcd5bf2 bo_knife Knife
595f545a bo_frag Grenades
3dc9e501 bo_claymore Claymores
4a9e38d1 bo_cola1 Perk bottle 1
9e5cad3e bo_cola2 Perk bottle 2
dd602cd2 bo_cola3 Perk bottle 3
6a4fd627 bo_cola4 Perk bottle 4
1561c758 bo_monkey Monkey Bomb
927964c7 bo_bowie Bowie Knife
08d62f8c bo_sickle Sickle
1b81b03b bo_semtex Semtex
832c1d12 bo_doll Matryoshka Dolls
75121c4e bo_gersh Gersh Device
"""
known={int(key,16):(slug,label) for key,slug,label in [line.split(' ',2) for line in labels.strip().splitlines()]}
aliases={0x9ada05ed:0xf6e38840,0x527a0d03:0xb03d9bd6}
def collect():
    path=Path(__file__).resolve().parent.parent/'blackops_hires.dz'
    assert sha(path.read_bytes())==BO_PACK
    p=derbh.Pack(path)
    seen={};upgrades=set();fingerprints={}
    for level in ('kino','ascension','callofthedead'):
        g=group.parse(p.read(f'ingame/weapons/weapons_{level}.group.bin'))
        specs=next(t for t in g.types() if t.class_hash==weapons.ENTITY_SPEC).resources
        for a,w in zip(specs,weapons.read_group(g),strict=True):
            blob=weapons.weapon_blob(resources.decode_entity_spec(a.body))
            def prop(k):return weapons.get_value(blob,k)
            key=prop('m_name')
            assert key in known,hex(key)
            if key in seen:
                assert fingerprints[key]==sha(a.body),f'Variant of {key:08x} on {level} requires its own review'
                assert level not in seen[key]['levels']
                seen[key]['levels'].append(level)
                continue
            fingerprints[key]=sha(a.body)
            slug,name=known[key]
            row=dict(source=key,resource=a.in_group_hash,slug=slug,name=name,level=level,levels=[level],kind='base',behaviour=w.values['behaviour'])
            asset=spec_fields.prop(blob,'renderableAsset')
            if asset and asset.nested:
                row['source_model']=weapons.get_value(asset.nested,'model')
            if key in aliases:
                row.update(kind='other',reason='Last Stand variant',alias=known[aliases[key]][0])
            elif key in (0x8d78eee1,0x5886878d):
                row.update(kind='other',reason='Secondary mode with no separate model',parent_item='aug50m3' if key==0x8d78eee1 else 'skullcrusher')
            elif key in (0x0fcd5bf2,0x927964c7,0x08d62f8c):
                row.update(kind='other',reason='Static melee model outside the main inventory')
            elif not prop('m_armsAsm'):
                row.update(kind='other',reason='No standalone first-person rig')
            elif not w.values['m_clipSize']:
                row.update(kind='other',reason='Perk animation' if prop('m_weaponAsm')=='perkCola' else 'Equipment outside the main inventory')
            equivalent={'bo_knife':'knife','bo_bowie':'bowieKnife','bo_frag':'grenade','bo_monkey':'monkeyBomb'}.get(slug)
            if equivalent:row['stock_equivalent']=equivalent
            if prop('Upgrade'):
                upgrade=prop('Upgrade')
                upgrades.add(upgrade)
                row['upgrade']=known[upgrade][0]
            seen[key]=row
    p.close()
    for key in upgrades:
        assert seen[key]['kind']=='base'
        seen[key]['kind']='upgrade'
    assert set(seen)==known.keys(),known.keys()-seen.keys()
    suffixes=('', '_ads','_lod','_display','_asm','_hud')
    ids={h(row['slug']+s) for row in seen.values() for s in suffixes}
    assert len(ids)==len(seen)*len(suffixes)
    assert not ids.intersection(v for _,v,_ in items(read_waw()))
    assert seen[0x2be609f7]['source_model']!=seen[0xbd907361]['source_model']
    assert seen[0x2be609f7]['resource']==seen[0xbd907361]['resource']
    assert sum(len(r['levels']) for r in seen.values())==67+69+72
    return list(seen.values())

if __name__=='__main__':
    rows=collect()
    path=Path(__file__).with_suffix('.json')
    tmp=path.with_suffix('.tmp')
    tmp.write_text(json.dumps(rows,indent=2)+'\n',encoding='utf8')
    tmp.replace(path)
    print(collections.Counter(r['kind'] for r in rows))
