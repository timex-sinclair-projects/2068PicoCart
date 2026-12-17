#include "push_presenter.h"
#include "../include/presenter_mailbox.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t home[65536],code[16368],image[40000],previous[40000];
static unsigned execute(size_t bytes){
 unsigned pc=0,sp=0,bc=0,hl=0,a=0,writes=0,steps=0;
 home[0xc100]=0xf0;home[0xc101]=0xdf;
 while(pc!=0xc102){
  assert(pc<bytes&&++steps<20000);unsigned op=code[pc++],w;
  switch(op){
  case 0xf3:break;
  case 0x3e:a=code[pc++];break;
  case 1:case 0x21:case 0x31:case 0x32:
   assert(pc+1<bytes);w=code[pc]|code[pc+1]<<8;pc+=2;
   if(op==1)bc=w;else if(op==0x21)hl=w;else if(op==0x31)sp=w;
   else{assert(w>=0x4000&&w<0x8000);home[w]=a;writes++;}break;
  case 0xc5:case 0xe5:
   assert(sp>=0x4002&&sp<=0x8000);w=op==0xc5?bc:hl;
   home[--sp]=w>>8;home[--sp]=w;writes+=2;break;
  case 0xed:assert(code[pc++]==0x7b);w=code[pc]|code[pc+1]<<8;pc+=2;sp=home[w]|home[w+1]<<8;break;
  case 0xc3:pc=code[pc]|code[pc+1]<<8;break;
  default:assert(!"bad opcode");
  }
 }
 assert(sp==0xdff0);return writes;
}
static unsigned present(pp_frame *f,size_t capacity,unsigned budget){
 pp_cursor c;assert(pp_begin(f,&c)==0);unsigned total=0,pages=0;
 do{
  pp_result result;pp_cursor before=c;int status=pp_compile(f,&c,code,capacity,budget,&result);
  assert(status>=0);assert(result.code_bytes<=capacity);assert(!budget||result.written_bytes<=budget);
  /* A failed execution can recompile exactly the same independent page. */
  uint8_t saved[16368];memcpy(saved,code,result.code_bytes);pp_result retry;pp_cursor replay=before;
  assert(pp_compile(f,&replay,code,capacity,budget,&retry)==status);
  assert(!memcmp(&replay,&c,sizeof c));assert(!memcmp(saved,code,result.code_bytes));
  assert(execute(result.code_bytes)==result.written_bytes);total+=result.written_bytes;
  assert(++pages<40000);
 }while(!c.done);
 return total;
}
int main(void){
 for(unsigned i=0;i<sizeof image;i++)image[i]=(i*37u+i/23u)&255;
 pp_plane planes[2]={{image,0,6144,0,192,32,32,0x4000,32,PP_TS_BITMAP},
 {image+6144,0,6144,0,192,32,32,0x6000,32,PP_TS_BITMAP}};
 pp_frame f={planes,2,0xc100,0};assert(present(&f,128,64)==12288);
 for(unsigned y=0;y<192;y++){
  unsigned r=(y&192)*32+(y&7)*256+(y&56)*4;
  assert(!memcmp(home+0x4000+r,image+y*32,32));assert(!memcmp(home+0x6000+r,image+6144+y*32,32));
 }
 memcpy(previous,image,12288);planes[0].previous=previous;planes[1].previous=previous+6144;
 planes[0].previous_bytes=planes[1].previous_bytes=6144;assert(present(&f,16,2)==0);
 image[6144+123]^=1;assert(present(&f,16,2)==2);
 f.force=1;assert(present(&f,16368,0)==12288);
 planes[0]=(pp_plane){image,0,1536,0,24,32,32,0x5800,32,PP_LINEAR};
 planes[1]=(pp_plane){image+768,0,768,0,24,32,32,0x7800,32,PP_LINEAR};
 f.force=0;assert(present(&f,64,32)==1536);assert(!memcmp(home+0x5800,image,768));assert(!memcmp(home+0x7800,image+768,768));
 /* Padded, odd-width rectangle: neither Spectrum-specific nor word-aligned. */
 planes[0]=(pp_plane){image,0,4096,0,19,17,23,0x4101,29,PP_LINEAR};f.plane_count=1;
 assert(present(&f,32,6)==19*17);
 for(unsigned y=0;y<19;y++)assert(!memcmp(home+0x4101+y*29,image+y*23,17));
 /* A 304x256 INDEX4 surface fits through repeated 32-row staging strips. */
 for(unsigned y=0;y<256;y+=32){
  planes[0]=(pp_plane){image+y*152,0,38912-y*152,0,32,152,152,0x4000,152,PP_LINEAR};
  assert(present(&f,256,256)==4864);assert(!memcmp(home+0x4000,image+y*152,4864));
 }
 /* C64-sized 320x200 INDEX4 with padded source stride and a partial final strip. */
 for(unsigned y=0;y<200;y+=24){
  unsigned rows=200-y<24?200-y:24;
  planes[0]=(pp_plane){image+y*168,0,sizeof image-y*168,0,rows,160,168,0x4000,160,PP_LINEAR};
  assert(present(&f,192,160)==rows*160);
  for(unsigned z=0;z<rows;z++)assert(!memcmp(home+0x4000+z*160,image+(y+z)*168,160));
 }
 pp_cursor c;planes[0].destination=0x7fff;assert(pp_begin(&f,&c)==PP_INVALID);
 planes[0].destination=0x4000;planes[0].pixels_bytes=2;assert(pp_begin(&f,&c)==PP_INVALID);
 planes[0].pixels_bytes=40000;f.plane_count=2;planes[1]=planes[0];assert(pp_begin(&f,&c)==PP_INVALID);
 puts("PASS: generic PUSH ECM, attributes, odd/padded rows, dirty/forced output, bounded/retryable pages, staged C64/Williams INDEX4 and invalid ranges");
}
