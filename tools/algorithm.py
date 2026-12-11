"""Build validated modules and reusable TSPico upload/runner tapes."""
from pathlib import Path
import argparse,struct
from tapio import symbols,tape,num,basic
ROOT=Path(__file__).resolve().parents[1];BUILD=ROOT/'build'
MAXIMUM=16384
TARGETS={'picocart':(b'APC1','.apc',197),'megabank':(b'AMB1','.amb',137),'picovideo':(b'APV1','.apv',17)}
def envelope(module,target,requires=1):
 validate(module)
 if module[:4] not in (b'MBP1',b'MBNA',b'MBN2'):raise ValueError('Expected an unwrapped module')
 if module[:4]==b'MBN2':requires|=128
 magic,extension,caps=TARGETS[target]
 if requires&~caps:raise ValueError('Unsupported capability requirements for '+target)
 data=magic+struct.pack('<HHIII',1,32,requires,len(module),fnv(module))+bytes(12)+module
 if len(data)>MAXIMUM:raise ValueError('Accelerator including its headers exceeds 16 KB')
 return data

def fnv(data):
 h=2166136261
 for v in data:h=((h^v)*16777619)&0xffffffff
 return h
def validate(data,target=None):
 if data[:4] in [v[0] for v in TARGETS.values()]:
  actual=next(k for k,v in TARGETS.items() if v[0]==data[:4])
  if target and target!=actual:raise ValueError('Accelerator target mismatch: '+actual+' vs '+target)
  if len(data)<41:raise ValueError('Truncated accelerator envelope')
  version,size,caps,n,checksum=struct.unpack_from('<HHIII',data,4)
  if version!=1 or size!=32 or caps&~TARGETS[actual][2] or (actual!='picocart' and data[20:24]!=bytes(4)) or data[24:32]!=bytes(8) or n!=len(data)-32 or checksum!=fnv(data[32:]):raise ValueError('Invalid accelerator header/capabilities/checksum')
  if data[32:36] not in (b'MBNA',b'MBP1',b'MBN2'):raise ValueError('Nested accelerator envelopes are not supported')
  validate(data[32:])
 elif data[:4]==b'MBP1':
  if len(data)!=9 or data[4:6]!=b'\x10\x20' or data[6] not in (1,2,3,4) or data[7:]!=b'\x30\xff':raise ValueError('Invalid reference program')
 elif data[:4]==b'MBN2':
  from module_v2 import validate as validate_v2
  validate_v2(data)
 elif data[:4]==b'MBNA':
  if len(data)<18 or data[4:6]!=b'\x01\x01' or data[12:16]!=bytes(4):raise ValueError('Unsupported native module ABI/architecture/header')
  length,checksum=struct.unpack_from('<HI',data,6)
  if length!=len(data)-16 or checksum!=fnv(data[16:]):raise ValueError('Native module length/checksum mismatch')
 else:raise ValueError('Expected a versioned MBN2 module, not an ELF, UF2, or raw firmware image')
 if len(data)>MAXIMUM:raise ValueError('Module exceeds 16 KB runtime capacity including header')
 return data

def native_from_elf(path):
 data=Path(path).read_bytes()
 if data[:7]!=b'\x7fELF\x01\x01\x01':raise ValueError('Expected little-endian ELF32')
 h=struct.unpack_from('<16sHHIIIIIHHHHHH',data)
 if h[1]!=2 or h[2]!=40 or h[4]!=1:raise ValueError('Expected ARM executable with Thumb entry at offset zero')
 sections=[struct.unpack_from('<10I',data,h[6]+i*h[11]) for i in range(h[12])]
 strings=sections[h[13]];names=data[strings[4]:strings[4]+strings[5]];text=None
 for s in sections:
  name=names[s[0]:].split(b'\0',1)[0]
  if name==b'.text':
   if s[3]!=0 or s[2]&6!=6:raise ValueError('Text must be executable at link address zero')
   text=data[s[4]:s[4]+s[5]]
  elif s[2]&2 and s[5]:raise ValueError('Unsupported allocated section '+name.decode())
  if s[1] in (4,9):
   if s[1]!=9:raise ValueError('Unsupported RELA relocations')
   for i in range(s[4],s[4]+s[5],8):
    kind=struct.unpack_from('<II',data,i)[1]&255
    if kind not in (0,3,10,30):raise ValueError('Module is not self-contained PIC: relocation type '+str(kind))
 if not text:raise ValueError('No executable text')
 return validate(b'MBNA\x01\x01'+struct.pack('<HI',len(text),fnv(text))+bytes(4)+text)

def runner(target):
 stem='flight' if target=='megabank' else 'picocart-client'
 code=bytearray((BUILD/(stem+'.bin')).read_bytes());syms=symbols(BUILD/(stem+'.sym'))
 if target=='megabank':code[syms['skip_upload']-49152]=1
 return bytes(code),syms

def runner_tap(target):
 code,s=runner(target)
 bas=basic([(10,b'\xfd '+num(49151)),(20,b'\xef ""\xaf'),
 (30,b'\xf9 \xc0 '+num(s['prepare'])),(40,b'\xf1 r=\xc0 '+num(49152)),
 (50,b'\xf9 \xc0 '+num(s['cleanup'])),(60,b'\xfb:\xf5 "RESULT ";r')])
 return tape('CP RUNNER',bas,0,10)+tape('cp-client',code)

def upload_tap(module,target,run=False):
 validate(module,target)
 stem='upload-'+target;code=bytearray((BUILD/(stem+'.bin')).read_bytes());s=symbols(BUILD/(stem+'.sym'))
 offset=s['module_length']-49152;code[offset:offset+2]=struct.pack('<H',len(module))
 lines=[(10,b'\xfd '+num(32767)),(20,b'\xef ""\xaf'),(30,b'\xef ""\xaf'),
 (40,b'\xf1 r=\xc0 '+num(49152)),(50,b'\xf5 "UPLOAD RESULT ";r')]
 extra=b''
 if run:
  client,syms=runner(target)
  lines += [(60,b'\xfa r\xc9'+num(0)+b'\xcb\xe2'),(65,b'\xfd '+num(49151)),(70,b'\xef ""\xaf'),
   (80,b'\xf9 \xc0 '+num(syms['prepare'])),(90,b'\xf1 r=\xc0 '+num(49152)),
   (100,b'\xf9 \xc0 '+num(syms['cleanup'])),(110,b'\xfb:\xf5 "RESULT ";r')]
  extra=tape('cp-client',client)
 return tape('CP UPLOAD',basic(lines),0,10)+tape('cp-upload',code)+tape('cp-module',module,start=32768)+extra

def dck_hash(data):
 if len(data)<9 or data[:9]!=bytes([0,0,0,0,0,2,3,0,0]) or len(data)!=16393:raise ValueError('v1 accelerator cartridge requires ROM chunk 4 and RAM chunk 5 only')
 image=bytearray(b'\xff'*65536);image[32768:49152]=data[9:]
 if image[0xb1f0:0xb1f4]!=b'MBPC':raise ValueError('Cartridge does not declare the v1 coprocessor mailbox layout')
 return fnv(image+bytes([0x30,0x20]))

def main():
 p=argparse.ArgumentParser(description=__doc__);sub=p.add_subparsers(dest='command',required=True)
 n=sub.add_parser('native');n.add_argument('elf');n.add_argument('--output',required=True)
 n=sub.add_parser('pack');n.add_argument('module');n.add_argument('--target',choices=['megabank','picocart'],required=True);n.add_argument('--output',required=True);n.add_argument('--run',action='store_true')
 n=sub.add_parser('wrap');n.add_argument('module');n.add_argument('--target',choices=list(TARGETS),required=True);n.add_argument('--requires',type=lambda s:int(s,0),default=1);n.add_argument('--output',required=True)
 n=sub.add_parser('bundle');n.add_argument('module');n.add_argument('--output',required=True);n.add_argument('--dck')
 n=sub.add_parser('runner');n.add_argument('--target',choices=['megabank','picocart'],required=True);n.add_argument('--output',required=True)
 a=p.parse_args()
 try:
  if a.command=='native':out=native_from_elf(a.elf)
  elif a.command=='wrap':out=envelope(Path(a.module).read_bytes(),a.target,a.requires)
  elif a.command=='bundle':
   data=Path(a.module).read_bytes();validate(data,'picocart')
   if data[:4]!=b'APC1':raise ValueError('Menu bundles require a targeted .apc')
   dck=Path(a.dck).read_bytes() if a.dck else (BUILD/'COPROC.DCK').read_bytes();binding=dck_hash(dck)
   data=bytearray(data);struct.pack_into('<I',data,20,binding)
   prefix=Path(a.output);prefix.with_suffix('.apc').write_bytes(data);prefix.with_suffix('.dck').write_bytes(dck);print('Menu pair:',prefix.with_suffix('.dck'),prefix.with_suffix('.apc'));return
  elif a.command=='pack':out=upload_tap(Path(a.module).read_bytes(),a.target,a.run)
  else:out=runner_tap(a.target)
  Path(a.output).write_bytes(out);print(a.output,':',len(out),'bytes')
 except (ValueError,struct.error,IndexError) as e:p.error(str(e))
if __name__=='__main__':main()
