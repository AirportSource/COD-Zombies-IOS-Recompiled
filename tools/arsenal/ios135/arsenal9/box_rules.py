"""Mystery Box policy for the standalone One Window data archive only."""
import struct

# Leave original WaW wunderwaffe and its uniqueness rule intact.
SELECTOR_ONLY=frozenset({'humangun','bo_wunder'})
POOL_KEY=b'MysteryWeaponsDerriese\0'
# Each setting is a 32-bit integer in the original console.bin.
# Never reach the first bear roll in normal play. Also set the chance to
# zero for the reset path. Do not change prices, timers, or other maps.
BEAR_RULES={
    b'MysteryTeddyBearPercentDerRiese\0':(20,0),
    b'MysteryUsedCountTeddyDerRiese\0':(3,0x7fffffff),
    b'MysteryResetUsedCountTeddyDerRiese\0':(2,0x7fffffff),
}
def eligible(row):
    return row['kind']=='base' and row['slug'] not in SELECTOR_ONLY

def one_window_box(console,rows,include=True):
    c=bytearray(console)
    for key,(old,new) in BEAR_RULES.items():
        assert c.count(key)==1,key
        at=c.index(key)+len(key)
        assert struct.unpack_from('<I',c,at)[0]==old,key
        struct.pack_into('<I',c,at,new)
    assert c.count(POOL_KEY)==1
    start=c.index(POOL_KEY)+len(POOL_KEY)
    end=c.index(0,start)
    stock=bytes(c[start:end]).split(b',')
    pool=stock[:]
    if include:
        bonus=[r['slug'].encode('ascii') for r in rows if eligible(r)]
        at=pool.index(b'fg42')
        pool[at:at]=bonus
    assert len(set(pool))==len(pool)
    assert pool.count(b'wunderwaffe')==1 and all(s.encode() not in pool for s in SELECTOR_ONLY)
    c[start:end]=b','.join(pool)
    return bytes(c),pool,stock
