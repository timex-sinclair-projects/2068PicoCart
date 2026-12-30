#!/bin/sh
# Test the loader and the bank switch on this computer: run.sh [cart.dck ...]
set -e
here=$(cd "$(dirname "$0")" && pwd); src="$here/../../romemu"; tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/drive"; for f in "$@"; do cp "$f" "$tmp/drive/"; done
sed -n '/^static void __not_in_flash_func(bus_core)/,/^}/p' "$src/main.c" |
    sed 's/sio_hw->gpio_in/pins()/g; s/sio_hw->//g' > "$tmp/bus_core.inc"
cp "$src/loader.c" "$tmp/"                       # beside our ff.h, not FatFs's
cc -std=gnu11 -Wall -g -fsanitize=address,undefined -I"$here" -I"$src" -I"$tmp" "$here/banks_test.c" "$tmp/loader.c" -o "$tmp/t"
"$tmp/t" "$tmp/drive" "$@"
