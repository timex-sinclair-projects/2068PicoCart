# Draft post: loadable accelerators for the TS2068

The expanded publication article is [Giving the TS2068 a helping hand](picocart-acceleration-article.md), covering file loading, board adapters, PUSH transfers and the current demos. The shorter announcement draft follows.

I've been experimenting with using the processor on a TS2068 peripheral as a loadable coprocessor. The idea is to install a generic runtime once, then load native application modules alongside the Z80 program instead of building a new peripheral firmware for every algorithm.

There are two examples. Terrain Flight puts its flight model, terrain generation, rendering and palette in a module. VU-3D keeps the original Z80 editor and controls, but sends geometry and camera information to a native renderer. It adds live shaded rotation, Gouraud shading and optional enhanced-video views. A separate Pattern module helps demonstrate that the runtime itself is not a terrain engine.

PicoCart is particularly useful here because its processor serves the cartridge image from its own SRAM. The Z80 can access a mailbox and results through DOCK memory, and execute generated PUSH code to copy the picture into HOME display RAM. PicoCart does not write the TS2068 display by DMA: the Z80 still performs that transfer.

Full-screen ECM PUSH tests include bitmap and attributes: 12,288 bytes. Representative terrain takes about 28 ms of Z80 drawing; random data about 38 ms, depending on register-value reuse. Rendering the next frame overlaps drawing, so the steady-state budget is the slower stage plus compilation/publication overhead. That puts drawing-only ceilings near 35 and 26 frames/s, not verified application rates. Megabank's current INIR stream costs about 73 ms and its client serializes rendering and copying. A future PicoVideo could consider a selected memory window for direct Z80 data/code reads, bus-master DMA into HOME, or HDMI-local rendering. These are distinct hardware choices, all constrained by keeping HDMI output running; the expanded article compares their budgets.

The execution ABI is separate from that cartridge interface. Megabank has a backend using its FCh/FDh register interface and AMB files, while PicoCart uses paired DCK/APC files. A future PicoVideo with an onboard processor could implement another backend; the APV file family is reserved, but that runtime has not been built.

Could several accelerator boards coexist? In principle, yes, when their bus interfaces do not conflict and the host explicitly selects each one. PicoCart and Megabank use different interfaces. That is an architectural possibility, not a verified multi-board configuration: there is no automatic device discovery, arbitration or load balancing in this version. Two boards responding to the same ports or selected memory need an explicit selection scheme.

For an initial demonstration, I'll show Flight and Pattern on the same firmware, compare Fast and Detail terrain, then use the wineglass in VU-3D to show wireframe and live Gouraud rotation. Enhanced video is a separate capability: normal-display Gouraud works through Bayer dithering without ULA+.

This remains an experimental build for physical testing. The software validation includes actual ARM module execution and Z80 transfer code, but hardware bus timing, sustained USB responsiveness and multi-board operation remain to be checked. Published cycle-model results are estimates, not measured board frame rates.

The likely contribution would separate the generic runtime and module tools, the PicoCart and Megabank adapters, and the example applications. The architecture, compatibility boundaries and demonstration steps are documented in [the scheme](accelerator-scheme.md) and [examples](accelerator-examples.md). VU-3D and ROM material retain their original rights and need separate redistribution consideration.
