#include "accelerator_v2.h"
static unsigned phase;
static volatile unsigned stride=3; /* initialized .data, deliberately exercised */
__attribute__((section(".text.entry")))
void entry(const ac_services *api,ac_call *c){
 (void)api;
 if(c->event==AC_INIT){phase=0;for(unsigned i=0;i<64;i++)c->palette[i]=i;return;}
 phase+=stride;
 for(unsigned y=0;y<192;y++)for(unsigned x=0;x<32;x++){
  unsigned at=((y&192)<<5)|((y&7)<<8)|((y&56)<<2)|x;
  c->frame[at]=(unsigned char)(phase+x+y);
  c->frame[6144+at]=(unsigned char)(((x+(phase>>3))&7)|(((y>>3)&7)<<3));
 }
 c->palette[0]=(unsigned char)(phase&255);
}
