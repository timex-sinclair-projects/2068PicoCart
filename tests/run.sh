#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
python3 tests/test_module_v2.py
flags='-std=c11 -O1 -g -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer -Iinclude'
gcc $flags -DCP_DESKTOP -DCP_DEVICE_TARGET=1 -Ifirmware firmware/coprocessor.c tests/test_module_v2.c -lm -o build/test_module_v2
for module in terrain-v2 terrain-detail-v2 pattern-v2; do
  ASAN_OPTIONS=detect_leaks=0 build/test_module_v2 "build/$module.apc"
done
gcc $flags -Ifirmware -Ifirmware/romemu tests/test_mailbox_packets.c firmware/romemu/coprocessor_cart.c -o build/test_mailbox_packets
ASAN_OPTIONS=detect_leaks=0 build/test_mailbox_packets
# Deterministic mixed-content fixture; generated output stays under build/.
python3 -c "from pathlib import Path; Path('build/preview.ecm').write_bytes(bytes(64)+bytes((i*37+i//32)%256 for i in range(12288)))"
gcc $flags tests/test_compiled_frame.c -o build/test_compiled_frame
ASAN_OPTIONS=detect_leaks=0 build/test_compiled_frame
