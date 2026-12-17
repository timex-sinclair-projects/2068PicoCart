# Generic presenter mailbox v1: experimental firmware v2.6

Integration note: this guide records the original development milestone. For this fork, use [the current build/API guide](accelerator-current.md). Adapter paths are now firmware/romemu; historical build paths and measured results below refer to the source project, not a new certification of this combined build.


This is a working optional mailbox endpoint (`EXPERIMENTAL_GENERAL_PRESENTER`),
not a public ACX VIDEO table or an allocation of new native service IDs. Probe
before use. All multi-byte wire fields are little-endian. Native ABI-2 frame,
input and palette sizes are unchanged. Existing commands 1..20 retain their
meanings. Normal PicoCart menu/USB/bus handling remains in the firmware.

## Commands and ownership

Use the existing sequence/ack/error handshake at B110/B111/B104/B103.

| Command | Meaning |
|---|---|
| 21 | Probe; returns GPC1 capability metadata at B130 |
| 22 | Validate and copy the 80-byte configuration at B200 |
| 23 | Begin presentation of the frame prepared by existing command 9 |
| 24 | Acknowledge execution of this batch, compile next or finish |
| 25 | Abort, release the prepared frame and invalidate dirty history |

Normal flow: configure, submit native input with command 12, compute with command
9, begin with 23, execute generated code, ACK with 24, repeat execution/ACK until
IDLE. Do not execute an IDLE response. Batches are independent code pages starting
at DOCK 0000. Uploading descriptors does not itself select a hardware video mode.

While active, every command except 24/25 fails with mailbox error 7. This protects
the immutable native frame, descriptor and generated code. Stale generation/page
ACKs fail with error 6 and do not advance. Abort is valid even after some writes;
it cannot undo a partially updated visible display, so the next cached frame is
forced full. Protocol errors leave the current page available for a correct ACK
or abort. Do not retry an unknown command with a new ACK token automatically.

Command 22 is rejected during a prepared/active frame or host module upload.
An invalid descriptor returns error 6 and leaves the generic configuration invalid.
No compiler memory writes occur for invalid descriptors. Command 23 requires a
configured endpoint and a successfully prepared frame. Final ACK releases the
frame; it does not advance the guest CPU. Native output buffers cannot be reused
for another RUN while a presentation is active. A cooperative host can poll local
input between pages and deliver it when the generation finishes.

## Probe metadata

At B130: ASCII GPC1, byte 4 version=1, byte 5 max planes=4. LE16 fields at
6/8/10/12 are source bytes=12288, maximum code bytes=16368, maximum rows=256,
and supported layout bitmask=3 (linear and TS bitmap). Bytes 14..15 are zero.
A successful probe alone does not guarantee a particular PicoVideo mode.

## Configuration at B200: 80 bytes

| Offset | Bytes | Meaning |
|---|---:|---|
| 0 | 4 | ASCII PPD1 |
| 4 | 1 | Version 1 |
| 5 | 1 | Plane count 1..4 |
| 6 | 1 | Flags: bit 0 force refresh; bit 1 retain acknowledged history |
| 7 | 1 | Zero |
| 8 | 2 | Saved-SP HOME address C000..DFFE; resume at address+2 |
| 10 | 2 | Code capacity 16..16368 |
| 12 | 2 | Write-byte budget: zero unlimited, otherwise at least 2 |
| 14 | 2 | Zero |
| 16 | 64 | Four 16-byte plane records; unused records should be zero |

Each plane record contains six LE16 fields at offsets 0..11: source offset,
row count, row bytes, source stride, destination base, destination stride.
Byte 12 is layout (0 linear, 1 TS bitmap); byte 13 and LE16 at 14 are zero.
Every referenced source byte must fit inside the 12288-byte native frame.
Rows must be 1..256 (TS bitmap at most 192); source stride is at least row bytes.
Destinations must stay wholly in HOME 4000..7FFF. Linear destination stride must
be at least row bytes. TS layout allows at most 32 bytes per row and maps y to
`((y&192)*32)+((y&7)*256)+((y&56)*4)`; destination stride is ignored.
Overlapping destination rows/planes are rejected. Multiple planes may read the
same source bytes. A new configuration does not allocate a full frame.

For QL's already TS-ordered native frame, use two *linear* 192x32-byte planes,
source offsets 0/6144, destination bases 4000/6000, stride 32. For logical linear
mono rows needing TS interleaving, select TS bitmap layout. Attribute planes are
ordinary linear data, e.g. 24x32 bytes to 5800/7800. C64 INDEX4 staging can use
160-byte rows, with its own source stride and bounded strip height. These are
converted bytes, not guest-machine display register contents.

## Batch metadata and execution

B130 now contains ASCII GP01. Byte 4: IDLE=0, MORE=1, LAST=2; byte 5 version=1.
LE16 fields at 6/8/10/12 are generation, page, generated code bytes and bytes
written. Bytes 14..15 are zero. IDLE reports zero code/written bytes. Palette
metadata B140..B17F and its generation are latched from the prepared native frame
at BEGIN; device-specific palette installation is the host adapter's job.

Before command 24, copy generation B136..B137 to B116..B117 and page B138..B139
to B118..B119. The final LAST page also requires an ACK. Without it, history is
not committed and the frame stays locked. Generations/pages are 16-bit session
counters, not persistent globally unique IDs. The existing request sequence is
still required. A client must not retain tokens across resets or arbitrary wraps.

See video/presenter_client.inc for the shared HOME runner. Save SP before each
jump, map DOCK chunks 0/1 and 4/5 with HSR 33, then jump 0000. Generated code keeps
interrupts disabled, writes only the validated HOME window, restores SP and jumps
to saved-SP-address+2. That HOME trampoline unmaps DOCK with HSR 30 and returns.
A/BC/HL/flags are clobbered. Never execute a partially received code page.

## Dirty history and limits

The existing 12288-byte firmware shadow is reused, without a second framebuffer.
Only a successfully ACKed cached generation updates it. Exact configuration
changes or abort invalidate its use; every 64th cached generation forces refresh.
Only one cached configuration is retained. Non-cached uploads preserve that history
when their destination envelopes are disjoint, allowing separate attributes.
Overlapping non-cached uploads invalidate it conservatively. Legacy publication,
new handshake and module upload/reset also invalidate history. After external
writes to HOME video, request a forced refresh or abort before trusting history.

The current host/cache compares complete words and emits changed words. Odd row
edges use byte stores. There is no framebuffer allocation, scaling, colour
quantization, palette-port writing, page flip or raster-event execution in this
endpoint. Pixels can already contain the result of those guest effects. Batch
budgets cap code bytes and bytes written, not elapsed wall time. All batches write
the currently visible HOME memory; tear-free output is not promised.

Larger or different hardware framebuffers require a verified adapter that consumes
staged strips or another advertised route. Williams INDEX4 canvases are 38912
bytes and 512x192 byte-colour is 98304 bytes; neither fits in the native legacy
frame buffer or HOME window in full. This endpoint does not invent their bank,
port or palette register interface. Existing mode support remains unchanged.
