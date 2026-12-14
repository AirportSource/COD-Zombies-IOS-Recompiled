"""Check traces of the scripted offline tests and final build."""
from build import *
import re
def trace(n):
    t=(base/n/'test.log').read_text(errors='replace')
    assert "CUSTOM playing one-window" in t and "GL 0000" in t and 'STOP ' in t
    return t
def at(s,n):
    return next(x for x in s.splitlines() if x.startswith('POS '+str(n)+' '))
for tag in ('boxfinal','testearly'):
    s=trace(tag)
    assert 'pts=500 ' in at(s,500)
    assert 'pts=6500 ' in at(s,600)
    assert s.count('MK purchase')==1 and 'MK purchase 10500 -> 6500' in s
    assert s.count('MK third')==1
    rows=[line.split()[3:] for line in s.splitlines() if line.startswith('MK cycle')]
    assert len(rows)==(3 if tag=='boxfinal' else 6)
    for row in rows:
        assert {x.split(':')[0] for x in row}=={'0f7de62e','da10dd7d','f6e38840'}
    tail=rows[-3:]
    assert tail[1]==tail[0][1:]+tail[0][:1] and tail[2]==tail[1][1:]+tail[1][:1]
    if tag=='boxfinal':
        assert 'pts=5550 ' in at(s,1000) and 'f7de62e:35:315 da10dd7d:20:200 f6e38840:8:32' in at(s,1900)
        assert 'SOLO pickup 0f7de62e' not in s
    else:
        assert '0:0:0 0:0:0' in at(s,600)
        assert 'f7de62e:33:315 f6e38840:8:32 da10dd7d:18:200' in at(s,1800)
    print(tag,'OK')
s=trace('testnone')
assert 'MK purchase' not in s and 'MK third' not in s and 'MK cycle' not in s
assert 'pts=10500 ' in at(s,1400) and at(s,1400).endswith(' 0:0:0')
print('no-perk control OK')
s=trace('final')
assert 'MK purchase' not in s and b'MULE_TEST' not in exe.read_bytes()
assert b'MULE_TEST' not in (base/'run.c').read_bytes()
print('final offline build OK')
