"""v2.2 packer; complete APC files are limited to 32 KiB, including envelope."""
from pathlib import Path
import struct
from module_v2 import from_elf,validate as native_validate,fnv,FILE_MAX
CAPS=1|4|64|128|256|512
def validate(data):
 if len(data)<72 or len(data)>FILE_MAX:raise ValueError('APC file bounds')
 magic,version,header,caps,length,checksum,binding,r0,r1=struct.unpack_from('<4sHH6I',data)
 if magic!=b'APC1' or version!=1 or header!=32 or caps&~CAPS or not caps&128 or r0 or r1:raise ValueError('APC header/capabilities')
 if caps&512 and not caps&256:raise ValueError('MEMORY requires extended services')
 if length!=len(data)-32 or fnv(data[32:])!=checksum:raise ValueError('APC length/checksum')
 native_validate(data[32:]);return data
def wrap(payload,extended=False,binding=0,memory=False):
 native_validate(payload)
 caps=129|(256 if extended or memory else 0)|(512 if memory else 0)
 return validate(b'APC1'+struct.pack('<HH6I',1,32,caps,len(payload),fnv(payload),binding,0,0)+payload)
if __name__=='__main__':
 import argparse
 p=argparse.ArgumentParser();p.add_argument('elf');p.add_argument('output');p.add_argument('--extended',action='store_true');p.add_argument('--memory',action='store_true');a=p.parse_args()
 data=wrap(from_elf(a.elf),a.extended,memory=a.memory);Path(a.output).write_bytes(data)
 print(a.output,len(data),'bytes; native ABI 2; requires runtime', 'v2.3' if a.memory else 'v2.2','or newer')
