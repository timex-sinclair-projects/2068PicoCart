"""ABI-2 relocatable RAM image: initialized bytes + BSS + ABS32 fixups."""
import struct
from pathlib import Path
HEADER=40
RAM_MAX=208*1024
FILE_MAX=16384

def fnv(b):
 h=2166136261
 for v in b:h=((h^v)*16777619)&0xffffffff
 return h

def validate(data):
 if len(data)<HEADER:raise ValueError('Truncated ABI-2 header')
 magic,abi,arch,image,memory,entry,count,ic,rc,r0,r1=struct.unpack_from('<4sHH8I',data)
 if magic!=b'MBN2' or abi!=2 or arch!=1 or r0 or r1:raise ValueError('Unsupported ABI-2 module')
 if image<2 or image&3 or image>memory or memory>RAM_MAX or entry&1!=1 or entry&~1>=image:raise ValueError('Invalid image/RAM/entry bounds')
 if len(data)!=HEADER+image+count*4 or len(data)>FILE_MAX:raise ValueError('Invalid ABI-2 file size')
 body=data[HEADER:HEADER+image];relocs=data[HEADER+image:]
 if fnv(body)!=ic or fnv(relocs)!=rc:raise ValueError('ABI-2 checksum mismatch')
 last=-1
 for (off,) in struct.iter_unpack('<I',relocs):
  if off&3 or off>image-4 or off<=last or struct.unpack_from('<I',body,off)[0]>=memory:raise ValueError('Invalid relocation')
  last=off
 return data

def from_elf(path):
 b=Path(path).read_bytes();h=struct.unpack_from('<16sHHIIIIIHHHHHH',b)
 if b[:7]!=b'\x7fELF\x01\x01\x01' or h[1]!=2 or h[2]!=40:raise ValueError('Expected ARM ELF32 executable')
 ss=[struct.unpack_from('<10I',b,h[6]+i*h[11]) for i in range(h[12])]
 allocated=[s for s in ss if s[2]&2 and s[5]]
 initialized=[s for s in allocated if s[1]!=8]
 image_end=max(s[3]+s[5] for s in initialized);memory_end=max(s[3]+s[5] for s in allocated)
 image_end=(image_end+3)&~3;memory_end=(memory_end+15)&~15
 if memory_end>RAM_MAX:raise ValueError('Module requires too much RAM')
 image=bytearray(image_end)
 for s in initialized:image[s[3]:s[3]+s[5]]=b[s[4]:s[4]+s[5]]
 offsets=set()
 for s in ss:
  if s[1] not in (4,9):continue
  if not ss[s[7]][2]&2:continue
  if s[1]!=9:raise ValueError('RELA not supported')
  syms=ss[s[6]]
  for at in range(s[4],s[4]+s[5],8):
   off,info=struct.unpack_from('<II',b,at);kind=info&255;index=info>>8
   if kind in (0,3,10,30):continue
   if kind!=2:raise ValueError('Unsupported relocation '+str(kind))
   symbol=struct.unpack_from('<IIIBBH',b,syms[4]+index*syms[9])
   if not symbol[5] or symbol[5]>=len(ss) or not ss[symbol[5]][2]&2:raise ValueError('External/absolute symbol import')
   offsets.add(off)
 relocs=b''.join(struct.pack('<I',v) for v in sorted(offsets))
 header=struct.pack('<4sHH8I',b'MBN2',2,1,len(image),memory_end,h[4],len(offsets),fnv(image),fnv(relocs),0,0)
 return validate(header+image+relocs)
if __name__=='__main__':
 import sys
 result=from_elf(sys.argv[1]);Path(sys.argv[2]).write_bytes(result)
 print(sys.argv[2],len(result),'bytes;',struct.unpack_from('<I',result,12)[0],'RAM bytes;',struct.unpack_from('<I',result,20)[0],'relocations')
