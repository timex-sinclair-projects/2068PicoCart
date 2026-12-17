// The cart drive: a FAT volume in flash, shared by USB mass storage and the loader.
// Its size follows the flash chip, read from its JEDEC ID at boot (flashdisk_detect):
// 2 MB flash (rev 0.1/0.2): 1.4 MB, FAT12. 16 MB flash (rev 0.3): 15.4 MB, FAT16.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "pico.h"

extern uint32_t flash_bytes;                       // flash size, set by flashdisk_detect()

#define DISK_FLASH_OFFSET 0x80000u                 // firmware lives below 512 KB
#define CONFIG_FLASH_OFFSET (flash_bytes - 0x1000u)   // last 4 KB of flash; the settings log
                                                     // (config.c) uses this sector and the one before it
#define DISK_BYTES        (flash_bytes - 0x90000u)    // up to 64 KB below the config block:
                                                     // 0x170000 on 2 MB boards, as before
#define DISK_SECTOR       512u
#define DISK_SECTORS      (DISK_BYTES / DISK_SECTOR)   // at most 31872 (16 MB): fits the 16-bit BPB field
#define DISK_FAT16        (DISK_SECTORS > 8192u)    // FAT12 tops out at 4084 one-sector clusters

uint32_t flashdisk_detect(void);                   // read the flash size from its ID; call first, before
                                                   // core 1 runs. Returns flash_bytes
void flashdisk_init(void);                         // format the drive if it has no FAT boot sector
void flashdisk_read(uint32_t sector, uint8_t *buf, uint32_t count);
void flashdisk_write(uint32_t sector, const uint8_t *buf, uint32_t count);
void flashdisk_flush(void);
void flashdisk_poll(uint32_t now_ms);              // write the cache back once writes go quiet

// set by USB writes and eject; the loader clears them after a rescan
extern volatile bool disk_changed, disk_ejected;
extern volatile uint32_t disk_last_write_ms;
