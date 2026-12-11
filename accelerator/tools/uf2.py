from pathlib import Path
import struct,argparse

def convert(source,output,limit):
 data=Path(source).read_bytes();assert len(data)<limit,'Firmware overlaps reserved storage/settings'
 count=(len(data)+255)//256
 with Path(output).open('wb') as stream:
  for i in range(count):
   chunk=data[i*256:(i+1)*256].ljust(256,b'\0')
   stream.write(struct.pack('<8I',0x0a324655,0x9e5d5157,0x2000,0x10000000+i*256,256,i,count,0xe48bff59)+chunk+bytes(220)+struct.pack('<I',0x0ab16f30))
 print(f'{output}: {count} UF2 blocks, {len(data)} flash bytes')
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--source',default='build/rp2350/megabank.bin');p.add_argument('--output',default='build/megabank-flight.uf2');p.add_argument('--limit',type=lambda s:int(s,0),default=16*1024*1024-4096);a=p.parse_args();convert(a.source,a.output,a.limit)
