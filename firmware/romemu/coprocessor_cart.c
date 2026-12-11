#include "coprocessor_cart.h"
#include "coprocessor.h"
#include "accelerator_format.h"
#include <string.h>
#include <stdio.h>
#define M 0xb100
#define FRAME 0x8000
static volatile uint8_t *memory;
static bool mode,started,host_upload,store_requested,pending,needs_module,detach,store_seen;
static char support_name[64]="COPROC.APC";
static uint8_t last_request,generation,published_palette_generation;
static bool frame_published,prepared,compiled_mode;
static uint16_t compiled_sp_addr;
/* Generic bitmap output: format 0 = two ECM planes, 1 = one bitmap.
 * The clip is in logical scanlines and leaves application chrome intact. */
static uint32_t previous_run_us;
#include "compiled_frame.inc"
static uint32_t cart_hash,store_hash;
static unsigned store_length;
void pc_bind(uint8_t *image,bool coprocessor_cart,const char *cart_name){
 memory=image;mode=coprocessor_cart;started=false;host_upload=false;pending=false;needs_module=true;detach=false;
 store_seen=false;frame_published=false;prepared=false;compiled_mode=false;previous_run_us=0;
 compiled_format=compiled_top=0;compiled_bottom=192;
 cart_hash=0;
 if(mode){cart_hash=acc_fnv(image,65536);cart_hash=(cart_hash^0x30)*16777619u;cart_hash=(cart_hash^0x20)*16777619u;}
 size_t n=strlen(cart_name);const char *dot=strrchr(cart_name,'.');if(dot)n=(size_t)(dot-cart_name);
 if(n>sizeof support_name-5)n=sizeof support_name-5;
 memcpy(support_name,cart_name,n);memcpy(support_name+n,".APC",5);
 if(mode)store_requested=true;
}
bool pc_started(void){return mode&&started;}
bool pc_take_detach(void){bool value=detach;detach=false;return value;}
void pc_store_request(void){store_requested=true;}
static void publish(uint8_t request,uint8_t error,uint8_t override){
 memory[M]=0xc7;memory[M+1]=1;
 memory[M+3]=error?error:cp_read(0x23);
 memory[M+7]=31; /* bit 4: generic input packets and clipped bitmap PUSH output */
 memory[M+15]=published_palette_generation;
 memory[M+5]=generation;memory[M+6]=cp_read(0x2c);
 for(unsigned i=0;i<4;i++)memory[M+8+i]=cp_read(0x28+i);
 memory[M+2]=error?3:override==255?cp_read(0x22):override;
 __atomic_thread_fence(__ATOMIC_RELEASE);memory[M+4]=request;
}
static void present_frame(void){
 if(compiled_mode){compile_frame(cp_frame_data());}
 else{
   for(unsigned row=0;row<192;row++){memory[0xb200+row*2]=32;memory[0xb201+row*2]=0;}
   cp_write(0x22,4);
   for(unsigned i=0;i<CP_FRAME_BYTES;i++){
    uint8_t value=cp_read(0x24);unsigned row=(i%6144)/32,col=i%32,meta=0xb200+row*2;
    if(!frame_published||memory[FRAME+i]!=value){
     unsigned first=memory[meta],last=memory[meta+1];
     if(col<first)memory[meta]=col;
     if(col+1>last)memory[meta+1]=col+1;
    }
    memory[FRAME+i]=value;
   }
   for(unsigned row=0;row<192;row++){
    unsigned meta=0xb200+row*2,first=memory[meta],end=memory[meta+1];
    memory[meta+1]=end?end-first:0;
   }
   frame_published=true;

 }
 cp_write(0x22,4);for(unsigned i=0;i<64;i++)memory[M+0x40+i]=cp_read(0x25);
 published_palette_generation=cp_read(0x2f);
}
void pc_poll(void){
 if(store_requested&&mode&&!host_upload){
  store_requested=false;uint32_t hash;unsigned length;
  int r=pc_store_stage(support_name,cart_hash,&hash,&length);
  if(r==1){if(!store_seen||hash!=store_hash||length!=store_length)pending=true;store_seen=true;store_hash=hash;store_length=length;}
  else{pending=false;store_seen=false;}
  printf("accelerator %s: %s (%d)\n",support_name,r==1?"validated, activate on next RUN":r==0?"no paired .APC":"invalid image; active module retained",r);
 }
 if(!memory||!mode)return;
 if(!started){
  static const uint8_t hello[8]={'M','B','S','T','A','R','T','!'};
  for(unsigned i=0;i<8;i++)if(memory[0xb1f8+i]!=hello[i])return;
  for(unsigned i=0;i<128;i++)memory[M+i]=0;
  frame_published=false;prepared=false;compiled_mode=false;previous_run_us=0;last_request=0;memory[M+0x11]=0;started=true;
  for(unsigned i=0;i<8;i++)memory[0xb1f8+i]=0;
  publish(0,0,255);
 }
 uint8_t request=memory[M+0x11];if(request==last_request)return;
 __atomic_thread_fence(__ATOMIC_ACQUIRE);
 uint8_t command=memory[M+0x10],keys=memory[M+0x12],dt=memory[M+0x13];
 unsigned length=memory[M+0x14]|(unsigned)memory[M+0x15]<<8;
 last_request=request;memory[M+2]=1;uint8_t error=0;
 switch(command){
 case 1:prepared=false;frame_published=false;pending=false;host_upload=true;cp_write(0x22,1);cp_poll();break;
 case 2:
  if(!host_upload){error=6;break;}
  host_upload=false;
  if(cp_staged_valid()&&cp_staged_binding()&&cp_staged_binding()!=cart_hash){error=9;break;}
  cp_write(0x22,2);cp_poll();if(cp_read(0x22)!=3){generation++;needs_module=false;}
  break;
 case 10:
  if(!prepared){error=6;break;}
  present_frame();prepared=false;break;
 case 11:{
  unsigned sp=memory[M+0x16]|(unsigned)memory[M+0x17]<<8;
  unsigned format=memory[M+0x18],top=memory[M+0x19];
  unsigned bottom=memory[M+0x1a]?memory[M+0x1a]:192;
  if(!((sp>=0xc000&&sp<=0xdffe)||(sp>=0x6000&&sp<=0x7ff8))||
     format>1||top>=bottom||bottom>192){error=6;break;}
  compiled_sp_addr=sp;compiled_format=format;compiled_top=top;compiled_bottom=bottom;
  compiled_mode=true;frame_published=false;break;
 }
 case 12:
  /* Copy before acknowledging; input belongs to core 0 until this returns.
   * Byte zero remains the existing key byte. Packet payload starts at 1. */
  if(!length||length>64||prepared){error=6;break;}
  cp_set_input((const uint8_t *)memory+M+0x80,length);break;
 case 13:
  /* Compute without publishing or replacing the live display stream.
   * Useful for chunked application input. A later RUN publishes a frame. */
  if(host_upload||prepared){error=7;break;}
  if(pending){cp_write(0x22,2);cp_poll();pending=false;if(cp_read(0x22)==3)break;generation++;needs_module=false;}
  if(needs_module){error=7;break;}
  cp_write(0x2d,keys);cp_write(0x2e,dt);cp_write(0x22,3);cp_poll();break;
 case 9:
  if(prepared){error=7;break;}
  /* Render into the internal frame; the live DOCK stream stays immutable. */
  /* fall through */
 case 3:
  if(host_upload){error=7;break;}
  if(pending){
   cp_write(0x22,2);cp_poll();pending=false;
   if(cp_read(0x22)==3)break;
   generation++;needs_module=false;
  }
  if(needs_module){error=8;break;}
  if(compiled_mode){
   uint32_t now=cp_time_us();
   if(previous_run_us){unsigned ms=(now-previous_run_us)/1000;cp_set_period(ms);dt=ms<10?10:ms>240?240:ms;}else cp_set_period(0);
   previous_run_us=now;
  }
  cp_write(0x2d,keys);cp_write(0x2e,dt);cp_write(0x22,3);cp_poll();
  if(cp_read(0x22)==2){
   prepared=true;
   if(command==3){present_frame();prepared=false;}
  }
  break;
 case 5:
  frame_published=false;
  if(!host_upload||!length||length>CP_FRAME_BYTES){error=6;break;}
  for(unsigned i=0;i<length;i++)cp_write(0x24,memory[FRAME+i]);
  break;
 case 7:detach=true;break;
 case 8:
  for(unsigned i=0;i<8;i++){memory[FRAME+i]=0;memory[0xb1f8+i]=0;}
  started=false;prepared=false;compiled_mode=false;frame_published=false;break;
 case 6:host_upload=false;pending=false;cp_write(0x22,1);cp_poll();break;
 default:error=6;break;
 }
 publish(request,error,command==11?0:255);
 if(!started)memory[M]=0;
}
