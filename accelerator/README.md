# Loadable PicoCart accelerator (ABI 2)

This optional firmware uses the RP2350 as a coprocessor while the Z80 retains
control of the TS2068. Native ARM applications are loaded from `.apc` files,
paired by name and cartridge hash with their `.dck` clients. The runtime
validates module headers, checksums, memory requirements and relocations,
initializes data/BSS, and provides a versioned service table. Modules are
trusted native code, not sandboxed programs. Only install modules you trust.

The runtime contains no resident terrain renderer. Pattern and Terrain Flight
are examples of changing ARM applications without another firmware flash.
The optional target is separate from `../firmware/romemu`; stock releases,
hardware files and the browser installer are unaffected.

## Build

Run from this `accelerator/` directory on Linux or WSL. Install Python 3.9+,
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
menu binary is included as a fallback. The board header comes from the
repository's existing `firmware/boards` directory. No adjacent Megabank or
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

- [ABI-2 execution contract](docs/accelerator-v2.md)
- [Package format](docs/accelerator-format.md)
- [Writing native modules](docs/writing-accelerator-modules.md)
- [Architecture and hardware coexistence](docs/accelerator-scheme.md)
- [Background article: calculations, PUSH drawing and pipelining](docs/picocart-acceleration-article.md)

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

Preserve `LICENSE`, `NOTICE.txt` and `firmware/picocart/LICENSE`. Original
VU-3D and Timex ROMs are not included or licensed by this contribution.
