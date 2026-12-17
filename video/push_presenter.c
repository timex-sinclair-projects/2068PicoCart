#include "push_presenter.h"
#include <string.h>
static unsigned row_address(const pp_plane *p,unsigned y){
 unsigned row=p->layout==PP_TS_BITMAP?((y&192u)*32u+(y&7u)*256u+(y&56u)*4u):y*p->destination_stride;
 return p->destination+row;
}
static int valid(const pp_frame *f){
 if(!f||!f->planes||!f->plane_count||f->plane_count>8||f->saved_sp<0xc000||f->saved_sp>0xdffe||f->force>1)return 0;
 for(unsigned n=0;n<f->plane_count;n++){
  const pp_plane *p=f->planes+n;
  if(!p->pixels||!p->rows||!p->row_bytes||p->source_stride<p->row_bytes||p->layout>PP_TS_BITMAP)return 0;
  if(p->layout==PP_TS_BITMAP&&(p->rows>192||p->row_bytes>32))return 0;
  if(p->layout==PP_LINEAR&&p->destination_stride<p->row_bytes)return 0;
  size_t need=(size_t)(p->rows-1)*p->source_stride+p->row_bytes;
  if(need>p->pixels_bytes||(p->previous&&need>p->previous_bytes))return 0;
  unsigned lo=65536,hi=0;
  for(unsigned y=0;y<p->rows;y++){
   unsigned a=row_address(p,y);
   if(a<0x4000||a+p->row_bytes>0x8000)return 0;
   if(a<lo)lo=a;
   if(a+p->row_bytes>hi)hi=a+p->row_bytes;
  }
  /* Each supported layout is injective within one plane. Disjoint address
   * envelopes avoid quadratic row comparisons for the common two-plane case. */
  for(unsigned m=0;m<n;m++){
   const pp_plane *q=f->planes+m;unsigned qlo=65536,qhi=0;
   for(unsigned z=0;z<q->rows;z++){unsigned b=row_address(q,z);if(b<qlo)qlo=b;if(b+q->row_bytes>qhi)qhi=b+q->row_bytes;}
   if(lo>=qhi||qlo>=hi)continue;
   for(unsigned y=0;y<p->rows;y++)for(unsigned z=0;z<q->rows;z++){
    unsigned a=row_address(p,y),b=row_address(q,z);
    if(a<b+q->row_bytes&&b<a+p->row_bytes)return 0;
   }
  }
 }
 return 1;
}
int pp_begin(const pp_frame *f,pp_cursor *c){
 if(!c||!valid(f))return PP_INVALID;
 *c=(pp_cursor){0,0,f->planes[0].row_bytes,0};return PP_OK;
}
static void byte(uint8_t *out,size_t *at,unsigned b){out[(*at)++]=(uint8_t)b;}
static void word(uint8_t *out,size_t *at,unsigned op,unsigned w){byte(out,at,op);byte(out,at,w);byte(out,at,w>>8);}
int pp_compile(const pp_frame *f,pp_cursor *cursor,uint8_t *out,size_t capacity,uint32_t budget,pp_result *result){
 /* Full descriptor validation is performed once by pp_begin. */
 if(!f||!cursor||!out||!result||capacity<16||capacity>16368||(budget&&budget<2)||
    cursor->done||cursor->plane>=f->plane_count)return PP_INVALID;
 pp_cursor c=*cursor;
 if(c.row>=f->planes[c.plane].rows||!c.column||c.column>f->planes[c.plane].row_bytes)return PP_INVALID;
 size_t at=0;unsigned writes=0,regs[2]={65536,65536},replace=0,sp=65536;
 byte(out,&at,0xf3);
 while(c.plane<f->plane_count){
  const pp_plane *p=f->planes+c.plane;
  unsigned n=c.column>=2?2:1,x=c.column-n,dest=row_address(p,c.row)+x;
  size_t source=(size_t)c.row*p->source_stride+x;
  int changed=f->force||!p->previous||memcmp(p->pixels+source,p->previous+source,n);
  if(changed){
   unsigned value=p->pixels[source],slot=0,load=0;
   if(n==2){
    value|=(unsigned)p->pixels[source+1]<<8;
    if(regs[0]==value)slot=0;else if(regs[1]==value)slot=1;else{slot=replace;load=1;}
   }
   unsigned need=n==1?5:1+(load?3:0)+(sp==dest+2?0:3);
   if(at+need+7>capacity||(budget&&writes+n>budget))break;
   if(n==1){byte(out,&at,0x3e);byte(out,&at,value);word(out,&at,0x32,dest);}
   else{
    if(sp!=dest+2)word(out,&at,0x31,dest+2);
    if(load){word(out,&at,slot?0x21:0x01,value);regs[slot]=value;replace=slot^1;}
    byte(out,&at,slot?0xe5:0xc5);sp=dest;
   }
   writes+=n;
  }
  c.column-=n;
  if(!c.column){if(++c.row==p->rows){c.row=0;c.plane++;}if(c.plane<f->plane_count)c.column=f->planes[c.plane].row_bytes;}
 }
 if(!writes&&c.plane<f->plane_count)return PP_NO_SPACE;
 byte(out,&at,0xed);byte(out,&at,0x7b);byte(out,&at,f->saved_sp);byte(out,&at,f->saved_sp>>8);
 word(out,&at,0xc3,f->saved_sp+2);
 c.done=c.plane==f->plane_count;*cursor=c;
 *result=(pp_result){at,writes,c.done};return c.done?PP_DONE:PP_OK;
}
