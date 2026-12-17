#pragma once
#include "ff.h"
/* Core 0, synchronous. One shared FatFs workspace; mount epoch detects invalidation of retained objects. */
FRESULT pc_fs_mount(void);

uint32_t pc_fs_epoch(void);
