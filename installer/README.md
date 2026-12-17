# Web installer

A static page that installs the cart firmware from the browser:
**https://timex-sinclair-projects.github.io/2068PicoCart/**. Desktop Chrome or Edge.

1. **Board.** Rev 0.3 or rev 0.1. Rev 0.3 is built with its own board header (`picocart_rev03`: RP2350B,
   PSRAM chip select on GPIO47, white LED at 100%); rev 0.1 dims the white LED to 3%. Rev 0.2 boards haven't
   been made, so there's no rev 0.2 build. A board missing from `manifest.json` can't be picked.
2. **BOOTSEL.** Web Serial opens the cart's serial port at 1200 baud, and the firmware restarts into the
   boot ROM (`PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE`). Or the user holds BOOT while plugging in.
3. **Install.** WebUSB/PICOBOOT erases, writes and reads back the firmware, then reboots. If the boot ROM
   can't be opened, the page writes the UF2 onto the `RP2350` drive through the File System Access API
   instead, as a drag would.

The page never touches the `PICOCART` drive (from 0x080000) or the settings log. The SDK's RP2350 UF2s
carry an extra block in the "absolute" family at 0x10FFFF00 (the RP2350-E10 workaround). A plain
UF2-to-buffer conversion would span 16 MB from 0x10000000 and erase the drive; `uf2Image()` in
[flasher.js](flasher.js) drops that block and refuses any image that reaches past 0x080000.
[test/uf2.test.mjs](test/uf2.test.mjs) checks this, and CI runs it on every build.

Before writing, the page looks for `PicoCart Drive` in the flash (or in `CURRENT.UF2` on the boot drive)
and asks before installing on a board that doesn't have it: a new cart, or another RP2350 board such as
a TS-Pico v3 card.

## Files

| File | |
|---|---|
| `index.html`, `installer.css` | the page, in the user's manual's look |
| `app.js` | the steps |
| `flasher.js` | UF2 parsing, WebUSB and drive writing, the 1200-baud reset. Adapted from the TS-Pico web updater (`tspico-firmware-build/web-updater/flasher.js`) |
| `vendor/picoflash/` | Pico⚡Flash's PICOBOOT library, MIT, © Piers Finlayson |
| `build-payload.sh` | puts a release's UF2s and `firmware/manifest.json` beside the page |
| `test/uf2.test.mjs` | `node installer/test/uf2.test.mjs [uf2 ...]` |

## Deployment

[firmware.yml](../.github/workflows/firmware.yml) builds both UF2s on every push. A `v*` tag also
publishes a GitHub Release with them. [pages.yml](../.github/workflows/pages.yml) then publishes this
page to GitHub Pages with the latest release's UF2s beside it: the page fetches them same-origin, since
release downloads send no CORS headers. One-time setup: **Settings → Pages → Source → GitHub Actions**.

To release: `git tag v1.2.3 && git push origin v1.2.3`.

## Run it locally

Web Serial and WebUSB need a secure context, which includes `http://localhost`:

```bash
installer/build-payload.sh installer v0.0-test https://example.invalid 2026-01-01 <dir with picocart-rev0.{1,3}.uf2>
python3 -m http.server 8000 --directory installer
```
