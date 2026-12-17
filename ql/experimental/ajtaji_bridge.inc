static intptr_t M68kHookRd8(intptr_t a){return active->read8_cb(active,(uint32_t)a);}
static intptr_t M68kHookRd16(intptr_t a){return active->read16_cb(active,(uint32_t)a);}
static void M68kHookWr8(intptr_t a,intptr_t v){active->write8_cb(active,(uint32_t)a,(uint8_t)v);}
static void M68kHookWr16(intptr_t a,intptr_t v){active->write16_cb(active,(uint32_t)a,(uint16_t)v);}
static void M68kResetHook(void){}
static void aj_sync(M68kCpu *c){c->pc=(uint32_t)M68kGetPC();c->sr=(uint16_t)M68kGetSR();c->stopped=Stopped;c->halted=Halted;}
void m68k_init(M68kCpu *c,void *unused,unsigned bytes){(void)unused;(void)bytes;active=c;Ready=0;}
void m68k_map_ql(M68kCpu *c,uint8_t *rom,uint8_t *ram){active=c;
#ifdef QL_68008_BUS
AjRomBase=(uintptr_t)rom;AjRamBase=(uintptr_t)ram;
#endif
M68kMapHook(0,0x100000);M68kMapRom(0,49152,(intptr_t)rom);M68kMapRam(0x20000,131072,(intptr_t)ram);}
void m68k_reset(M68kCpu *c){active=c;IplLine=0;M68kReset();aj_sync(c);}
void m68k_set_irq(M68kCpu *c,int level){active=c;if(IplLine!=level)M68kSetIpl(level);}
unsigned m68k_run_chunk(M68kCpu *c,unsigned limit,unsigned budget){active=c;AjInstructionCount=0;AjInstructionLimit=limit;intptr_t cycles=M68kRun(budget);c->cycles_remaining=-(int)cycles;aj_sync(c);return AjInstructionCount;}
void m68k_step(M68kCpu *c){(void)m68k_run_chunk(c,1,1);}
#ifdef AJ_FIRMWARE_SERVICE
#include "ajtaji_service.h"
const aj_service ajtaji_service={1,sizeof(aj_service),sizeof(M68kCpu),m68k_init,m68k_map_ql,m68k_reset,m68k_set_irq,m68k_step,m68k_run_chunk};
#endif

#ifdef QL_TEST_HOOKS
void ql_test_set_pc(M68kCpu*c,unsigned pc,unsigned sr){active=c;M68kSetPC(pc);M68kSetSR(sr);aj_sync(c);}
#endif

#ifdef QL_68008_BUS
/* The 68008 needs two four-clock byte transfers per word, versus one
 * four-clock word transfer in the 68000 timing tables. Register operands
 * are host pointers outside the mapped memory ranges and incur no bus wait. */
static inline __attribute__((always_inline)) void AjBus(uintptr_t p,unsigned bytes){
 /* ROM timing is constant, and register pointers need no timing arithmetic.
  * Keep both out of the RAM contention path. */
 if(p-AjRamBase>=131072u){
  if(p-AjRomBase<49152u)CLeft-=(intptr_t)((bytes-1)*4);
  return;
 }
 static const uint8_t waits[120]={
  8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,
  8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,
  8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,
  8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0,8,4,0
 };
 unsigned start=(unsigned)(M68kCycles+Budget-CLeft),clock=start;
 for(unsigned n=0;n<bytes;n++){
  clock=(clock+3)&~3u;
  clock+=waits[(clock/4)%120];
  clock+=4;
 }
 CLeft-=(intptr_t)(clock-start-4);
}
static inline __attribute__((always_inline)) intptr_t AjPeekA(uintptr_t p){AjBus(p,1);return *(uint8_t*)p;}
static inline __attribute__((always_inline)) void AjPokeA(uintptr_t p,uint8_t v){AjBus(p,1);*(uint8_t*)p=v;}
static inline __attribute__((always_inline)) intptr_t AjPeekU(uintptr_t p){AjBus(p,2);return *(uint16_t*)p;}
static inline __attribute__((always_inline)) void AjPokeU(uintptr_t p,uint16_t v){AjBus(p,2);*(uint16_t*)p=v;}
#endif
