# Current experimental accelerator integration

This branch incorporates the local QL runtime extensions through the v2.10
experiment and the C64 v2.7.1 USB-reload fix. These are development lineages,
not a new stable upstream release. Native ABI 2 and transport ABI 1 remain;
the 64-byte legacy service prefix and 48-byte call descriptor are unchanged.
The baseline source now supports 32,768-byte complete APC files, SYSTEM v1,
MEMORY v1 and commands 19/20. Legacy modules and commands 1–13 retain their
contracts. Optional services must be queried on the actual installed firmware.

## Build profiles

Set `PICO_SDK_PATH` to Pico SDK 2.2.0 (including TinyUSB), and optionally set
`CMAKE`. Install Arm GNU Embedded GCC, a native C compiler, Python 3 and Pasmo.

```sh
bash tools/build_loaders.sh
bash tools/build_examples.sh
bash tests/run.sh
bash tests/run_extended.sh
bash tools/build_picocart_runtime.sh
bash tools/build_extended_runtime.sh --cpu
```

The baseline script builds SYSTEM/MEMORY with optional services OFF. The
extended script enables storage, generic presentation and attribute PUSH;
`--cpu` additionally generates the MIT-licensed experimental resident 68000
core. Omit `--cpu` for a generic runtime without that CPU. The CPU-specific
service is private, opt-in and not a portable ACX contract. The optional
`EXPERIMENTAL_68008_BUS` timing model remains OFF unless explicitly selected
through CMake. Its QL behavior belongs to the experiment.

Both profiles default to no built-in cartridge. Copy matching DCK/APC pairs
onto the normal drive. The new output filenames are
`build/picocart-runtime-base-experimental.uf2` and
`build/picocart-extended-experimental.uf2`; historical v2.1 downloads are not
overwritten. UF2 conversion rejects writes beyond firmware offset 0x80000.
Building does not flash a board or publish a release.

## Native and Z80 API selection

Use `firmware/accelerator_v2.h`, `include/accelerator_ext.h`,
`include/accelerator_io.h` and `include/presenter_mailbox.h` from this branch.
The extended table is 68 bytes on ARM: call `acx_services_available`, then
`query(id, 1, &bytes)` and check the returned version/size before accessing it.
SYSTEM and MEMORY are always present here. STORAGE and private MODULE_PUSH
exist only with `EXPERIMENTAL_IO_PUSH`. ACX VIDEO/DRAW/AUDIO/INPUT/STATE and
ASSETS are not implemented by this integration; the generic presenter is a
mailbox endpoint, not a VIDEO table. Ticket operations remain unsupported.

The arena is still 212,992 bytes, shared by native image/BSS and MEMORY
allocations. The latter use the aligned unused tail, up to 16 live handles.
Mappings persist until unmap or valid module replacement. Invalid updates
preserve the active module and allocations. The 2 ms deadline is advisory,
not preemption. Legacy buffers remain 64 input, 12,288 result and 64 palette
bytes; input byte zero carries keys.

After MBSTART, require B107 bit 6 for command 19 (`ACL1` resource descriptor)
and bit 7 for command 20 (`MEM1` memory descriptor). Discovery shares the
existing one-request sequence/ACK protocol and must not overwrite owned
output. Never infer optional native tables from a version string alone.

Use `tools/extended/package.py module.elf module.apc --extended` or `--memory`
for the 32 KiB envelope. The memory flag includes required capabilities
0x100/0x200. The original `tools/module_v2.py`/`algorithm.py` remain the v2.1
16 KiB workflow for legacy demos. `package.wrap` accepts a DCK binding hash;
do not accidentally drop an application's required pairing when repackaging.

## Presentation and storage

- [MEMORY contract](module-memory.md): allocation, leases and stale handles.
- [Generic presenter](presenter-mailbox.md): commands 21–25, bounded pages,
  generation/page acknowledgement and immutable prepared frames.
- [Storage and module PUSH](storage-and-module-push.md): synchronous bounded
  file I/O, exclusive USB/native leases, and commands 26–28. Storage includes
  the v2.9 retained FIL/cache and durable-write changes.
- [USB reload fix](PICOCART_USB_RELOAD.md): full-file change detection even
  when size/date are preserved, and refreshing next-boot staging after scans.

Legacy command 11 still compiles the returned frame in firmware. Separately,
MODULE_PUSH (private ID 0x50555348) accepts trusted module-generated Z80 code
during RUN. Keep its arena buffer immutable until matching ACK/abort; publish
with 26, acknowledge the 32-bit token with 27, or abort with 28. The saved SP
must be HOME C000–DFFE and the stream needs DI and the required return tail.
These checks do not validate arbitrary instruction bodies.

STORAGE has one logical file, transfers up to 512 bytes, paths up to 95
characters, and listing limits of 256 records. Claim only after USB eject or
disconnect. Release/replace flushes and invalidates handles; never interleave
PC ownership and module I/O. Handle short reads/writes and error results.

## Provenance and verification

[Source manifest](accelerator-source-provenance.json) records imported source
hashes before path adaptations. Imported detailed guides describe their
original milestones; their historical measurements do not certify this new
combined build. The self-contained native suite covers 32 KiB boundaries,
invalid-update retention, memory ownership, compiled drawing, generic page
bounds, real FatFs storage and preserved-metadata cartridge overwrites.
Firmware builds additionally check linkability and UF2 bounds. Physical bus,
USB endurance and interrupt-inclusive stack high-water testing remain separate.

The combined `--cpu` build checked during this integration uses 263,456 flash
bytes before UF2 block padding. Its linker symbols leave 2,388 bytes between
`__end__` and `__HeapLimit`, with separate 2 KiB core stacks. This is static
capacity, not measured operating free heap or a worst-case stack guarantee.
Do not add resident services without rechecking the complete memory budget.
