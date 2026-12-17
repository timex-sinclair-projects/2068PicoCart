#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#define CP_PUSH_ATTRIBUTES 1
#define M 0xb100
static uint8_t dock[65536],home[65536],frame[12288];
static volatile uint8_t *memory=dock;
static unsigned compiled_sp_addr=0xc100;
#include "../../firmware/romemu/compiled_frame.inc"
static void execute(void){
 unsigned pc=0,sp=0,bc=0,hl=0,steps=0;
 home[0xc100]=0xf0;home[0xc101]=0xdf;
 while(pc!=0xc102){
  assert(++steps<20000);unsigned op=dock[pc++],word;
  switch(op){
   case 0xf3:break;
   case 0x01:case 0x21:case 0x31:
    word=dock[pc]|dock[pc+1]<<8;pc+=2;
    if(op==1)bc=word;else if(op==0x21)hl=word;else sp=word;break;
   case 0xc5:case 0xe5:
    word=op==0xc5?bc:hl;assert(sp>=0x4002&&sp<=0x7b00);
    home[--sp]=word>>8;home[--sp]=word;break;
   case 0xed:assert(dock[pc++]==0x7b);word=dock[pc]|dock[pc+1]<<8;pc+=2;sp=home[word]|home[word+1]<<8;break;
   case 0xc3:pc=dock[pc]|dock[pc+1]<<8;break;
   default:assert(!"invalid generated opcode");
  }
 }
 assert(sp==0xdff0);assert(code_at<0xb000);
}
static uint32_t seed=12345;
static uint8_t random_byte(void){seed=seed*1664525u+1013904223u;return seed>>24;}
int main(void){
 for(unsigned n=0;n<140;n++){
  compiled_format=0;compiled_top=0;compiled_bottom=192;
  for(unsigned i=0;i<12288;i++)if(n==0||!(random_byte()&31))frame[i]=random_byte();
  compile_frame(frame);execute();
  assert(!memcmp(home+0x4000,frame,6144));assert(!memcmp(home+0x6000,frame+6144,6144));
  if(n==0)assert(code_at>0x8000); /* Force the DOCK region transition. */
  compile_frame(frame);assert(code_at==8||!(compiled_refresh&63u));execute();
  uint8_t saved[12288];memcpy(saved,frame,12288);
  compiled_format=2;memcpy(dock+M+0x40,"QP01",4);memset(dock+M+0x40+28,255,3);
  for(unsigned i=0;i<1536;i++)frame[i]=random_byte();
  compile_frame(frame);execute();
  assert(!memcmp(home+0x5800,frame,768));assert(!memcmp(home+0x7800,frame+768,768));
  memset(dock+M+0x40+28,0,3);compile_frame(frame);assert(code_at==8);execute();
  memcpy(frame,saved,12288);compiled_format=0;compile_frame(frame);execute();
  assert(code_at==8||!(compiled_refresh&63u)); /* Attributes preserve bitmap history. */
 }
 puts("PASS: generated PUSH streams, worst-case region transition, random bitmaps/attributes, stack restoration and bitmap history");
 return 0;
}
