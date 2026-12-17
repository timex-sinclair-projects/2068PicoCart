#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${PICO_SDK_PATH:?Set PICO_SDK_PATH}"
mkdir -p build/extended
flags=(-std=c11 -O1 -g -no-pie -fsanitize=address,undefined -fno-omit-frame-pointer)
export ASAN_OPTIONS=detect_leaks=0
python3 tests/extended/make_probe.py
gcc "${flags[@]}" -DCP_DESKTOP -DCP_DEVICE_TARGET=1 -Itests/extended/mock -Ifirmware -Ifirmware/romemu -Iinclude firmware/coprocessor.c firmware/romemu/coprocessor_cart.c firmware/romemu/algorithm_store.c tests/extended/test_runtime.c -lm -o build/extended/test-runtime
build/extended/test-runtime build/extended/probe.apc
gcc "${flags[@]}" tests/extended/test_push_compiler.c -o build/extended/test-push
build/extended/test-push
gcc "${flags[@]}" video/push_presenter.c video/test_push_presenter.c -o build/extended/test-presenter
build/extended/test-presenter
gcc "${flags[@]}" -Iinclude -Ifirmware/romemu tests/extended/test_module_push.c -o build/extended/test-module-push
build/extended/test-module-push
python3 tools/make_storage_fixture.py
fat="$PICO_SDK_PATH/lib/tinyusb/lib/fatfs/source"
gcc "${flags[@]}" -Iinclude -Ifirmware/romemu -I"$fat" firmware/romemu/storage.c firmware/romemu/filesystem.c tests/extended/test_storage.c "$fat/ff.c" "$fat/ffunicode.c" -o build/extended/test-storage
build/extended/test-storage build/io-push/storage-fat12.img
gcc "${flags[@]}" -Ifirmware/romemu -I"$fat" tests/extended/test_cart_reload.c firmware/romemu/loader.c "$fat/ff.c" "$fat/ffunicode.c" -o build/extended/test-reload
build/extended/test-reload build/io-push/storage-fat12.img
