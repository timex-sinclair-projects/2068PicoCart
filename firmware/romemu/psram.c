// QSPI PSRAM on XIP chip select 1 (QMI window 1, 0x11000000).
//
// The command set is the common one for 3 V QSPI PSRAMs (APS6404L-3SQR, and as used for the
// ISSI IS66WVS16M8FBLL on RP2350 boards): 0x66/0x99 reset, 0x9F read ID, 0x35 enter QPI, then
// QPI 0xEB read with 6 wait cycles and QPI 0x38 write. Checked against the ISSI
// IS66/67WVS16M8FALL/BLL datasheet, Rev. A, 01/2025: 104 MHz, MFID 0x9D, KGD 0x5D (pass),
// tCEM 4 us up to 85 C. The IS66 has no linear burst: reads and writes always wrap within a
// 1 KB page, and may not cross the 8 MB die boundary. PAGEBREAK 1024 below makes the QMI end
// every transfer at a 1 KB boundary, which covers both.
//
// The PSRAM shares the QSPI bus with the flash. Any flash erase or program (the drive, the
// settings log) stalls PSRAM access, and a cache miss can take a microsecond or more. So the bus
// core never touches PSRAM: anything the 2068 reads has to be copied into the SRAM image first.
#include "psram.h"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "hardware/structs/qmi.h"
#include "hardware/structs/xip_ctrl.h"

#define PSRAM_MAX_HZ 104000000u                    // IS66WVS16M8: 104 MHz (APS6404L: 133 MHz)
#define PSRAM_TCEM_NS 4000u                        // CE# low at most 4 us (IS66, to 85 C; APS6404L: 8 us)

static uint32_t id;

uint32_t psram_id(void) { return id; }

#ifdef PICOCART_PSRAM_CS_PIN

// Runs from SRAM with interrupts off: while QMI direct mode is on nothing may touch flash, so the
// command bytes are immediates and the reply lands on the stack (no .rodata, no library calls).
static void __no_inline_not_in_flash_func(direct_cmd)(uint8_t cmd, uint8_t *rx, int nrx) {
    qmi_hw->direct_csr |= QMI_DIRECT_CSR_ASSERT_CS1N_BITS;
    for (int i = -1; i < nrx; i++) {
        qmi_hw->direct_tx = i < 0 ? cmd : 0;
        while (qmi_hw->direct_csr & QMI_DIRECT_CSR_BUSY_BITS) {}
        uint8_t b = (uint8_t)qmi_hw->direct_rx;
        if (i >= 0) rx[i] = b;
    }
    qmi_hw->direct_csr &= ~QMI_DIRECT_CSR_ASSERT_CS1N_BITS;
}

// SPI-mode reset and ID, then into QPI mode. Returns MFID << 8 | KGD.
static uint32_t __no_inline_not_in_flash_func(psram_wake)(void) {
    qmi_hw->direct_csr = 30u << QMI_DIRECT_CSR_CLKDIV_LSB | QMI_DIRECT_CSR_EN_BITS;   // slow clock
    while (qmi_hw->direct_csr & QMI_DIRECT_CSR_BUSY_BITS) {}
    uint8_t r[5];
    direct_cmd(0x66, r, 0);                                               // reset enable
    direct_cmd(0x99, r, 0);                                               // reset
    for (volatile int i = 0; i < 200; i++) {}                             // tRST: well under 1 us
    direct_cmd(0x9f, r, 5);                                               // read ID: 3 address bytes, MFID, KGD
    direct_cmd(0x35, r, 0);                                               // enter QPI
    qmi_hw->direct_csr &= ~QMI_DIRECT_CSR_EN_BITS;
    return (uint32_t)r[3] << 8 | r[4];
}

static void psram_window(uint32_t sys_hz) {
    // window 1 timing: clock <= PSRAM_MAX_HZ, CE# low < tCEM, 1 KB page breaks
    uint32_t div = (sys_hz + PSRAM_MAX_HZ - 1) / PSRAM_MAX_HZ;
    if (div < 2) div = 2;
    uint32_t rxdelay = div;                                               // half a system clock per unit
    uint64_t period_fs = 1000000000000000ull / sys_hz;
    uint32_t max_select = (uint32_t)((uint64_t)PSRAM_TCEM_NS * 1000000u / 64u / period_fs);   // units of 64 clocks
    uint32_t min_deselect = (uint32_t)((18ull * 1000000u + period_fs - 1) / period_fs);         // 18 ns tCPH
    min_deselect = min_deselect > (div + 1) / 2 ? min_deselect - (div + 1) / 2 : 0;
    qmi_hw->m[1].timing = 1u << QMI_M1_TIMING_COOLDOWN_LSB |
                          QMI_M1_TIMING_PAGEBREAK_VALUE_1024 << QMI_M1_TIMING_PAGEBREAK_LSB |
                          max_select << QMI_M1_TIMING_MAX_SELECT_LSB |
                          min_deselect << QMI_M1_TIMING_MIN_DESELECT_LSB |
                          rxdelay << QMI_M1_TIMING_RXDELAY_LSB |
                          div << QMI_M1_TIMING_CLKDIV_LSB;
    const uint32_t q = QMI_M1_RFMT_PREFIX_WIDTH_VALUE_Q << QMI_M1_RFMT_PREFIX_WIDTH_LSB |
                       QMI_M1_RFMT_ADDR_WIDTH_VALUE_Q << QMI_M1_RFMT_ADDR_WIDTH_LSB |
                       QMI_M1_RFMT_SUFFIX_WIDTH_VALUE_Q << QMI_M1_RFMT_SUFFIX_WIDTH_LSB |
                       QMI_M1_RFMT_DUMMY_WIDTH_VALUE_Q << QMI_M1_RFMT_DUMMY_WIDTH_LSB |
                       QMI_M1_RFMT_DATA_WIDTH_VALUE_Q << QMI_M1_RFMT_DATA_WIDTH_LSB |
                       QMI_M1_RFMT_PREFIX_LEN_VALUE_8 << QMI_M1_RFMT_PREFIX_LEN_LSB;
    qmi_hw->m[1].rfmt = q | QMI_M1_RFMT_DUMMY_LEN_VALUE_24 << QMI_M1_RFMT_DUMMY_LEN_LSB;   // 6 wait cycles
    qmi_hw->m[1].rcmd = 0xeb;
    qmi_hw->m[1].wfmt = q;
    qmi_hw->m[1].wcmd = 0x38;
    xip_ctrl_hw->ctrl |= XIP_CTRL_WRITABLE_M1_BITS;
}

uint32_t psram_init(void) {
    gpio_set_function(PICOCART_PSRAM_CS_PIN, GPIO_FUNC_XIP_CS1);
    uint32_t ints = save_and_disable_interrupts();
    id = psram_wake();
    restore_interrupts(ints);
    psram_window(clock_get_hz(clk_sys));

    // size it: the chip ignores address bits above its size, so writing at 1, 2, 4 and 8 MB lands
    // back on 0 once past the end. 2 MB (APS1604M, IS66WVS2M8) to 16 MB (IS66WVS16M8). The
    // uncached alias makes every access go to the chip. No chip: the pattern doesn't read back.
    volatile uint32_t *p = (volatile uint32_t *)(PSRAM_BASE + 0x04000000u);   // XIP_NOCACHE_NOALLOC
    p[0] = 0x2068cafe;
    if (p[0] != 0x2068cafe) return 0;
    for (uint32_t size = 1u << 20; size < 16u << 20; size <<= 1) {
        p[size / 4] = 0x5a5a0000u | (size >> 20);
        if (p[size / 4] != (0x5a5a0000u | (size >> 20))) return 0;
        if (p[0] != 0x2068cafe) return size;          // wrapped onto 0: that's the end of the chip
    }
    return 16u << 20;
}

#else

uint32_t psram_init(void) { return 0; }

#endif
