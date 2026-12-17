/* Exercise the generic transport with a deterministic mock application. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "coprocessor.h"
#include "coprocessor_cart.h"
static uint8_t image[65536],frame[12288],input[64],seq,state,cmd;
static unsigned runs,activations,cursor,store_calls;
void cp_memory_report(uint32_t words[8]){memset(words,0,8*sizeof(*words));}
void cp_set_input(const uint8_t*p,unsigned n){memcpy(input,p,n);memset(input+n,0,64-n);}
void cp_set_period(unsigned n){(void)n;}
uint32_t cp_time_us(void){return 100000;}
const uint8_t*cp_frame_data(void){return frame;}
uint8_t cp_read(uint8_t r){if(r==0x22)return state;if(r==0x24)return frame[(cursor++)%12288];return 0;}
void cp_write(uint8_t r,uint8_t v){if(r==0x22){if(v==4)cursor=0;else cmd=v;}}
void cp_poll(void){if(cmd==2){activations++;state=0;}else if(cmd==3){runs++;memset(frame,input[1],sizeof frame);state=2;}else state=0;cmd=0;}
int cp_staged_valid(void){return 2;}
uint32_t cp_staged_binding(void){return 0;}
int pc_store_stage(const char*n,uint32_t b,uint32_t*h,unsigned*l){(void)n;(void)b;store_calls++;*h=1;*l=100;return 1;}
static unsigned send(unsigned c){image[0xb110]=c;image[0xb111]=++seq;pc_poll();assert(image[0xb104]==seq);return image[0xb103];}
int main(void){
 // Mainline firmware must leave ordinary cartridge RAM alone, including
 // bytes that happen to resemble the accelerator startup handshake.
 static uint8_t ordinary[65536];
 memset(image,0xa5,sizeof image);memcpy(image+0xb1f8,"MBSTART!",8);
 memcpy(ordinary,image,sizeof image);
 pc_bind(image,false,"Ordinary.dck");pc_store_request();pc_poll();
 assert(!pc_started()&&!pc_take_detach());
 assert(!memcmp(ordinary,image,sizeof image));
 assert(store_calls==0&&runs==0&&activations==0);
 memset(image,0,sizeof image);
 pc_bind(image,true,"Generic.dck");pc_poll();memcpy(image+0xb1f8,"MBSTART!",8);pc_poll();assert(image[0xb107]&16);
 image[0xb114]=0;assert(send(12)==6);image[0xb114]=65;assert(send(12)==6);
 image[0xb114]=64;for(unsigned i=0;i<64;i++)image[0xb180+i]=i;
 assert(send(12)==0);for(unsigned i=0;i<64;i++)assert(input[i]==i);
 uint8_t before[0x4000];memcpy(before,image,sizeof before);
 assert(send(13)==0);assert(activations==1&&runs==1);assert(!memcmp(before,image,sizeof before));
 assert(send(13)==0);assert(activations==1&&runs==2);
 image[0xb116]=0;image[0xb117]=0x67;image[0xb118]=1;image[0xb119]=24;image[0xb11a]=184;assert(send(11)==0);
 assert(send(3)==0);assert(image[0]==0xf3);
 image[0xb118]=2;assert(send(11)==6);image[0xb118]=0;
 image[0xb117]=0x80;assert(send(11)==6);image[0xb117]=0xc7;
 image[0xb119]=180;image[0xb11a]=24;assert(send(11)==6);
 // A fresh binding returns the generic ECM configuration to its defaults.
 pc_bind(image,true,"Other.dck");pc_poll();memcpy(image+0xb1f8,"MBSTART!",8);pc_poll();seq=0;
 image[0xb116]=0;image[0xb117]=0xc7;image[0xb118]=image[0xb119]=image[0xb11a]=0;
 assert(send(11)==0);assert(send(3)==0);
 puts("Generic input packet bounds/ack, compute without publish, bitmap negotiation, invalid config and fresh ECM binding: PASS");
}
