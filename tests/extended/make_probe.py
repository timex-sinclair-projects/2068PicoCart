"""Synthetic ABI-2 RET module for native loader/resource tests; no guest ROM."""
from pathlib import Path
import struct, sys
sys.path.insert(0, str(Path(__file__).resolve().parents[2]/'tools/extended'))
from module_v2 import fnv
from package import wrap
image=b'\x70\x47'+bytes(21050)
native=struct.pack('<4sHH8I',b'MBN2',2,1,len(image),201312,1,0,fnv(image),fnv(b''),0,0)+image
Path('build/extended/probe.apc').write_bytes(wrap(native,extended=True))
