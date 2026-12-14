from geom import *
def sector(b,m,mesh,orig,nm,j):
 # Keep the original spatial partition and all sector-specific triangle lists.
 # Only the leaf containing this wall gains the cabinet's two materials.
 verts=native._blocks(b,0x8f132671)
 assert len(verts)==[6,5,9][j]
 node=verts[[5,4,3][j]]
 start=b.index(chunk(0x4a267b0d)*2)
 end=native._blocks(mesh,native._TRIS)[0]-4
 head=bytearray(mesh[:end])
 struct.pack_into('<I',head,0,0x40000)
 head[8:28]=b[8:28]
 numverts=ushort(b,node+6)
 post=node+10+numverts*2
 part=bytearray(b[start:post])
 struct.pack_into('<H',part,node+6-start,numverts+len(m.vertices)-orig)
 struct.pack_into('<I',part,node-8-start,uint(b,node-8)+2)
 part.extend(struct.pack('<%dH'%(len(m.vertices)-orig),*range(orig,len(m.vertices))))
 # Local triangle indices refer to the full render vertex array.
 last=[a for a in native._blocks(b,native._TRIS) if a>node][uint(b,node-8)-2]
 tail=last+18+2*ushort(b,last+6)
 assert struct.unpack_from("<i",b,tail)[0]==[-7620,10161,4187][j]
 part.extend(b[post:tail])
 blocks=native._blocks(mesh,native._TRIS)[-2:]
 assert [uint(mesh,i+10) for i in blocks]==[nm,nm+1]
 part.extend(mesh[blocks[0]-4:blocks[1]+18+2*ushort(mesh,blocks[1]+6)])
 part.extend(b[tail:-4-4*nm])
 part.extend(mesh[-4-4*(nm+2):])
 return bytes(head+part)
