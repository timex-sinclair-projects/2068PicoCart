// QSPI PSRAM on XIP chip select 1 (rev 0.3 boards: GPIO47). Mapped at PSRAM_BASE once psram_init()
// has run; reads and writes go through the XIP cache, so the bus core must not use it (see psram.c).
#pragma once
#include <stdint.h>

#define PSRAM_BASE 0x11000000u

// Set up GPIO47 and QMI window 1, and size the part by writing to it. Call on core 0 before core 1
// starts. Returns the size in bytes (1 to 16 MB, found by probing), or 0 on boards without PSRAM or if none answers.
uint32_t psram_init(void);
uint32_t psram_id(void);                           // manufacturer ID and KGD byte read at init, 0 if none
