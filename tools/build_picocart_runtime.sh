#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
: "${CMAKE:=cmake}"
: "${PICO_SDK_PATH:=$PWD/pico-sdk}"
# Preserve the SDK's build-date string from the published v2.1 image.
: "${SOURCE_DATE_EPOCH:=1796688000}"
export SOURCE_DATE_EPOCH
mkdir -p build
# Mainline firmware starts with no built-in cartridge, as stock releases do.
"$CMAKE" -S firmware/romemu -B build/picocart \
  -DPICO_SDK_PATH="$PICO_SDK_PATH" -DPICO_NO_PICOTOOL=1 \
  -DPICOCART_VERSION=accelerator-runtime-2.3-local-updates-experimental -DROM_IMAGE=
"$CMAKE" --build build/picocart -j4
python3 tools/uf2.py --source build/picocart/romemu.bin \
  --output build/picocart-runtime-base-experimental.uf2 --limit 0x80000
