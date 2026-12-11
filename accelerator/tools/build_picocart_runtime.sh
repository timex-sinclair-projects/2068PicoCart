#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
: "${CMAKE:=cmake}"
: "${PICO_SDK_PATH:=$PWD/pico-sdk}"
# Preserve the SDK's build-date string from the published v2.1 image.
: "${SOURCE_DATE_EPOCH:=1796688000}"
export SOURCE_DATE_EPOCH
mkdir -p build
# build/COPROC.DCK is the generic Z80 bootstrap, not an ARM application.
test -f build/COPROC.DCK || { echo 'Build the generic client with tools/build_loaders.sh first.' >&2; exit 1; }
"$CMAKE" -S firmware/picocart -B build/picocart \
  -DPICO_SDK_PATH="$PICO_SDK_PATH" -DPICO_NO_PICOTOOL=1 \
  -DPICOCART_VERSION=accelerator-runtime-2.1 -DROM_IMAGE="$PWD/build/COPROC.DCK"
"$CMAKE" --build build/picocart -j4
python3 tools/uf2.py --source build/picocart/romemu.bin \
  --output build/picocart-runtime-v2.1.uf2 --limit 0x80000
