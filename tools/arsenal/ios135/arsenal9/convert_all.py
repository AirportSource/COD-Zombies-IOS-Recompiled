"""Import local BOZ geometry and animations. No donor audio. Fail on partial conversion."""
from utils import *
import convert as cv
from runner import base
import models,clips,functools,time
def put(b,i,v):struct.pack_into('<I',b,i,v)
def add(g,kind,key,body):
    assert key not in rec(g,kind),(kind,hex(key))
    tb=tab(g,kind)
    tb.resources.append(group.Resource(tb.resources[0].name_hash,key,bytes(body)))
def source_items(g):
    specs=next(t for t in g.types() if t.class_hash==weapons.ENTITY_SPEC).resources
    return {weapons.get_value(weapons.weapon_blob(resources.decode_entity_spec(a.body)),'m_name'):w.values for a,w in zip(specs,weapons.read_group(g),strict=True)}
def convert():
    assert sha((base.parent/'blackops_hires.dz').read_bytes())==cv.BO_PACK
    p,_=read_bo('hires')
    read=functools.lru_cache(None)(p.read)
    g=read_waw()
    tabtypes=list(g.types())
    cache=base/'cache';cache.mkdir(exist_ok=True)
    rows=json.loads((base/'catalog.json').read_text())
    old=group.parse
    group.parse=functools.lru_cache(None)(old)
    datasets={}
    for level in ['kino','ascension','callofthedead']:
        bo=group.parse(read('ingame/weapons/weapons_'+level+'.group.bin'))
        datasets[level]=bo,source_items(bo)
    log={}
    for r in rows:
        if r['kind']=='other':continue
        slug=r['slug'];key=r['source']
        bo,specs=datasets[r['level']]
        counts=[len(t.resources) for t in tabtypes]
        # The two Crossbow records have the same resource ID in this IPA.
        # Resolve the duplicate through its distinct internal m_name for the rig lookup.
        entry=None
        if r['resource']!=key:
            entry=next(z for tb in bo.types() if tb.class_hash==weapons.ENTITY_SPEC for z in tb.resources
                       if z.in_group_hash==r['resource'] and weapons.get_value(weapons.weapon_blob(resources.decode_entity_spec(z.body)),'m_name')==key)
            entry.in_group_hash=key
        try:rig=viewmodel.Rig(read,r['level'],'0x%08x'%key)
        finally:
            if entry:entry.in_group_hash=r['resource']
        assert rig.gun_model_hash==r['source_model'],slug
        detail=log[slug]={'source':key,'spec':specs[key]}
        models.models(g,bo,rig,r,add,detail)
        clips.machine(g,bo,rig,r,add,detail)
        with (cache/(slug+'.assets')).open('wb') as file:
            for n,tb in zip(counts,tabtypes):
                for a in tb.resources[n:]:
                    file.write(struct.pack('<III',tb.class_hash,a.in_group_hash,len(a.body))+a.body)
        print(slug, (cache/(slug+'.assets')).stat().st_size,flush=True)
    p.close()
    (cache/'manifest.json').write_text(json.dumps(log,indent=2))
    print('converted',len(log),len(group.encode(g)))
if __name__=='__main__':convert()
