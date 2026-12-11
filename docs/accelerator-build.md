# Loadable PicoCart accelerator (ABI 2)

The mainline cartridge firmware uses the RP2350 as a coprocessor while the Z80 retains
control of the TS2068. Native ARM applications are loaded from `.apc` files,
paired by name and cartridge hash with their `.dck` clients. The runtime
validates module headers, checksums, memory requirements and relocations,
initializes data/BSS, and provides a versioned service table. Modules are
trusted native code, not sandboxed programs. Only install modules you trust.

The runtime contains no resident terrain renderer. Pattern and Terrain Flight
are examples of changing ARM applications without another firmware flash.
The normal `firmware/romemu` target includes the runtime and display compiler.
The existing release workflow and browser installer build and distribute this
combined firmware. It defaults to no built-in cartridge; ordinary cartridges
do not activate the accelerator mailbox or load native modules.

## Build

Run from the repository root on Linux or WSL. Install Python 3.9+,
Arm GNU Embedded GCC, CMake, native GCC, and Pasmo. Obtain Pico SDK with its
submodules separately. The tested SDK revision is
`a1438dff1d38bd9c65dbd693f0e5db4b9ae91779`.

```sh
export PICO_SDK_PATH=/absolute/path/to/pico-sdk
export PASMO=/absolute/path/to/pasmo
mkdir -p build
bash tools/build_loaders.sh
bash tools/build_picocart_runtime.sh
bash tools/build_examples.sh
bash tests/run.sh
```

`CMAKE` can override the CMake executable. sjasmplus is optional; the upstream
menu binary is included as a fallback. The board header comes from `firmware/boards`. No adjacent Megabank or
TSRun checkout is required for these build and native test commands.

The output `build/picocart-runtime-v2.1.uf2` is for PicoCart only. Install it
through PicoCart's BOOTSEL procedure, then copy a matching pair such as
`build/Pattern Demo.dck` and `build/Pattern Demo.apc` to the PICOCART drive.
Select the DCK through the normal cartridge menu. Keep both files together
when updating an application. The loader rejects missing, mismatched or
malformed companion packages. Existing ordinary cartridges still work.

The generic client uses ECM/ULA+ video; the terrain demo expects a compatible
video implementation. O/P bank, Q/A pitch, Space adds throttle, and H returns
to BASIC. Native TS2068 joystick input is supported. The modules and client
are examples, not replacements for arbitrary existing cartridges.

## Design and further reading

- [ABI-2 execution contract](accelerator-v2.md)
- [Shared ARM, mailbox and PUSH display services](accelerator-services.md)
- [Package format](accelerator-format.md)
- [Writing native modules](writing-accelerator-modules.md)
- [Architecture and hardware coexistence](accelerator-scheme.md)
- [Background article: calculations, PUSH drawing and pipelining](picocart-acceleration-article.md)

The shared display compiler is part of `firmware/romemu`, alongside the
module loader and mailbox adapter. It is available to any accelerator-aware
cartridge, independently of the example modules. It is not a Terrain or VU-3D
renderer. Through mailbox command 11, a client selects two-plane ECM or a
single bitmap, a vertical clip range, and its HOME stack-restoration address.
The runtime compiles its module's frame output when presenting that frame.
There is no separate arbitrary-buffer or general Z80-code compilation API.

The adapter exchanges commands through DOCK memory. It can compile completed
frames into Z80 PUSH instruction streams that execute directly from cartridge
memory and write HOME display RAM. Publishing a replacement waits for the
client's acknowledgement so processing can overlap display transfer.
The ARM does not DMA into HOME RAM.

The longer writeups are reused from the development project. Their `build/`
download paths, VU-3D integration and Megabank workflows describe that separate
workspace; those release archives, proprietary application bytes, emulator
dependencies and Megabank board support are not included here. The commands
above are the supported build path for this PR.

Native sanitizer tests cover relocation/BSS, corrupted-module rejection,
mailbox bounds and display configuration. The PUSH fixture generator and
`test_compiled_transfer.js` are retained for optional Z80 execution checks;
that JS check requires the separately obtained TSRun emulator. After the
native tests generate fixtures, run `TSRUN_PATH=/path/to/TSRun node tests/test_compiled_transfer.js`.
Instruction-model timings in the article are not measured physical frame
rates. Hardware bus timing, display synchronization and sustained throughput
still need upstream confirmation. The author reports successful hardware use;
this PR's reproducible validation is recorded in its description.

Preserve `ACCELERATOR-LICENSE`, `ACCELERATOR-NOTICE.txt` and `firmware/LICENSE`. Original
VU-3D and Timex ROMs are not included or licensed by this contribution.
