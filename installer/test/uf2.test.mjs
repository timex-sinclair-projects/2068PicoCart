// Host test for flasher.js's uf2Image(): the installer must never write past
// the firmware area into the PICOCART drive.
//   node installer/test/uf2.test.mjs [romemu.uf2 ...]
import { readFileSync } from 'node:fs'
import assert from 'node:assert/strict'
import { uf2Image, FLASH_BASE, FIRMWARE_END } from '../flasher.js'

function block(addr, data, family, n, total) {
    const b = new Uint8Array(512)
    const v = new DataView(b.buffer)
    v.setUint32(0, 0x0A324655, true); v.setUint32(4, 0x9E5D5157, true)
    v.setUint32(8, 0x2000, true); v.setUint32(12, addr, true); v.setUint32(16, data.length, true)
    v.setUint32(20, n, true); v.setUint32(24, total, true); v.setUint32(28, family, true)
    b.set(data, 32); v.setUint32(508, 0x0AB16F30, true)
    return b
}
const cat = (...bs) => { const o = new Uint8Array(bs.length * 512); bs.forEach((b, i) => o.set(b, i * 512)); return o }
const page = (x) => new Uint8Array(256).fill(x)

// the SDK's shape: an E10 block at the top of a 16 MB flash, then the image
let img = uf2Image(cat(block(0x10FFFF00, page(0), 0xE48BFF57, 0, 2),
    block(FLASH_BASE, page(1), 0xE48BFF59, 0, 2), block(FLASH_BASE + 256, page(2), 0xE48BFF59, 1, 2)))
assert.equal(img.address, FLASH_BASE)
assert.equal(img.data.length, 512)
assert.equal(img.data[0], 1); assert.equal(img.data[256], 2)

// an image that reaches the drive is refused
assert.throws(() => uf2Image(cat(block(FLASH_BASE, page(1), 0xE48BFF59, 0, 2),
    block(FIRMWARE_END, page(1), 0xE48BFF59, 1, 2))), /outside the firmware area/)
// an RP2040 image is refused
assert.throws(() => uf2Image(cat(block(FLASH_BASE, page(1), 0xE48BFF56, 0, 1))), /not an RP2350 Arm UF2/)
// not a UF2
assert.throws(() => uf2Image(new Uint8Array(512)), /bad magic/)
console.log('synthetic: ok')

for (const f of process.argv.slice(2)) {
    const bytes = new Uint8Array(readFileSync(f))
    const { address, data } = uf2Image(bytes, f)
    assert.equal(address, FLASH_BASE)
    assert.ok(address + data.length <= FIRMWARE_END)
    const text = new TextDecoder('latin1').decode(data)
    assert.ok(text.includes('PicoCart Drive'), `${f}: no PicoCart mark`)
    console.log(`${f}: ok, 0x${address.toString(16)} + ${data.length} bytes`)
}
