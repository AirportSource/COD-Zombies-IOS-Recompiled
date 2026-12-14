"""Stage English instructions, inventory and in-game captures in the local demo folder."""
from runner import base,dest
import csv,shutil,json
from check_modes import verify
verify()
rows=json.loads((base/'order.json').read_text())
packed=json.loads((base/'packed.json').read_text())
modes=packed['modes']
pool=set(packed['pool'])
by_parent={m['parent_item']:m for m in modes}
with (dest/'Inventory.csv').open('w',encoding='utf-8-sig',newline='') as f:
    w=csv.writer(f)
    w.writerow(['Number','Display name','ID','Group','Source map','Upgrade','Profile','In box','Secondary mode','Secondary capacity','Secondary reserve'])
    for i,r in enumerate(rows):
        m=by_parent.get(r['slug'],{})
        w.writerow([i+1,r['name'],r['slug'],r['kind'],r['level'],r.get('upgrade',''),r['profile'],'yes' if r['slug'] in pool else 'no',m.get('name',''),m.get('clip',''),m.get('spare','')])
shutil.copyfile(base/'PROCEDURE.md',dest/'Import-guide.md')
shutil.copyfile(base/'README.txt',dest/'README.txt')
