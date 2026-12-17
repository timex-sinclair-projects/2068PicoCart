from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from tapio import symbols
if sys.argv[1]=='prepare':
 s=symbols('build/picocart-client.sym');length=len(Path('build/picocart-client.bin').read_bytes())
 Path('build/picocart-client.inc').write_text(f"cart_entry EQU {s['cart_entry']}\nclient_length EQU {length}\n")
else:
 body=Path('build/picocart-cart.bin').read_bytes();assert len(body)==16384
 Path('build/COPROC.DCK').write_bytes(bytes([0,0,0,0,0,2,3,0,0])+body)
