#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
source=$1
prefix=$2
arm-none-eabi-gcc -mcpu=cortex-m33 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=softfp -ffreestanding -mword-relocations -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables -fstack-usage -Ifirmware -O2 -c "$source" -o "$prefix-entry.o"
arm-none-eabi-ld --gc-sections --emit-relocs --no-undefined -T tools/modules/module_v2.ld "$prefix-entry.o" -o "$prefix.elf"
python3 tools/module_v2.py "$prefix.elf" "$prefix.mbp"
python3 tools/algorithm.py wrap "$prefix.mbp" --target picocart --requires 129 --output "$prefix.apc"
python3 tools/algorithm.py wrap "$prefix.mbp" --target megabank --requires 129 --output "$prefix.amb"
