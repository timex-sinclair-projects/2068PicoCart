/* Real FatFs + real loader, in-memory copy of the private FAT12 test volume. */
#include "loader.h"
#include "flashdisk.h"
#include "filesystem.h"
#include "diskio.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned char disk[DISK_BYTES];
static FATFS fs;
static char remembered[64]="A.BIN";
const char *config_cart(void){return remembered;}
void config_set_cart(const char *name){strcpy(remembered,name);}
FRESULT pc_fs_mount(void){return f_mount(&fs,"",1);}
DSTATUS disk_initialize(BYTE d){return d?STA_NOINIT:0;}
DSTATUS disk_status(BYTE d){return d?STA_NOINIT:0;}
DRESULT disk_read(BYTE d,BYTE *b,LBA_t at,UINT n){if(d||at+n>DISK_SECTORS)return RES_PARERR;memcpy(b,disk+at*512,n*512);return RES_OK;}
DRESULT disk_write(BYTE d,const BYTE *b,LBA_t at,UINT n){if(d||at+n>DISK_SECTORS)return RES_PARERR;memcpy(disk+at*512,b,n*512);return RES_OK;}
DRESULT disk_ioctl(BYTE d,BYTE command,void *b){(void)b;return !d&&command==CTRL_SYNC?RES_OK:RES_PARERR;}
static void write_bytes(const char *name,unsigned offset,unsigned n,unsigned value,int create){
 assert(pc_fs_mount()==FR_OK);FIL f;assert(f_open(&f,name,FA_WRITE|(create?FA_CREATE_ALWAYS:FA_OPEN_EXISTING))==FR_OK);
 assert(f_lseek(&f,offset)==FR_OK);unsigned char buf[512];memset(buf,value,sizeof buf);
 while(n){UINT done=0,w=n<sizeof buf?n:sizeof buf;assert(f_write(&f,buf,w,&done)==FR_OK&&done==w);n-=w;}
 assert(f_close(&f)==FR_OK);f_mount(NULL,"",0);
}
static FILINFO info(const char *name){assert(pc_fs_mount()==FR_OK);FILINFO i;assert(f_stat(name,&i)==FR_OK);f_mount(NULL,"",0);return i;}
static void same_metadata(FILINFO a,FILINFO b){assert(a.fsize==b.fsize&&a.fdate==b.fdate&&a.ftime==b.ftime);}
int main(int argc,char **argv){
 assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);assert(fread(disk,1,sizeof disk,f)==sizeof disk);fclose(f);
 assert(pc_fs_mount()==FR_OK);assert(f_mkdir("/C64")==FR_OK);f_mount(NULL,"",0);
 write_bytes("A.BIN",0,8192,0x11,1);write_bytes("B.BIN",0,8192,0x22,1);
 static cart_image_t staged,active;
 assert(loader_scan(&staged,true));assert(!strcmp(loader_current(),"A.BIN")&&staged.data[0x8000]==0x11);active=staged;
 FILINFO a=info("A.BIN"),b=info("B.BIN");
 write_bytes("A.BIN",8191,1,0x33,0);same_metadata(a,info("A.BIN"));
 assert(loader_scan(&staged,false));assert(staged.data[0x9fff]==0x33&&!strcmp(loader_current(),"A.BIN"));
 /* A nonselected cart overwritten with identical metadata must become eligible. */
 write_bytes("B.BIN",4096,1,0x44,0);same_metadata(b,info("B.BIN"));
 assert(loader_scan(&staged,false));assert(!strcmp(loader_current(),"B.BIN")&&staged.data[0x9000]==0x44);
 /* Even unchanged bytes refresh a damaged/reused staging workspace. */
 memset(staged.data,0xcc,sizeof staged.data);assert(loader_scan(&staged,false));assert(staged.data[0x9000]==0x44);
 /* Neither companion updates nor C64 software BIN files select another ROS. */
 write_bytes("B.APC",0,128,0x99,1);write_bytes("/C64/INNER.BIN",0,8192,0x88,1);
 assert(loader_scan(&staged,false)&&!strcmp(loader_current(),"B.BIN"));
 /* Full-size overwrites split across idle scans: final bytes must win. */
 write_bytes("A.BIN",0,4096,0x55,0);assert(loader_scan(&staged,false));
 write_bytes("A.BIN",4096,4096,0x66,0);same_metadata(a,info("A.BIN"));
 assert(loader_scan(&staged,false)&&!strcmp(loader_current(),"A.BIN"));
 for(unsigned i=0;i<8192;i++)assert(staged.data[0x8000+i]==(i<4096?0x55:0x66));
 active=staged;
 /* Invalid partial DCK: caller clears ready; the live active image is untouched. */
 write_bytes("BAD.DCK",0,32,0,1);assert(pc_fs_mount()==FR_OK);FIL bad;UINT done;unsigned char header[9]={0,0,0,0,0,2,0,0,0};
 assert(f_open(&bad,"BAD.DCK",FA_WRITE)==FR_OK);assert(f_write(&bad,header,9,&done)==FR_OK&&done==9);assert(f_close(&bad)==FR_OK);f_mount(NULL,"",0);
 int pending=1;pending=loader_scan(&staged,false);assert(!pending);assert(active.data[0x8000]==0x55&&active.data[0x9000]==0x66);
 /* Finishing that same DCK later becomes a valid next-boot image. */
 write_bytes("BAD.DCK",9,8192,0x77,0);pending=loader_scan(&staged,false);assert(pending&&staged.data[0x8000]==0x77);
 assert(active.data[0x8000]==0x55); /* staging never swaps the live bus */
 puts("PASS: unchanged FAT metadata, nonselected overwrite, EOF changes, split copy, stale staging, companion/subdirectory filtering and invalid/complete DCK");
 return 0;
}
