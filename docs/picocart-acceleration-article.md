# Giving the TS2068 a helping hand: loadable PicoCart acceleration

The Timex Sinclair 2068 can draw surprisingly rich pictures, but its Z80 has to do a great deal of work to produce them. A rotating solid needs its vertices transformed, its faces checked for visibility, its surfaces shaded and its pixels written into the display. Even after a faster processor has calculated the picture, moving that picture onto the Timex screen can become the next bottleneck.

This project tackles both parts. It uses the ARM processor on PicoCart for demanding calculations, then gives the Z80 a specially prepared sequence of instructions that draws the result efficiently. The aim is to keep the character of the original computer and its programs while making more ambitious graphics practical.

VU-3D illustrates the motivation. Its editor and modelling workflow are worth keeping. Waiting for a shaded picture after every change is less appealing. Acceleration lets the same kind of application offer live shaded rotation, smoother lighting and optional high-resolution views. Terrain Flight explores the other direction: a new application whose flight model, landscape and renderer live in a loadable accelerator module.

## Accelerating VU-3D

The pioneering 3D program **VU-3D** benefits greatly from an add-on accelerator. Painfully long shaded renders and hidden-line calculations give way to interactive, real-time views, including fully shaded rotation. The additions go beyond speed: **Gouraud shading**, **ULA+ support with four shades of gray or eight shades of red or green**, and **true 512×192 highres** expand what the original program can display. The accelerated VU-3D retains the original Z80 modeller, figure editor, menus, camera and colour controls. The application sends its vertices, polygons, camera and light to the native module, which performs transformation, projection, clipping, triangulation, visibility and rasterization. Geometry is cached so a camera change need not resend the model. The resulting drawing stream updates the picture while retaining the surrounding controls.

Holding the rotation keys generates new views of the actual model; shading remains selected during rotation, magnification and distance changes. CAPS SHIFT provides finer rotation. The performance figures below describe execution-model results, with physical-board confirmation still pending.

The built-in wineglass gives a concrete comparison. The saved execution report records about **1.85 seconds for the original wireframe**, versus **84 ms for the accelerated first view**, including upload, and about **22 ms for cached wireframe updates**. The original shaded-picture operation takes about **34 seconds**, versus about **35 ms for the accelerated normal-display shaded operation** in that report—roughly a thousandfold reduction for that operation. A 35 ms update corresponds to about 29 updates/s if repeated at that cost, but is not a sustained benchmark of every style or model. The native rasterizer differs from the original, so these compare application operations, not identical pixels.

Enhanced views do more work. The tested complete Gouraud updates are about **16 fps in four-gray ECM**, **13.5 fps in eight-shade colour ECM**, and **11 fps in 512-pixel highres**. These are cycle-model estimates, not physical-board frame rates. They distinguish the faster normal-display path from the cost of richer shading and highres; the full-screen PUSH ceilings must not be substituted for these application timings.

Acceleration also adds display and rendering features:

- **Gouraud shading:** area-weighted vertex normals, preserved hard creases and perspective-correct interpolated lighting produce smoother surfaces. V selects it directly in Picture and toggles it in the isolated viewer.
- **ULA+ ECM ramps:** four grayscale values, or eight intensity levels in red and green, provide graded shading. Gray, green and red are readily selectable; other Spectrum tints are available too. Blue has four physical intensity levels under ULA+'s colour precision.
- **True 512×192 highres:** geometry, hidden lines and dithered flat/Gouraud shading are independently rasterized at 512 pixels, rather than stretching a 256-pixel picture. Version 0.12 adds native 64-column text for controls and live values.
- **Antialiased lines and retained styles:** wireframe, depth-tested hidden lines, Bayer, Pattern and shaded-edge views remain available. ECM uses intermediate coverage intensities; one-bit/highres paths use ordered dithering.
- **Normal-display fallback:** without compatible ULA+, Gouraud remains available through Bayer dithering in the selected ink/paper colours. Enhanced-video support is optional for that path.

Four-gray and eight-shade describe the palette values available across the image. ECM still selects only two palette endpoints per 8×1 cell, with fitting and dithering; it is not unrestricted four- or eight-colour output at every pixel. Highres also uses dithering rather than adding unrestricted colour depth.

The performance work went beyond moving arithmetic to ARM. Uniform and two-tone cells gained exact fast encodings instead of exhaustive palette searches; mixed cells retain the full fit. Static controls are cached, numeric text is staged off-screen, and highres avoids unnecessary whole-screen text work. Matched v0.8/v0.9 smooth-view estimates fell from roughly 123 to 60 ms in gray, 304 to 72 ms in colour and 197 to 106 ms in highres. These are separate matched regression cases, not interchangeable with every current Gouraud timing. See the [VU-3D release and validation notes](VU-3D-PicoCartAccel.md) and `build/vu3d-performance.json` for their respective evidence.

## Terrain Flight: a terrain-generation demo and an optimization experiment

Terrain Flight is a demo of procedural terrain generation and rendering, with a simple flight model for exploring the landscape. It is not a finished flight simulator. Hills, ridges, lighting, distance colouring, dithering and ECM fitting are generated by the loadable ARM application. The Timex client supplies keyboard or native joystick input and displays the result. Fast and Detail change mesh density while retaining the display resolution. Pattern is a separate optional module that demonstrates the same firmware running an unrelated application.

The first ray-marched implementation was far from real time. An early hardware photograph recorded **1,703 ms of rendering**: approximately 1,168 ms of base ray work, 474 ms of ridge/sky edge refinement and 60 ms of colour fitting. That is only about 0.59 renders/s before copying. With the then-estimated 85 ms display-copy cost, it implies roughly **0.56 displayed frames/s** for that scene. The render figure came from a hardware photo; the copy estimate and combined fps were not a separate end-to-end measurement.

Development then attacked several different costs. Terrain-cell coefficients and bounds were reused during ray traversal; exact colour-fit caching avoided repeated searches; lower sampling presets reduced rendering work, although the full 12 KiB transfer remained. Conservative ridge intersections and full-resolution silhouette refinement aimed to retain thin crests. A triangle mesh then replaced per-pixel ray marching, with distance-dependent geometry and perspective-correct interpolation. A seven-pose desktop comparison found the mesh about six times faster, which demonstrated the algorithmic gain without establishing RP2350 fps.

Further changes added analytic normals, skipped geometry behind the near plane, deduplicated colour candidates and used material-local palette fitting in Fast mode. Compiled PUSH drawing reduced the Z80 copy cost, while pipelining overlapped the next render with the current draw. Moving the complete terrain engine into ABI-2 modules then made further algorithm changes possible without embedding another renderer in the firmware.

One recorded fast-mesh instruction-model example has a **112.247 ms steady-state frame period**, about **8.9 fps**, following a 131.715 ms initial fill. That is a particular modeled scene, not an average or a latest physical measurement. The Fast experiment targets **20 fps**, which requires a total period of 50 ms; it is not a verified hardware result. The 26–35 fps PUSH figures earlier in this article describe transfer capacity, not achieved terrain rendering throughput. See [execution-cycle evidence](execution-cycles.txt) and the [optimization notes](terrain-mesh-fast-v0.10.txt).

There is still visible instability at some ridge tops as the viewpoint moves. It remains an image-quality issue to resolve, rather than something acceleration has automatically fixed. Conservative intersection and more detailed edge/silhouette refinement have been explored, but the corrective algorithms tried so far have not delivered the necessary combination of stability and performance. Denser geometry and additional sampling spend the same frame budget needed for responsive flight. The remaining work is to stabilize those silhouettes without giving back the gains, then measure the complete pipeline on hardware. Screen tearing during publication is a separate remaining issue.

The interesting result is the combination: the ARM processor makes the picture affordable to calculate, while the generated drawing program makes it cheaper for the Z80 to put that picture on screen. Neither change alone removes every bottleneck. Together they let familiar Timex software do more while remaining recognizably Timex software.

## Why PicoCart is especially effective as an accelerator

PicoCart's distinctive advantage is the connection between its processor and cartridge memory. The ARM can prepare data or Z80 instructions in its local SRAM, and the Z80 can read or execute them directly through the cartridge address space. The result does not first have to be streamed through an I/O port into HOME RAM. That makes PicoCart more than a fast processor attached to a slow return channel: its memory interface gives the Z80 an efficient way to use the processor's work.

For graphics, three parts work together. **The ARM calculates the image. The PUSH compiler turns that image into an efficient Z80 drawing program. Pipelining lets the next image be calculated while the current drawing program runs.** The Z80 executes that program directly from DOCK memory, reusing register values and pushing two bytes at a time into HOME display RAM. Unchanged rows and row edges can be skipped. The current instruction stream stays stable until drawing finishes, then the prepared replacement is published.

This combination produces quick screen updates without requiring the ARM to take over the TS2068 bus. Full-screen ECM drawing, including both bitmap and attribute planes, takes roughly **28–38 ms** in the tested instruction-model workloads—transfer-only capacities around **35–26.5 frames/s**, compared with roughly **73 ms** for an ordinary copy or Megabank register stream. Pipelining means the steady-state budget follows the slower of rendering and drawing, plus compilation and publication overhead, rather than simply adding rendering to drawing. The current terrain client implements that overlap; each application must arrange it explicitly.

Mapped memory alone does not provide this entire gain: a plain LDIR copy still costs about 73 ms. The important combination is **directly executable cartridge memory, generated PUSH code and safe overlap of processing and presentation**. The ARM still does not DMA into HOME; the Z80 performs the writes. Scene complexity, compilation, bus contention and video timing still govern the achieved application frame rate. The sections below explain the implementation and distinguish measured instruction costs from physical hardware performance.

## Turning a picture into a drawing program

An ordinary screen copy treats a finished picture as a long list of bytes. The Z80 repeatedly reads a byte from the source and writes it to the display. An ECM frame has two 6,144-byte planes: bitmap bits and fine-grained colour attributes. Moving all 12,288 bytes is a substantial job for a 3.528 MHz processor.

The PUSH method treats the picture as something that can be described by a small program. PicoCart examines the completed frame and generates Z80 instructions that place pairs of bytes into registers, position the stack pointer at the end of a display strip and push those pairs into screen memory. The stack grows backwards, so successive PUSH instructions paint the strip from right to left. Each strip starts with a new stack position to match the display layout.

When the same pair of bytes occurs again, the compiler can reuse a register's value and issue another PUSH without loading it again. Empty backgrounds, repeated shading patterns and other regular areas are especially favourable. The compiler also skips unchanged rows and trims unchanged ends from changed rows. It does not yet omit every unchanged gap inside a remaining strip.

The Z80 executes this drawing program directly from PicoCart's mapped memory. There is no preliminary copy of the instruction stream into Timex RAM. Interrupts are disabled while the stack pointer is being used for drawing, and the real stack is restored before returning to the application.

PicoCart does not DMA the picture into the display. It prepares the work, but the Z80 still makes every write to Timex display RAM. The saving comes from making those writes with fewer instructions and reusing values already in registers. LDIR costs approximately 21 clocks per byte; loading a register pair and pushing it costs 21 clocks for two bytes. A repeated PUSH needs only 11 clocks for two bytes.

## How much faster is it?

There are two different gains to distinguish: **accelerating the complete application operation** and **accelerating the transfer of an already calculated image into display memory**. Their speedup ratios describe different work and should not be multiplied together.

### The accelerator as a whole: VU-3D

The original VU-3D wineglass shaded-picture operation takes about **34 seconds**. A recorded accelerated normal-display shaded operation takes about **35 milliseconds**, including the ARM processing and Z80 presentation work covered by that test. That is roughly a **thousandfold reduction in time for the operation**. Repeating updates at that cost would correspond to approximately **29 frames/s**, turning a long wait for one shaded picture into interactive shaded rotation. The single-operation timing is not a sustained frame-rate measurement, and the new rasterizer does not produce identical pixels to the original.

The richer Gouraud modes have their own complete-frame estimates: about **16 fps for four-gray ECM**, **13.5 fps for eight-shade colour ECM**, and **11 fps for 512-pixel highres**, for the tested views. Those figures show what the accelerated application can do with enhanced shading and display modes; they are not the reciprocal of the PUSH transfer time. The original monochrome 34-second operation is useful context, but it is not an identical-output benchmark for these additional modes. All accelerated figures here are execution-model estimates pending physical validation.

The overall gain comes from moving costly geometry and rendering work to ARM, caching model data, optimizing the renderer and presenting its output efficiently. The PUSH method below addresses only that last part.

### PUSH alone: transferring a finished image

Here the picture has already been calculated. We compare the Z80 work needed to move it from PicoCart's cartridge-mapped memory into HOME display memory: ordinary LDIR, unrolled LDI, or direct execution of a generated PUSH stream. ARM rendering is outside this comparison.

These figures come from executing the transfer instructions in the Z80 emulator at a nominal 3.528 MHz. They describe a complete 12,288-byte ECM frame and exclude ARM rendering, instruction generation, application logic and physical bus/contention effects.

| Full-frame method | Transfer time | Transfer-only capacity |
|---|---|---|
| Ordinary LDIR copy | 73.2 ms | 13.7 frames/s |
| Unrolled LDI copy | 56.8 ms | 17.6 frames/s |
| Compiled PUSH, representative image | 28.3 ms | 35.3 frames/s |
| Compiled PUSH, random bytes | 37.7 ms | 26.5 frames/s |
| Compiled PUSH, highly repetitive screen, approximate best case | 20.3 ms | 49 frames/s |

For the representative frame, PUSH is about **2.6 times faster than LDIR**, and about twice as fast as unrolled LDI. Even random data is about 1.9 times faster than LDIR. Very repetitive full screens approach a 3.6-fold gain. Small changed regions can cost much less, but skipping an unchanged image is not equivalent to drawing a new full frame at an enormous frame rate.

The difference between roughly 28 and 38 ms comes from the image contents. The compiler keeps two 16-bit values in registers. Reusing either value costs only an 11-clock PUSH; a new value needs a 10-clock register load as well. Terrain's sky, repeated colour attributes and dither patterns therefore draw faster than random bytes. On subsequent frames, unchanged rows and unchanged row edges can reduce the work further. These are full-screen ECM tests, including both bitmap and attributes, not VU-3D's smaller viewport. The 64-byte palette and protocol work are outside these transfer figures. The earlier test notes quote 28.54 and 38.00 ms at 3.5 MHz; the table above scales those results to 3.528 MHz.

## VU-3D uses a smaller viewport

VU-3D draws a clipped viewport and keeps the surrounding controls intact. In the captured workflow, the two-plane PUSH stage takes roughly **19 ms**, a transfer-only capacity of about 52 updates per second. Current complete Gouraud-frame estimates are approximately **16 frames/s for four-gray ECM**, **13.5 for eight-shade colour ECM**, and **11 for 512-pixel highres**. Those include rendering, compilation and Z80 work for the tested views; model complexity and the amount of changed screen data affect the result.

The 52-updates figure is neither a complete application frame rate nor a video-synchronized presentation rate. Screen updates can tear, and long interrupt-disabled transfers affect interrupt-driven activity. These are experimental software timings, not measured sustained frame rates from a physical PicoCart.

## Pipelining: what full-frame rate is achievable?

PicoCart can render the next frame while the Z80 draws the current one. The live instruction stream remains stable until drawing finishes; publication of the next stream waits for both sides. In steady state the approximate budget is:

**Frame period ≈ max(next-frame ARM rendering, current-frame Z80 drawing) + instruction compilation and publication/host overhead.**

This is throughput after the pipeline fills. The first frame still has to be rendered and prepared before it can be drawn, and pipelining does not remove input-to-display latency or synchronize writes to video refresh.

If rendering fits below the drawing time, the representative full ECM frame leaves a drawing-only ceiling around **35 frames/s**; random full-frame data leaves around **26 frames/s**. Those are useful targets for the pipeline, rather than rates obtained by adding render and draw times. Compilation and other overhead must fit the remaining budget. If ARM rendering instead takes 50 ms, rendering alone limits throughput to about 20 frames/s before that overhead, regardless of whether drawing takes 28 or 38 ms. The repetitive-screen figure is a favourable transfer bound, not a general terrain frame-rate claim.

## Different boards, different strengths

**PicoCart** is particularly well suited to graphics because its processor serves the cartridge image directly from local SRAM. The Z80 exchanges data through mapped DOCK memory and executes code prepared there by the ARM processor. Storage-based companion loading and generated PUSH drawing both benefit from this arrangement.

**Megabank** puts the same native execution ABI behind its existing register interface: FDh selects a register and FCh transfers data. Its strength is adding computation through that established interface while retaining normal bank service. It uses AMB packages and has a Terrain Flight tape example. This adapter streams data through registers; it does not provide PicoCart's mapped compiled-PUSH output. The present VU-3D bridge therefore needs more work than merely repackaging its module to run on Megabank.

**A processor-equipped PicoVideo** could eventually offer a third adapter, possibly placing rendering closer to display generation. That is a design possibility, not an implemented accelerator. Existing ULA+ or PicoVideo display support is a separate capability: it can display enhanced output without running the ARM module itself.

Earlier ABI-1 experiments depended on application services built into firmware. ABI 2 moves the application engine into the loadable module. The current downloads use this more general arrangement. The adapters share an execution model, not identical bus access or performance. Multi-board discovery, automatic load balancing and simultaneous-board operation have not been implemented or verified.

## How a Megabank accelerator compares

Megabank can communicate with its processor without the processor directly accessing the external banked SRAM. The Z80 selects a register through FDh and reads or writes its data through FCh. The custom accelerator firmware adds module upload, activation, input/control, run/status and result-stream registers. The processor computes in internal SRAM; the Z80 reads the returned picture into display memory. Stock Megabank firmware does not acquire these features automatically.

| Property | PicoCart accelerator | Current Megabank accelerator |
|---|---|---|
| Processor-to-Z80 results | Mapped cartridge memory, including executable drawing code | FCh register stream |
| Full 12 KiB ECM presentation | Roughly 28–38 ms with compiled PUSH for the tested workloads | Roughly 73 ms using INIR, before contention/overhead |
| Why the difference | Z80 executes generated code directly from DOCK and reuses register words | Z80 must read each result byte through the port and write it to HOME |
| Current overlap | Next render overlaps current draw through explicit prepare/publish ownership | Current client serializes rendering and reading; equivalent overlap would require adapter/client changes and stable buffers |
| Small calculations and results | Low transfer volume can make computation dominant | Also a practical use: the full-screen transfer penalty need not dominate |

INIR is approximately 21 clocks per byte, so its full-frame cost is close to ordinary LDIR. PicoCart's advantage comes from executing generated PUSH code directly, not merely from using memory instead of ports. Reading generated instructions through Megabank into HOME and then executing them would incur an initial transfer cost that PicoCart avoids. Module/model uploads do not automatically gain the same PUSH speedup.

For these full-frame workloads PicoCart's Z80 drawing stage is about **1.9–2.6 times faster** than the Megabank stream. Overall application speed depends on processing and overlap too. Even a future pipelined Megabank implementation retaining this full-frame INIR path would have a transfer ceiling around 13.7 frames/s before overhead. The current serialized path adds rendering to that transfer. Compact commands, coordinates, partial images or other small results could make Megabank much more effective than the full-screen comparison suggests; these would need suitable protocols and clients. The present VU-3D packet/PUSH bridge is PicoCart-specific.

## What this suggests for a future PicoVideo

A processor-equipped PicoVideo has another obligation: it must keep the HDMI output running on time. Rendering, input capture, scanout buffers, memory bandwidth and any DMA or output-engine resources must be budgeted together. A core available for application work on PicoCart cannot simply be assumed available on a video board. Reserving a core alone also does not eliminate contention for shared SRAM and peripheral resources.

Two output paths would have different costs. If the accelerator must update the TS2068's HOME display memory, a Z80 copy or a separately designed bus-master path is still required; HDMI output does not provide that access. If it can render into a framebuffer consumed directly by its own HDMI pipeline, it could avoid the Z80 full-frame return transfer for that output. That would require explicit buffer ownership and a safe handoff to scanout, plus a decision about how locally rendered graphics combine with the Timex display. A local HDMI image would not automatically update HOME RAM for BASIC, screen saves or other software that reads it.

This is also a reason to consider a **Z80-readable memory interface** on a future PicoVideo. If the processor can publish a stable buffer or executable instruction stream in a selected memory window, the Z80 could fetch results directly, including PicoCart-style PUSH code, without first streaming it through a port. Connecting address lines for passive video snooping is insufficient: the board needs address decoding, a selected read-response path, data-bus drivers and a timing-correct way to serve the buffer. Executable code also needs a mapping that leaves the destination HOME display RAM visible. This could improve both graphics return and general bulk-data exchange. Ordinary LDIR from that window would still cost about 73 ms for 12 KiB; the larger gain comes from PUSH, compact results or another optimized consumer.

That interface would have to coexist with PicoCart and other memory responders. Use an exclusive selection/window and prevent multiple devices driving the data bus at once. Buffer publication must remain safe while HDMI scans out and the accelerator renders. Whether bus service can meet Z80 timing alongside video output is a hardware/resource question, not just another firmware mailbox.

The architecture should therefore reserve the video system's deadline and memory requirements first, expose the remaining accelerator capacity honestly, and keep long application work from blocking scanout service. Possible approaches include bounded rendering steps, carefully partitioned hardware resources or a separate application processor. These are design choices for the actual board, not features of the present runtime. A direct HDMI framebuffer could remove the 28–38 ms Z80 drawing stage, but HDMI refresh, scanout bandwidth and rendering would then set the limits. Neither PicoCart's current full-frame rates nor its 208 KiB module allocation should be promised for a future PicoVideo without that budget and hardware validation.

## A potential DMA path

A bus-master DMA design would take a different approach: obtain the Z80 bus, drive addresses and data, and write the result into HOME display memory itself. The Z80 would not execute a copy loop or PUSH program. This requires bus request/acknowledge handling, isolation of competing drivers, valid memory-control timing and compatibility with SCLD/video access. Merely exposing a readable memory window does not provide DMA.

For 12,288 bytes at a 3.528 MHz reference clock, the following are illustrative **effective cycles per delivered byte**, including source access if it cannot overlap the destination write. They are design budgets, not timings of an implemented DMA engine:

| Proposed DMA budget | Full ECM transfer | Transfer-only capacity |
|---|---|---|
| 4 Z80-equivalent cycles/byte | 13.9 ms | 71.8 frames/s |
| 6 cycles/byte | 20.9 ms | 47.9 frames/s |
| 8 cycles/byte | 27.9 ms | 35.9 frames/s |

Arbitration, setup, wait states, source bandwidth and display contention can increase these figures. At four effective cycles per byte DMA would be roughly twice as fast as the representative PUSH transfer, but that target needs an actual electrical/timing design. The transfer-only capacities are not HDMI refresh rates or application frame rates.

The processor could render another frame while a sufficiently independent DMA engine transfers the current one, using stable buffers. As with PUSH, throughput would depend on the slower stage plus synchronization overhead. However, a conventional bus-master burst holds the Z80 stopped during ownership; it removes Z80 copy instructions without giving the Z80 those bus cycles for other work. Shorter bursts could trade transfer throughput against CPU availability. Video generation must keep running throughout, and writes into the visible display can still tear unless presentation is coordinated.

This leaves three distinct future PicoVideo choices: a selected memory window lets the Z80 consume data or execute PUSH code; bus-master DMA writes HOME directly; a local framebuffer feeds HDMI without returning the full picture through the TS2068 bus. A board could support more than one, but each needs its own timing, ownership and compatibility contract. Earlier integration exploration in the Megabank development project discusses a private SRAM/video path and possible later bus mastering; those remain proposals rather than capabilities of current Megabank or this accelerator runtime.

## One firmware, different applications

The firmware is a version of the standard PicoCart firmware extended with general-purpose cooperative ARM accelerator support. It includes the normal PicoCart functions, including the on-screen menu, cartridge loading from USB storage and cartridge serving, alongside a general-purpose host for small native programs. Cooperative means each module completes its requested work and returns control to the firmware; it must not take over the board or indefinitely block housekeeping. Install it on PicoCart once; afterwards, load the application-specific ARM code as a separate file. Changing the terrain renderer does not require putting a terrain engine into a new firmware image, and selecting VU-3D does not turn the firmware into a dedicated VU-3D device.

The addition lets a Z80 program use a separately supplied ARM accelerator module: the Z80 supplies data, requests a routine in the module, then receives the results through a transfer window. PicoCart can also expose a segment of cartridge-mapped memory containing Z80 code that the host executes directly. For image transfers, the firmware can compile the returned image into optimized stack PUSH code. Tested full-screen ECM transfers—including the bitmap and attribute planes, 12,288 bytes in total—have transfer-only capacities of about **26.5 to 35 frames/s** for random and representative terrain data respectively. These are instruction-model results before physical contention and protocol overhead, not guaranteed application frame rates. Repetitive images or small changed regions can transfer faster; rendering and instruction compilation still contribute to the complete pipeline budget.

Install the accelerator-capable **UF2 once** for the current runtime. After that, each application can supply its own optimized native module as an **APC (Accelerator PicoCart)** file, without reflashing firmware for every application or algorithm revision. The corresponding **AMB** family targets Megabank; **APV** is reserved for a future PicoVideo accelerator and has no implemented runtime here. Each board needs its own compatible firmware—the files are target-checked, not interchangeable by renaming. A later runtime, ABI or hardware-driver change may still require another UF2 update; a changed Z80 bridge may require a new matching DCK. Ordinary compatible application-module changes only replace the module.

Four pieces cooperate. The Z80 application handles its interface and sends requests. An ARM module does the expensive application work. A shared runtime loads and calls that module. A board adapter connects the runtime to the peripheral's storage and the Timex bus.

On PicoCart, requests travel through a mailbox in cartridge memory: a small shared area containing commands, input data and completion status. The Z80 posts a request; the peripheral processor invokes the module and publishes the result. The host displays that result and continues handling the application. VU-3D also sends geometry in packets and caches the model so ordinary camera movement need not upload the entire object again.

PicoCart's second processor core continues serving the cartridge bus while the main core handles requests and runs the ARM module. There is one active module and one outstanding request. The firmware keeps ownership of the peripheral; the module is called to do a job, rather than replacing its bus and USB machinery.

The current native interface, **ABI 2 (Application Binary Interface, version 2)**, defines the contract between a compiled ARM module and the firmware: how it is loaded and called, how buffers are passed, and which runtime services it can use. It is separate from the firmware release and board hardware version. ABI 2 supplies initialization and run calls, memory and single-precision math services, a clock, input data, an output image and a palette. The loader checks the module's target, format, size and checksums, copies its code and initialized data into RAM, adjusts its internal address references, clears its uninitialized data and calls its initialization entry. Persistent module data survives subsequent run calls. A malformed replacement is rejected without replacing the working module.

These modules are trusted ARM programs, rather than sandboxed scripts. They must finish a request and return control to the firmware so peripheral housekeeping can continue. Current limits are a 16 KiB packaged module and 208 KiB of module RAM, with separate output buffers. The execution ABI, file-container version and transport version are separate contracts; their version numbers need not match.

## What the filenames mean

| Extension | Purpose |
|---|---|
| `.uf2` | A USB Flashing Format board firmware image, installed through the Pico's BOOTSEL drive. Contains the general runtime and board adapter. |
| `.dck` | A Timex DOCK cartridge image containing the Z80 application or reusable client. This is the entry selected from the PicoCart menu. |
| `.apc` | This project's accelerator package family targeted at PicoCart: an application-specific ARM module inside a checked container. |
| `.amb` | The corresponding accelerator package family for Megabank. |
| `.apv` | A reserved package family for a possible future PicoVideo accelerator; no such runtime is supplied here. |
| `.tap` | A tape-image container. An accelerator upload tape includes a Z80 uploader and the module bytes, and can include the display/input client. |
| `.elf` / `.mbp` | Developer build artifacts: the linked ARM executable and the internal module package used before target wrapping. Users normally need the finished APC, DCK or TAP instead. |

APC, AMB and APV identify hardware targets. The header checks the target independently of the extension; renaming an AMB file to APC does not convert it. The loadable ARM package is an application add-on, distinct from the UF2 that installs the runtime.

## Two ways to load the ARM add-on

The simplest PicoCart route is a matching pair such as `Terrain Flight Demo.dck` and `Terrain Flight Demo.apc`. Copy both into the root of the PICOCART drive, safely eject it, and select the DCK from the menu. The firmware finds the companion APC with the same basename, validates it and prepares the module. The APC is a support file, not another menu entry. Supplied pairs also bind the module to the associated cartridge image so accidentally mixing builds can be detected.

For a compatible module-only update, replace the APC; a changed host bridge or protocol can also require a matching DCK. Firmware changes are needed when the general runtime or hardware interface changes. VU-3D v0.12 needs both of its matching files, but uses the same general-purpose PicoCart runtime v2.1 as the other ABI-2 examples.

The other route packages the module inside a TAP. A tape device such as TSPico loads the Z80 uploader, which sends the embedded ARM package to the accelerator in acknowledged chunks. An upload-and-run tape then starts the supplied client. The tape carries the program to the accelerator; the ARM code still runs on the accelerator's processor. TSPico is the delivery device in this arrangement.

An existing TAP does not search for a separate APC beside it. To change its embedded algorithm, repack the TAP. The supplied Terrain Flight upload-and-run tape demonstrates this path; VU-3D is distributed as its custom DCK/APC pair, not as a generic upload-and-run tape. PicoCart must already be running compatible accelerator firmware and expose the mailbox to the uploader.

## Implementation and programming interface

The shared runtime in `firmware/coprocessor.c` validates the target envelope and MBN2 native image, relocates it into an internal SRAM allocation, initializes data/BSS and invokes its `entry(services, call)` function. INIT establishes application state; subsequent RUN requests receive input, time information and writable result/palette buffers. The service table provides memory operations, a clock and single-precision math. Application state survives calls, but modules must cooperate by returning control after each bounded operation.

PicoCart's adapter connects this execution ABI to companion-file loading and a sequenced DOCK mailbox. A Z80 client stages input, commits a command and request number, then waits for the matching acknowledgement. Runtime v2.1 accepts up to 64 input bytes, with byte zero reserved for keys. Raw results occupy the 12 KiB transfer window. For images, the adapter can instead compile the module's output into cartridge-mapped Z80 PUSH code. Separate prepare and publish commands keep the current stream stable while the next frame is calculated.

Developers can start with the reusable graphics client and supply only a new native module, or write a custom Z80 bridge and application packet protocol. The [module programming guide](writing-accelerator-modules.md) provides a complete minimal C example, toolchain commands, INIT/RUN fields, services, image encoding, mailbox addresses, command sequencing, PUSH setup, cooperative-execution rules and validation steps. The [source/build guide](picocart-source-build.md) describes the prerequisites. Both are included in the downloadable source; the programming guide is also available as a standalone Markdown download on this page.

## Want to add acceleration to your program?

Point your AI tool at the [TS2068 accelerator-development skill](https://github.com/jon0x0/AISkill_TS2068/tree/main/skills/ts2068-accelerator-development) in the [TS2068 AI Skill Library](https://github.com/jon0x0/AISkill_TS2068). Ask it to read `SKILL.md` and the bundled programming-interface reference, or install/copy that complete skill directory if your tool supports skills. The skill covers the module ABI, Z80 mailbox, memory ownership, output formats and build workflow. The [human-readable programming guide](writing-accelerator-modules.md) is available alongside it.

Start with a prompt like this, replacing the bracketed fields:

```text
Read the ts2068-accelerator-development skill at
https://github.com/jon0x0/AISkill_TS2068/tree/main/skills/ts2068-accelerator-development
and its references/programming-interface.md.

Help add PicoCart runtime v2.1 acceleration to my TS2068 program at
[project path]. Inspect its bottlenecks and memory map first. Offload
[bounded operation, such as transforming and rendering a 3D model]
into a loadable ABI-2 APC module while retaining the existing Z80 interface.
Define the input/output packets and cache reusable data on the ARM side.
Reuse the published runtime, bridge and module tools where appropriate.
Keep code, stack and HOME display memory safe through every DOCK mapping,
and retain a working fallback. Use PUSH output and pipelining if they fit
this application's output and buffer ownership.
Validate the module and Z80 integration; distinguish execution-model
estimates from physical measurements. Deliver source, build instructions
and matching DCK/APC files without embedding my renderer in a new UF2.
```

For a first experiment, adapt Pattern with the reusable graphics client. For an existing application, use VU-3D as the example of a custom bridge and cached input. The right unit of acceleration is a clearly defined operation with a bounded input/result contract; it need not be a complete game or renderer.

## Downloads, source and credits

David Anderson's upstream hardware and firmware repositories are [2068 PicoCart](https://github.com/timex-sinclair-projects/2068PicoCart) and [TS-2068 Megabank](https://github.com/timex-sinclair-projects/TS-2068-Megabank). These accelerator experiments build on that work; the upstream repositories provide the original board designs, firmware and documentation.

The accompanying project page provides the general-purpose runtime v2.1 UF2, matching demo pairs, the Terrain upload tape, source/build instructions, checksums and validation records. These are experimental builds for hardware evaluation. Actual board installation, sustained bus/USB behaviour and frame timing still need physical confirmation.

The PicoCart adapter is based on David Anderson's MIT-licensed [2068PicoCart firmware](https://github.com/timex-sinclair-projects/2068PicoCart), with the Megabank work retaining its upstream attribution. VU-3D is original Psion/Timex software; this project does not relicense it. The cartridge conversion is by Jon Becker. Josef Jelinek's [WU-3D](https://github.com/josef-jelinek/WU-3D) provided inspiration and public-domain dither/pattern tables, and [TSRun](https://github.com/josef-jelinek/TSRun) supplies the Z80 emulation used by the validation tools. Source and third-party notices accompany the downloads.
