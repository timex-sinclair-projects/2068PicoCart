#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
quality=${1:-4}
prefix=${2:-build/terrain-v2}
flags='-mcpu=cortex-m33 -mthumb -mfpu=fpv5-sp-d16 -mfloat-abi=softfp -ffreestanding -mword-relocations -ffunction-sections -fdata-sections -fno-unwind-tables -fno-asynchronous-unwind-tables -Ifirmware'
arm-none-eabi-gcc $flags -O3 -fno-math-errno -DAC_MODULE_BUILD -DAC_MESH_ONLY -DCP_PROFILE_HUD -Wno-unused-function -c modules/terrain_flight/terrain.c -o "$prefix-engine.o"
arm-none-eabi-gcc $flags -O2 -DFLIGHT_QUALITY="$quality" -c modules/terrain_flight/entry.c -o "$prefix-entry.o"
arm-none-eabi-gcc $flags -O2 -fno-builtin -c modules/module_v2_support.c -o "$prefix-support.o"
arm-none-eabi-ld --gc-sections --emit-relocs --no-undefined -T tools/modules/module_v2.ld "$prefix-entry.o" "$prefix-engine.o" "$prefix-support.o" -o "$prefix.elf"
arm-none-eabi-size "$prefix.elf"
