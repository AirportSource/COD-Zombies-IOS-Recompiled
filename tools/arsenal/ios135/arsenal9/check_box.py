"""Check the private One Window pool, data retention and repeated purchases."""
from runner import base,data,dest
from utils import derbh,group,rec,h,REF,sha,uint
from convert import PLAYER
from check_modes import trace
from box_rules import POOL_KEY
import json,re,struct,csv

def read_pool(c):
    i=c.index(POOL_KEY)+len(POOL_KEY)
    end=c.index(b'\0',i)
    return c[i:end].decode('ascii').split(','),c[:i]+c[end:]

def verify_box():
    pack=json.loads((base/'packed.json').read_text())
    assert sha((data/'_main.dz').read_bytes())==pack['archive']['sha256']
    ref=derbh.Pack(REF/'_main.dz')
    game=derbh.Pack(data/'_main.dz')
    try:
        stock,unchanged=read_pool(ref.read('console.bin'))
        pool,other=read_pool(game.read('console.bin'))
        entries=rec(group.parse(game.read(PLAYER)),'CItemGun')
        originals=rec(group.parse(ref.read(PLAYER)),'CItemGun')
        assert entries[h('wunderwaffe')].body==originals[h('wunderwaffe')].body
        # Only the pool text and the three map-specific integers can differ.
        expected=bytearray(unchanged)
        for name,n in [('MysteryTeddyBearPercent',0),('MysteryUsedCountTeddy',2147483647),('MysteryResetUsedCountTeddy',2147483647)]:
            key=(name+'DerRiese\0').encode('ascii')
            struct.pack_into('<I',expected,expected.index(key)+len(key),n)
        assert other==expected
        before=base/'cache'/'box-before.dz'
        if before.exists():
            old=derbh.Pack(before)
            try:
                assert set(old.names())==set(game.names())
                for name in game.names():
                    if name!='console.bin':assert old.read(name)==game.read(name),name
                previous=read_pool(old.read('console.bin'))[0]
                assert pool==[s for s in previous if s not in ('humangun','bo_wunder')]
            finally:old.close()
    finally:game.close();ref.close()
    assert len(pool)==len(set(pool))==50 and pool==pack['pool']
    assert len(stock)==22 and [s for s in pool if s in stock]==stock and 'wunderwaffe' in stock
    assert 'bo_wunder' not in pool and 'humangun' not in pool
    order=json.loads((base/'order.json').read_text())
    assert len(order)==58 and [r['slug'] for r in order[28:30]]==['humangun','bo_wunder']
    assert uint(entries[h('humangun')].body,60)==h('lazarus')
    for item in order:
        assert h(item['slug']) in entries
    keep=trace('reloadKeep')
    for i in [28,29]:
        key='%08x'%h(order[i]['slug'])
        assert f'OBS {i} 91 expect={key} got={key}' in keep
    log=trace('boxLongPinnedAfter')
    records=[(int(t),int(s),int(g,16)) for t,s,g in re.findall(r'^BOXTRACE (\d+) (\d+) ([0-9a-f]{8}) ',log,re.M)]
    assert records[0][1]==26500
    payments=[]
    pickups=0
    for a,b in zip(records,records[1:]):
        if b[1]!=a[1]:
            assert b[1]==a[1]-950,(a,b)
            payments.append(b[0])
        if b[2]!=a[2]:
            assert b[2] not in (h('humangun'),h('bo_wunder'))
            pickups+=1
    assert len(payments)>=12 and all(735<=b-a<=745 for a,b in zip(payments,payments[1:])),payments
    assert pickups>=9 and payments[-1]>8900,(payments,pickups)
    print(len(pool),'items,',len(stock),'stock,',len(payments),'paid spins,',pickups,'equipped item changes, both selector entries verified')

if __name__=='__main__':
    verify_box()
    from check_audio import docs
    docs()
    with (dest/'Inventory.csv').open(encoding='utf-8-sig',newline='') as f:
        rows=list(csv.DictReader(f))
    assert len(rows)==58 and sum(x['In box']=='yes' for x in rows)==28
    assert all(rows[i]['In box']=='no' for i in (28,29))
    short=trace('box1')
    assert short.count('MK purchase')==1 and 'MK third' in short and short.count('MK cycle')>=3 and 'pts=5550' in short
    trace('final')
    assert b'BOXTRACE' not in (dest/'Arsenal.exe').read_bytes()
    print('Inventory, Mule Kick rotation and final executable verified')
