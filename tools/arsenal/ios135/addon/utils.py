from pathlib import Path
from bozkit import derbh, group, viewmodel, weapons, native, anim, weapon_model as wm, resources, spec_fields,assets
from bozkit.hashing import iw_hash as h
import struct, math, collections, hashlib
def tab(g,k):return next(t for t in g.types() if t.class_hash==h(k))
def rec(g,k):return {r.in_group_hash:r for r in tab(g,k).resources}
def read_bo(s="gles1",lvl="kino"):
 p=derbh.Pack(Path('ios135')/('blackops_'+s+'.dz'))
 def read(n):return p.read(n)
 g=group.parse(read(f'ingame/weapons/weapons_{lvl}.group.bin'))
 return p,g
def read_waw():
 from archives import decode
 return group.parse(decode(Path('../ow-coop/w2/data/_main.dz'))['ingame/player/player.group.bin'])

import re,sys,json
from archives import *
from bozkit import sound
A=Path(__file__).resolve().parent
W=A.parents[2]
REF=W/'ow-coop/w2/data'
B=A/'data'
B.mkdir(exist_ok=True)
kiwi=(REF/'kiwi.decoded').read_bytes()
def chunk(k):return struct.pack('<I',k)
def uint(b,i=0):return struct.unpack_from('<I',b,i)[0]
def ushort(b,i=0):return struct.unpack_from('<H',b,i)[0]
def find(b,k):return [m.start() for m in re.finditer(re.escape(chunk(k) if type(k)==int else k),b)]
def strings(b):return [x.decode('ascii') for x in re.findall(rb'[a-zA-Z0-9 _./-]{4,}',b)]
def waw(n='_main.dz'):
 p=derbh.Pack(REF/n)
 d={s:p.read(s) for s in p.names()};p.close()
 return d
def items(g):return [(t.class_hash,r.in_group_hash,r.body) for t in g.types() for r in t.resources]
def allg(d):return [(n,group.parse(v)) for n,v in d.items() if n.endswith('.group.bin')]
t=h('thompson')
gal=h('galil')
