# Generic STORAGE and module-owned PUSH: experimental runtime v2.7

Integration note: this guide records the original development milestone. For this fork, use [the current build/API guide](accelerator-current.md). Adapter paths are now firmware/romemu; historical build paths and measured results below refer to the source project, not a new certification of this combined build.


Implemented optional native tables are in include/accelerator_io.h. They extend
ABI-2's existing query function without changing the 64-byte legacy service
prefix, the 48-byte call descriptor, or legacy mailbox command meanings. Build
option EXPERIMENTAL_IO_PUSH defaults OFF. This package enables it alongside the
existing AJCPU and general-presentation options.

## STORAGE v1

Query ACX_STORAGE (4), major 1. Check returned bytes, table version and table size
before use. The table has limits, claim/release, list/stat, open, read/write,
flush and close. It contains no emulator name, image extension, device registers
or disk format parser. Directory roots such as /QL and /C64 are module policy.

Limits in this implementation: one logical open file, 512 bytes per read/write,
95 path characters plus NUL, and 256 directory records per listing. Files are
opened by name and offset; no disk image is copied into PicoCart SRAM. A module
can cache sectors or close/reopen files when switching multiple virtual drives.
The underlying volume is PicoCart's existing flash FAT filesystem, not extra RAM
or an unlimited disk. Handle all errors and short byte counts.

Claim with READ, optionally WRITE. A lease succeeds only when USB is disconnected
or the PC has ejected the volume. While held, USB MSC readiness, reads, writes
and reload requests are refused; background loader rescans and companion-file
staging are deferred. Services run synchronously on core 0. They do not call
TinyUSB or re-enter the loader. Version2.7/2.8 closed/unmounted FatFs after each
call. Version2.9 retains the mounted volume and physical FIL while a lease owns
it, so sequential reads retain the FAT position and sector cache. LIST/STAT
close the physical FIL temporarily to reuse the FIL/DIR workspace; the logical
handle remains valid and reopens lazily. A filesystem mount epoch detects
loader remounts and prevents reuse of an invalidated native object. The shared
workspace still reuses the loader's existing FATFS allocation.

Release or module replacement flushes the flash cache, drops the logical file,
invalidates lease/file handles and releases USB exclusion. Handles use monotonically
changing IDs. The PC may need to reload/remount an ejected volume. Native leases
do not silently take ownership away from a mounted PC filesystem. Legacy demos
never claim storage and retain their USB/update behaviour.

LIST uses a zero-initialized cursor, skips dot/hidden/system entries, and returns
ACX_END at end or ACX_RANGE at the record/name limit. STAT reports byte size and
DIRECTORY. The char path encoding is the configured FatFs backend encoding;
portable applications should use ASCII. Absolute or relative volume paths work;
colon, backslash, wildcard and . or .. traversal components are rejected. This
is a trusted native module API, not a security sandbox.

OPEN requires READ and optionally WRITE. CREATE requires WRITE and creates a
new file exclusively; it never truncates an existing file. There is no directory
creation, rename, delete or truncate service in this first table. Create directories
on the PC. READ at EOF returns OK with done=0; offsets beyond EOF are RANGE.
WRITE can overwrite or append at EOF, but cannot create holes. Version2.9 writes
synchronize the FatFs file and flush the flash cache before returning; earlier
versions closed it. Partial disk-full writes
report NO_SPACE with their actual count. FLUSH is explicit; CLOSE is also durable.
Calls are byte-bounded, not hard real-time, and flash writes can be much slower
than reads. Emulator adapters must schedule and cache I/O accordingly.

QL microdrive, QLWA, floppy, C64 drive and NES mapper semantics belong to emulator
modules/libraries. This release supplies storage primitives and tested examples;
it does not add a QL media browser or guest disk controller. A QL disk adapter is
the next layer, rather than QL code inside the firmware.

## Module-owned PUSH v1

Query experimental private ID 0x50555348 (ACX_MODULE_PUSH), major 1. Its table
provides limits, submit and status. A module compiles its own Z80 instructions
and submits an immutable buffer in its arena. The runtime does not call a resident
compiler on this route. Jobs can link video/push_presenter.c as a library, or
provide another compiler with different packing, register reuse or transfer logic.
Those compiler changes require an APC replacement, not another UF2, provided the
installed transport capabilities suffice.

Maximum submitted code is 16368 bytes, mapped at DOCK 0000..3FEF. Submit is valid
only during AC_RUN, with no other native batch or legacy compiled mode active.
The buffer must lie in the module arena and stay unchanged until ACK or abort.
The saved-SP word must be in HOME C000..DFFE. Require DI first and this exact
seven-byte tail: LD SP,(saved_sp); JP saved_sp+2. These envelope/range checks do
not validate the body: arbitrary native modules and their generated Z80 code
are trusted. There is no sandbox or inferred write/cycle budget for custom code.

Legacy command 11, including its HOME 6000-range return addresses and clipping,
continues to use the resident compiler. New submission is explicitly separate;
old raw frames are never guessed to be executable streams.

### Mailbox transport

1. Submit native input with command 12, invoke the module with unpublished RUN
   command 13. It compiles a batch and calls submit; the native status becomes
   pending and no further module invocation is allowed yet.
2. Command 26 copies that immutable batch to DOCK 0000 and publishes MP01 at B130.
3. Save the Z80 SP in the agreed HOME word, map HSR 33, jump 0000. Generated code
   restores SP and jumps into the HOME return trampoline before unmapping DOCK.
4. Copy the four-byte token at B136..B139 to B116..B119 and send command 27.
5. Only after ACK may the module reuse its code buffer and compute another batch.

MP01 byte 4 is 2 for a published batch, 0 after ACK/abort; byte 5 is version 1.
The token is LE32 at offset 6, code length LE16 at 10, and offsets 12..15 are
reserved zero. Native palette/metadata is latched to B140..B17F on publication.
Command 26 can republish the same immutable batch without advancing. A stale
ACK returns error 6. Command 28 aborts and releases the batch. Other commands
are rejected with busy error 7 while a batch is pending/published. Status reports
the pending token plus last completed and aborted tokens, so modules can decide
whether to commit their own dirty history. Activation resets ownership and makes
previous pointers/tokens inapplicable. The host's normal request sequence remains
required; do not treat a delayed packet as a new batch.

See video/module_presenter_client.inc for the shared host runner. Transport and
return coordination are generic; emulator render packets belong only to their
clients. Code bytes cap upload size, not execution time. A job must ensure its
code terminates, preserves its return word and writes only intended destinations.

## QL example

QLMP is one auto-selecting four-mode cartridge. Its APC links the compiler and
owns a 12288-byte acknowledged bitmap history plus a 4096-byte code buffer. It
compiles pages with a 2048-write-byte budget and register reuse; static images
emit just the return stream. Attributes remain a separate native render request.
Guest RAM/frame data stays stable while the display generation is drawn.

Application operations 19/20/21 start compilation, request another page and commit
the acknowledged generation. They are QL adapter details, not firmware opcodes.
History is copied only after the final page is ACKed. The current QL client completes
its generation before polling input; it does not offer a mid-generation cancel UI.
Other clients must handle status.aborted_token and invalidate their own history.
The fixed Fit scaler, auto selection and manual controls are retained. Mode 9
continues to use its pixel-port adapter rather than the HOME PUSH compiler.

QLMP memory: 209088 / 212992 arena bytes (3904 free), APC 6900 bytes. The firmware
reuses the existing legacy shadow; no second firmware framebuffer is allocated.
Firmware flash image is 262296 bytes, safely below its 512 KiB partition. Main
SRAM ends at 0x2007f398, leaving 3176 bytes; the two 2 KiB stacks remain separately
reserved in scratch banks. This is still a constrained platform, so limits are
reported explicitly.

## Compatibility evidence

The original Terrain Flight Demo, VU-3D and Fireplace Sim APCs were run on v2.1
and v2.7 with their legacy compiler configurations. All generated streams in the
21 tested frames match byte for byte. The actual Z80 engine executes them and
checks pixels, clipped/chrome regions and restored SP, including VU-3D's old
HOME 6661 return word. Original DCK/APC hashes are recorded. These are stream and
pixel tests, not a complete run through every original application's UI.

The earlier runtime suite also passes Pattern, Terrain/Detail, Fire, VU-3D,
SYSTEM/MEMORY, module replacement and old compiled-stream checks. MEMTEST/RSCHECK
pass. One new QLMP binary boots/types PRINT 2+2 under all three display profiles,
and the mode-switching run verifies its actual guest image through mode 9 ports.
Native STORAGE tests use actual FatFs against a memory-backed FAT12 volume,
cover create/append/remount and run under address/undefined-behaviour sanitizers.
The actual ARM firmware reads the flash-backed FAT12 fixture and tests storage
and submitted-code ownership. Physical flash write durability, USB-host interaction
and sustained performance still need board tests. They are not inferred from the
memory-backed native write test. Missing services on v2.6 return unsupported and
legacy modules continue running.
