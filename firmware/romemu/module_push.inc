/* Additive trusted-code route. Never invoked by legacy command 11. */
#include "module_push.h"
#include "storage.h"
static const uint8_t *np_code;
static uint32_t np_bytes,np_token,np_next_token,np_completed,np_aborted;
static uint16_t np_sp;
static uint8_t np_state;
void pc_module_push_reset(void){
 np_state=0;np_code=0;np_completed=np_aborted=0;pc_storage_reset();
}
static acx_result np_limits(void *context,acx_push_limits *out){
 (void)context;if(!out||out->size<sizeof(*out))return ACX_INVALID;
 *out=(acx_push_limits){sizeof(*out),16368,0,1};return ACX_OK;
}
static acx_result np_submit(void *context,const void *code,uint32_t bytes,uint32_t saved_sp,uint32_t *token){
 (void)context;
 if(!token||!cp_in_module()||bytes<8||bytes>16368||saved_sp<0xc000||saved_sp>0xdffe||!cp_module_span(code,bytes))return ACX_INVALID;
 if(np_state||compiled_mode
#ifdef CP_GENERAL_PRESENTER
 ||gp_active
#endif
 )return ACX_BUSY;
 const uint8_t *b=code;
 if(b[0]!=0xf3||b[bytes-7]!=0xed||b[bytes-6]!=0x7b||b[bytes-5]!=(uint8_t)saved_sp||
    b[bytes-4]!=(uint8_t)(saved_sp>>8)||b[bytes-3]!=0xc3||b[bytes-2]!=(uint8_t)(saved_sp+2)||b[bytes-1]!=(uint8_t)((saved_sp+2)>>8))return ACX_INVALID;
 /* Middle instructions are trusted module code, not sandboxed by this check. */
 np_code=b;np_bytes=bytes;np_sp=saved_sp;if(!++np_next_token)++np_next_token;
 *token=np_token=np_next_token;np_state=1;return ACX_OK;
}
static acx_result np_status(void *context,acx_push_status *out){
 (void)context;if(!out||out->size<sizeof(*out))return ACX_INVALID;
 *out=(acx_push_status){sizeof(*out),np_state,np_state?np_token:0,np_completed,np_aborted};return ACX_OK;
}
const acx_module_push_v1 module_push_api={{ACX_VERSION,sizeof(acx_module_push_v1),0},np_limits,np_submit,np_status};
static void np_meta(unsigned state){
 memory[M+0x30]='M';memory[M+0x31]='P';memory[M+0x32]='0';memory[M+0x33]='1';memory[M+0x34]=state;memory[M+0x35]=1;
 for(unsigned i=0;i<4;i++)memory[M+0x36+i]=(uint8_t)(np_token>>(i*8));
 memory[M+0x3a]=state?np_bytes:0;memory[M+0x3b]=state?np_bytes>>8:0;
 for(unsigned i=0x3c;i<0x40;i++)memory[M+i]=0;
}
static unsigned np_command(unsigned command){
 if(command==28){if(np_state)np_aborted=np_token;np_state=0;np_code=0;prepared=false;compiled_bitmap_valid=false;
#ifdef CP_GENERAL_PRESENTER
 gp_history_valid=false;
#endif
 np_meta(0);return 0;}
 if(command==26){
  if(!np_state)return 7;
  for(unsigned i=0;i<np_bytes;i++)memory[i]=np_code[i];
  cp_write(0x22,4);for(unsigned i=0;i<64;i++)memory[M+0x40+i]=cp_read(0x25);
  published_palette_generation=cp_read(0x2f);np_state=2;prepared=true;np_meta(2);return 0;
 }
 if(np_state!=2)return 7;
 uint32_t token=0;for(unsigned i=0;i<4;i++)token|=(uint32_t)memory[M+0x16+i]<<(i*8);
 if(token!=np_token)return 6;
 np_completed=np_token;np_state=0;np_code=0;prepared=false;compiled_bitmap_valid=false;
#ifdef CP_GENERAL_PRESENTER
 gp_history_valid=false;
#endif
 np_meta(0);return 0;
}
