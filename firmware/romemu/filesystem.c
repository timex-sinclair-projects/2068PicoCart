#include "filesystem.h"
static FATFS filesystem;
static uint32_t epoch;
uint32_t pc_fs_epoch(void){return epoch;}
FRESULT pc_fs_mount(void){if(!++epoch)++epoch;return f_mount(&filesystem,"",1);}
