#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
static uint8_t image[65536];static volatile uint8_t *memory=image;
static bool frame_published;static uint16_t compiled_sp_addr;
#include "../firmware/picocart/compiled_frame.inc"
static void save(const char *name,const uint8_t *frame){
 char p[128];snprintf(p,sizeof p,"build/compiled-%s.bin",name);FILE*f=fopen(p,"wb");assert(f);fwrite(image,1,65536,f);fclose(f);
 snprintf(p,sizeof p,"build/compiled-%s.frame",name);f=fopen(p,"wb");assert(f);fwrite(frame,1,12288,f);fclose(f);
 assert(code_at<=0xb000);printf("compiled %s ends %04x\n",name,code_at);
}
int main(void){
 FILE*f=fopen("build/picocart-client.sym","r");assert(f);char label[100],line[200];unsigned value;
 while(fgets(line,sizeof line,f))if(sscanf(line,"%99s EQU %x",label,&value)==2&&!strcmp(label,"compiled_sp"))compiled_sp_addr=value;
 fclose(f);assert(compiled_sp_addr>=0xc000);
 uint8_t frame[12288];f=fopen("build/preview.ecm","rb");assert(f);fseek(f,64,SEEK_SET);assert(fread(frame,1,12288,f)==12288);fclose(f);
 compile_frame(frame);save("full",frame);compile_frame(frame);save("unchanged",frame);
 frame[5]^=0xa5;frame[6144+5]^=0x19;frame[4500]^=0x55;compile_frame(frame);save("delta",frame);
 uint32_t seed=17;for(unsigned i=0;i<12288;i++){seed=seed*1664525u+1013904223u;frame[i]=seed>>24;}
 frame_published=false;compile_frame(frame);save("random",frame);
 memset(frame,0,sizeof frame);frame_published=false;compile_frame(frame);save("solid",frame);
 puts("Compiled frame bounds and fixtures: PASS");
}
