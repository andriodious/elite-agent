import struct
def pack(*v):return struct.pack('<'+'I'*len(v),*v)
def sprite(name,cover):
 a=[[1]*32 for i in range(16)]
 def box(l,t,r,b,c):
  for y in range(t,b):
   for x in range(l,r):a[y][x]=c
 box(6,2,28,16,4);box(4,0,26,15,7);box(6,1,25,14,8 if cover else 0)
 box(5,1,8,14,7);box(8,1,9,14,15)
 box(7,3,9,4,9);box(7,10,9,11,9)
 if cover:
  for i in range(5):box(16-i*2,4+i,18+i*2,5+i,9)
  box(14,8,20,9,8);box(13,11,21,12,9)
 else:
  for y in [3,6,9]:box(11,y,23,y+1,8)
  box(19,11,22,16,9)
 b=bytes(a[y][x]|a[y][x+1]<<4 for y in range(16) for x in range(0,32,2))
 return pack(44+len(b))+name.encode().ljust(12,b'\0')+pack(3,15,0,31,44,44,12)+b
body=sprite('!pilotlog',1)+sprite('file_b6d',0)
open('Sprites','wb').write(pack(2,16,len(body)+16)+body)
