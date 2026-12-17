#include "coprocessor_cart.h"
#include "coprocessor.h"
#include "accelerator_format.h"
#include "ff.h"
#ifdef CP_IO_PUSH
#include "filesystem.h"
#endif
#include <stdio.h>
int pc_store_stage(const char *name,uint32_t cart_hash,uint32_t *hash,unsigned *length){

#ifndef CP_IO_PUSH
 FATFS fs;
#endif
 FIL file;UINT got;uint8_t block[128];int result=-1;
#ifdef CP_IO_PUSH
 if(pc_fs_mount()!=FR_OK)return -1;
#else
 if(f_mount(&fs,"",1)!=FR_OK)return -1;
#endif
 if(f_open(&file,name,FA_READ)!=FR_OK){f_mount(0,"",0);return 0;}
 unsigned n=(unsigned)f_size(&file);
 uint8_t header[ACC_HEADER];unsigned payload;uint32_t expected;
 if(n<ACC_HEADER+9||n>CP_PROGRAM_MAX||f_read(&file,header,ACC_HEADER,&got)!=FR_OK||got!=ACC_HEADER||!acc_header(header,ACC_PICOCART,ACC_PICOCART_CAPS,&payload,&expected)||payload!=n-ACC_HEADER){result=-2;goto done;}
 if(acc_u32(header+20)&&acc_u32(header+20)!=cart_hash){result=-5;goto done;}
 cp_write(0x22,1);cp_poll();uint32_t h=2166136261u;unsigned left=payload;
 while(left){unsigned want=left>sizeof block?sizeof block:left;
  if(f_read(&file,block,want,&got)!=FR_OK||got!=want){result=-3;goto done;}
  for(unsigned i=0;i<want;i++){h=(h^block[i])*16777619u;cp_write(0x24,block[i]);}
  left-=want;
 }
 if(h!=expected||!cp_staged_valid()){result=-4;goto done;}
 *hash=h;*length=payload;result=1;
 done:f_close(&file);f_mount(0,"",0);return result;
}
