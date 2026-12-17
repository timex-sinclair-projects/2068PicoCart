#pragma once
#include <stdint.h>
typedef unsigned UINT;
typedef struct {unsigned unused;} FATFS;
typedef struct {unsigned position,size;} FIL;
#define FR_OK 0
#define FA_READ 1
#define f_size(file) ((file)->size)
int f_mount(FATFS *,const char *,unsigned);
int f_open(FIL *,const char *,unsigned);
int f_read(FIL *,void *,unsigned,UINT *);
int f_close(FIL *);
