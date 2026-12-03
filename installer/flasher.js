/*
 * 2068 PicoCart installer: writing the firmware to a cart in BOOTSEL.
 *
 * Adapted from the TS-Pico web updater (timex-sinclair-projects/
 * tspico-firmware-build, web-updater/flasher.js). Two ways in:
 *
 *   UsbBootsel    WebUSB + PICOBOOT (vendor/picoflash). Erases, writes,
 *                 reads back and reboots, with no drive and no drag. The
 *                 RP2350 boot ROM carries Microsoft OS descriptors, so this
 *                 needs no driver on Windows either.
 *   DriveBootsel  File System Access API on the RP2350 drive: the UF2 is
 *                 written onto it, as a drag would. Desktop Chrome/Edge on
 *                 macOS and Linux.
 *
 * Neither path touches the PICOCART drive or the settings log. The firmware
 * area is the first 512 KB of flash (README: Flash layout); the drive starts
 * at 0x080000. UsbBootsel refuses any image that reaches past it.
 *
 * The SDK's RP2350 UF2s start with one extra block in the "absolute" family
 * (0xE48BFF57) at 0x10FFFF00, the boot ROM's RP2350-E10 workaround. A naive
 * UF2-to-buffer conversion spans from 0x10000000 to there, 16 MB, and would
 * erase the PICOCART drive along the way. uf2Image() keeps only the blocks
 * for the RP2350 Arm image.
 */

import { Picoboot } from './vendor/picoflash/picoboot.js'

export const FLASH_BASE = 0x10000000
export const FIRMWARE_END = FLASH_BASE + 0x80000     // the PICOCART drive starts here
const FAMILY_RP2350_ARM_S = 0xE48BFF59
const FAMILY_ABSOLUTE = 0xE48BFF57
const UF2_FLAG_NOT_MAIN_FLASH = 0x00000001
const UF2_FLAG_FAMILY = 0x00002000
const SECTOR = 4096
const ERASE_CHUNK = 64 * 1024
const WRITE_CHUNK = 16 * 1024
// Strings every PicoCart firmware carries: the USB interface names.
const PICOCART_MARKS = ['PicoCart Drive', 'PicoCart Serial']

export const sleep = (ms) => new Promise((r) => setTimeout(r, ms))

/** Parse a UF2 into the flash image it writes: { address, data }. Only RP2350
 *  Arm blocks for main flash are kept (the E10 block is dropped); anything
 *  else, or an image outside the firmware area, is an error. */
export function uf2Image(bytes, name = 'firmware') {
    if (bytes.length < 512 || bytes.length % 512) throw new Error(`${name} is not a UF2 (size ${bytes.length})`)
    const blocks = []
    let lo = Infinity, hi = 0
    for (let off = 0; off < bytes.length; off += 512) {
        const v = new DataView(bytes.buffer, bytes.byteOffset + off, 512)
        if (v.getUint32(0, true) !== 0x0A324655 || v.getUint32(4, true) !== 0x9E5D5157 ||
            v.getUint32(508, true) !== 0x0AB16F30) {
            throw new Error(`${name} is not a UF2 (bad magic in block ${off / 512})`)
        }
        const flags = v.getUint32(8, true)
        const addr = v.getUint32(12, true)
        const size = v.getUint32(16, true)
        const family = flags & UF2_FLAG_FAMILY ? v.getUint32(28, true) : null
        if (flags & UF2_FLAG_NOT_MAIN_FLASH) continue
        if (family === FAMILY_ABSOLUTE) continue
        if (family !== FAMILY_RP2350_ARM_S) {
            throw new Error(`${name} is not an RP2350 Arm UF2 (family ${family === null ? 'none' : '0x' + family.toString(16)})`)
        }
        if (size > 476) throw new Error(`${name}: block ${off / 512} is malformed`)
        blocks.push({ addr, data: bytes.subarray(off + 32, off + 32 + size) })
        lo = Math.min(lo, addr)
        hi = Math.max(hi, addr + size)
    }
    if (!blocks.length) throw new Error(`${name} has no RP2350 image in it`)
    if (lo !== FLASH_BASE || hi > FIRMWARE_END) {
        throw new Error(`${name} reaches outside the firmware area (0x${lo.toString(16)}–0x${hi.toString(16)}); ` +
            'it would overwrite the PICOCART drive, so it was not written')
    }
    const data = new Uint8Array(hi - lo).fill(0xFF)
    for (const b of blocks) data.set(b.data, b.addr - lo)
    return { address: lo, data }
}

function hasMark(bytes) {
    const text = new TextDecoder('latin1').decode(bytes)
    return PICOCART_MARKS.some((m) => text.includes(m))
}

// ---------------------------------------------------------------------------
// WebUSB / PICOBOOT
// ---------------------------------------------------------------------------
export class UsbBootsel {
    static supported() { return typeof navigator.usb !== 'undefined' }

    /** Ask for the device (needs a click). Throws if cancelled or it won't open. */
    static async request() {
        return await UsbBootsel.open(await Picoboot.requestDevice())
    }

    /** A BOOTSEL device this page already has permission for, or null. Polls
     *  up to `ms`: a reboot into BOOTSEL takes a second or two. */
    static async find(ms = 0) {
        const end = Date.now() + ms
        for (;;) {
            const list = await Picoboot.getDevices()
            for (const pb of list) {
                try { return await UsbBootsel.open(await pb) } catch (_e) { /* still enumerating */ }
            }
            if (Date.now() >= end) return null
            await sleep(500)
        }
    }

    static async open(pb) {
        const conn = await pb.connect()
        await conn.setExclusiveAccess(1)       // keep the OS off the boot drive while we write
        await conn.exitXip()
        return new UsbBootsel(pb, conn)
    }

    constructor(pb, conn) {
        this.pb = pb
        this.conn = conn
        this.kind = 'usb'
        this.chip = pb.target && pb.target.type === 'RP2350' ? 'RP2350' : 'RP2040'
    }

    describe() { return `the USB bootloader (${this.pb.getInfo()}, ${this.chip})` }

    /** Does the flash hold PicoCart firmware now? (false for a blank cart, or
     *  another board's firmware.) */
    async looksLikePicoCart() {
        for (let off = 0; off < FIRMWARE_END - FLASH_BASE; off += WRITE_CHUNK) {
            const back = await this.conn.flashRead(FLASH_BASE + off, WRITE_CHUNK)
            if (hasMark(back)) return true
            if (back.every((b) => b === 0xFF)) return false     // past the end of the image
        }
        return false
    }

    /** Erase what the image covers, write it, read it back. */
    async writeUf2(bytes, name, progress = () => {}) {
        if (this.chip !== 'RP2350') throw new Error(`this is an ${this.chip}, not a PicoCart (RP2350)`)
        const { address, data } = uf2Image(bytes, name)
        const len = Math.ceil(data.length / SECTOR) * SECTOR
        const img = new Uint8Array(len).fill(0xFF)
        img.set(data)
        const total = 3 * len
        let done = 0
        const tick = (n, what) => progress((done += n) / total, what)
        for (let off = 0; off < len; off += ERASE_CHUNK) {
            const n = Math.min(ERASE_CHUNK, len - off)
            await this.conn.flashErase(address + off, n)
            tick(n, 'Erasing')
        }
        for (let off = 0; off < len; off += WRITE_CHUNK) {
            const chunk = img.subarray(off, off + WRITE_CHUNK)
            await this.conn.flashWrite(address + off, chunk)
            tick(chunk.length, 'Writing')
        }
        for (let off = 0; off < len; off += WRITE_CHUNK) {
            const back = await this.conn.flashRead(address + off, Math.min(WRITE_CHUNK, len - off))
            const want = img.subarray(off, off + back.length)
            for (let i = 0; i < want.length; i++) {
                if (back[i] !== want[i]) throw new Error(`verify failed at 0x${(address + off + i).toString(16)}`)
            }
            tick(back.length, 'Verifying')
        }
    }

    /** Boot the new firmware. The device drops off USB. */
    async reboot() {
        try { await this.conn.reboot(100) } catch (_e) { /* it may go before it answers */ }
        try { await this.pb.disconnect() } catch (_e) { /* gone already */ }
    }

    async close() {
        try { await this.pb.disconnect() } catch (_e) { /* gone already */ }
    }
}

// ---------------------------------------------------------------------------
// File System Access API: the RP2350 boot drive
// ---------------------------------------------------------------------------
export class DriveBootsel {
    static supported() { return typeof window.showDirectoryPicker === 'function' }

    /** Ask the user to pick the boot drive (needs a click). */
    static async pick() {
        const dir = await window.showDirectoryPicker({ id: 'rp2350-boot', mode: 'readwrite' })
        const d = new DriveBootsel(dir)
        if (!(await d.present())) {
            throw new Error(`"${dir.name}" isn't the RP2350 boot drive (its INFO_UF2.TXT doesn't name an RP2350)`)
        }
        return d
    }

    constructor(dir) {
        this.dir = dir
        this.kind = 'drive'
        this.chip = null
    }

    describe() { return `the ${this.dir.name} drive` }

    async present() {
        try {
            const text = await (await (await this.dir.getFileHandle('INFO_UF2.TXT')).getFile()).text()
            this.chip = /RP2350/.test(text) ? 'RP2350' : /RPI-RP2/.test(text) ? 'RP2040' : null
            return this.chip === 'RP2350'
        } catch (_e) {
            return false
        }
    }

    async waitGone(ms) {
        const end = Date.now() + ms
        while (Date.now() < end) {
            if (!(await this.present())) return true
            await sleep(300)
        }
        return false
    }

    /** CURRENT.UF2 on the boot drive is the flash as it is: look in its first
     *  512 KB of payload for the PicoCart's marks. */
    async looksLikePicoCart() {
        try {
            const f = await (await this.dir.getFileHandle('CURRENT.UF2')).getFile()
            const n = Math.min(f.size, ((FIRMWARE_END - FLASH_BASE) / 256) * 512)
            const raw = new Uint8Array(await f.slice(0, n).arrayBuffer())
            const parts = []
            for (let off = 0; off + 512 <= raw.length; off += 512) parts.push(raw.subarray(off + 32, off + 32 + 256))
            const payload = new Uint8Array(parts.length * 256)
            parts.forEach((p, i) => payload.set(p, i * 256))
            return hasMark(payload)
        } catch (_e) {
            return false
        }
    }

    /** Write the UF2 onto the drive. The boot ROM acts on the blocks as they
     *  land and reboots on the last one, so Chrome's close/rename of its temp
     *  file can fail because the drive has gone: that is success, and the
     *  drive vanishing is how we know. */
    async writeUf2(bytes, name, progress = () => {}) {
        uf2Image(bytes, name)                  // same checks as the USB path
        progress(0.05, 'Writing')
        let err = null
        try {
            const fh = await this.dir.getFileHandle(name, { create: true })
            const w = await fh.createWritable()
            await w.write(bytes)
            progress(0.6, 'Writing')
            await w.close()
        } catch (e) {
            err = e
        }
        progress(0.8, 'Waiting for the cart to restart')
        if (!(await this.waitGone(15000))) throw err || new Error(`wrote ${name} but the cart didn't restart`)
        progress(1, 'Done')
    }

    async reboot() { /* a UF2 write reboots by itself */ }
    async close() {}
}

// ---------------------------------------------------------------------------
// USB serial: the running firmware restarts into BOOTSEL when the port is
// opened at 1200 baud (PICO_STDIO_USB_ENABLE_RESET_VIA_BAUD_RATE).
// ---------------------------------------------------------------------------
export const PICOCART_USB = { usbVendorId: 0x2E8A, usbProductId: 0x0009 }

export async function serialToBootsel() {
    const port = await navigator.serial.requestPort({ filters: [PICOCART_USB] })
    try {
        await port.open({ baudRate: 1200 })
        await sleep(200)
    } finally {
        try { await port.close() } catch (_e) { /* the cart has gone: expected */ }
    }
}
