# Reusable application memory — runtime v2.3

Integration note: this guide records the original development milestone. For this fork, use [the current build/API guide](accelerator-current.md). Adapter paths are now firmware/romemu; historical build paths and measured results below refer to the source project, not a new certification of this combined build.


The QL's 128 KiB RAM and 48 KiB ROM are allocations belonging to its module,
not permanent machine-wide reservations. The runtime now exposes the unused
tail of the 208 KiB native arena through **ACX MEMORY v1**. A small native
game gets a much larger pool than the QL module does. No extra RAM hardware
or TS2068 HOME-memory access is required for this pool.

## Allocation boundary

The loader reads each validated MBN2 module's total RAM length, covering its
initialized native code/data and BSS. The pool starts at that length rounded
up to 16 bytes and ends at byte 212,992 of the same ARM SRAM arena.

```
208 KiB arena
+-------------------------------+-------------------------------+
| Native image + declared BSS    | MEMORY allocations / free gaps |
+-------------------------------+-------------------------------+
0                 align16(module RAM length)               212992
```

The QL probe declares 201,312 bytes, leaving **11,680 bytes** in its pool.
The native memory probe reserves only its own small code/state; it does not
reserve a QL RAM/ROM pair. Its test allocates two 38,912-byte Williams
framebuffers and 65,536 bytes of game data, **143,360 bytes total**.
These are ARM-local test buffers, not allocated PicoVideo display pages.

The ARM firmware test confirms that the probe's declared footprint is 736
bytes, its available pool is **212,256 bytes**, and **68,896 bytes remain**
after those allocations. It verifies data across repeated calls and module
replacement, then reloads the same workload with fresh handles.

Firmware heap, upload staging, legacy result buffers and stacks remain
separate static reservations. Pool allocation does not use or grow malloc's
heap. Small fixed allocator metadata does consume some additional firmware
SRAM; inspect `build/runtime-build.json` for the exact linked budget.

## Native contract

Query `ACX_MEMORY`, major 1 through the existing extension entry. The table
layout is in `include/accelerator_ext.h`; SYSTEM v1 and native ABI 2 retain
their previous layouts. Unsupported external/system-memory routes are not
advertised. This implementation provides one FAST | MAPPABLE pool, ID 1,
enumerated at index 0. Index 1 returns RANGE.

`pool` reports total/free bytes, the largest allocation currently possible,
16-byte alignment, maximum live allocations (16) and live count. Total
capacity is determined by the active module; it is zero before activation.
Allocations have stable handles and do not move or compact. Sizes are rounded
to 16-byte storage units, although reads/writes may only address the exact
requested length. Alignment requests 1, 2, 4, 8 and 16 are accepted; zero,
non-powers-of-two and larger alignments are rejected explicitly.

Allocate initializes the entire storage block to zero. Free clears it and
returns the gap to the pool. First-fit allocation reuses holes; adjacent
free gaps are naturally available together. A failed allocation changes no
existing block. Sixteen live allocations exhaust metadata even if free bytes
remain; then max-allocation is zero and allocate returns NO_SPACE. Byte-space
exhaustion returns NO_MEMORY. Modules can subdivide a larger allocation for
many small objects instead of using one runtime handle per object.

Modules that require MEMORY use envelope capability 0x200 in addition to
extended-services 0x100 and native ABI-2/ECM flags. The packer option `--memory`
sets these together. The v2.2 capability mask rejects such modules instead of
starting them with a missing service. Modules with optional memory support
can instead query and choose an explicit fallback.

`read` and `write` perform synchronous, overlap-safe checked copies and return
ticket zero. Zero-byte operations at the logical end are allowed. Bounds
checks avoid offset-plus-length overflow. An invalid/stale handle returns
STALE; a nonzero transfer with a null pointer is INVALID.

`map(handle, offset, length, &pointer)` provides direct ARM access for fast
game/emulator code. Mapping is a native-only lease, never a pointer sent to
the Z80 or PicoVideo. One lease per allocation is supported. It can persist
across RUN calls; the module releases it with the exact pointer and handle.
Free while mapped returns BUSY. Mapping requires a nonempty in-range region.
Direct access outside the leased range is a module bug: trusted native code
is not isolated by these checks.

## Activation and failure ownership

A successful module replacement discards all old allocations and leases
before the new module's INIT. New handles do not reuse previously issued
IDs, even when storage addresses repeat. The counter persists through module
switches; exhaustion at u32 wrap refuses new handles until runtime restart.
Old handles fail STALE. Old raw pointers must never be used after replacement.

Starting or staging an upload does not clear the running module's pool.
Rejected checksums, malformed images, overflows and failed companion reads
preserve its allocations and leases. New code/BSS is only installed after
validation. This is replacement ownership, not a promise to recover from
a native module crashing inside INIT.

## Z80 discovery command 20

B107 feature bit 7 advertises this read-only snapshot. It uses normal
request/ACK sequencing and returns 64 bytes at DOCK 8000h. Like command 19,
it rejects an upload, prepared output or active compiled stream, and does
not inherit a previous module-operation error into its own successful reply.

| Offset | Little-endian u32 field, except magic |
|---:|---|
| 0 | `MEM1` |
| 4 | Descriptor version = 1 |
| 8 | Descriptor length = 64 |
| 12 | Pool ID = 1 |
| 16 | Flags = FAST | MAPPABLE (9) |
| 20 | Total pool bytes |
| 24 | Free pool bytes |
| 28 | Largest free contiguous gap |
| 32 | Storage alignment = 16 |
| 36 | Active module's declared RAM bytes |
| 40 | Live allocation count |
| 44 | Mapped allocation count |
| 48–60 | Reserved zero |

Command 19 remains the same descriptor version/length, but its implemented
interface mask now reports 3: SYSTEM bit 0 and MEMORY bit 1. It does not expose
native pointers or grant the Z80 direct access to module RAM. Pool capacity
is useful separately from global maximum module-arena capacity.

## Validation

Native tests cover bounds, alignment, map/unmap, zeroing, freeing/reusing holes,
full-capacity allocations, metadata exhaustion, handle invalidation and
rejected-update retention. ARM firmware tests load the QL and native memory
probes through the real mailbox, verify persistence across calls, switch
modules repeatedly and compare legacy rendering with v2.1.
The allocator tests also pass AddressSanitizer and UndefinedBehaviorSanitizer.

The instruction emulator is not a physical board test. It does not establish
USB endurance or the worst-case interrupt-inclusive stack budget. External
RAM and Z80-mediated system RAM remain future independent pools/routes.
