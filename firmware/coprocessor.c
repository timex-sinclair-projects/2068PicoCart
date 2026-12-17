#include "coprocessor.h"
#include "accelerator_v2.h"
#include "accelerator_ext.h"
#ifdef CP_IO_PUSH
#include "romemu/storage.h"
#include "romemu/module_push.h"
static int module_invoking;
int cp_in_module(void){return module_invoking;}
#endif
#include "module_v2_format.h"
#include <string.h>
#include <math.h>
#ifdef AJ_FIRMWARE_SERVICE
#include "ajtaji_service.h"
#endif
#ifndef CP_DEVICE_TARGET
#define CP_DEVICE_TARGET ACC_MEGABANK
#endif
#ifdef CP_DESKTOP
#include <time.h>
static uint32_t micros(void){return (uint32_t)((double)clock()*1000000/CLOCKS_PER_SEC);}
static uint64_t micros64(void){return (uint64_t)((double)clock()*1000000/CLOCKS_PER_SEC);}
#else
#include "pico/time.h"
static uint32_t micros(void){return time_us_32();}
static uint64_t micros64(void){return time_us_64();}
#endif
/* Generic ABI-2 host. There are no resident algorithms or graphics routines. */
enum {IDLE=0,BUSY=1,READY=2,ERROR=3};
static uint8_t state,command,error,keys,dt=16,palette_generation;
static uint8_t upload[CP_PROGRAM_MAX];
static uint8_t arena[AC_RAM_MAX] __attribute__((aligned(16)));
static uint8_t frame[CP_FRAME_BYTES],palette[64],old_palette[64],input[64];
static unsigned uploaded,cursor,entry_offset,module_memory;
static unsigned upload_failed;
#ifdef CP_IO_PUSH
int cp_module_span(const void *p,unsigned n){uintptr_t a=(uintptr_t)p,b=(uintptr_t)arena;return a>=b&&a-b<AC_RAM_MAX&&n<=AC_RAM_MAX-(a-b);}
#endif
static uint32_t elapsed,sequence,period_ms;
static uint32_t activation_id;
static acx_invocation invocation;
static int active;
static acx_result describe(void *out,unsigned capacity,const void *value,unsigned bytes){
 if(!out||capacity<8)return ACX_INVALID;
 memcpy(out,value,capacity<bytes?capacity:bytes);return ACX_OK;
}
#include "arena_memory.inc"
static acx_result limits(void *context,acx_limits *out){
 (void)context;if(!out)return ACX_INVALID;
 const acx_limits value={.size=sizeof(value),.max_module_file_bytes=CP_PROGRAM_MAX,
 .module_arena_bytes=AC_RAM_MAX,
#ifdef CP_IO_PUSH
 .max_storage_io_bytes=512,.max_command_bytes=16368,
#endif
 .legacy_input_bytes=sizeof input,
 .legacy_output_bytes=sizeof frame,.legacy_palette_bytes=sizeof palette};
 return describe(out,out->size,&value,sizeof value);
}
static acx_result get_invocation(void *context,acx_invocation *out){
 (void)context;if(!out)return ACX_INVALID;
 return describe(out,out->size,&invocation,sizeof invocation);
}
static uint64_t system_now(void *context){(void)context;return micros64();}
static acx_result unsupported_poll(void *context,acx_ticket ticket,acx_completion *out){
 (void)context;(void)ticket;(void)out;return ACX_UNSUPPORTED;
}
static acx_result unsupported_ticket(void *context,acx_ticket ticket){
 (void)context;(void)ticket;return ACX_UNSUPPORTED;
}
static const acx_system_v1 system_api={{ACX_VERSION,sizeof(acx_system_v1),0},
 limits,get_invocation,system_now,unsupported_poll,unsupported_ticket,unsupported_ticket};
static const void *query(uint32_t id,uint32_t major,uint32_t *bytes){
 if(bytes)*bytes=0;
 if(major!=1)return 0;
#ifdef AJ_FIRMWARE_SERVICE
 if(id==ACX_EXPERIMENTAL_AJTAJI){if(bytes)*bytes=sizeof(ajtaji_service);return &ajtaji_service;}
#endif
#ifdef CP_IO_PUSH
 if(id==ACX_STORAGE){if(bytes)*bytes=sizeof(storage_api);return &storage_api;}
 if(id==ACX_MODULE_PUSH){if(bytes)*bytes=sizeof(module_push_api);return &module_push_api;}
#endif
 if(id==ACX_SYSTEM){if(bytes)*bytes=sizeof(system_api);return &system_api;}
 if(id==ACX_MEMORY){if(bytes)*bytes=sizeof(memory_api);return &memory_api;}
 return 0;
}
static const acx_services services={
 {AC_ABI,sizeof(acx_services),micros,memcpy,memset,memcmp,sinf,cosf,tanf,expf,sqrtf,
 floorf,fabsf,fminf,fmaxf,ceilf},query};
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
 case 0x34:case 0x35:case 0x36:case 0x37:return (CP_PROGRAM_MAX>>(8*(r-0x34)))&255;
 default:return 0xff;
 }
}
void cp_write(uint8_t r,uint8_t v){
 if(status()==BUSY)return;
 switch(r){
 case 0x22:if(v>=1&&v<=3){command=v;publish(BUSY);}else if(v==4)cursor=0;break;
 case 0x24:if(uploaded<CP_PROGRAM_MAX&&!upload_failed)upload[uploaded++]=v;else{upload_failed=1;error=2;publish(ERROR);}break;
 case 0x2d:keys=v;break;case 0x2e:dt=v<10?10:v;break;
 }
}
static unsigned module_offset(void){return uploaded>=ACC_HEADER&&(upload[0]=='A'||upload[0]=='P')?ACC_HEADER:0;}
uint32_t cp_staged_binding(void){return uploaded>=ACC_HEADER&&!memcmp(upload,"APC1",4)?acc_u32(upload+20):0;}
int cp_staged_valid(void){
 if(upload_failed)return 0;
 unsigned off=module_offset();
 if(off){unsigned n;uint32_t hash;unsigned caps=CP_DEVICE_TARGET==ACC_PICOCART?ACC_PICOCART_CAPS:ACC_MEGABANK_CAPS;
  if(!acc_header(upload,CP_DEVICE_TARGET,caps,&n,&hash)||n!=uploaded-off||acc_fnv(upload+off,n)!=hash)return 0;
 }
 return ac_image_valid(upload+off,uploaded-off)?2:0;
}
static void note_palette(void){if(memcmp(palette,old_palette,64)){memcpy(old_palette,palette,64);palette_generation++;}}
static void invoke(unsigned event){
 invocation=(acx_invocation){.size=sizeof(invocation),.flags=ACX_INV_HOST_TIME|ACX_INV_DEADLINE,
 .invocation_id=event==AC_INIT?0:sequence+1,.session_id=activation_id};
 invocation.host_now_us=micros64();invocation.deadline_us=invocation.host_now_us+AC_ADVISORY_RUN_US;
#ifndef CP_DESKTOP
 ac_call call={AC_ABI,sizeof(ac_call),event,frame,palette,sizeof frame,sizeof palette,dt,period_ms,input,sizeof input,keys,1,0};
 __asm volatile("dsb\n isb" ::: "memory");
#ifdef CP_IO_PUSH
 module_invoking=event==AC_RUN;
#endif
 ((ac_entry)((uintptr_t)arena+entry_offset))(&services.legacy,&call);
#ifdef CP_IO_PUSH
 module_invoking=0;
#endif
#else
 (void)event;(void)services;
#endif
}
void cp_poll(void){
 if(status()!=BUSY)return;
 if(command==1){uploaded=0;upload_failed=0;error=0;publish(IDLE);return;}
 if(command==2){
  if(!cp_staged_valid()){error=1;publish(ERROR);return;}
  const uint8_t *p=upload+module_offset();unsigned image=acc_u32(p+8),count=acc_u32(p+20);
  module_memory=acc_u32(p+12);entry_offset=acc_u32(p+16);
#ifdef CP_IO_PUSH
  pc_module_push_reset();
#endif
  memset(blocks,0,sizeof blocks);
  memset(arena,0,module_memory);memcpy(arena,p+AC_HEADER,image);
  uint32_t base=(uint32_t)(uintptr_t)arena;
  for(unsigned i=0;i<count;i++){unsigned offset=acc_u32(p+AC_HEADER+image+i*4);uint32_t value=acc_u32(arena+offset)+base;memcpy(arena+offset,&value,4);}
  active=1;activation_id++;invoke(AC_INIT);note_palette();error=0;publish(IDLE);return;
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
const acx_services *cp_test_services(void){return &services;}
#endif
