#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${CMAKE:=cmake}"
: "${PICO_SDK_PATH:?Set PICO_SDK_PATH}"
: "${SOURCE_DATE_EPOCH:=1797202800}"
export SOURCE_DATE_EPOCH
mkdir -p build
cpu=OFF
if [ "${1:-}" = --cpu ]; then
 python3 tools/generate_ajtaji_c.py --arm
 cpu=ON
fi
"$CMAKE" -S firmware/romemu -B build/extended-runtime \
 -DPICO_SDK_PATH="$PICO_SDK_PATH" -DPICO_NO_PICOTOOL=1 \
 -DEXPERIMENTAL_IO_PUSH=ON -DEXPERIMENTAL_GENERAL_PRESENTER=ON \
 -DEXPERIMENTAL_PUSH_ATTRIBUTES=ON -DEXPERIMENTAL_AJTAJI_CORE="$cpu" \
 -DPICOCART_VERSION=accelerator-runtime-2.10-local-updates-experimental -DROM_IMAGE=
"$CMAKE" --build build/extended-runtime -j4
python3 tools/uf2.py --source build/extended-runtime/romemu.bin \
 --output build/picocart-extended-experimental.uf2 --limit 0x80000
