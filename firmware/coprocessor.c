#include "coprocessor.h"
#include "accelerator_v2.h"
#include "module_v2_format.h"
#include <string.h>
#include <math.h>
#ifndef CP_DEVICE_TARGET
#define CP_DEVICE_TARGET ACC_MEGABANK
#endif
#ifdef CP_DESKTOP
#include <time.h>
static uint32_t micros(void){return (uint32_t)((double)clock()*1000000/CLOCKS_PER_SEC);}
#else
#include "pico/time.h"
static uint32_t micros(void){return time_us_32();}
#endif
/* Generic ABI-2 host. There are no resident algorithms or graphics routines. */
enum {IDLE=0,BUSY=1,READY=2,ERROR=3};
static uint8_t state,command,error,keys,dt=16,palette_generation;
static uint8_t upload[CP_PROGRAM_MAX];
static uint8_t arena[AC_RAM_MAX] __attribute__((aligned(16)));
static uint8_t frame[CP_FRAME_BYTES],palette[64],old_palette[64],input[64];
static unsigned uploaded,cursor,entry_offset,module_memory;
static uint32_t elapsed,sequence,period_ms;
static int active;
static const ac_services services={AC_ABI,sizeof(ac_services),micros,memcpy,memset,memcmp,sinf,cosf,tanf,expf,sqrtf,floorf,fabsf,fminf,fmaxf,ceilf};
static uint8_t status(void){return __atomic_load_n(&state,__ATOMIC_ACQUIRE);}
static void publish(uint8_t s){__atomic_store_n(&state,s,__ATOMIC_RELEASE);}
const uint8_t *cp_frame_data(void){return frame;}
uint32_t cp_time_us(void){return micros();}
void cp_set_period(unsigned ms){period_ms=ms;}
void cp_set_input(const uint8_t *bytes,unsigned n){if(n>sizeof input)n=sizeof input;memcpy(input,bytes,n);memset(input+n,0,sizeof input-n);}
uint8_t cp_read(uint8_t r){
 uint8_t s=status();
 switch(r){
 case 0x20:return 0xc7;case 0x21:return 1;case 0x22:return s;case 0x23:return s==BUSY?0:error;
 case 0x24:return s==READY&&cursor<CP_FRAME_BYTES?frame[cursor++]:0xff;
 case 0x25:return s==READY&&cursor<64?palette[cursor++]:0xff;
 case 0x26:return CP_FRAME_BYTES&255;case 0x27:return CP_FRAME_BYTES>>8;
 case 0x28:case 0x29:case 0x2a:case 0x2b:return s==BUSY?0:(elapsed>>(8*(r-0x28)))&255;
 case 0x2c:return sequence&255;case 0x2f:return palette_generation;
 case 0x30:case 0x31:case 0x32:case 0x33:return (AC_RAM_MAX>>(8*(r-0x30)))&255;
 default:return 0xff;
 }
}
void cp_write(uint8_t r,uint8_t v){
 if(status()==BUSY)return;
 switch(r){
 case 0x22:if(v>=1&&v<=3){command=v;publish(BUSY);}else if(v==4)cursor=0;break;
 case 0x24:if(uploaded<CP_PROGRAM_MAX)upload[uploaded++]=v;else{error=2;publish(ERROR);}break;
 case 0x2d:keys=v;break;case 0x2e:dt=v<10?10:v;break;
 }
}
static unsigned module_offset(void){return uploaded>=ACC_HEADER&&(upload[0]=='A'||upload[0]=='P')?ACC_HEADER:0;}
uint32_t cp_staged_binding(void){return uploaded>=ACC_HEADER&&!memcmp(upload,"APC1",4)?acc_u32(upload+20):0;}
int cp_staged_valid(void){
 unsigned off=module_offset();
 if(off){unsigned n;uint32_t hash;unsigned caps=CP_DEVICE_TARGET==ACC_PICOCART?ACC_PICOCART_CAPS:ACC_MEGABANK_CAPS;
  if(!acc_header(upload,CP_DEVICE_TARGET,caps,&n,&hash)||n!=uploaded-off||acc_fnv(upload+off,n)!=hash)return 0;
 }
 return ac_image_valid(upload+off,uploaded-off)?2:0;
}
static void note_palette(void){if(memcmp(palette,old_palette,64)){memcpy(old_palette,palette,64);palette_generation++;}}
static void invoke(unsigned event){
#ifndef CP_DESKTOP
 ac_call call={AC_ABI,sizeof(ac_call),event,frame,palette,sizeof frame,sizeof palette,dt,period_ms,input,sizeof input,keys,1,0};
 __asm volatile("dsb\n isb" ::: "memory");
 ((ac_entry)((uintptr_t)arena+entry_offset))(&services,&call);
#else
 (void)event;(void)services;
#endif
}
void cp_poll(void){
 if(status()!=BUSY)return;
 if(command==1){uploaded=0;error=0;publish(IDLE);return;}
 if(command==2){
  if(!cp_staged_valid()){error=1;publish(ERROR);return;}
  const uint8_t *p=upload+module_offset();unsigned image=acc_u32(p+8),count=acc_u32(p+20);
  module_memory=acc_u32(p+12);entry_offset=acc_u32(p+16);
  memset(arena,0,module_memory);memcpy(arena,p+AC_HEADER,image);
  uint32_t base=(uint32_t)(uintptr_t)arena;
  for(unsigned i=0;i<count;i++){unsigned offset=acc_u32(p+AC_HEADER+image+i*4);uint32_t value=acc_u32(arena+offset)+base;memcpy(arena+offset,&value,4);}
  active=1;invoke(AC_INIT);note_palette();error=0;publish(IDLE);return;
 }
 if(!active){error=3;publish(ERROR);return;}
#ifdef CP_DESKTOP
 error=4;publish(ERROR);return; /* ARM code must be executed by the ARM model. */
#else
 input[0]=keys;uint32_t start=micros();invoke(AC_RUN);elapsed=micros()-start;note_palette();sequence++;cursor=0;error=0;publish(READY);
#endif
}
#ifdef CP_DESKTOP
const uint8_t *cp_test_arena(void){return arena;}
unsigned cp_test_memory(void){return module_memory;}
#endif
