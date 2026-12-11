# Accelerator demonstration examples

These are repeatable walkthroughs for an initial post or release demonstration. They describe implemented behavior, not newly measured hardware performance. Use matching DCK/APC pairs and the board-specific firmware. Current VU-3D needs PicoCart runtime v2.1, which also runs the ABI-2 Flight and Pattern examples.

## Terrain: change the application without reflashing

1. Copy `Terrain Flight Demo.dck` and `Terrain Flight Demo.apc` to PICOCART. Start the DCK through MENU.
2. Use either native TS2068 joystick: left/right banks, forward descends, pull back climbs, fire increases throttle. Keyboard alternatives are O/P, Q/A and Space. Fly level, bank, then descend toward a ridge.
3. Press H to return to BASIC standby. Restart through the normal PicoCart menu workflow and select the matching `Pattern Demo.dck`/`.apc` pair.
4. Show its unrelated animated pattern and changing palette using the same installed runtime. The application changed; the UF2 did not.

Suggested caption: “Flight physics, terrain generation and rendering live in the loadable module. Pattern is a separate native application using the same generic runtime.”

For source reproduction: `wsl bash tools/build_v2.sh` builds Flight, Detail and Pattern pairs plus the board runtimes. For this demonstration on a v2.1 installation, retain that newer runtime rather than replacing it with an older packaged UF2.

## Terrain: geometry quality versus transport cost

1. Add the matching `Terrain Flight Detail.dck`/`.apc` pair.
2. Compare Fast (the default Flight Demo) and Detail at a similar level, banked and near-ridge view. Detail uses denser geometry; both retain the full display resolution and the same two-plane frame size.
3. Record runtime version, view, render time and complete frame period separately if collecting measurements. Do not describe a lower render time as an equal increase in displayed fps.

Suggested caption: “Fast changes mesh density, not display resolution. The processor's rendering work and the Z80's display transfer are separate costs.”

The Megabank variant uses `terrain-flight-v2-megabank.tap` from `build_v2.sh`, or `megabank/terrain-flight.tap` in the ABI-2 ZIP, with the Megabank runtime. It uploads the embedded AMB through FCh/FDh. It does not exercise PicoCart's compiled PUSH path. Repack a TAP when its embedded module changes; copying an APC beside it does not update the TAP.

## VU-3D: accelerate an existing application

1. Install the matching v0.12 `VU-3D-PicoCartAccel.dck`/`.apc` pair with runtime v2.1. See the [VU-3D guide](VU-3D-PicoCartAccel.md) for installation.
2. Release keys between presses. Use `2`, `X`, `6` to display the built-in wineglass, then `P`, `S`, `A`, `L`, `G` for the documented shading workflow.
3. In Picture, press V to select GOURAUD directly. Rotate with 5–8; CAPS SHIFT gives finer movement. M/R changes magnification and N/F changes distance. The selected shading remains active.
4. Compare W wireframe and the T style cycle. Keep the original editor and camera controls visible in the demonstration.

Suggested caption: “VU-3D remains a Z80 application. Its native module receives geometry and camera data, renders the view, and returns output through an application bridge. Model data is cached for ordinary camera updates.”

## VU-3D: video capability and recovery

1. With compatible ULA+/ECM video, open the isolated viewer with G from Picture. C cycles gray/green/red ramps; I then 0–7 selects a tint. H switches ECM/highres; V toggles Gouraud.
2. Rotate, then press Q to restore Picture and its workspace/video state. Exercise another view after returning.
3. Separately demonstrate the no-compatible-ULA+ configuration: Gouraud uses Bayer dithering in the normal 256×192 display and selected ink/paper colours. This is still native acceleration; ULA+ is not required for that path.

Suggested caption: “The accelerator and the video enhancement are independent roles. ECM adds palette ramps; normal-display Gouraud remains available without ULA+.”

For a post, capture the same model and camera when comparing styles. Label cycle-model timings as estimates and avoid a headline speedup that mixes monochrome, ECM and highres paths. The detailed guide records both methodology and limitations. Actual tape/printer I/O and physical save/load still need testing.
