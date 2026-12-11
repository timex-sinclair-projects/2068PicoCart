# Loadable accelerator ABI 2

For release/PR scope and board coexistence, see [accelerator-scheme.md](accelerator-scheme.md). See [accelerator-examples.md](accelerator-examples.md) for Terrain and VU-3D walkthroughs.


The flight application is now entirely in the accelerator file. `modules/terrain_flight/` contains physics, terrain generation, triangle rasterization, shading, dithering, ECM fitting, palette and profiling HUD. The firmware does not link these application sources. The native C service table supplies memory operations, a microsecond clock and standard single-precision math functions. The PicoCart adapter additionally supplies the shared PUSH display compiler through the mailbox; it has no terrain, flight or application-renderer callback.

Install `picocart-runtime-v2.uf2` once through BOOTSEL. Copy `Terrain Flight Demo.dck` and `Terrain Flight Demo.apc` together to PICOCART and choose the DCK from the menu. Later compatible flight edits require replacing the APC only. The DCK is a reusable input/display client; a changed client or protocol may still require updating the DCK. Hardware driver/ABI changes may require a new UF2. ABI-1 flight wrappers are intentionally rejected by this runtime.

The full-resolution Fast mesh is the default. Detail uses a denser mesh at the same display resolution. The pattern example is an unrelated native algorithm, with initialized data, persistent BSS and a changing palette. It uses the same runtime and DCK client.

Use the [mainline build guide](accelerator-build.md) to build the firmware, Z80 clients and examples. Build only flight modules with `tools/build_flight_v2.sh QUALITY PREFIX`, then `tools/module_v2.py PREFIX.elf PREFIX.mbp` and `tools/algorithm.py wrap` for the target. `tools/build_module_v2.sh SOURCE PREFIX` builds a simple self-contained module. Programs needing generic math/memory wrappers can link `modules/module_v2_support.c` as the flight build does.

## Entry and services

The [shared service reference](accelerator-services.md) covers the C service
table and the PicoCart mailbox/display services separately. The PUSH compiler
is shared firmware in the mainline proposal; it is not an application module
or a function in `ac_services`.

`firmware/accelerator_v2.h` is the authoritative C contract. Build Cortex-M33 Thumb, FPv5 single precision, softfp calling convention, with `-mword-relocations`. Link at zero using `tools/modules/module_v2.ld`, retaining relocations with `--emit-relocs`. Entry must be named `entry` and reside in `.text.entry`.

The runtime calls `entry(services, call)` with INIT after loading and RUN after each host request. INIT resets state and defines the palette. RUN receives keys, elapsed/period milliseconds, 64 generic input bytes, a 12,288-byte ECM output buffer and 64-byte ULA+ palette. State survives between calls. Return to the runtime after completing a call; do not take over interrupts, USB, bus service or the second core. Modules are trusted native code, without isolation or a watchdog execution budget.

Each palette generation is published with its matching frame. The Z80 client uploads changed palette entries before drawing that frame. Input currently maps bank left/right, pitch up/down and throttle to bits 0–4; the driver API also provides `cp_set_input` for future payloads. Joystick forward pitches down and back pitches up.

## File and memory layout

The existing 32-byte APC1/AMB1 target envelope contains an MBN2 payload. Required capabilities are ECM (1) and native module ABI 2 (128), totaling 129. APC files can additionally bind a DCK fingerprint using the existing envelope field. APV is reserved; no PicoVideo runtime is implemented here.

The MBN2 40-byte little-endian header contains magic, 16-bit ABI=2 and architecture=1; then eight 32-bit fields: initialized image bytes, total RAM bytes, Thumb entry offset, relocation count, image FNV-1a, relocation-table FNV-1a, two zero reserved words. Initialized bytes follow, then sorted unique 32-bit offsets of internal ABS32 words. On activation the runtime validates all lengths/checksums/offsets, clears the RAM allocation, copies the initialized image and adds the allocation base to each listed word. PC-relative branches remain unchanged. Invalid candidates leave the old active allocation intact.

Limits: 16,384 bytes for the complete accelerator file, 212,992 bytes (208 KiB) module RAM. Flight currently takes 10,744 file bytes and 194,144 RAM bytes. The fixed frame and palette buffers are outside this allocation. RAM limits are shared across each target implementation, not an assertion that all future accelerators have identical hardware.

## Storage paths

PicoCart: same-basename DCK/APC loading and replacement from its USB storage. A program may also upload a complete image through the existing chunked mailbox transport. Megabank uses the same execution ABI behind its register transport and an AMB target envelope.

TSPico: the supplied upload-and-run TAP embeds the complete APC or AMB, uploads it, then starts the reusable display client. A separate APC copied alongside an unchanged TAP is **not** opened by filename. Repack the TAP with `tools/algorithm.py pack FILE --target picocart --run --output FILE.tap`. A standalone TSPico disk-file reader remains future work.

## Validation and timing

The ARM instruction emulator loads the actual runtime ELF, validates/relocates the APC through `cp_poll`, calls INIT/RUN from its SRAM allocation, and executes the generic frame publisher. The Z80 emulator executes the generated PUSH transfer and verifies both ECM planes byte-for-byte. No terrain function is called directly by the ARM harness. The separate desktop preview compiles application sources for convenience and is not the execution-cycle timing path.

The same firmware executed both flight and pattern APCs. C tests verify relocation, initialized-data preservation, zero BSS and corrupted-update rejection; Python tests exercise malformed headers and relocation bounds. ROM tests verify cartridge startup, frame copying and H-to-BASIC exit. Hardware testing is still needed for this ABI-2 release. It does not claim 20 fps or eliminate existing visible update tearing.
