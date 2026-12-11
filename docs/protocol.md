Current native execution ABI: [accelerator-v2.md](accelerator-v2.md). Firmware now loads the complete flight application from APC/AMB. Resident flight callbacks described below belong to the older ABI-1 implementation.

# Coprocessor protocol v1

Transport-independent operations: discover ABI, begin upload, write module bytes, activate, submit input/time, run one processing call, wait completion, read palette/frame, return to housekeeping. Buffers have a single owner; writes/commands during BUSY are ignored. There is one request and one frame in flight. Reset of the Z80 resets bank registers but does not forcibly abort a running processing routine or erase the module; the next client begins a fresh upload.

## Megabank transport

Select register with `OUT (FDh),register`; transfer through FCh. Original registers 00hâ€“16h keep their stock meanings. FDh reads back the selected register. These extension register numbers are local experimental allocations, not an upstream published standard.

| Register | Read | Write |
|---|---|---|
| 20h | C7h signature | ignored |
| 21h | ABI 1 | ignored |
| 22h | 0 idle, 1 busy, 2 ready, 3 error | 1 begin upload, 2 activate, 3 run, 4 rewind output cursor |
| 23h | error: 0 none, 1 invalid module, 2 upload overflow, 3 no module, 4 native execution unsupported on desktop | ignored |
| 24h | next frame byte, FFh beyond end or unavailable | next upload byte, max 16384 |
| 25h | next palette byte, FFh beyond end or unavailable | ignored |
| 26h/27h | frame length low/high = 12288 | ignored |
| 28hâ€“2Bh | render duration microseconds, little endian; zero while busy | ignored |
| 2Ch | completion sequence low byte; zero while busy | ignored |
| 2Dh | FFh | input bits bank-left/bank-right/pitch-up/pitch-down/throttle in bits 0â€“4 |
| 2Eh | FFh | delta time in milliseconds, clamped to 10â€“255 |

Begin, activate and run publish BUSY immediately; core 0 performs work from `cp_poll`. Poll the expected state before the next operation. Begin clears staged upload/error only; a validated activation atomically replaces the active module and resets flight/scratch. Invalid activation retains the last active module. An overflow must be followed by begin before retry. Activate checks the complete received byte count. Rewind before reading each stream because frame and palette share one cursor. Frame bytes are display file 1 (6144 bytes), then display file 2 (6144 bytes), each in Spectrum bitmap address order. Palette is 64 raw ULA+ GRB bytes.

Core 1 owns I/O and staging; core 0 owns execution. Release/acquire status publication transfers buffer ownership. Core 1 never renders or validates modules in the bus-service path. Errors and timing can only be read meaningfully after completion. Reads do not report a ready palette until a frame is complete.

## Native module format MBNA

| Offset | Size | Value |
|---|---|---|
| 0 | 4 | ASCII MBNA |
| 4 | 1 | ABI 1 |
| 5 | 1 | Architecture 1: ARM Thumb Cortex-M33, integer/soft-float calling convention |
| 6 | 2 | Code byte length, little endian |
| 8 | 4 | FNV-1a 32-bit checksum of code, little endian |
| 12 | 4 | zero reserved bytes |
| 16 | n | freestanding position-independent executable code, entry at offset zero |

FNV starts at 2166136261 and applies `(h XOR byte) * 16777619 modulo 2^32`. It detects accidental corruption; it is not authentication. Runtime capacity includes the 16-byte header. The reusable uploader supports the full 16 KB limit using HOME 8000h–BFFFh for the source. The old bundled flight loader retains its smaller legacy buffer. Target envelopes add 32 bytes within the same 16 KB maximum.

The active image is copied to aligned internal SRAM. A data/instruction barrier precedes a Thumb call. `module_abi.h` is the concrete call contract: callbacks for resident flight step and renderer, frame pointer, 4096 zero-initialized persistent scratch bytes, elapsed milliseconds, keys and quality. The supplied native module chooses to use the resident services; another trusted module can produce its own ECM output in the same frame buffer. Palette selection is currently resident/fixed and not module-defined.

Modules must return, must stay within buffers, must not touch core 1/PIO/DMA/flash/interrupt configuration, and must not retain service pointers across activation. There is no relocation table, dynamic linker, BSS initialization, memory sandbox, execution timeout or fault recovery. A stuck native call stops core-0 housekeeping; the independent bank core continues unless the module corrupts it. This is trusted experimental code. General ELF/UF2 applications cannot be uploaded as modules.

## Reference image MBP1

Nine bytes: `4d 42 50 31 10 20 qq 30 ff`, where qq is 1 (128Ã—96) or 2 (64Ã—48). These select step, sampling quality, render, return. This intentionally bounded reference form is implemented directly by the runtime. It is useful for the desktop emulator and isolating ARM loader faults; it is not a general-purpose bytecode VM.

## Evolution

Keep command semantics and call arguments independent of transport. Add negotiated capabilities, sequence IDs, cancellation, explicit pixel format, module-defined palettes and bounded work quanta before standardizing ABI 2. Native and reference module support are separate from firmware updates: a controller UF2 still installs via USB, whereas MBP images travel through TSPico/TS2068.

## Target-specific files and reusable loading

Current accelerator files use `.apc`, `.amb` and reserved `.apv` families; see [accelerator-format.md](accelerator-format.md). The controller checks target, capability requirements and envelope checksum before activating a payload. The general `.amb` uploader streams the full file. Legacy raw `.mbp` uploads remain accepted. PicoCart has an additional mapped-memory transport and paired `.dck`/`.apc` storage workflow, described in [accelerators.md](accelerator-build.md).
