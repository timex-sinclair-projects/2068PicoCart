#include "storage.h"
#include "flashdisk.h"
#include "ff.h"
#include "diskio.h"
#include "filesystem.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static unsigned char disk[DISK_BYTES];
static unsigned long long disk_reads;
unsigned long long storage_read_count(void){return disk_reads;}
bool flashdisk_storage_owned,host_online;
volatile bool disk_changed,disk_ejected;
volatile uint32_t disk_last_write_ms;
void flashdisk_flush(void){}
bool flashdisk_claim_storage(void){if(flashdisk_storage_owned||host_online)return false;flashdisk_storage_owned=true;return true;}
DSTATUS disk_initialize(BYTE d){return d?STA_NOINIT:0;}
DSTATUS disk_status(BYTE d){return d?STA_NOINIT:0;}
DRESULT disk_read(BYTE d,BYTE *b,LBA_t sector,UINT n){if(d||sector+n>DISK_SECTORS)return RES_PARERR;disk_reads+=n;memcpy(b,disk+sector*512,n*512);return RES_OK;}
DRESULT disk_write(BYTE d,const BYTE *b,LBA_t sector,UINT n){if(d||sector+n>DISK_SECTORS)return RES_PARERR;memcpy(disk+sector*512,b,n*512);return RES_OK;}
DRESULT disk_ioctl(BYTE d,BYTE cmd,void *b){(void)b;return !d&&cmd==CTRL_SYNC?RES_OK:RES_PARERR;}
#ifdef STORAGE_HARNESS
void storage_load_image(const char *path){FILE *f=fopen(path,"rb");assert(f);assert(fread(disk,1,sizeof disk,f)==sizeof disk);fclose(f);host_online=false;}
void storage_save_image(const char *path){FILE *f=fopen(path,"wb");assert(f);fwrite(disk,1,sizeof disk,f);fclose(f);}
#else
int main(int argc,char **argv){
 assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(disk,1,sizeof disk,f)==sizeof disk);fclose(f);
 const acx_storage_v1 *s=&storage_api;void *c=s->base.context;acx_handle lease,file;
 host_online=true;assert(s->claim(c,1,&lease)==ACX_BUSY);host_online=false;
 assert(s->claim(c,1,&lease)==ACX_OK);assert(s->claim(c,1,&file)==ACX_BUSY);
 acx_storage_entry entry={.size=sizeof entry};uint32_t cursor=0;
 assert(s->list(c,lease,"/QL",&cursor,&entry)==ACX_OK&&!strcmp(entry.name,"SAMPLE.BIN"));
 assert(s->list(c,lease,"/QL",&cursor,&entry)==ACX_OK&&!strcmp(entry.name,"DEMO.MDV"));
 assert(s->list(c,lease,"/QL",&cursor,&entry)==ACX_END);
 assert(s->stat(c,lease,"/QL/SAMPLE.BIN",&entry)==ACX_OK&&entry.bytes==1024);
 assert(s->open(c,lease,"/QL/../SAMPLE.BIN",1,&file)==ACX_INVALID);
 assert(s->open(c,lease,"/QL/SAMPLE.BIN",1,&file)==ACX_OK);
 unsigned char buf[512];uint32_t done;
 assert(s->read(c,file,508,buf,16,&done)==ACX_OK&&done==16);for(unsigned i=0;i<16;i++)assert(buf[i]==(unsigned char)((508+i)*37+11));
 assert(s->read(c,file,1024,buf,16,&done)==ACX_OK&&!done);
 /* Directory operations may reuse the FIL/DIR union without invalidating the
  * logical handle. An external loader mount invalidates FatFs objects only. */
 cursor=0;assert(s->list(c,lease,"/QL",&cursor,&entry)==ACX_OK);
 assert(s->read(c,file,100,buf,16,&done)==ACX_OK&&done==16);
 assert(s->stat(c,lease,"/QL/SAMPLE.BIN",&entry)==ACX_OK);
 assert(s->read(c,file,116,buf,16,&done)==ACX_OK&&done==16);
 assert(pc_fs_mount()==FR_OK);f_mount(0,"",0);
 assert(s->read(c,file,132,buf,16,&done)==ACX_OK&&done==16);
 for(unsigned i=0;i<16;i++)assert(buf[i]==(unsigned char)((132+i)*37+11));

 assert(s->read(c,file,1025,buf,1,&done)==ACX_RANGE);
 assert(s->read(c,file,0,buf,513,&done)==ACX_INVALID&&!done);
 assert(s->write(c,file,0,buf,1,&done)==ACX_CONFLICT);
 assert(s->release(c,lease)==ACX_OK);assert(!flashdisk_storage_owned);
 assert(s->read(c,file,0,buf,1,&done)==ACX_STALE);
 assert(s->claim(c,3,&lease)==ACX_OK);
 assert(s->open(c,lease,"/QL/TEST.BIN",7,&file)==ACX_OK);
 assert(s->write(c,file,0,"TEST",4,&done)==ACX_OK&&done==4);
 assert(s->write(c,file,4,"12",2,&done)==ACX_OK&&done==2);
 assert(s->read(c,file,0,buf,20,&done)==ACX_OK&&done==6&&!memcmp(buf,"TEST12",6));
 assert(s->flush(c,file)==ACX_OK);assert(s->close(c,file)==ACX_OK);assert(s->close(c,file)==ACX_STALE);
 assert(s->open(c,lease,"/QL/TEST.BIN",7,&file)==ACX_CONFLICT);
 assert(s->open(c,lease,"/QL/TEST.BIN",3,&file)==ACX_OK);
 assert(s->read(c,file,0,buf,6,&done)==ACX_OK&&!memcmp(buf,"TEST12",6));
 pc_storage_reset();assert(s->release(c,lease)==ACX_STALE&&!flashdisk_storage_owned);
 puts("PASS: actual FatFs FAT12 directory/stat, leases, bounded/cross-sector reads, EOF, read-only, create/append/remount, flush and stale handles");
}

#endif
