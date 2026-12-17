# Accelerator envelope v1 and PicoCart transport

All numbers are little endian. The complete file, including both headers, is at most 16,384 bytes. The payload is a validated ABI-1 MBNA native routine or a nine-byte MBP1 reference routine.

| Offset | Bytes | Meaning |
|---|---|---|
| 0 | 4 | `APC1` (PicoCart), `AMB1` (Megabank), `APV1` (future PicoVideo) |
| 4 | 2 | Container version = 1 |
| 6 | 2 | Header bytes = 32 |
| 8 | 4 | Required capability mask |
| 12 | 4 | Payload byte count |
| 16 | 4 | FNV-1a checksum of the payload |
| 20 | 4 | Optional associated DCK image fingerprint, APC only; 0 means unbound |
| 24 | 8 | Reserved, zero |
| 32 | n | MBNA/MBP1 payload |

Capabilities: bit 0 ECM frame interface, bit 1 resident flight/terrain services, bit 2 PicoCart DOCK RAM window, bit 3 Megabank banked RAM hardware, bit 4 future PicoVideo direct display, bit 5 resident triangle-mesh renderer, bit 6 PicoCart compiled-PUSH transport. Current PicoCart source accepts 0,1,2,5,6 (103); current Megabank source accepts 0,1,3,5 (43). Installed firmware must actually implement each requested capability; older UF2s do not gain services merely because these source definitions changed. `.apv` remains reserved.

FNV-1a starts at 2166136261; for each byte apply `(hash XOR byte) * 16777619` modulo 2^32. For a DCK fingerprint, reconstruct the stock loader's complete 64 KB image (unpopulated bytes FFh), then hash all 65,536 bytes followed by the chunk-present mask (30h) and original RAM mask (20h). Firmware captures this identity before the running client changes memory. Support files created by `bundle` include the fingerprint; generic upload packages may be unbound. This is corruption/compatibility checking, not authentication or a native-code sandbox.

## PicoCart v1 memory contract

Chunk 4 starts as ROM so startup probes cannot overwrite the AROS bootstrap. Chunk 5 is RAM. A live handshake enables writes to both chunks after the bootstrap has moved to HOME RAM. The stock core-1 read path still serves `image[address]` directly; it does not call the renderer, file parser or coprocessor register functions.

| Address | Ownership / meaning |
|---|---|
| 8000h–AFFFh | Stable 12,288-byte frame, or upload-block scratch when uploading |
| B100h | C7h signature |
| B101h | Transport ABI 1 |
| B102h | Status: idle 0, busy 1, frame ready 2, error 3 |
| B103h | Error: shared runtime codes, 6 bad command/block, 7 upload session active, 8 no companion for this cart, 9 companion binding mismatch |
| B104h | Last completed request sequence (written last) |
| B105h | Algorithm generation |
| B106h | Completed frame sequence low byte |
| B107h | Transport features: bit 0 changed spans, bit 1 queued render/present, bit 2 compiled PUSH, bit 3 RP-clock flight dt |
| B108h–B10Bh | Render microseconds |
| B110h | Command written by Z80 |
| B111h | Request sequence, committed last by Z80 |
| B112h | Input: bank left/right, pitch up/down, throttle in bits 0–4 |
| B113h | Milliseconds for one processing call |
| B114h–B115h | Upload block length, 1–12,288 |
| B140h–B17Fh | Stable ULA+ palette, 64 bytes |
| B1F0h–B1F3h | Initial DCK declaration `MBPC` |
| B1F8h–B1FFh | Z80 startup handshake `MBSTART!` |

Commands: 9 render next frame without modifying the published image, 10 publish the prepared frame/stream, 11 negotiate compiled-PUSH mode; 1 begin upload, 2 validate/activate, 3 run once, 5 append upload block, 6 cancel upload, 7 detach the cartridge until power cycle, 8 enter BASIC standby. Standby clears the live AROS header and pauses mailbox access through ROM startup probes; a fresh `MBSTART!` reconnects without changing the selected algorithm or original cartridge fingerprint. The client writes arguments and command, then increments B111h. It waits for B104h to equal that sequence before examining status or consuming a frame. Only one request is outstanding. Recommitting the same sequence does not rerun an algorithm.

Core 0 publishes BUSY before executing. It fills the frame/palette, then status and the completion sequence with a release barrier. The Z80 never reads or writes the frame window while the device owns it. Upload blocks are acknowledged before reuse. The generic uploader uses 2 KB HOME staging blocks to avoid hiding its own source with DOCK mapping. Client code and stack live in C000h–DFFFh.

Storage rescans stage only the current `.dck` basename's `.apc`. A valid changed support file activates at the next RUN, after the previous stable frame has been consumed. It does not modify that previous frame during staging. Store rescans are deferred during an explicit host upload. A new cartridge has no runnable algorithm until its companion validates or a host upload succeeds; it cannot accidentally run the previous cartridge's algorithm. Failed updates retain a working active module for the same cartridge.

## Megabank

The original FCh/FDh register transport remains ABI 1. The general uploader streams the complete `.amb` into the staging slot. The controller verifies target, capabilities, lengths and checksums before stripping the envelope and activating its payload. Legacy raw `.mbp` images are still accepted for compatibility. See `protocol.md` for registers and the native call ABI.


## Current modularity boundary

ABI 2 moves the complete flight engine into the APC/AMB. Firmware no longer links terrain code or exposes flight/render services. See [accelerator-v2.md](accelerator-v2.md) for the current native header, relocation/data/BSS support, services, limits and release instructions. Earlier ABI-1 modules are historical and rejected by the ABI-2 runtime. The transport remains ABI 1; B10F now publishes the palette generation matching the visible frame.

PicoCart loads same-basename DCK/APC pairs. TSPico TAPs embed the complete accelerator; a standalone disk-file reader for a separate APC remains unimplemented.
