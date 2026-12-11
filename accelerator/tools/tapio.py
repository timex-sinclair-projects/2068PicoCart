"""Sinclair/Timex TAP block helpers; no disk or tool side effects on import."""
import struct,re
from pathlib import Path
def symbols(path):
 return {m[1]:int(m[2],16) for m in re.finditer(r'(\w+)\s+EQU\s+0?([0-9A-F]+)H',Path(path).read_text())}
def block(flag,data):
 data=bytes([flag])+data;c=0
 for b in data:c^=b
 data+=bytes([c]);return struct.pack('<H',len(data))+data
def tape(name,data,kind=3,start=49152):
 h=bytes([kind])+name.encode('ascii').ljust(10)[:10]+struct.pack('<HHH',len(data),start,32768 if kind==3 else len(data))
 return block(0,h)+block(255,data)
def num(n):return str(n).encode()+b'\x0e\0\0'+struct.pack('<H',n)+b'\0'
def basic(lines):
 return b''.join(struct.pack('>H',n)+struct.pack('<H',len(s)+1)+s+b'\r' for n,s in lines)
