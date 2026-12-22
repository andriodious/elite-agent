"""Immutable reader bundle for the local A3000 child. No ADF bytes or paths."""
from pathlib import Path as P
from hashlib import sha256
import struct,sys,zlib
resources=('Boot','Run','Sprites','Reader')
types=(0xfeb,0xfeb,0xff9,0xff8)
def make_manifest(version,parts):
 assert len(parts)==4
 return struct.pack('<4sIII',b'PLMF',1,version,2 if version>=4 else 1)+b''.join(struct.pack('<III32s',i+1,t,len(p),sha256(p).digest()) for i,(t,p) in enumerate(zip(types,parts)))
def append(raw,version,parts):
 raw+=bytes(-len(raw)%4)
 m=make_manifest(version,parts)
 body=b''.join(parts)+m
 return raw+body+struct.pack('<4sIII',b'PLRF',1,len(body),len(m))
def unpack(img):
 assert struct.unpack_from('<IHH',img)==(0x50504142,2,152)
 size,crc=struct.unpack_from('<II',img,60)
 assert len(img)==size and zlib.crc32(img[:64]+bytes(4)+img[68:])==crc
 magic,v,n,k=struct.unpack('<4sIII',img[-16:])
 assert (magic,v,k)==(b'PLRF',1,192) and k<n<=size-168
 m=img[-16-k:-16];data=img[-16-n:-16-k]
 rev=struct.unpack_from('<I',m,8)[0];parts=[]
 for i in range(4):
  length=struct.unpack_from('<I',m,24+i*44)[0]
  assert 0<length<=min(len(data),7800)
  parts.append(data[:length]);data=data[length:]
 assert not data and m==make_manifest(rev,parts)
 return m,parts
if __name__=='__main__':
 p=P(sys.argv[1]);parts=[P(f).read_bytes() for f in resources]
 p.write_bytes(append(p.read_bytes(),4,parts))
