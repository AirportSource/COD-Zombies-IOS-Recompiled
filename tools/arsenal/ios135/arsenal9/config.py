from runner import base
import json
from bozkit.hashing import iw_hash as h
def make():
    rows=json.loads((base/'packed.json').read_text())['items']
    rows.sort(key=lambda r:r['kind']!='base')
    (base/'order.json').write_text(json.dumps(rows,indent=2))
    f=base/'adjust.json'
    params=json.loads(f.read_text()) if f.exists() else {}
    modes=json.loads((base/'packed.json').read_text())['modes']
    from tuning import write_profiles
    write_profiles(rows+modes)
    ids={r['slug']:i for i,r in enumerate(rows+modes)}
    pairs={ids[r['parent_item']]:ids[r['slug']] for r in modes}
    lines=['#define AR_COUNT %d'%len(rows),'static const ArsenalEntry ar_list[]={']
    for i,r in enumerate(rows+modes):
        slug=r['slug']
        label='%02d / %02d     %s%s'%(i+1,len(rows),r['name'],'   [PaP]' if r['kind']=='upgrade' else '')
        if i in pairs:
            label='%s     [B / D-Left]  %s'%(r['name'],'Launcher' if slug=='skullcrusher' else 'Masterkey')
        if i>=len(rows):
            label=('GRENADE LAUNCHER' if slug=='bo_altgl' else 'MASTERKEY')+'     [B / D-Left]  Primary'
        off=list(params.get(r.get('parent_item',slug),[0]*4))
        off.extend([r.get('aperture',0),int(r['behaviour']==15),ids[r.get('parent_item',slug)],pairs.get(i,-1)])
        lines.append('    {0x%08xu,L%s,%s},'%(h(slug),json.dumps(label),','.join(str(v) for v in off)))
    (base/'sights.h').write_text('\n'.join(lines+['};\n']))
if __name__=='__main__':make()
