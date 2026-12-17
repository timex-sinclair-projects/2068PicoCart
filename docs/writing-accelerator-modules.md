# Writing PicoCart accelerator modules

This guide targets the published PicoCart runtime v2.1, native ABI 2 and transport ABI 1. Download the source archive and firmware from the [accelerator demos page](https://jon0x0.github.io/ts2068/accelerator/picocart/). Read the [source/build guide](picocart-source-build.md) for toolchain setup. The authoritative interfaces are `firmware/accelerator_v2.h` and `firmware/romemu/coprocessor_cart.c`; the format validator is `firmware/module_v2_format.h`.

**ABI** stands for **Application Binary Interface**. **ABI 2** is version 2 of the binary contract between a compiled ARM module and the firmware: loading, entry calls, input/output buffers and runtime services. It is separate from the firmware release, board hardware version and mailbox transport version. Compared with the earlier ABI 1, it supports self-contained application modules with initialized data and persistent state, without requiring application-specific renderer routines in firmware.

## How the accelerator interface works

Think of the accelerator as a worker called by your Z80 application. The application sends a request, the ARM module calculates a result, and the application collects it. The normal PicoCart menu and cartridge-loading functions remain available in the firmware.

1. **Load the two parts.** Select the Z80 DCK from the PicoCart menu. Its matching APC supplies the ARM module. The firmware checks and loads that module; it is separate from the firmware UF2.
2. **Supply input.** The Z80 writes controls or an application-defined packet into a small DOCK memory mailbox. For example, a modeller can upload geometry once and then send only camera changes.
3. **Request work.** The Z80 writes a command and a new request number. The firmware calls the ARM module's RUN entry. The Z80 can wait or do work that does not touch buffers owned by the accelerator.
4. **Acknowledge completion.** The firmware publishes status and the matching request number after the work completes. The host checks both before consuming the result. The request number prevents an old result being mistaken for a new one.
5. **Collect or display the result.** In raw mode the Z80 reads returned bytes from the transfer window. In compiled image mode the firmware turns the result into optimized Z80 PUSH instructions in cartridge memory; the Z80 executes them directly to draw into HOME display RAM.

There are two programming interfaces. **The Z80-to-firmware interface** is the mailbox and its commands. **The firmware-to-module interface** is the native C entry function and service table. A module normally needs only the second interface when using the supplied graphics client. A new Z80 application needs both, plus an agreed meaning for its input and output bytes.

The transfer window is a selected region of cartridge memory, not memory that the ARM can use to write directly into the TS2068. PicoCart serves the data or instructions when the Z80 reads them. The Z80 still performs the HOME display writes. Module RAM and persistent state are private to the ARM runtime and are not automatically mapped into cartridge space.

For animation, a prepare command lets the ARM render the next frame while the Z80 draws the current stable stream. The host requests publication only after drawing finishes. This buffer-ownership rule is what makes pipelining safe. Each native call must also return control to the firmware: cooperative execution does not permit a module to take over the board indefinitely.

The sections below turn this request/result model into a working module and then document the exact fields and commands for custom clients.

## Choose the host client

See [shared accelerator services](accelerator-services.md) for the complete
C service inventory, display formats, PUSH configuration and publication
ownership. The firmware's display compiler is reusable across applications;
modules supply frame data rather than embedding their own compiler. The
[TS2068 skill library](https://github.com/jon0x0/AISkill_TS2068) includes a
portable [accelerator development skill](https://github.com/jon0x0/AISkill_TS2068/blob/main/skills/ts2068-accelerator-development/SKILL.md)
with bundled programming and service references.

For a graphics module, start with the reusable Terrain/Pattern client. It handles keys, joystick, requests, palette updates, display copying and exit. Your module only needs to produce the expected ECM image and palette.

For a custom application, supply your own Z80 bridge. It can send application packets and use the output buffer for binary results, or request the generic firmware to compile an image into Z80 PUSH code. The native module returns bytes in a buffer; it does not itself gain a pointer into the live cartridge image. The adapter publishes those bytes or generates the executable stream. Arbitrary module-generated executable output would require a matching adapter/client contract; it is not a separate existing mailbox command.

## Native entry and lifetime

```c
#include "accelerator_v2.h"

static unsigned phase;  /* BSS: cleared on activation, persists across RUN */

__attribute__((section(".text.entry")))
void entry(const ac_services *api, ac_call *c) {
    if (api->abi != AC_ABI || c->abi != AC_ABI ||
        api->size < sizeof(*api) || c->size < sizeof(*c)) return;
    if (c->frame_bytes < 12288 || c->palette_bytes < 64) return;
    if (c->event == AC_INIT) {
        phase = 0;
        for (unsigned i = 0; i < 64; ++i) c->palette[i] = 0;
        c->palette[7] = 255; /* white, palette bank zero */
        return;
    }
    if (c->event != AC_RUN) return;
    ++phase;
    for (unsigned y = 0; y < 192; ++y) {
        for (unsigned x = 0; x < 32; ++x) {
            unsigned at = ((y & 192) << 5) | ((y & 7) << 8) |
                          ((y & 56) << 2) | x;
            c->frame[at] = (uint8_t)(phase + x + y);
            c->frame[6144 + at] = 7; /* white ink, black paper */
        }
    }
}
```

The loader validates and relocates the image into internal SRAM, restores initialized data, clears BSS and calls `entry(api, call)` with `AC_INIT`. Each request then invokes `AC_RUN`. Activation resets state; ordinary calls retain it. There is one active module per board. Do not assume frame contents on INIT or leave required output uninitialized on RUN. Palette contents persist and changed palettes are published with their corresponding frames.

This example requires compatible ECM/ULA+ display support when used with the standard graphics client. It is not a normal-display fallback implementation.

## Call fields

| Field | Meaning in the current runtime |
|---|---|
| `abi`, `size`, `event` | Contract version, structure bytes, `AC_INIT=1` or `AC_RUN=2` |
| `frame`, `frame_bytes` | Writable output, currently 12,288 bytes |
| `palette`, `palette_bytes` | Writable ULA+ GRB palette, currently 64 bytes |
| `dt_ms` | Integration timestep; ordinary register writes clamp it to at least 10 ms; compiled PicoCart frame requests derive and clamp it to 10–240 ms |
| `period_ms` | Measured request period in compiled PicoCart mode, zero for its first frame; not universally populated on every backend |
| `input`, `input_bytes` | Read-only 64-byte application input; packet writes zero-pad the unused tail |
| `keys` | Bits 0–4: bank left, bank right, pitch up, pitch down, throttle; runtime also overwrites `input[0]` with this byte before RUN |
| `quality` | Currently passed as 1 by the shared runtime; build application quality into the module or use your own packet |
| `reserved` | Reserved; do not use |

`ac_services` supplies `micros`, `copy`, `fill`, `compare`, and single-precision `sin_f`, `cos_f`, `tan_f`, `exp_f`, `sqrt_f`, `floor_f`, `abs_f`, `min_f`, `max_f`, `ceil_f`. Call these through the table; the small single-file builder does not link libc or libm. `modules/module_v2_support.c` shows wrappers for multi-file applications; initialize its `ac_runtime` pointer from the current API before invoking those wrappers. `tools/build_flight_v2.sh` is a multi-file link example.

Use globals/static arrays for persistent state. Keep call/buffer pointers scoped to their invocation and do not use them asynchronously. There is no allocator service. Module image plus BSS is limited to 208 KiB, separate from the runtime output buffers; stack is additional runtime memory and needs a conservative budget. Inspect the generated `.su` reports, avoid recursion and unbounded local arrays, and verify the entire call path.

## Frame encoding

The first 6,144 bytes are bitmap bits; the next 6,144 are ECM attributes. Both use Spectrum bitmap address order, with byte offset `((y & 192) << 5) | ((y & 7) << 8) | ((y & 56) << 2) | x`, where `x` is a byte column 0–31. Each attribute byte describes the corresponding eight-pixel row cell. Ink occupies bits 0–2, paper bits 3–5, and the upper two bits select one of four eight-colour palette banks. Each cell therefore has two endpoints, not eight independent per-pixel colours. The 64 palette bytes use ULA+ GRB encoding.

Custom binary results can occupy this buffer with a length/status header defined by your application. Keep the stock frame length; the current interface does not negotiate arbitrary result lengths or pixel formats. Command 13 executes without publishing results into DOCK, useful for model-upload packets; use 3 or 9/10 when you need published output.

## Build and install

Save the C example as `modules/my_accel.c`, then from the extracted source root in Linux/WSL:

```sh
mkdir -p build
bash tools/build_module_v2.sh modules/my_accel.c build/my-accel
python3 tools/algorithm.py bundle build/my-accel.apc --output "build/My Accelerator"
```

The builder targets Cortex-M33 Thumb, FPv5 single precision, softfp calling convention, uses `-mword-relocations`, links at zero with `tools/modules/module_v2.ld`, and retains relocations. `tools/module_v2.py` turns the ELF into MBN2; `tools/algorithm.py` adds the target envelope with capability mask 129 (ECM interface + native ABI 2). Do not upload ELF or UF2 as a module. The complete APC, headers and relocations included, must fit 16,384 bytes. Unsupported external symbols/relocations must be resolved, not stripped to hide them.

Copy `My Accelerator.dck` and `My Accelerator.apc` together to PICOCART and choose the DCK. The bundler binds the APC to the cartridge fingerprint. Compatible module-only revisions can replace the bound APC; bind the new build to the same client again. A changed client needs its matching pair. With matching runtime already installed, this does not require a UF2 update.

For an embedded upload-and-run tape:

```sh
python3 tools/algorithm.py pack build/my-accel.apc --target picocart --run --output build/my-accel.tap
```

This uses the builder's unbound APC, not a companion bound to a different cartridge. Select a compatible accelerator cartridge before using the tape. Repack the TAP after changing the module; it does not open an adjacent APC by filename.

## Custom Z80 mailbox client

Reuse `host/picocart_client.asm` or the VU-3D bridge before writing a new bootstrap. The standard bundle expects chunks 4/5 and an `MBPC` declaration at DOCK B1F0. Keep code and stack in visible HOME RAM while mapping DOCK; never hide the executing code, stack or HOME display destination. The initial `MBSTART!` handshake at B1F8 enables the protocol and writable upload window.

| DOCK address | Use |
|---|---|
| B100/B101 | Signature C7h / transport ABI 1 |
| B102/B103 | Status: idle 0, busy 1, ready 2, error 3 / error byte |
| B104/B105 | Acknowledged request sequence / module generation |
| B107 | Features; require bit 4 for v2.1 packet/clipped-output extensions |
| B108–B10B | Completed native RUN time, microseconds, little endian |
| B10F | Palette generation associated with published output |
| B110/B111 | Command / request sequence, committed last |
| B112/B113 | Keys / timestep |
| B114/B115 | Upload-block or input-packet byte length |
| B140–B17F | Published palette |
| B180–B1BF | Input-packet staging area |
| 8000–AFFF | Raw output window, or upload staging; not raw image data when compiled mode is active |

Write arguments, then command, then a fresh sequence byte to B111. Wait with a timeout for B104 to match that sequence; only then inspect status/error or consume output. Keep one request outstanding and check errors after every acknowledgement. Sequence bytes wrap; reusing the last sequence does not issue another command. Do not change buffers still owned by the firmware.

| Command (decimal) | Operation |
|---|---|
| 1 / 5 / 2 | Begin upload / append staged block / validate and activate; length 1–12,288 for each block, complete image at most 16 KiB |
| 6 | Cancel upload session; does not provide cancellation of a running native routine |
| 3 | Run and publish output immediately |
| 9 / 10 | Prepare next frame without changing live DOCK output / publish prepared output |
| 11 | Enable compiled PUSH with validated return/clip configuration |
| 12 | Copy 1–64 input bytes from B180, zero-pad and acknowledge; rejected while a prepared frame owns input |
| 13 | Run without publishing output, useful for application packets |
| 8 / 7 | BASIC standby / detach cartridge until power cycle |

For application packets, reserve byte zero for keys and define opcodes/payload from byte one. Command 12 only copies input: follow with 13 to process an upload packet or 3/9 to render. VU-3D defines its own model-upload/render messages in `modules/vu3d_accel.c`; those messages are not a generic firmware API.

For PUSH, command 11 takes a saved-SP cell at B116/B117, format at B118 (0 two-plane ECM, 1 bitmap only), and inclusive top/exclusive bottom scanline at B119/B11A (bottom zero means 192). Valid saved-SP addresses are HOME 6000–7FF8 or C000–DFFE. Place the HOME return stub immediately after the two-byte saved-SP cell. Generated code restores SP from that cell and jumps to the stub. Code starts at DOCK 0000, can cross to 8000, and occupies 0000–3FEF and 8000–AFFF; use the existing client's mapping/interrupt/stack sequence rather than assuming a plain callable subroutine. Negotiate before execution; compiled output is executable code, not the raw ECM buffer.

For pipelining: after the first publish, request 9, draw the current stable stream while the ARM computes, wait for acknowledgement, then request 10 only after drawing completes. Do not overwrite or republish instructions the Z80 is still executing. Upload the matching palette before displaying its frame. This overlaps stages but does not synchronize to video refresh.

## Cooperative execution and validation

Modules must return promptly and stay within their buffers. Do not reconfigure interrupts, USB, GPIO, PIO, DMA, flash, the second core or bus service. There is no sandbox, native execution timeout or fault recovery; checksum validation is not authentication. Break long algorithms into bounded requests and retain progress in BSS. The runtime cannot service core-0 housekeeping while your entry is running.

Start by building and running Pattern, then your module. Check initialization, repeated calls, palette updates, malformed requests, packet bounds and exit/re-entry. Run `tests/run.sh` for native loader, mailbox and compiler checks, then `tests/test_compiled_transfer.js` with the separate TSRun dependency for actual generated Z80 output. The development workspace additionally has `tests/test_loadable_runtime.py` for actual ARM activation/module switching; that external emulator environment is not bundled in this contribution. A desktop C preview alone does not establish ARM correctness or board timing. Measure physical bus reliability and sustained USB responsiveness before claiming hardware support or a frame rate.

Megabank can execute the same compatible MBN2 payload inside an AMB wrapper, but its present register adapter does not expose PicoCart command 12/13 packets or mapped PUSH execution. APV remains reserved. Port both the host protocol and required adapter features when changing boards; do not simply rename files.
