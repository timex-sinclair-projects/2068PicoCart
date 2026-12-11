# Loadable accelerators for TS2068 peripherals

This is the architecture and proposed contribution boundary for the experimental accelerator runtime. The implementation supports PicoCart and Megabank; a processor-equipped PicoVideo is a possible future backend. Physical validation remains pending. See [ABI 2](accelerator-v2.md) for the execution contract, [examples](accelerator-examples.md) for demonstrations and [post draft](accelerator-post.md) for an initial announcement.

## Separate the application, runtime and board

The Z80 application sends input or model data to a peripheral processor. A loadable native module performs the expensive work, returns a frame and palette, and yields to the peripheral firmware. The Z80 client presents the result and continues its application. The peripheral does not become the TS2068 CPU.

There are four distinct pieces:

| Piece | Responsibility | Update path |
|---|---|---|
| Z80 client or application bridge | Input, requests, display copying, banking and return to the application | DCK or TAP |
| Native application module | Terrain/flight or VU-3D geometry and rendering | APC or AMB |
| Generic runtime | Validate, relocate, initialize and invoke modules; memory, clock and math services | Board-specific UF2 |
| Board adapter | Storage, mailbox/register transport, bus service and optional output compilation | Board-specific UF2 |

ABI 2 has no resident terrain or VU-3D renderer. `firmware/accelerator_v2.h` defines INIT/RUN and the generic service table. Modules have initialized data and persistent zero-initialized BSS. Current limits are a 16 KiB complete file, 208 KiB module RAM, 64 input bytes, a 12,288-byte output buffer and 64 palette bytes. Modules are trusted native Cortex-M33 Thumb code and must return; there is no isolation or execution budget.

The outer APC1/AMB1 container is version 1, the native MBN2 execution ABI is 2, and the existing transport ABI remains 1. These version numbers describe different interfaces. Runtime v2.1 adds generic PicoCart input packets and clipped bitmap PUSH output without changing MBN2.

## Board addressing is a transport property

| Board | Implemented access | Consequence |
|---|---|---|
| PicoCart | Processor serves a local 64 KiB SRAM cartridge image, indexed by the incoming Z80 A0–A15 address; DOCK mailbox and frame/code windows | Efficient mapped-memory reads and generated Z80 PUSH streams; same-basename DCK/APC storage loading |
| Megabank | FDh register selector and FCh data port; accelerator registers extend the stock bank registers | AMB upload and streamed results; retains ordinary bank service |
| Future processor-equipped PicoVideo | No accelerator backend implemented; APV family reserved | Requires its own transport, capabilities, memory budget and firmware integration |

PicoCart's special advantage is its processor-controlled local cartridge memory. Its bus loop supplies `image[address]` directly and accepts writes to RAM-designated chunks. It does **not** originate Z80 memory cycles or directly write HOME display RAM. The Z80 generates those addresses, maps DOCK windows and executes the display transfer. Generated PUSH instructions accelerate that Z80 copying; they are not DMA.

Megabank v1's controller cannot independently address all external SRAM: BA8–BA12 and local read/write strobes are not driven by it. Its accelerator therefore uses internal processor SRAM and the register stream. A firmware-only port must not assume PicoCart's memory window or reserve RAM-disk banks. A future hardware revision could provide different access, but that is a separate design.

## Can different accelerator boards coexist?

Yes in principle, provided each board has an exclusive bus selection and the host chooses the intended backend. The present software does not implement accelerator enumeration, automatic routing, multi-device scheduling or shared bus arbitration. Distinguish three cases:

| Configuration | Assessment |
|---|---|
| PicoCart accelerator plus Megabank accelerator | Uses different interfaces (DOCK memory versus FCh/FDh I/O). Architecturally compatible, subject to actual board decoding, electrical compatibility and host banking; simultaneous hardware operation is unverified. |
| Accelerator plus current video hardware | Rendering and displaying are separate roles. PicoVideo may supply video/ULA+ facilities without running a native module. Its existing ports must still be checked for conflicts. |
| Two responders on the same interface | Unsafe to assume compatibility. Two Megabanks responding to FCh/FDh or two devices driving the same selected DOCK read need hardware selection, disabling or a new addressing scheme. Software signatures cannot resolve electrical contention. |
| Future PicoVideo accelerator plus either existing accelerator | Possible design goal only. Allocate a nonconflicting interface and define explicit host selection before claiming support. |

Each current runtime holds one active module and one outstanding request. Separate boards would hold separate state; the host would need separate backend state and ownership. There is no distributed renderer or transparent load balancing. Existing clients select a backend at build/package time.

The same module source and MBN2 payload can be reused when processor architecture, services, RAM and required features match. Package it separately for each target: renaming APC to AMB does not change the checked header. A PicoCart-bound companion also carries a cartridge fingerprint. Porting VU-3D to Megabank needs more than wrapping its payload: the present bridge uses PicoCart input-packet and compiled-output features that the Megabank register adapter does not expose.

## Contribution and release scope

The expanded article compares [PUSH throughput, pipelining, Megabank streaming and future PicoVideo memory/DMA paths](picocart-acceleration-article.md#pipelining-what-full-frame-rate-is-achievable). Full-screen ECM means 12,288 bytes including attributes. At 3.528 MHz the tested PUSH workloads take about 28–38 ms of Z80 drawing, versus about 73 ms for Megabank INIR. PicoCart overlaps next-frame rendering with drawing; the current Megabank client serializes them. These are modeled transfer costs, not measured sustained board frame rates.

A future PicoVideo should consider a selected Z80-readable memory/code window as well as port I/O: it could expose generated PUSH code directly. Passive address-bus snooping alone cannot serve reads. Bus-master DMA is a separate option requiring arbitration and driven address/data/control signals; four effective cycles per byte would imply about 13.9 ms per full ECM frame before extra overhead, but no such engine is implemented here. Direct rendering to HDMI-local buffers is another path and would not automatically update HOME RAM. All options must budget HDMI scanout deadlines, shared bandwidth, RAM and exclusive bus selection before promising accelerator capacity.

A reviewable contribution should separate the shared runtime/format/tools from each board adapter and from the example applications. PicoCart's changes include companion-file storage, the mapped mailbox, write-policy handshake and output compiler. Megabank's changes include register dispatch and runtime integration. A PicoVideo implementation would be another adapter, not a dependency of either existing contribution.

Suggested PR description:

> Add a generic loadable native accelerator runtime for the TS2068. Applications upload or select a validated module without reflashing board firmware for each algorithm. PicoCart uses paired DCK/APC files and a DOCK mailbox; Megabank uses AMB uploads over its existing register interface. Terrain Flight demonstrates a standalone application module, and VU-3D demonstrates accelerating an existing Z80 application's renderer. APV is reserved for future work; no PicoVideo accelerator backend is included.

Before a public binary release, record physical tests for each claimed board: installation and rollback, startup/exit, upload and failed-update retention, long-running rendering with USB/bank activity, display restoration and measured timing. Test PicoCart plus Megabank together before advertising coexistence as verified. Keep emulator cycle estimates separate from measured hardware results.

Include source/build requirements, target-specific installation instructions, artifact hashes, test evidence and known limitations. Review redistribution rights separately for VU-3D and ROM material: the project license does not relicense those assets. Existing packaging is in `tools/package_v2.py` and `tools/package_vu3d_accel.py`; this document does not declare their output ready for publication.

## Source map

- Shared execution: `firmware/coprocessor.c`, `firmware/accelerator_v2.h`, `firmware/module_v2_format.h`.
- Containers and tools: `firmware/accelerator_format.h`, `tools/module_v2.py`, `tools/algorithm.py`.
- PicoCart adapter: `firmware/picocart/main.c`, `coprocessor_cart.c`, `algorithm_store.c` in that directory.
- Megabank adapter: `firmware/main.c`; register details in [protocol.md](protocol.md).
- Applications: `modules/terrain_flight/`, `modules/pattern_v2.c`, `modules/vu3d_accel.c`, `host/vu3d_accel.asm`.

Older installation and protocol notes include ABI-1 history. Use [accelerator-v2.md](accelerator-v2.md) and the [VU-3D guide](VU-3D-PicoCartAccel.md) for current builds.
