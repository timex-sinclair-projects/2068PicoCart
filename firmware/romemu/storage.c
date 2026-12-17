#include "storage.h"
#include "filesystem.h"
#include "flashdisk.h"
#include <string.h>
/* One logical file; its FIL remains live while the exclusive lease owns FAT. */
static union {FIL file;DIR directory;} workspace;
static char opened_path[96];
static uint32_t mounted_epoch;
static int file_live;
static uint32_t lease_id,file_id,next_id=1,lease_flags,opened_flags;
static uint32_t id(void){if(!++next_id)++next_id;return next_id;}
static acx_result result(FRESULT r){return r==FR_OK?ACX_OK:r==FR_NO_FILE||r==FR_NO_PATH?ACX_STALE:r==FR_EXIST?ACX_CONFLICT:r==FR_DENIED||r==FR_WRITE_PROTECTED?ACX_CONFLICT:ACX_IO_ERROR;}
static int path_valid(const char *s,int root){
 if(!s||!*s)return 0;
 unsigned n=0,part=0;for(;s[n]&&n<96;n++){
  unsigned c=(unsigned char)s[n];
  if(c<32||c==':'||c=='\\'||c=='*'||c=='?')return 0;
  if(c=='/'){if(part==1&&s[n-1]=='.')return 0;if(part==2&&s[n-1]=='.'&&s[n-2]=='.')return 0;if(!part&&n)return 0;part=0;}else part++;
 }
 if(n==96||(!root&&(!part||s[n-1]=='/')))return 0;
 if((part==1&&s[n-1]=='.')||(part==2&&s[n-1]=='.'&&s[n-2]=='.'))return 0;
 return root||strcmp(s,"/");
}
static int lease_ok(acx_handle h){return h&&h==lease_id&&flashdisk_storage_owned;}
static int file_ok(acx_handle h){return lease_id&&file_id&&h==file_id&&flashdisk_storage_owned;}
static FRESULT fs_ready(void){
 if(mounted_epoch&&mounted_epoch==pc_fs_epoch())return FR_OK;
 file_live=0;FRESULT r=pc_fs_mount();mounted_epoch=r==FR_OK?pc_fs_epoch():0;return r;
}
static FRESULT pause_file(void){
 if(mounted_epoch!=pc_fs_epoch())file_live=0;
 if(!file_live)return FR_OK;
 FRESULT r=f_close(&workspace.file);if(r==FR_OK)file_live=0;return r;
}
static FRESULT live_file(void){
 FRESULT r=fs_ready();if(r!=FR_OK||file_live)return r;
 r=f_open(&workspace.file,opened_path,FA_READ|((opened_flags&ACX_STORAGE_WRITE)?FA_WRITE:0));
 if(r==FR_OK)file_live=1;return r;
}
void pc_storage_reset(void){
 if(flashdisk_storage_owned){pause_file();f_mount(0,"",0);mounted_epoch=0;file_live=0;flashdisk_flush();flashdisk_storage_owned=false;disk_changed=true;}
 mounted_epoch=0;file_live=0;lease_id=file_id=0;opened_path[0]=0;
}
static acx_result limits(void *c,acx_storage_limits *out){
 (void)c;if(!out||out->size<sizeof(*out))return ACX_INVALID;
 *out=(acx_storage_limits){sizeof(*out),ACX_STORAGE_READ|ACX_STORAGE_WRITE|ACX_STORAGE_CREATE|ACX_STORAGE_DIRECTORY,512,96,1,256};return ACX_OK;
}
static acx_result claim(void *c,uint32_t flags,acx_handle *out){
 (void)c;if(!out||!(flags&ACX_STORAGE_READ)||(flags&~3u))return ACX_INVALID;
 if(lease_id||!flashdisk_claim_storage())return ACX_BUSY;
 lease_flags=flags;lease_id=id();*out=lease_id;return ACX_OK;
}
static acx_result release(void *c,acx_handle h){(void)c;if(!lease_ok(h))return ACX_STALE;FRESULT r=pause_file();if(r!=FR_OK)return result(r);pc_storage_reset();return ACX_OK;}
static void entry(acx_storage_entry *out,const FILINFO *f){
 *out=(acx_storage_entry){.size=sizeof(*out),.flags=(f->fattrib&AM_DIR)?ACX_STORAGE_DIRECTORY:0,.bytes=f->fsize};
 unsigned n=strlen(f->fname);if(n>95)n=95;memcpy(out->name,f->fname,n);out->name[n]=0;
}
static acx_result stat_file(void *c,acx_handle h,const char *path,acx_storage_entry *out){
 (void)c;if(!lease_ok(h))return ACX_STALE;if(!path_valid(path,1)||!out||out->size<sizeof(*out))return ACX_INVALID;
 if(pause_file()!=FR_OK||fs_ready()!=FR_OK)return ACX_IO_ERROR;
 FILINFO info;FRESULT r=f_stat(path,&info);if(r==FR_OK)entry(out,&info);
 return result(r);
}
static acx_result list(void *c,acx_handle h,const char *path,uint32_t *cursor,acx_storage_entry *out){
 (void)c;if(!lease_ok(h))return ACX_STALE;if(!path_valid(path,1)||!cursor||!out||out->size<sizeof(*out))return ACX_INVALID;
 if(*cursor>=256)return ACX_RANGE;if(pause_file()!=FR_OK||fs_ready()!=FR_OK)return ACX_IO_ERROR;
 FRESULT r=f_opendir(&workspace.directory,path);acx_result answer=result(r);
 if(r==FR_OK){
  FILINFO info;unsigned pos=0;answer=ACX_END;
  for(;pos<256;pos++){
   r=f_readdir(&workspace.directory,&info);if(r!=FR_OK){answer=result(r);break;}
   if(!info.fname[0]){*cursor=pos;break;}
   if(pos<*cursor)continue;
   *cursor=pos+1;
   if(info.fattrib&(AM_HID|AM_SYS)||info.fname[0]=='.')continue;
   if(strlen(info.fname)>=sizeof(out->name)){answer=ACX_RANGE;break;}
   entry(out,&info);answer=ACX_OK;break;
  }
  if(pos==256)answer=ACX_RANGE;
  f_closedir(&workspace.directory);
 }
 return answer;
}
static acx_result open_file(void *c,acx_handle h,const char *path,uint32_t flags,acx_handle *out){
 (void)c;if(!lease_ok(h))return ACX_STALE;if(!out||!path_valid(path,0)||!(flags&ACX_STORAGE_READ)||(flags&~7u))return ACX_INVALID;
 if(file_id)return ACX_BUSY;if((flags&6u)&&!(lease_flags&ACX_STORAGE_WRITE))return ACX_CONFLICT;
 if((flags&ACX_STORAGE_CREATE)&&!(flags&ACX_STORAGE_WRITE))return ACX_INVALID;
 if(fs_ready()!=FR_OK)return ACX_IO_ERROR;
 FRESULT r=f_open(&workspace.file,path,FA_READ|((flags&ACX_STORAGE_WRITE)?FA_WRITE:0)|((flags&ACX_STORAGE_CREATE)?FA_CREATE_NEW:FA_OPEN_EXISTING));
 if(r==FR_OK){file_live=1;strcpy(opened_path,path);opened_flags=flags;file_id=id();*out=file_id;}
 return result(r);
}
static acx_result io(acx_handle h,uint32_t offset,void *buffer,uint32_t bytes,uint32_t *done,int writing){
 if(done)*done=0;if(!file_ok(h))return ACX_STALE;if(!done||(!buffer&&bytes)||bytes>512)return ACX_INVALID;
 if(writing&&!(opened_flags&ACX_STORAGE_WRITE))return ACX_CONFLICT;
 FRESULT r=live_file();
 if(r==FR_OK){
  if(offset>f_size(&workspace.file))return ACX_RANGE;
  r=f_lseek(&workspace.file,offset);UINT count=0;
  if(r==FR_OK)r=writing?f_write(&workspace.file,buffer,bytes,&count):f_read(&workspace.file,buffer,bytes,&count);
  *done=count;
  /* Preserve per-write durability of the previous implementation. */
  if(writing){FRESULT sync=f_sync(&workspace.file);if(r==FR_OK)r=sync;flashdisk_flush();}
 }
 if(r==FR_OK&&writing&&*done!=bytes)return ACX_NO_SPACE;
 return result(r);
}
static acx_result read_file(void *c,acx_handle h,uint32_t off,void *b,uint32_t n,uint32_t *done){(void)c;return io(h,off,b,n,done,0);}
static acx_result write_file(void *c,acx_handle h,uint32_t off,const void *b,uint32_t n,uint32_t *done){(void)c;return io(h,off,(void *)b,n,done,1);}
static acx_result flush(void *c,acx_handle h){(void)c;if(!file_ok(h))return ACX_STALE;FRESULT r=live_file();if(r==FR_OK)r=f_sync(&workspace.file);flashdisk_flush();return result(r);}
static acx_result close_file(void *c,acx_handle h){(void)c;if(!file_ok(h))return ACX_STALE;FRESULT r=pause_file();if(r!=FR_OK)return result(r);flashdisk_flush();file_id=0;opened_path[0]=0;return ACX_OK;}
const acx_storage_v1 storage_api={{ACX_VERSION,sizeof(acx_storage_v1),0},limits,claim,release,list,stat_file,open_file,read_file,write_file,flush,close_file};
