/* Experimental generic mailbox presentation; no guest-specific packet IDs. */
#include "../../video/push_presenter.h"
static pp_plane gp_planes[4];
static pp_frame gp_frame;
static pp_cursor gp_cursor;
static pp_result gp_result;
static uint8_t gp_config[80],gp_history_config[80];
static uint16_t gp_history_low[4],gp_history_high[4];
static bool gp_configured,gp_active,gp_history_valid;
static uint16_t gp_generation,gp_page,gp_refresh;
static unsigned gp_u16(unsigned a){return memory[a]|(unsigned)memory[a+1]<<8;}
static void gp_put(unsigned a,unsigned v){memory[a]=v;memory[a+1]=v>>8;}
static void gp_reset(void){gp_configured=gp_active=gp_history_valid=false;gp_refresh=0;}
static void gp_meta(unsigned state){
 memory[M+0x30]='G';memory[M+0x31]='P';memory[M+0x32]='0';memory[M+0x33]='1';
 memory[M+0x34]=state;memory[M+0x35]=1;
 gp_put(M+0x36,gp_generation);gp_put(M+0x38,gp_page);
 gp_put(M+0x3a,state?gp_result.code_bytes:0);gp_put(M+0x3c,state?gp_result.written_bytes:0);gp_put(M+0x3e,0);
}
static unsigned gp_setup(void){
 gp_configured=false;
 if(memory[0xb200]!='P'||memory[0xb201]!='P'||memory[0xb202]!='D'||memory[0xb203]!='1'||
    memory[0xb204]!=1||!memory[0xb205]||memory[0xb205]>4||(memory[0xb206]&~3u)||memory[0xb207]||gp_u16(0xb20e))return 6;
 unsigned capacity=gp_u16(0xb20a),budget=gp_u16(0xb20c);
 if(capacity<16||capacity>16368||(budget&&budget<2))return 6;
 for(unsigned i=0;i<80;i++)gp_config[i]=memory[0xb200+i];
 for(unsigned i=0;i<memory[0xb205];i++){
  unsigned a=0xb210+i*16,offset=gp_u16(a),rows=gp_u16(a+2),width=gp_u16(a+4),stride=gp_u16(a+6);
  if(!rows||rows>256||!width||stride<width||offset>=CP_FRAME_BYTES||
     (uint32_t)(rows-1)*stride+width>CP_FRAME_BYTES-offset||memory[a+13]||gp_u16(a+14))return 6;
  gp_planes[i]=(pp_plane){cp_frame_data()+offset,0,CP_FRAME_BYTES-offset,0,rows,width,stride,
      gp_u16(a+8),gp_u16(a+10),memory[a+12]};
 }
 gp_frame=(pp_frame){gp_planes,memory[0xb205],gp_u16(0xb208),0};
 if(pp_begin(&gp_frame,&gp_cursor)!=PP_OK)return 6;
 compiled_mode=false;compiled_bitmap_valid=false;frame_published=false;
 gp_configured=true;gp_meta(0);return 0;
}
static unsigned gp_compile_page(void){
 unsigned capacity=gp_config[10]|(unsigned)gp_config[11]<<8,budget=gp_config[12]|(unsigned)gp_config[13]<<8;
 int result=pp_compile(&gp_frame,&gp_cursor,(uint8_t *)memory,capacity,budget,&gp_result);
 if(result<0){gp_active=false;prepared=false;gp_history_valid=false;gp_meta(0);return 6;}
 gp_page++;gp_meta(result==PP_DONE?2:1);return 0;
}
static void gp_bounds(const pp_plane *p,unsigned *low,unsigned *high){
 *low=65536;*high=0;
 for(unsigned y=0;y<p->rows;y++){
  unsigned row=p->layout==PP_TS_BITMAP?((y&192)*32+(y&7)*256+(y&56)*4):y*p->destination_stride;
  unsigned a=p->destination+row;if(a<*low)*low=a;if(a+p->row_bytes>*high)*high=a+p->row_bytes;
 }
}
static unsigned gp_command(unsigned command){
 switch(command){
 case 21:
  if(prepared||host_upload||compiled_mode)return 7;
  memory[M+0x30]='G';memory[M+0x31]='P';memory[M+0x32]='C';memory[M+0x33]='1';
  memory[M+0x34]=1;memory[M+0x35]=4;
  gp_put(M+0x36,CP_FRAME_BYTES);gp_put(M+0x38,16368);gp_put(M+0x3a,256);gp_put(M+0x3c,3);gp_put(M+0x3e,0);return 0;
 case 22:
  if(host_upload||prepared)return 7;
  return gp_setup();
 case 23:{
  if(!gp_configured||!prepared||compiled_mode)return 7;
  bool cache=(gp_config[6]&2)!=0;
  if(!cache && gp_history_valid)for(unsigned i=0;i<gp_frame.plane_count;i++){
   unsigned low,high;gp_bounds(gp_planes+i,&low,&high);
   for(unsigned j=0;j<gp_history_config[5];j++)if(low<gp_history_high[j]&&gp_history_low[j]<high)gp_history_valid=false;
  }
  bool history=cache&&gp_history_valid&&!memcmp(gp_config,gp_history_config,80);
  gp_frame.force=(gp_config[6]&1)||!history;
  if(cache && !(++gp_refresh&63u))gp_frame.force=1;
  for(unsigned i=0;i<gp_frame.plane_count;i++){
   unsigned offset=(unsigned)(gp_planes[i].pixels-cp_frame_data());
   gp_planes[i].previous=history?compiled_previous+offset:0;
   gp_planes[i].previous_bytes=history?CP_FRAME_BYTES-offset:0;
  }
  if(pp_begin(&gp_frame,&gp_cursor)!=PP_OK)return 6;
  /* Publish native palette/metadata alongside this frozen generation. Device
   * palette writes remain the host adapter's responsibility. */
  cp_write(0x22,4);for(unsigned i=0;i<64;i++)memory[M+0x40+i]=cp_read(0x25);
  published_palette_generation=cp_read(0x2f);
  gp_active=true;gp_generation++;gp_page=0;return gp_compile_page();
 }
 case 24:
  if(!gp_active)return 7;
  if(gp_u16(M+0x16)!=gp_generation||gp_u16(M+0x18)!=gp_page)return 6;
  if(!gp_cursor.done)return gp_compile_page();
  if(gp_config[6]&2){memcpy(compiled_previous,cp_frame_data(),CP_FRAME_BYTES);memcpy(gp_history_config,gp_config,80);
   for(unsigned i=0;i<gp_frame.plane_count;i++){unsigned low,high;gp_bounds(gp_planes+i,&low,&high);gp_history_low[i]=low;gp_history_high[i]=high;}
   gp_history_valid=true;}
  gp_active=false;prepared=false;gp_meta(0);return 0;
 case 25:
  gp_active=false;prepared=false;gp_history_valid=false;gp_meta(0);return 0;
 }
 return 6;
}
