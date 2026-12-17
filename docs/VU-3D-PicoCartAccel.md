# VU-3D-PicoCartAccel v0.12 — native 64-column highres text

Press **G** from Picture to enter the compatible ULA+ viewer, then **H** for
**512×192 graphics and 64-column text**. All help text, AA/Gouraud indicators,
tint prompts and live numeric fields use native eight-pixel-wide glyphs.
The right side includes the highres label, fine-rotation and hidden-line cues.
The numeric footer is still formatted off-screen before publication.

Highres graphics remain independently rasterized at 512 pixels, including
hidden lines and dithered flat or Gouraud shading. **V** toggles Gouraud,
**S** selects shading, **W** wireframe and **Y** hidden lines. **5–8** rotate;
hold **Shift** for fine movement. **M/R** magnify/reduce and **N/F** near/far.
Without compatible ULA+, normal-resolution rendering and Gouraud remain usable.

Replace **both DCK and APC** from v0.12. The general-purpose runtime v2.1 UF2
is unchanged. Physical hardware confirmation remains pending.

v0.11 introduced explicit Gouraud selection:

Press **V in Picture** to select **GOURAUD** directly. Its name appears above
the view, and the selection remains active during rotation, magnification and
distance changes. T cycles back to the other styles and clears the Gouraud
selection so the flat/Bayer, Pattern and edge styles remain distinct.

In the isolated ECM or highres viewer, **V toggles Gouraud on/off**; **GOU1**
means enabled and **GOU0** means flat lighting. Switching it off there and
returning with Q now also clears a previously selected Picture Gouraud mode.
Gray, green, red and arbitrary tints remain available. Without compatible ULA+,
Gouraud renders with Bayer dithering in the normal selected ink/paper colours.

The renderer uses area-weighted vertex normals, preserves hard creases and
interpolates vertex lighting with perspective correction. Tests explicitly
compare flat and Gouraud on a curved mesh in normal, gray ECM, green ECM, red
ECM and 512-pixel output. ARM/Z80 integration verifies direct selection, the
visible GOURAUD caption, live rotation, flat-mode restoration and no-ULA+
fallback. Previous text-staging, finer-rotation and speed improvements remain.

Replace **both DCK and APC** from v0.11. The general-purpose runtime v2.1 UF2 is
unchanged. Physical hardware confirmation remains pending.

v0.10 introduced staged highres text and finer rotation:

**No ULA+ required for Gouraud shading.** If palette access is absent, the
required ECM mode cannot be identified, or its enable request is rejected,
the program stays in its normal **256×192 display**. Gouraud is then Bayer
dithered using the original selected ink/paper colours, with live rotation and
the normal Colour command retained. G does not switch into unsupported video.
Regression tests explicitly exercise all three cases and confirm unchanged
model data, normal HOME/video mappings and continued smooth-style rotation.

The live footer is now formatted entirely off-screen, expanded there for
512-pixel mode, and copied into the display only after it is complete. This
removes the ordinary-width digit construction that could be seen briefly on
every highres rotation, including the remaining footer path in v0.9. Cached
controls and the small HIRES indicator remain in place. Publication is a short
copy, not a video-synchronized whole-screen swap; physical confirmation remains
pending.

Rotation alone now uses **12/1020 of a turn (4.24°)** normally and **3 units
(1.06°)** with CAPS SHIFT, in both Picture and the isolated viewer. Magnify,
reduce, near and far keep their existing 20/5 increments. The previous v0.9
renderer optimizations and all styles/colours are retained.

The test traps any visible bitmap write during numeric formatting, checks each
published footer against a separate execution of the original formatter (both
highres planes included), and verifies signed increments and wraparound. It
also checks the font-address hook is restored before the accelerator runs or
the viewer returns. These checks pass through the deployed ARM/Z80 path and
sustained-input tests.

Replace **both DCK and APC** from v0.10. The general-purpose runtime v2.1 UF2 is
unchanged.

Current isolated-view scratch layout, all below the original DFA7 globals:

| Region | Use |
|---|---|
| C900–D0FF | Viewer code/data (build bound: less than 2048 bytes) |
| D100–D81F, first 32 bytes of each 256-byte page | Unexpanded footer glyph rows |
| Same pages, bytes 32–63 | Unused in v0.12; native glyph bytes publish directly to alternating planes |
| D380–D3BF | Saved palette, outside those row spans |
| D8F0 downward | Private stack, above footer staging |
| D900–D9FF | Unexpanded footer template |

The native model ends at C832. Viewer source remains protected in DOCK F800.

v0.9 added the following renderer and text-cache optimizations:

This release removes two measured bottlenecks without lowering resolution or
shading quality. Uniform and two-tone ECM cells now take exact direct encodings;
mixed cells retain the exhaustive best-pair search and its tie rules. Static
controls are redrawn only when needed. An unexpanded footer template in unused
HOME D900–D9FF polygon scratch feeds the original live number formatter, and
only the footer is expanded on ordinary highres rotation frames. Highres skips
whole alternating byte blocks belonging to the other bitmap pass.

Matched ARM replay (same model/camera, full viewport, three runs per case):

| Smooth view | v0.8 render + compile | v0.9 render + compile | Z80 work before → cached after | Estimated full frame before → after |
|---|---:|---:|---:|---:|
| Four gray levels | 66.3 ms | 27.4 ms | 56.6 → 32.2 ms | 122.9 → 59.6 ms |
| Eight-level colour, including green8 | 247.1 ms | 39.8 ms | 56.5 → 32.3 ms | 303.6 → 72.0 ms (~4.2×) |
| True 512-pixel highres | 61.7 ms | 54.5 ms | 135.1 → 51.5 ms | 196.8 → 106.0 ms (~1.9×) |

These are **cycle-model estimates**, not physical hardware measurements. ARM
figures use identical saved input; Z80 figures use median measured interpreter
and PUSH cycles during the original key workflow, excluding initial mode/text
redraws. Both flat and Gouraud viewport output compare byte for byte with v0.8 across
all six replay cases. The exhaustive cell-fit reference also checks uniform,
two-tone and random cells at both palette sizes. Header invariance, dynamic
camera readouts, arbitrary tints, highres labels, recovery and bank restoration
remain covered. Mode changes can still cost more than a cached rotation frame.

Controls, rotation steps and all shading modes are retained. The AA/smooth
status glyphs now use the font lookup before drawing their 0/1 indicators.
Replace **both DCK and APC** from v0.9; the general-purpose runtime v2.1 UF2 is
unchanged. Benchmark sources and before/after evidence are included in the ZIP.

v0.8 introduced AA lines, smooth shading and Print recovery:

Normal rotation is **20/1020 of a turn (7.06°)** instead of v0.7's 40 units.
CAPS SHIFT uses **5 units (1.76°)**. WU-3D uses 0.12 rad horizontal and 0.10 rad
vertical steps with Shift at one quarter speed. This build uses the same
quarter-step relationship and a gentler normal step on both axes, retaining
the original camera and full rotation range.

| Control | Original Picture | Isolated ECM/highres viewer (G) |
|---|---|---|
| A | Toggle line antialiasing; AA ON/OFF cue | Toggle line antialiasing; 0/1 cue |
| T | Bayer → Pattern → Edges → **Gouraud smooth** | Original styles after Q |
| V | Select Gouraud directly | Toggle flat/Gouraud shading |
| W | Wireframe | Wireframe |
| Y | — | Hidden lines |
| S | Original light prompts | Shaded surfaces with the selected light |
| C | Original five colour prompts, all eight colours | Cycle gray/green/red ramps |
| I, then 0–7 | Original Colour command remains available | Select any Spectrum tint; Q cancels |
| H | Hidden lines | Toggle 512×192 / ECM, preserving style and tint |
| 5–8 / CAPS SHIFT | Normal / quarter-step rotation | Normal / quarter-step rotation |
| M/R, N/F, Q | Magnify/reduce, near/far, back | Same camera controls; Q restores original Picture |

For graded antialiased wireframe on compatible hardware, select **W, A, G**.
ECM coverage uses intermediate palette intensities, including hidden-line depth
tests. Ordinary one-bit and 512-pixel output use ordered coverage dithering;
they cannot display continuous per-pixel edge intensities. AA affects lines
(wire, hidden lines and the edge style), not filled-surface silhouettes.
WU-3D requests WebGL antialiasing; this bounded software coverage renderer is
an adaptation to the Timex display limits, not a WebGL renderer port.

Gouraud shading blends area-weighted vertex normals, retains creases over 45°,
and interpolates lighting with perspective correction. It works with existing
Bayer dithering, ECM ramps and highres. The isolated viewer keeps its controls
legible in white even with a black tint. Blue has four physical intensities;
red/green have eight. I offers the full original eight-colour choice, including
blue, magenta, cyan, yellow and white, and keeps digits separate from rotation.

Highres carries a small **HIRES** label drawn with true eight-pixel-wide glyphs,
beside the larger control text. Both bitmap planes are checked in the tests.

**Print:** a missing TS2040 is detected through port FB bit 6 before entering
the BASIC printer path. Picture stays live with a `NO TS2040 PRINTER` message;
holding P triggers only once. With a connected printer, the existing printer
gateway is retained and its return now redraws Picture. Connected-printer
output and timing still require hardware testing. The reproduced no-printer
exit, continued rotation and unchanged model are covered by ARM/Z80 tests.

The native module remains application-owned. The **general-purpose runtime
v2.1 UF2 is unchanged**. Replace **both DCK and APC** from v0.8.

v0.7 fixed the original Colour prompts:

The original Picture **Colour** command now consumes each numeric choice once.
Previously the cartridge's direct scanner repeated a held digit through all
five prompts, setting ink and paper alike and making the model disappear.
Each prompt now waits for that digit to be released before advancing. Held
rotation remains continuous. The original colour settings and model are kept.

Answer **Border colour → Banner paper → Banner ink → Screen paper → Screen ink**
with separate presses. Numbers are **0 black, 1 blue, 2 red, 3 magenta, 4 green,
5 cyan, 6 yellow, 7 white**. All original screen and border colours are available.
The ECM viewer's C shortcut continues to cycle its dithered gray/green/red ramps;
Q returns to the original Picture menu and Colour command.

The regression reproduced one border press writing all five settings before
the fix. It now checks independent choices, exact screen attributes and border,
unchanged model data, continued shaded rotation, ECM re-entry and save/load hook
restoration through the actual ARM/Z80 path. Physical hardware testing remains
pending. Replace **both DCK and APC**; runtime v2.1 UF2 is unchanged.

v0.6 added dithered ECM ramps:

ECM shading now uses the 8×8 Bayer threshold to dither between adjacent palette
levels. Gray retains four grayscale entries; **C** cycles **gray → green → red**.
Green and red each offer eight levels: black plus seven intensities, using the
full three-bit green/red channel. This gives finer tonal steps while retaining
live rotation, M/R, N/F and the highres toggle. C from highres returns to ECM
with the next ramp; H returns to the selected ramp from highres.

ECM still has only two endpoints per 8×1 cell. Each cell chooses the best pair
for its dithered samples. These are flat-lit faces with finer dithered tones;
this does not add interpolated vertex lighting. Color and gray ramps, exact
Bayer coverage, all eight palette entries, rotation, toggles, and restoration
are tested in the renderer and actual ARM/Z80 integration path.

Replace both DCK and APC from **v0.6**. Runtime v2.1 UF2 remains unchanged.

v0.5 added the following control fixes and highres option:

Shade → Above → Right now draws the first shaded frame immediately and consumes
the held light-selection key before accepting camera controls. Right no longer
carries into Reduce. Full on-screen cues show **M: Magnify, R: Reduce, N: Near,
F: Far**, **5–8: Turn**, **CAPS SHIFT: Fine**, and **Q: Back**.

Inside the isolated shaded viewer, **H** toggles four-gray ECM and true
**512×192 monochrome Bayer shading**. Rotation, magnification and distance remain
live in either mode. In the original Picture controls, H still selects hidden
lines. The viewer checks mode-6 register readback; an unsupported highres write
returns safely to four-gray ECM. This option requires compatible detected
ULA+/Timex video hardware. Hardware validation remains pending.

Highres alternates eight-pixel bytes between DF1 and DF2, doubles horizontal
projection to preserve proportions, and samples all 512 columns. Two depth
passes reuse the existing 256-column depth buffer; RAM use stays below the
module limit. Since v0.12, header/footer glyphs use native 64-column text;
static help is cached and numeric fields publish after staging. All palette entries used for ink/paper are
set explicitly. Q restores the complete original workspace and video state
from either mode. Holding H toggles once per press.

Update **both DCK and APC** together. The general-purpose runtime v2.1 UF2 is
unchanged; an existing installation needs no reflash.

v0.4 introduced the detected four-gray viewer:

When ULA+ palette access and the required ECM mode respond correctly, Shade
automatically opens a **live four-gray viewer**. G in Picture also opens it.
Rotate with 5–8, use CAPS SHIFT for fine motion, M/R for zoom and N/F for
near/far. Q returns to the original Picture controls and monochrome styles.
Without compatible video hardware, the Bayer/Pattern paths remain available.

Replace **both DCK and APC** for this version. The general-purpose runtime
v2.1 UF2 is unchanged; no reflash is needed if it is already installed.

Detection tests two separate palette entries with different values and restores
both entries and the previous selector. The isolated viewer validates the
enable/mode register contract before enabling ECM. Unknown mode readback or a
rejected ECM write falls back safely. Both initially enabled and disabled ULA+
states are preserved on exit.

The gray palette uses GRB bytes 00, 49, B6 and FF. These are four quantized
grayscale palette values under ULA+'s 3/3/2 RGB precision. ECM still permits only
two palette endpoints per 8×1 cell: the renderer chooses the pair minimizing
squared error for that cell. Four levels are available across the image; this
is not unrestricted four-color-per-pixel hardware. Bayer/Pattern are separate
monochrome styles, not the gray encoding.

To protect VU-3D, the gray viewer runs at HOME C900 in the original native-render
scratch area, with a D8F0 private stack. It backs up the entire HOME 6000–77FF
workspace into writable DOCK E000–F7FF before that region becomes DF2. Its source
at DOCK F800 is outside the backup. The scanner and BASIC are not executed while
DF2 is live. Q, unsupported-mode and failed-request paths restore the workspace,
palette, ULA+ mode/enable, selector and HOME mappings before returning. Original
file/print controls are used after Q; their normal screen formats are retained.

Actual ARM/Z80 tests cover four-gray output, rotation, zoom/near/far, Q and G
re-entry, exact restoration, initially disabled ULA+, unsupported mode registers,
rejected mode writes and an injected accelerator failure followed by retry.
The ULA+ register/capture behavior is modeled; physical PicoVideo testing remains
necessary. `--ula` enables this model in the integration test; `--no-ecm`,
`--reject-ecm`, `--ula-disabled` and `--gray-fail` exercise its alternate paths.

v0.3 matches WU-3D's **8×8 Bayer matrix with 65 coverage levels** and its
**nine fixed 8×8 Spectrum-style pattern tiles**. These replace v0.2's smaller
4×4 Bayer/clustered patterns. Select shading and rotate directly with 5–8;
do not leave Picture mode. Tests exercise this exact sequence and verify that
every subsequent rotation remains shaded. T switches styles without changing
the camera or leaving Picture. The existing runtime v2.1 UF2 is unchanged.

The upstream modes are Grey (continuous WebGL diffuse ramp), Pattern and Bayer.
Pattern and Bayer are available here; continuous grayscale is not implemented
on the original one-bit display. Source/provenance: references/wu3d/README.md.

Version 0.2 adds live rotation, cached geometry, faster normal motion, halftone
and shaded-edge styles, and fixes a reproduced banking fault. If runtime v2.1
is already installed, **replace both DCK and APC; no UF2 reflash is needed**.

In Picture mode:

| Key | Action |
|---|---|
| 5 / 6 / 7 / 8 | Rotate left / down / up / right, retaining the current style |
| CAPS SHIFT + rotation | Fine adjustment |
| M / R / N / F | Magnify / reduce / near / far, retaining the current style |
| H | Live hidden-line view |
| S | Original light/shading prompts, followed by live shaded rotation |
| T | Cycle 65-level Bayer → nine-tile Pattern → Bayer shading with visible edges |
| W | Wireframe |
| Q | Original return/back action |

The screen includes a W/T/rotation hint. Release mode keys between presses;
rotation repeats while held. Geometry uploads once per view/edit transition or
module replacement; ordinary camera changes update only parameters. Normal
rotation now uses 12 units; CAPS SHIFT uses three. Camera zoom/depth use 20/5.

v0.1 used F4/FF port readback as saved banking state. Unstable F4 readback can
therefore restore a mapping that hides the HOME bridge and stack. This fault
is reproduced in the banking regression. v0.2 uses VU-3D's known HOME/normal-
video mapping contract and returns with exact SP and mappings without reading
those ports. This fixes a reproduced fault; it does not establish that every
reported hardware exit had that cause. Held-key and style-switch stress tests
supplement the actual ARM integration test.

This is the original finished TS2068 VU-3D cartridge with a loadable native
PicoCart renderer. Its menus, figure editor, wineglass example, camera and colour
controls, file commands, Keep and Print paths remain in the original Z80
program. The original direct keyboard fix is retained. It is not a backport of
the WU-3D web application.

## Install

1. Install **picocart-runtime-v2.1.uf2** through the PicoCart RP2350 BOOTSEL
   procedure. This is PicoCart firmware, not Megabank or TSPico firmware.
2. Copy **VU-3D-PicoCartAccel.dck** and **VU-3D-PicoCartAccel.apc** together to
   the normal PICOCART storage drive. Keep their matching base names. Eject the
   drive normally, start the TS2068 with MENU held, and select the DCK.
3. Use VU-3D as before. For the example: `2`, `X`, `6` displays the wineglass;
   `P`, `S`, `A`, `L`, `G` requests shading. Release each key between presses.

No board was flashed during development. This is an emulator-verified build for
physical testing. Keep the previous UF2 and working cartridge available.

The new UF2 is needed once for generic input packets and clipped single-bitmap
PUSH output. Later renderer updates can replace the APC alone unless the bridge
or protocol also changes. The UF2 contains no VU-3D renderer or model data and
also executes the existing ABI-2 Flight, Detail and Pattern modules. Absent or
incompatible firmware, a missing APC, or a failed request falls back to the
original renderer.

## Rendering and files

The original vertex and polygon pools, rotation matrix, magnification, depth,
view centre and light selection are sent to the APC. The ARM module performs
transformation, projection, concave polygon triangulation, near-plane clipping,
visibility and rasterization. Hidden lines use a depth buffer. Shading uses flat
lighting and ordered Bayer dithering. Pictures are not bit-identical to the
original integer renderer. The Shade prompts remain; T adds halftone and
shaded-edge styles. Continuous WebGL grayscale is not reproduced on this
one-bit display.

The monochrome path compiles the result into Z80 `LD BC/HL` + `PUSH` strips. Only bitmap
scanlines **24–183** are drawn. Menu/status text, normal attributes, BASIC
workspace, keyboard scanner and program memory remain intact. This is the
original **256×192 normal display mode**; no ULA+ or ECM display is required for
that fallback. The detected gray viewer uses both ECM planes as described above.
Transfers are not video-synchronized screen swaps.

The APC is 7,824 bytes and uses 192,944 bytes of module RAM. Scratch arrays are
in module BSS; compiler stack usage reports 424 bytes for the entry path, with
bounded helpers (up to 40 bytes each). No firmware-resident application callback
is used.

Both BASIC USR gateways remove hooks before returning to BASIC and reinstall
them before entering a loaded program. VU-3D can save code as well as data:
full code saves therefore retain the original cartridge's render entry bytes.
File commands and their original formats are retained. Gateway tests verify
hook removal, BC result preservation and reinstallation. Actual tape/TSPico
file I/O, printer I/O and a physical save/load round trip remain untested.

## Performance and validation

The built-in wineglass at its initial view was measured with the real TS2068
ROMs and original cartridge. The accelerated test executes the actual relocated
ARM APC through the compiled PicoCart runtime, mapped-memory protocol and
actual generated Z80 PUSH stream.

| Operation | Original Z80 | Accelerated model | Estimated speedup |
|---|---:|---:|---:|
| Initial wireframe/model upload | 1,850 ms | 82.5 ms | 22.4× |
| Cached wireframe camera update | — | about 21 ms | — |
| Shaded picture with cached model | 34,005 ms | about 30 ms | about 1,100× |
| Cached hidden-line update | — | about 36 ms | — |

Accelerated totals include model upload, bridge execution, ARM processing,
instruction compilation and PUSH drawing, excluding test-worker waiting.
Clocks: 3.528 MHz Z80, 150 MHz RP2350. PUSH drawing itself is about 9.4–9.6 ms.
Physical bus service, contention, USB housekeeping and core scheduling latency
remain unmeasured. These are **cycle-model estimates, not hardware measurements
or continuous frame-rate claims**. The rasterizers differ: this compares the
same application operation, not identical instructions or pixels.

Tests cover startup, wire/shade/hidden modes, camera movement, exact viewport
transfer, preserved scanner/chrome/code, restored mappings, file gateways,
concave triangulation, clipping, malformed input, module relocation/BSS and
corrupted-update rejection. Legacy two-plane PUSH tests pass. The same new
firmware also passes Flight → Pattern → Detail switching and exact ECM copies.

Remaining hardware checks: named-pair menu loading, render styles and palette
ramps, highres output, held view keys, menu return, file/printer I/O and measured
timing. Emulator validation covers the implemented highres and ECM paths.

## Memory contract

| Chunk | DOCK contents | Runtime use |
|---|---|---|
| 0, 0000–1FFF | Compressed original media | Startup source; generated PUSH code later |
| 1, 2000–3FFF | Compressed original media | Startup source; generated PUSH code later |
| 2, 4000–5FFF | Remaining compressed media | Mapped for individual source reads; HOME visible for decoded writes |
| 3, 6000–7FFF | Absent | HOME bridge at 6200; private stack below 67F0; original bootstrap 6840, decoder 6900, scanner 69C0; copy hook 6A40 |
| 4, 8000–9FFF | BASIC/decoder; resident helpers at 8600 | Startup; available to compiled PUSH code afterwards |
| 5, A000–BFFF | RAM, MBPC marker/mailbox | Protocol, including B180 input packets |
| 6, C000–DFFF | Absent | HOME model ends C832; C900 viewer, staged footer/template and D8F0 stack use projected-polygon scratch during isolated viewing |
| 7, E000–FFFF | RAM with initial bridge and F800 viewer sources | E000–F7FF workspace backup during isolated viewing |

The original BASIC AROS ownership byte remains EFh, with low chunks HOME at OS
handoff. The decoder runs with DI, maps a single source chunk per byte and
returns to HOME before each decoded write. The bridge saves the caller's stack
and switches to its private HOME stack before **F4=30h**. Drawing uses **F4=33h**;
the compiler restores SP and jumps to its adjacent HOME return stub before the
bridge restores F4=0/FF=0. The bitmap destination remains HOME. The original render
path uses DI and direct scanning; no interrupt handler is added.

## General runtime extension

The MBN2 ABI and its 64-byte input buffer are unchanged. Feature bit **10h** in
B107 advertises these additions. Input byte zero remains the runtime key byte.

| Command | Contract |
|---|---|
| 12 | Copy 1–64 bytes from B180 into input, length at B114/B115; zero-pad the rest and acknowledge after copying. Reject while a prepared frame owns input. |
| 13 | Run without publishing/replacing the live DOCK stream. Activates a validated paired module if needed. Useful for application upload packets. |
| 11, extended | B116/B117: saved-SP cell, immediately followed by return stub. B118: 0 = two ECM planes, 1 = bitmap only. B119/B11A: first inclusive/last exclusive logical scanline; zero bottom means 192. Old-client defaults are unchanged. |

Saved-SP cells must be in HOME 6000–7FF8 or C000–DFFE. Invalid configuration
retains the previous valid settings. Requests use existing sequence/ack and
error status. These extensions are application-neutral.

VU-3D's application-owned packet format is documented in
`modules/vu3d_accel.c`: opcode at byte 1, offset at 2–3, length at 4, up to 59
bytes at 5–63. Opcode 1 updates model RAM; opcode 2 renders.

## Build

From the project root with the existing WSL toolchains:

```
wsl bash tools/build_vu3d_accel.sh --firmware
wsl bash tools/build_vu3d_accel.sh --test
wsl bash tools/build_cycle_runner.sh
```

Run `tests/test_vu3d_accel.mjs` with modern Node for the WSL ARM/Z80 integration
test. `tests/benchmark_vu3d_original.mjs` measures the original. Existing
`tests/test_compiled_transfer.js` and `tests/test_loadable_runtime.py` cover
legacy output and unrelated modules. `tools/package_vu3d_accel.py` creates the
release ZIP and comparison after the tests produce their evidence.

For sustained input, add `--desktop --stress` to the integration test. It runs
the real Z80 bridge and native C renderer/compiler across all live styles,
checks repeated normal/fine rotation and rejects unexpected HOME resets or
application exits. The v0.2 run completed 601 renders. The separate default run
executes the deployed ARM module for all five modes. To reproduce the banking
regression, build `--bank-repro` and run `tests/test_vu3d_bank_restore.mjs` with
modern Node; the preserved v0.1 bridge is a source fixture.

v0.9 profiling: `tests/test_vu3d_accel.mjs --ula --profile` records frame cycles
and saves the first model/camera for gray4, color8 and highres. Existing replay
inputs are preserved. `tests/benchmark_vu3d_views.mjs APC_PATH TAG` uploads each
captured input, measures three ARM renders plus full PUSH compilation per
flat/smooth case, executes the PUSH code, and writes its exact viewport bytes.
Use tags `baseline` and `optimized` to enable the byte comparison. The included
`evidence/vu3d-baseline.apc` is v0.8 for benchmarking only; install the root v0.9
DCK/APC pair. Copy replay evidence to build/ before running from the source tree.
`--desktop --ula --stress` exercises sustained green8/highres input and cached
header invariance; `--tints` verifies all eight tint keys.

Resident helpers use HOME 6800–68EF, an already executed bootstrap area below
the 6900 decoder. The still-live BASIC continuation at 6A40 and above is kept.
The isolated viewer preserves its quality preference byte at 6800 and may clear
the Picture Gouraud mode when V was switched off; the rest of DF2's backup is
restored byte for byte. Its source is
in DOCK F800 so the E000 workspace backup cannot overwrite later re-entry code.

References: [WU-3D source](https://github.com/josef-jelinek/WU-3D/blob/main/index.html)
(`antialias: true` and camera controls); the original
[TS2068 Technical Manual](https://device.report/m/1dc234a90e0a0a4909414d23f9dbfa619954ecb352b23266185180d4a7e167b5.pdf)
documents TS2040 port FB. The unmodified printer-presence convention is also
described in the [ZX Printer instructions](https://speccyalista.hu/letoltes/mediatar/kezikonyvek/ZXPrinter_Instructions.pdf).

The builder requires the final `../cartridges/VU-3D.dck`, SHA-256
`a0610cab84f05ae3dcbbc70c4134bdd5d2caf83ff0270f3c73071a7f15e6826c`.
It refuses other revisions, relocates compressed streams without recompressing
them and creates a separate cartridge. The original is not modified; its
conversion builder was not recovered.

Original VU-3D: Psion / Timex. Cartridge conversion: Jon Becker with ChatGPT
assistance. WU-3D and TSRun: Josef Jelinek. v0.3 adapts WU-3D's public-domain
Bayer matrix and pattern tiles; its Unlicense is included under references/wu3d.
The native renderer and bridge are project source. Original software and ROMs
retain their rights. The repository license does not relicense VU-3D.
