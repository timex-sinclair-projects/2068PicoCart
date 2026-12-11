from pathlib import Path
import sys,struct
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from module_v2 import validate,fnv
from algorithm import validate as envelope
for name in ['terrain-v2','terrain-detail-v2','pattern-v2']:
 b=Path('build/'+name+'.mbp').read_bytes();assert validate(b)==b
 envelope(Path('build/'+name+'.apc').read_bytes(),'picocart')
 for offset,value in [(4,1),(6,2),(8,0),(12,213000),(16,0),(20,0xffffffff),(24,0),(28,0),(32,1)]:
  bad=bytearray(b);struct.pack_into('<I' if offset>=8 else '<H',bad,offset,value)
  try:validate(bad)
  except ValueError:pass
  else:raise AssertionError((name,offset))
 for cut in [0,12,39,len(b)-1]:
  try:validate(b[:cut])
  except ValueError:pass
  else:raise AssertionError(cut)
 image=struct.unpack_from('<I',b,8)[0];count=struct.unpack_from('<I',b,20)[0]
 for word in [1,image,0xffffffff]:
  bad=bytearray(b);struct.pack_into('<I',bad,40+image,word);struct.pack_into('<I',bad,28,fnv(bad[40+image:]))
  try:validate(bad)
  except ValueError:pass
  else:raise AssertionError(word)
print('ABI2 malformed lengths, entry, RAM, checksums, relocation bounds, target and real modules: PASS')
