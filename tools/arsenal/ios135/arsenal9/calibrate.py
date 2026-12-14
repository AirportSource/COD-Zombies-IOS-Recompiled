"""Measured aim correction for the solo host in normalized projection space."""
from runner import base
import json
# Signed translation toward image centre at 640x360. Record a sight gap at its base
# or a pin at its tip. Preserve the original optics without an overlay.
pixels=[
(-2,0),(0,-1),(0,2),(0,-2),(-1,0),
(-2,2),(0,0),(0,0),(0,0),(0,-4),
(0,1),(-1,0),(0,0),(0,5),(1,0),
(0,0),(-3,2),(0,0),(0,0),(0,0),
(0,-2),(1,0),(0,-8),(0,0),(1,0),
(0,0),(0,0),(0,0),(0,0),(0,0),
(-3,0),(0,2),(0,-1),(-1,0),(0,0),
(0,-4),(0,1),(0,0),(0,-4),(0,1),
(-1,0),(0,0),(0,0),(1,0),(0,0),
(-3,2),(0,0),(0,-1),(0,0),(0,2),
(0,-2),(0,0),(0,0),(0,0),(1,0),
(0,0),(0,0),(0,0)]
order=json.loads((base/'order.json').read_text())
assert len(order)==len(pixels) and order[22]['slug']=='galil'
params={q['slug']:[0,0,round(x/320,8),round(y/180,8)] for q,(x,y) in zip(order,pixels)}
# Clearance below the image centre, in pixels at the calibration resolution.
for i,dy in {7:2,8:3,9:2,10:5,11:2,12:2,14:2,15:2,17:2,20:2,23:1,26:3,
              37:3,38:2,39:5,40:2,41:2,43:2,44:2,48:2,50:2,53:1,56:3}.items():
    params[order[i]['slug']][3]=round((pixels[i][1]+dy)/180,8)
# Both rigs use the same front tip at X=14, Z=2361 and a much
# closer notch at X=21, Z=472. A screen-only shift cannot align both.
for i in (26,56):
    params[order[i]['slug']]=[-22.75,16,round(7/(2361-472),8),0]
(base/'adjust.json').write_text(json.dumps(params,indent=2))
