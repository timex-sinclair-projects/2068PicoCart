/* Exercise the real trusted-code transport with a bounded fake module arena. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "accelerator_io.h"
#define M 0xb100
static uint8_t dock[65536],arena[64];
static volatile uint8_t *memory=dock;
static bool compiled_mode,prepared,compiled_bitmap_valid;
static uint8_t published_palette_generation;
static int invoking=1,resets;
int cp_in_module(void){return invoking;}
int cp_module_span(const void *p,unsigned n){return p==arena && n<=sizeof arena;}
void pc_storage_reset(void){resets++;}
void cp_write(uint8_t r,uint8_t v){(void)r;(void)v;}
uint8_t cp_read(uint8_t r){return r==0x2f?7:0;}
#include "../../firmware/romemu/module_push.inc"
int main(void){
 const uint8_t code[]={0xf3,0x31,0x02,0x40,0x01,0x34,0x12,0xc5,0xed,0x7b,0x00,0xc1,0xc3,0x02,0xc1};
 memcpy(arena,code,sizeof code);uint32_t token=0;
 invoking=0;assert(np_submit(0,arena,sizeof code,0xc100,&token)==ACX_INVALID);invoking=1;
 assert(np_submit(0,arena,sizeof code,0x6000,&token)==ACX_INVALID);
 arena[0]=0;assert(np_submit(0,arena,sizeof code,0xc100,&token)==ACX_INVALID);arena[0]=0xf3;
 assert(np_submit(0,arena,sizeof code,0xc100,&token)==ACX_OK && token);
 assert(np_submit(0,arena,sizeof code,0xc100,&token)==ACX_BUSY);
 assert(!np_command(26)&&prepared&&!memcmp(dock,code,sizeof code));
 assert(!memcmp(dock+M+0x30,"MP01",4)&&published_palette_generation==7);
 assert(np_command(27)==6&&prepared); /* stale ACK preserves the batch */
 assert(!np_command(26)&&!memcmp(dock,code,sizeof code));
 for(unsigned i=0;i<4;i++)dock[M+0x16+i]=(uint8_t)(token>>(8*i));
 assert(!np_command(27)&&!prepared&&np_completed==token);
 assert(!np_submit(0,arena,sizeof code,0xc100,&token));
 assert(!np_command(28)&&np_aborted==token&&!np_state);
 pc_module_push_reset();assert(resets==1&&!np_completed&&!np_aborted);
 puts("PASS: module PUSH invalid envelopes, submit ownership, publication, stale ACK, republish, completion, abort and reset");
}
