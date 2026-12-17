// Board header for the 2068 PicoCart rev 0.3: RP2350B, 16 MB QSPI flash (W25Q128JVSIQ) on CS0
// and 16 MB QSPI PSRAM (IS66WVS16M8FBLL; an 8 MB APS6404L fits too) on CS1 = GPIO47.
// Pin map: hardware/scripts/gen_mcu.py and SCHEMATIC.md sheet 3. Rev 0.1/0.2: picocart.h.

#ifndef _BOARDS_PICOCART_REV03_H
#define _BOARDS_PICOCART_REV03_H

pico_board_cmake_set(PICO_PLATFORM, rp2350)

#define PICOCART_2068
#define PICOCART_REV03

// --- RP2350 VARIANT: QFN-80, 48 GPIO ---
#define PICO_RP2350A 0

// --- UART: TX only, test pad TP6 = GPIO46. GPIO47 (UART RX on rev 0.1/0.2) is the PSRAM chip select ---
#ifndef PICO_DEFAULT_UART
#define PICO_DEFAULT_UART 0
#endif
#ifndef PICO_DEFAULT_UART_TX_PIN
#define PICO_DEFAULT_UART_TX_PIN 46
#endif

// --- PSRAM: XIP CS1 on GPIO47 (R16 10k pull-up), mapped at 0x11000000 ---
#define PICOCART_PSRAM_CS_PIN 47

// --- LEDs: D3 red on GPIO44 (default), D4 white on GPIO43 ---
#ifndef PICO_DEFAULT_LED_PIN
#define PICO_DEFAULT_LED_PIN 44
#endif

// --- FLASH: W25Q128JVSIQ, 16 MB ---
#define PICO_BOOT_STAGE2_CHOOSE_W25Q080 1
#ifndef PICO_FLASH_SPI_CLKDIV
#define PICO_FLASH_SPI_CLKDIV 2
#endif
pico_board_cmake_set_default(PICO_FLASH_SIZE_BYTES, (16 * 1024 * 1024))
#ifndef PICO_FLASH_SIZE_BYTES
#define PICO_FLASH_SIZE_BYTES (16 * 1024 * 1024)
#endif

// --- CRYSTAL: 12 MHz YXC X322512MOB4SI; allow a slow start ---
#ifndef PICO_XOSC_STARTUP_DELAY_MULTIPLIER
#define PICO_XOSC_STARTUP_DELAY_MULTIPLIER 64
#endif

// No SMPS mode pin, VBUS pin or VSYS pin: GPIO23-29 are dock signals on this board.

pico_board_cmake_set_default(PICO_RP2350_A2_SUPPORTED, 1)
#ifndef PICO_RP2350_A2_SUPPORTED
#define PICO_RP2350_A2_SUPPORTED 1
#endif

#endif
