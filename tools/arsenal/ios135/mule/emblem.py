"""Compile the game medal from the cabinet's UI primitives."""
import math
from pathlib import Path
here=Path(__file__).resolve().parent
pixels=(here/'label.bgra').read_bytes()
tex=bytearray()
for y in range(128):
    for x in range(128):
        at=(2*x+512*(511-y*2))*4
        b,g,r,_=pixels[at:at+4]
        a=round(255*min(1,max(0,63.7-math.hypot(x-63.5,y-63.5))))
        tex.extend((r,g,b,a))
(here/'emblem.h').write_text('static const unsigned char mk_emblem[]={\n'+'\n'.join(','.join(map(str,tex[y:y+128]))+',' for y in range(0,len(tex),128))+'\n};\n')
