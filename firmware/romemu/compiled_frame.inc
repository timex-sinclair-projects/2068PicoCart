/* Runtime-generated PUSH strips, adapted from the local SpyHunter2068
 * compile-scenery.py approach. No copied assets or static scenery code.
 * Bounded output: <= 25800 bytes in DOCK 0000..3FEF + 8000..AFFF.
 * The host disables IRQs while SP draws, restores SP, then re-enables IRQs.
 * Flight dt comes from RP2350 request timestamps, independent of lost IRQs. */
static uint8_t compiled_previous[12288];
static uint8_t compiled_format,compiled_top,compiled_bottom=192;
static unsigned code_at;
#ifdef CP_PUSH_ATTRIBUTES
static bool compiled_bitmap_valid;
static uint8_t compiled_previous_format,compiled_previous_top,compiled_previous_bottom,compiled_refresh;
#else
#define compiled_bitmap_valid frame_published
#endif
static void code_emit(const uint8_t *bytes,unsigned n){
 if(code_at<0x8000&&code_at+n>0x3fed){
  memory[code_at++]=0xc3;memory[code_at++]=0;memory[code_at]=0x80;code_at=0x8000;
 }
 for(unsigned i=0;i<n;i++)memory[code_at++]=bytes[i];
}
static void code_byte(uint8_t b){code_emit(&b,1);}
static void code_word(uint8_t op,unsigned word){uint8_t bytes[3]={op,word,word>>8};code_emit(bytes,3);}
static void compile_frame(const uint8_t *frame){
 unsigned attributes=0;
#ifdef CP_PUSH_ATTRIBUTES
 attributes=compiled_format==2;
 if(!attributes && (!((++compiled_refresh)&63u) || compiled_previous_format!=compiled_format ||
    compiled_previous_top!=compiled_top || compiled_previous_bottom!=compiled_bottom))compiled_bitmap_valid=false;
#endif
 code_at=0;unsigned regs[2]={65536,65536};code_byte(0xf3);
 for(unsigned row=0;row<(attributes?24u:192u);row++)for(unsigned plane=0;plane<(attributes?2u:(compiled_format?1u:2u));plane++){
  unsigned y=attributes?row*8:((row&192)|((row&7)<<3)|((row&56)>>3));
  if(y<compiled_top||y>=compiled_bottom)continue;
#ifdef CP_PUSH_ATTRIBUTES
  if(attributes && memory[M+0x40]=='Q' && memory[M+0x41]=='P' && memory[M+0x42]=='0' && memory[M+0x43]=='1' &&
     !(memory[M+0x40+28+row/8]&(1u<<(row&7))))continue;
#endif
  unsigned offset=plane*(attributes?768u:6144u)+row*32,first=0,end=32;
  if(!attributes && compiled_bitmap_valid){
   while(first<end&&frame[offset+first]==compiled_previous[offset+first])first++;
   while(end>first&&frame[offset+end-1]==compiled_previous[offset+end-1])end--;
  }
  if(first==end)continue;
  first&=~1u;end=(end+1)&~1u;
  code_word(0x31,(attributes?(plane?0x7800:0x5800):(plane?0x6000:0x4000))+row*32+end);
  for(unsigned col=end;col>first;){
   col-=2;unsigned word=frame[offset+col]|(unsigned)frame[offset+col+1]<<8,slot;
   if(word==regs[0])slot=0;
   else if(word==regs[1])slot=1;
   else{
    /* Replace whichever register is used furthest ahead in this strip. */
    unsigned next[2]={100,100};
    for(unsigned k=col;k>first;){k-=2;unsigned candidate=frame[offset+k]|(unsigned)frame[offset+k+1]<<8;
     for(unsigned r=0;r<2;r++)if(next[r]==100&&candidate==regs[r])next[r]=col-k;}
    slot=next[0]>=next[1]?0:1;code_word(slot?0x21:0x01,word);regs[slot]=word;
   }
   code_byte(slot?0xe5:0xc5);
  }
 }
 uint8_t restore[4]={0xed,0x7b,compiled_sp_addr,compiled_sp_addr>>8};code_emit(restore,4);
 code_word(0xc3,compiled_sp_addr+2); /* Return to HOME before unmapping DOCK. */
 if(!attributes){
  memcpy(compiled_previous,frame,12288);compiled_bitmap_valid=true;
#ifdef CP_PUSH_ATTRIBUTES
  compiled_previous_format=compiled_format;compiled_previous_top=compiled_top;compiled_previous_bottom=compiled_bottom;
#endif
 }
}
