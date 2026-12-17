from pathlib import Path
import struct
out=Path('build/io-push');out.mkdir(parents=True,exist_ok=True)
sectors=0x170000//512;fat_sectors=9;root=1+2*fat_sectors;data=root+16
b=bytearray(sectors*512);b[:11]=b'\xeb\x3c\x90MSWIN4.1'
struct.pack_into('<HBHBHHBHHH',b,11,512,1,1,2,256,sectors,0xf8,fat_sectors,32,2)
b[36]=128;b[38]=41;struct.pack_into('<I',b,39,0x20682068);b[43:62]=b'PICOCART   FAT12   ';b[510:512]=b'\x55\xaa'
fat=bytearray(fat_sectors*512);fat[:3]=b'\xf8\xff\xff'
def link(c,v):
 pos=c+c//2;word=fat[pos]|fat[pos+1]<<8
 word=(word&15)|(v<<4) if c&1 else (word&0xf000)|v
 fat[pos:pos+2]=struct.pack('<H',word)
for c,v in [(2,0xfff),(3,4),(4,0xfff),(5,0xfff)]:link(c,v)
for i in range(2):b[(1+i*fat_sectors)*512:(1+(i+1)*fat_sectors)*512]=fat
def ent(at,name,attr,cluster,size):
 b[at:at+11]=name; b[at+11]=attr;struct.pack_into('<H',b,at+26,cluster);struct.pack_into('<I',b,at+28,size)
ent(root*512,b'QL         ',16,2,0)
a=data*512;ent(a,b'.          ',16,2,0);ent(a+32,b'..         ',16,0,0)
ent(a+64,b'SAMPLE  BIN',32,3,1024);ent(a+96,b'DEMO    MDV',32,5,32)
for i in range(1024):b[(data+1)*512+i]=(i*37+11)&255
b[(data+3)*512:(data+3)*512+32]=bytes(range(32))
(out/'storage-fat12.img').write_bytes(b)
print(out/'storage-fat12.img',len(b))
