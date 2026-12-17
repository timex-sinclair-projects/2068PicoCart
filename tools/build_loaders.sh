#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
: "${PASMO:=../PasmoAssembler/pasmo-0.5.5/pasmo}"
"$PASMO" host/flight.asm build/flight.bin build/flight.sym
"$PASMO" host/upload.asm build/upload-megabank.bin build/upload-megabank.sym
"$PASMO" --equ PICOCART=1 host/upload.asm build/upload-picocart.bin build/upload-picocart.sym
python3 tools/generate_picocart_client.py
python3 tools/cart_entry.py
"$PASMO" host/picocart_client.asm build/picocart-client.bin build/picocart-client.sym
python3 tools/make_cart.py prepare
"$PASMO" host/picocart_cart.asm build/picocart-cart.bin build/picocart-cart.sym
python3 tools/make_cart.py finish
python3 tools/algorithm.py runner --target picocart --output build/picocart-client.tap
python3 tools/algorithm.py runner --target megabank --output build/megabank-client.tap
