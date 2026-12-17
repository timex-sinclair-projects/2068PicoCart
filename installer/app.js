// 2068 PicoCart installer: the page's steps. The writing is in flasher.js.
import { UsbBootsel, DriveBootsel, serialToBootsel } from './flasher.js'

const $ = (id) => document.getElementById(id)
const REPO = 'https://github.com/timex-sinclair-projects/2068PicoCart'
const usbOk = UsbBootsel.supported()
const driveOk = DriveBootsel.supported()
const serialOk = typeof navigator.serial !== 'undefined'

let manifest = null
let board = null
const uf2Cache = {}

function log(msg) {
    const el = $('log')
    el.textContent += `${new Date().toLocaleTimeString()}  ${msg}\n`
    el.scrollTop = el.scrollHeight
    console.log(msg)
}

function status(id, msg, kind = '') {
    const el = $(id)
    el.textContent = msg
    el.className = 'status' + (kind ? ' ' + kind : '')
    if (msg) log(msg)
}

function busy(on) {
    for (const b of document.querySelectorAll('button')) b.disabled = on
}

// --- the release ------------------------------------------------------------

async function loadManifest() {
    try {
        const r = await fetch('firmware/manifest.json', { cache: 'no-cache' })
        if (!r.ok) throw new Error(`HTTP ${r.status}`)
        manifest = await r.json()
    } catch (e) {
        $('release').textContent = 'No firmware release is published yet.'
        $('downloads').innerHTML = `<li>See <a href="${REPO}/releases">the releases page</a>.</li>`
        log(`manifest: ${e.message}`)
        return
    }
    const date = manifest.published ? new Date(manifest.published).toLocaleDateString(undefined,
        { year: 'numeric', month: 'long', day: 'numeric' }) : ''
    $('release').innerHTML = `<span>Firmware <b>${manifest.version}</b></span>` +
        (date ? `<span>${date}</span>` : '') +
        `<span><a href="${manifest.url}">Release notes</a></span>`
    $('done-ver').textContent = manifest.version
    $('downloads').innerHTML = Object.entries(manifest.boards).map(([id, b]) =>
        `<li><a href="firmware/${b.file}" download>${b.file}</a> — ${id.replace('rev', 'rev ')} boards</li>`).join('')
}

async function getUf2() {
    const b = manifest.boards[board]
    if (uf2Cache[board]) return { bytes: uf2Cache[board], name: b.file }
    const r = await fetch(`firmware/${b.file}`, { cache: 'no-cache' })
    if (!r.ok) throw new Error(`couldn't download ${b.file} (HTTP ${r.status})`)
    const bytes = new Uint8Array(await r.arrayBuffer())
    if (b.size && bytes.length !== b.size) throw new Error(`${b.file} is ${bytes.length} bytes, expected ${b.size}`)
    if (b.sha256 && crypto.subtle) {
        const hash = [...new Uint8Array(await crypto.subtle.digest('SHA-256', bytes))]
            .map((x) => x.toString(16).padStart(2, '0')).join('')
        if (hash !== b.sha256) throw new Error(`${b.file} failed its checksum`)
    }
    log(`${b.file}: ${bytes.length} bytes`)
    uf2Cache[board] = bytes
    return { bytes, name: b.file }
}

// --- step 1: the board ------------------------------------------------------
// Rev 0.1 and rev 0.3 (rev 0.2 boards haven't been made). A board missing from
// the release's manifest can't be picked.

function pickBoard(value) {
    board = value
    localStorage.setItem('picocart-board', value)
    if (!usbOk && !driveOk) return
    $('s-bootsel').hidden = false
    getUf2().catch((e) => log(e.message))      // fetch ahead: Install needs a fresh click
}

for (const r of document.querySelectorAll('input[name=board]')) {
    r.addEventListener('change', () => pickBoard(r.value))
}

// --- step 2: BOOTSEL --------------------------------------------------------

function showInstall() {
    $('s-install').hidden = false
    $('b-drive').hidden = !driveOk
}

$('b-reset').addEventListener('click', async () => {
    if (!serialOk) {
        status('st-bootsel', "This browser has no serial port access. Use the button instead (below).", 'err')
        return
    }
    busy(true)
    try {
        status('st-bootsel', 'Restarting the cart…')
        await serialToBootsel()
        const dev = usbOk ? await UsbBootsel.find(6000) : null    // only if this page has used it before
        if (dev) await dev.close()
        status('st-bootsel', 'The cart is in BOOTSEL. Go on to step 3.', 'ok')
        showInstall()
    } catch (e) {
        if (e.name === 'NotFoundError') status('st-bootsel', 'No port chosen. Is the cart plugged in and showing the PICOCART drive?', 'err')
        else status('st-bootsel', `Couldn't restart it: ${e.message}. Use the button instead (below).`, 'err')
    } finally {
        busy(false)
    }
})

$('b-already').addEventListener('click', () => {
    status('st-bootsel', '')
    showInstall()
})

// --- step 3: install --------------------------------------------------------

async function install(dev) {
    log(`writing through ${dev.describe()}`)
    const { bytes, name } = await getUf2()
    status('st-install', 'Checking what the cart has on it now…')
    if (!(await dev.looksLikePicoCart())) {
        const go = confirm('This board has no PicoCart firmware on it now.\n\n' +
            'A new PicoCart, or one that was erased, has none: carry on.\n' +
            'If this is a TS-Pico or another RP2350 board, press Cancel.')
        if (!go) {
            await dev.close()
            status('st-install', 'Stopped. Nothing was written.', 'err')
            return
        }
    }
    const bar = $('progress')
    bar.hidden = false
    bar.value = 0
    await dev.writeUf2(bytes, name, (f, what) => {
        bar.value = f
        if (what) $('st-install').textContent = `${what}… ${Math.round(f * 100)}%`
    })
    await dev.reboot()
    bar.value = 1
    status('st-install', `Installed ${name}.`, 'ok')
    $('done').hidden = false
}

$('b-install').addEventListener('click', async () => {
    if (!board) return
    $('done').hidden = true
    busy(true)
    let dev = null
    try {
        dev = await UsbBootsel.find(0)
        if (!dev) {
            status('st-install', 'Pick “RP2350 Boot” in the list.')
            dev = await UsbBootsel.request()
        }
        if (dev.chip !== 'RP2350') {
            await dev.close()
            throw new Error(`that's an ${dev.chip} in BOOTSEL (a Raspberry Pi Pico or a TS-Pico), not a PicoCart`)
        }
        await install(dev)
    } catch (e) {
        if (dev) await dev.close()
        if (e.name === 'NotFoundError' || /cancelled|no device selected/i.test(e.message)) {
            status('st-install', 'Nothing chosen. If “RP2350 Boot” isn\'t in the list, the cart isn\'t in BOOTSEL yet (step 2).', 'err')
        } else {
            status('st-install', `Install failed: ${e.message}`, 'err')
            if (driveOk) {
                $('b-drive').hidden = false
                $('drive-help').hidden = false
                log('the RP2350 drive route is still open: press "Use the RP2350 drive instead"')
            }
        }
    } finally {
        busy(false)
    }
})

$('b-drive').addEventListener('click', async () => {
    if (!board) return
    $('done').hidden = true
    $('drive-help').hidden = false
    busy(true)
    try {
        status('st-install', 'Pick the RP2350 drive.')
        const dev = await DriveBootsel.pick()
        await install(dev)
    } catch (e) {
        if (e.name === 'AbortError') status('st-install', 'No drive chosen.', 'err')
        else status('st-install', `Install failed: ${e.message}`, 'err')
    } finally {
        busy(false)
    }
})

// --- start ------------------------------------------------------------------

if (!usbOk && !driveOk) $('unsupported').hidden = false
await loadManifest()
for (const r of document.querySelectorAll('input[name=board]')) {
    r.disabled = !manifest || !manifest.boards[r.value]
    if (manifest && r.disabled) r.closest('label').querySelector('.t').textContent += ' (not in this release yet)'
}
if (manifest) {
    const saved = localStorage.getItem('picocart-board')
    const r = saved && document.querySelector(`input[name=board][value="${saved}"]`)
    if (r && !r.disabled) { r.checked = true; pickBoard(saved) }
}
