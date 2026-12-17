# PicoCart ordinary-overwrite detection

Integration note: this guide records the original development milestone. For this fork, use [the current build/API guide](accelerator-current.md). Adapter paths are now firmware/romemu; historical build paths and measured results below refer to the source project, not a new certification of this combined build.


The experimental 2.7.1 USB-reload firmware fixes two startup-loader defects:

* Same-name/same-size copies with preserved FAT timestamps could leave the
  old cartridge selected or staged. Root cartridge candidates now have a
  complete-file 64-bit FNV-1a fingerprint, so content changes participate
  in selection. Changes at the end of a file count too.
* A failed DCK parse could overwrite the staging workspace while an older
  ready flag remained set. The main loop now replaces that flag with the
  scan's success result. Every post-update scan reloads the selected file,
  even if its metadata and contents are unchanged, repairing stale staging.

Scans still occur after the existing USB idle interval or eject, after
flushing the flash cache and outside an emulator's native-storage lease.
The running bus image is not replaced: activation remains on the next
2068 startup or an explicit cartridge-menu selection. The remembered-cart
and menu selection rules are retained. Hashing uses a fixed 128-byte buffer,
not an extra cartridge-sized allocation. A fingerprint is change detection,
not a cryptographic integrity guarantee.

Only root .DCK/.BIN/.ROM candidates are examined. APC files and C64 media
inside /C64 cannot become TS2068 boot cartridges. Copy the matching DCK,
APC and companion runtime together, then safely eject as usual. There is
no longer a requirement to give the DCK a fresh timestamp or copy it last.
Powering the 2068 during an unfinished copy is still unsupported.

## Installation

This is PicoCart firmware, not a C64 application file. It does not install
by copying it onto the normal PICOCART/F: filesystem.

1. Back up the files on PICOCART before a firmware update.
2. With the 2068 off, hold the PicoCart RP2350's BOOTSEL button while
   connecting USB. Use BOOTSEL, not the cartridge-menu button.
3. Copy `PicoCart_IO_PUSH_2.7.1_USB_Reload_Experimental.uf2` onto the RP2350
   bootloader drive. The board reboots into the updated firmware.
4. Test an ordinary overwrite with the old FAT date/size preserved, eject,
   then start the 2068. Physical validation is still required.

UF2 blocks are confined below flash offset 0x80000. The PICOCART filesystem
starts at 0x80000 and settings are near the end of flash; this update writes
neither region. The existing C64 DCK/APC/core need no format changes.

## Source and verification

`firmware/usb-reload` contains the changed loader/main sources, their
unmodified baselines and upstream MIT license. `tools/build_reload_firmware.py`
builds in an isolated workspace using the adjacent QLEmu2068 toolchain;
it does not edit that project. The diff is `dist/picocart-usb-reload.patch`.

Run `bash tools/test_cart_reload.sh` under WSL. Tests compile the actual
loader and real FatFs against a private, in-memory FAT12 volume, under
ASAN/UBSAN. They cover same-size/same-date overwrites of selected and
nonselected cartridges, EOF changes, split copies, reused staging,
invalid/incomplete then completed DCKs, and companion/subdirectory filtering.
The preserved-metadata regression fails against the original loader.
Firmware compilation and UF2 address checks complement these tests; they
do not establish the cause of every striped startup screen.
