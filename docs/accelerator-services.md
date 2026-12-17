# Shared accelerator services

This is the service reference for the ABI-2 / runtime-v2.1 interface used by
the PicoCart mainline firmware proposal. The proposal includes these services
in the normal `firmware/romemu` build; upstream adoption is still proposed.
The separately published v2.1 source snapshot uses `firmware/picocart` for the
same adapter. Check the installed firmware's interface before using extensions.

There are two interfaces: ARM modules call a C service table; Z80 applications
request transport and display services through the DOCK mailbox. The PUSH
compiler is a common firmware service, not part of Terrain or VU-3D and not a
function pointer in the ARM service table.

## Services callable by ARM modules

`firmware/accelerator_v2.h` defines `ac_services` and `ac_call`.
`firmware/coprocessor.c` supplies the implementation. At entry, check both
structures' `abi` and `size` before using their fields. ABI 2 uses Cortex-M33
Thumb code, FPv5 single precision and the softfp calling convention.

| Service | Signature / behavior |
|---|---|
| `micros` | `uint32_t micros(void)`; microsecond clock with 32-bit wrap. Use unsigned subtraction for elapsed intervals. |
| `copy` | `void *copy(void *dst, const void *src, size_t n)`; `memcpy` semantics, so source and destination must not overlap. |
| `fill` | `void *fill(void *dst, int value, size_t n)`; `memset` byte-fill semantics. |
| `compare` | `int compare(const void *a, const void *b, size_t n)`; `memcmp` semantics; use the sign of the result. |
| `sin_f`, `cos_f`, `tan_f` | `float fn(float)`; trigonometry in radians. |
| `exp_f`, `sqrt_f`, `floor_f`, `abs_f`, `ceil_f` | `float fn(float)`; standard single-precision math operations. |
| `min_f`, `max_f` | `float fn(float, float)`; single-precision minimum/maximum. |

Call through the table instead of assuming external libc/libm symbols will
resolve in a module. `modules/module_v2_support.c` supplies example wrappers
for multi-file applications; initialize its `ac_runtime` pointer at entry.
No allocator, filesystem, GPIO, DMA, USB or second-core service is exposed.

The loader validates the packaged module, applies supported relocations,
restores initialized data, clears BSS and invokes `AC_INIT`. Subsequent
`AC_RUN` calls retain module state. `ac_call` supplies 64 input bytes, a
12,288-byte result buffer, 64 palette bytes, keys and timing fields. Input
byte zero is overwritten with runtime keys before RUN; application packets
begin at byte one. Use pointers only within the invocation. Calls must return
promptly; native modules are trusted code without isolation or an execution
timeout. The complete APC is limited to 16 KiB and module image/BSS to 208 KiB;
runtime buffers and stack are separate.

## Z80 mailbox services

The complete address map and upload protocol are in the
[module programming guide](writing-accelerator-modules.md#custom-z80-mailbox-client).
The adapter implementation is `firmware/romemu/coprocessor_cart.c`.

| Command (decimal) | Shared operation |
|---|---|
| `1`, `5`, `2` | Start an upload, append a block, validate/activate the uploaded module. |
| `6` | Cancel an upload session; cannot interrupt a running ARM call. |
| `12` | Copy 1–64 bytes of input from DOCK B180, zero-pad the tail and acknowledge. |
| `13` | Execute a module call without publishing output or changing the live drawing stream. |
| `3` | Execute and immediately publish the result and its palette. |
| `9`, `10` | Compute the next result without replacing live output, then publish it separately. |
| `11` | Configure and enable shared PUSH compilation. |
| `8`, `7` | Enter BASIC standby, or detach the cartridge. |

Write arguments and command first, then commit a fresh request sequence at
B111. Wait with a timeout for the matching acknowledgement at B104 and check
status/error at B102/B103. Permit one outstanding request. Acknowledgement
of command 12 only means input was copied; issue 13, 3 or 9 to process it.

## Shared PUSH display compiler

`firmware/romemu/compiled_frame.inc` compiles the module's result buffer into
executable Z80 instructions. The firmware owns compilation and publication;
the Z80 executes the stream and writes HOME RAM. PicoCart does not DMA into
HOME. Any compatible accelerator application can use this service without
implementing or embedding its own PUSH compiler.

Check B107 bit 2 (`04h`) for compiled-output support. Require bit 4 (`10h`)
before relying on v2.1 input packets and format/clip extensions. Command 11
uses these fields:

| DOCK address | Meaning and accepted values |
|---|---|
| B116/B117 | Little-endian HOME address of the two-byte saved-SP cell; accepted ranges 6000–7FF8 or C000–DFFE. |
| B118 | `0`: two 6,144-byte planes to HOME 4000–57FF and 6000–77FF; `1`: first bitmap plane only. |
| B119 | Inclusive top logical scanline, 0–191. |
| B11A | Exclusive bottom scanline, greater than top and at most 192; zero means 192. |

Pixels use Spectrum bitmap address order, not linear scanline order. Format
0 normally carries bitmap plus ECM attributes; the application is responsible
for selecting the appropriate video mode and interpreting both planes. Format
1 leaves the second plane untouched; it does not generate normal 32×24 colour
attributes. The output format does not set video hardware or upload palettes.

The compiler skips unchanged rows and trims unchanged row edges, rounds
changed spans to byte pairs, reuses loaded register words, and emits PUSH
stores. The first frame after configuration refreshes the selected region.
If the application modifies that display region independently, reissue
command 11 to invalidate the compiler's previous-frame comparison before
publishing the next frame. Clipping preserves application controls outside
the selected rows.

Generated instructions occupy DOCK 0000–3FEF and 8000–AFFF. In compiled mode,
8000–AFFF is code, not a raw frame buffer. Keep the source windows mapped to
DOCK and the destination display, saved-SP cell and return stub visible in
HOME. The saved-SP cell and return stub must not be overwritten by drawing.

Use `host/picocart_client.asm`'s `copy_frame` sequence as the implementation
example. Before entering the stream at DOCK 0000, store the real SP in the
negotiated cell. The generated stream disables interrupts and temporarily
uses SP as the display write pointer. It clobbers BC and HL, restores SP from
the cell, then jumps to HOME at the saved-SP cell's address plus two. Place
the return stub there; restore mapping and the application's interrupt policy
before resuming normal code. It is not a normal subroutine that can simply
be CALLed with arbitrary memory mappings.

Publish the frame's matching palette from B140–B17F before displaying it;
B10F identifies the published palette generation. In raw mode, the output
window instead contains the fixed 12 KiB result. Applications can return
binary data there using an application-defined status/length header, but
there is no arbitrary-buffer PUSH API or negotiated arbitrary result length.

## Preparing and publishing safely

For a serialized client, command 3 computes and publishes before drawing.
For a pipeline, first publish a frame, then:

1. Issue command 9 to compute the next frame while the current stream remains stable.
2. Execute the current drawing stream while computation proceeds.
3. Wait for the command-9 acknowledgement and check its error status.
4. After drawing also finishes, issue command 10 and wait for acknowledgement.
5. Apply the newly published palette and consume the new drawing stream.

Do not publish or upload over instructions still being executed. Do not
replace input owned by a prepared result. This protocol overlaps stages; it
does not synchronize updates to video refresh. Transfer instruction counts
exclude ARM rendering, compilation, contention and physical display timing.

## Guides and reusable AI skill

- [Module programming guide](writing-accelerator-modules.md): C example, packaging and exact mailbox protocol.
- [Mainline build guide](accelerator-build.md): build, installation and verification.
- [TS2068 AI Skill Library](https://github.com/jon0x0/AISkill_TS2068).
- [Accelerator development skill](https://github.com/jon0x0/AISkill_TS2068/blob/main/skills/ts2068-accelerator-development/SKILL.md).

The skill bundles its own programming/service references for portable use.
Check its version against the actual installed firmware. The skill library
and this upstream contribution are maintained separately.
