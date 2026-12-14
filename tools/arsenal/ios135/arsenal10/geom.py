from base10 import *
from utils import *
spawn=[(-10134,0,-2843),(10574,491,1658),(5972,1858,5924),(381,949,3183)]
def env(n,base=REF):
 p=derbh.Pack(base/f'_{n}.dz')
 b=p.read(f'levels/{n}/environment/environment.group.bin');p.close()
 return group.parse(b)
def refs(g):
 ms=rec(g,'CIwModel');refs=collections.defaultdict(list)
 for r in next(t for t in g.types() if t.class_hash==0xc72dce3a).resources:
  b=r.body
  for i in find(b,struct.pack('<4i',1073741824,1048576,1048576,1048576)):
   k=uint(b,i-44)
   if k in ms:refs[k].append(struct.unpack_from('<3i',b,i-12))
 return refs
def around(j):
 n=names[j];g=env(n);models=rec(g,'CIwModel')
 d=refs(g);print(n,len(d));x,y,z=spawn[j]
 cand=[];lines=set()
 for k in models:
  a=d.get(k,[(0,0,0)])
  if len(a)!=1:continue
  p,q,r=a[0]
  b=models[k].body
  try:m=native.decode_model(b)
  except:continue
  vs=[(round(t[0]+p)-x,round(t[1]+q)-y,round(t[2]+r)-z) for t in m.vertices]
  if not vs:continue
  near=sum(1 for u,v,w in vs if abs(u)<3500 and abs(w)<3500 and abs(v)<1100)
  if near and m.uvs2 and m.vertex_colours:
    cand.append((near,hex(k),a[0],len(b),len(vs),len(m.triangles),len(set(m.face_materials)),hex(uint(b)),len(m.uvs2),len(m.vertex_colours)))
  for tri in m.triangles:
    pts=[vs[l] for l in tri]
    if min(t[1] for t in pts)>510 or max(t[1] for t in pts)<340:continue
    u,v,w=[(min(a),max(a)) for a in zip(*pts)]
    if u[0]>3000 or u[1]<-3000 or w[0]>3000 or w[1]<-3000:continue
    if u[1]-u[0]<14 and w[1]-w[0]>370:lines.add((u[0],w[0],u[1],w[1]))
    if w[1]-w[0]<14 and u[1]-u[0]>370:lines.add((u[0],w[0],u[1],w[1]))
 print(sorted(cand,reverse=True)[:3]);print(len(lines),sorted(lines)[:46])
if __name__=='__main__':
 for i in range(3):around(i)
