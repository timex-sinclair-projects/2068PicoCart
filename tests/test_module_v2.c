#include "coprocessor.h"
#include "module_v2_format.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
const uint8_t *cp_test_arena(void);
unsigned cp_test_memory(void);
static unsigned char bytes[CP_PROGRAM_MAX],before[AC_RAM_MAX];
int main(int argc,char **argv){
 assert(argc==2);FILE*f=fopen(argv[1],"rb");assert(f);unsigned size=fread(bytes,1,sizeof bytes,f);fclose(f);
 unsigned off=!memcmp(bytes,"APC1",4)?32:0;const unsigned char*p=bytes+off;
 assert(ac_image_valid(p,size-off));
 cp_write(0x22,1);cp_poll();for(unsigned i=0;i<size;i++)cp_write(0x24,bytes[i]);
 assert(cp_staged_valid()==2);cp_write(0x22,2);cp_poll();assert(cp_read(0x22)==0);
 const unsigned char*a=cp_test_arena();unsigned n=acc_u32(p+8),mem=acc_u32(p+12),count=acc_u32(p+20);
 assert(cp_test_memory()==mem);for(unsigned i=n;i<mem;i++)assert(a[i]==0);
 for(unsigned i=0;i<count;i++){unsigned at=acc_u32(p+40+n+4*i);assert(acc_u32(a+at)==acc_u32(p+40+at)+(uint32_t)(uintptr_t)a);}
 memcpy(before,a,mem);bytes[off+40]^=1;
 cp_write(0x22,1);cp_poll();for(unsigned i=0;i<size;i++)cp_write(0x24,bytes[i]);cp_write(0x22,2);cp_poll();
 assert(cp_read(0x22)==3&&cp_read(0x23)==1);assert(!memcmp(before,a,mem));
 printf("ABI2 relocation, zero BSS, rejection preserves active module: PASS (%u bytes, %u relocations)\n",mem,count);
}
