#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "coprocessor.h"
#include "module_v2_format.h"
#include "accelerator_ext.h"
#include "coprocessor_cart.h"
#include "ff.h"
const uint8_t *cp_test_arena(void);
unsigned cp_test_memory(void);
const acx_services *cp_test_services(void);
static uint8_t file_bytes[CP_PROGRAM_MAX+1],snapshot[AC_RAM_MAX],dock[65536];
static unsigned file_size,file_present,short_read;
int f_mount(FATFS *fs,const char *name,unsigned now){(void)fs;(void)name;(void)now;return 0;}
int f_open(FIL *file,const char *name,unsigned mode){(void)name;(void)mode;if(!file_present)return 1;file->size=file_size;file->position=0;return 0;}
int f_read(FIL *file,void *out,unsigned n,UINT *got){
 if(n>file->size-file->position)n=file->size-file->position;
 if(short_read&&file->position>=32&&n)n--;
 memcpy(out,file_bytes+file->position,n);file->position+=n;*got=n;return 0;
}
int f_close(FIL *file){(void)file;return 0;}
static void put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++)p[i]=v>>(8*i);}
static void upload(const uint8_t *p,unsigned n){cp_write(0x22,1);cp_poll();for(unsigned i=0;i<n;i++)cp_write(0x24,p[i]);}
static void activate(void){cp_write(0x22,2);cp_poll();}
static void request(unsigned command,unsigned seq){dock[0xb110]=command;dock[0xb111]=seq;pc_poll();assert(dock[0xb104]==seq);}
static void make_boundary(void){
 memset(file_bytes,0,sizeof file_bytes);file_size=CP_PROGRAM_MAX;
 memcpy(file_bytes,"APC1",4);file_bytes[4]=1;file_bytes[6]=32;
 put32(file_bytes+8,129);put32(file_bytes+12,file_size-32);
 uint8_t *p=file_bytes+32;memcpy(p,"MBN2",4);p[4]=2;p[6]=1;
 unsigned image=file_size-72;put32(p+8,image);put32(p+12,(image+15)&~15u);put32(p+16,1);
 p[40]=0x70;p[41]=0x47;put32(p+24,acc_fnv(p+40,image));put32(p+28,acc_fnv(0,0));
 put32(file_bytes+16,acc_fnv(p,file_size-32));
}
int main(int argc,char **argv){
 assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);
 file_size=fread(file_bytes,1,sizeof file_bytes,f);fclose(f);
 assert(file_size>16384&&file_size<=32768);
 const acx_services *s=cp_test_services();assert(acx_services_available(&s->legacy)==s);
 uint32_t bytes=0;const acx_system_v1 *sys=s->query(ACX_SYSTEM,1,&bytes);
 assert(sys&&bytes==sizeof *sys&&sys->base.version==ACX_VERSION);
 const acx_memory_v1 *mem=s->query(ACX_MEMORY,1,&bytes);assert(mem&&bytes==sizeof *mem);
 acx_pool_info pool={.size=sizeof pool};assert(!mem->pool(0,0,&pool)&&pool.total_bytes==0);
 assert(!s->query(ACX_VIDEO,1,&bytes)&&bytes==0);
 assert(!s->query(ACX_SYSTEM,2,&bytes));
 acx_limits l={.size=sizeof l};assert(!sys->limits(0,&l));
 assert(l.max_module_file_bytes==32768&&l.module_arena_bytes==212992);
 assert(l.legacy_input_bytes==64&&l.legacy_output_bytes==12288&&l.legacy_palette_bytes==64);
 assert(!l.max_jobs&&!l.max_surfaces&&!l.max_packet_bytes&&!l.stack_budget_bytes);
 _Alignas(4) uint8_t small[12];memset(small,0xa5,sizeof small);put32(small,8);
 assert(!sys->limits(0,(acx_limits *)small));assert(acc_u32(small)==sizeof l&&small[8]==0xa5);
 assert(sys->limits(0,0)==ACX_INVALID);l.size=4;assert(sys->limits(0,&l)==ACX_INVALID);
 assert(sys->cancel(0,1)==ACX_UNSUPPORTED&&sys->release_ticket(0,1)==ACX_UNSUPPORTED);
 upload(file_bytes,file_size);assert(cp_staged_valid()==2);activate();assert(cp_read(0x22)==0);
 unsigned memory=cp_test_memory();memcpy(snapshot,cp_test_arena(),memory);
 pool.size=sizeof pool;assert(!mem->pool(0,0,&pool));
 assert(pool.total_bytes==AC_RAM_MAX-((memory+15)&~15u)&&pool.free_bytes==pool.total_bytes);
 assert(pool.max_allocations==16&&pool.live_allocations==0&&pool.flags==9);
 acx_handle held=0;assert(!mem->allocate(0,1,8192,16,&held)&&held);
 void *pointer=0;assert(!mem->map(0,held,0,8192,&pointer)&&!((uintptr_t)pointer&15));
 for(unsigned i=0;i<8192;i++)assert(((uint8_t *)pointer)[i]==0);
 memset(pointer,0x6d,8192);void *duplicate=0;
 assert(mem->map(0,held,0,1,&duplicate)==ACX_BUSY&&duplicate==0);
 assert(mem->free(0,held)==ACX_BUSY&&mem->unmap(0,held,(uint8_t *)pointer+1)==ACX_INVALID);
 assert(!mem->unmap(0,held,pointer));
 uint8_t byte=0;acx_ticket ticket=123;
 assert(!mem->read(0,held,8191,&byte,1,&ticket)&&byte==0x6d&&ticket==0);
 assert(mem->read(0,held,8192,&byte,1,&ticket)==ACX_RANGE);
 assert(mem->write(0,held,0xffffffffu,&byte,2,&ticket)==ACX_RANGE);
 assert(!mem->read(0,held,8192,0,0,0));
 assert(mem->read(0,held,0,0,1,0)==ACX_INVALID);
 acx_handle failed=77;assert(mem->allocate(0,1,38912,16,&failed)==ACX_NO_MEMORY&&failed==0);
 acx_invocation inv={.size=sizeof inv};assert(!sys->invocation(0,&inv));
 assert(inv.session_id&&inv.invocation_id==0&&!(inv.flags&ACX_INV_SIM_TIME));
 assert(inv.deadline_us==inv.host_now_us+2000);
 assert(!mem->map(0,held,0,8192,&pointer));
 /* Corruption cannot modify the active allocation. */
 file_bytes[72]^=1;upload(file_bytes,file_size);activate();assert(cp_read(0x22)==3);
 assert(cp_test_memory()==memory&&!memcmp(snapshot,cp_test_arena(),memory));file_bytes[72]^=1;
 assert(!mem->read(0,held,8191,&byte,1,0)&&byte==0x6d);
 assert(mem->free(0,held)==ACX_BUSY); /* rejected update preserves the lease */
 /* Actual companion loader, with only the FAT byte source mocked. */
 file_present=1;uint32_t hash;unsigned length;
 assert(pc_store_stage("QL.apc",0,&hash,&length)==1&&length==file_size-32);
 assert(cp_staged_valid()==2);short_read=1;assert(pc_store_stage("QL.apc",0,&hash,&length)==-3);short_read=0;
 put32(file_bytes+20,0x1234);assert(pc_store_stage("QL.apc",0,&hash,&length)==-5);put32(file_bytes+20,0);
 file_bytes[72]^=1;assert(pc_store_stage("QL.apc",0,&hash,&length)==-4);file_bytes[72]^=1;
 assert(!memcmp(snapshot,cp_test_arena(),memory));
 make_boundary();unsigned payload;uint32_t checksum;
 assert(acc_header(file_bytes,ACC_PICOCART,ACC_PICOCART_CAPS,&payload,&checksum));
 upload(file_bytes,file_size);assert(cp_staged_valid()==2);activate();assert(cp_read(0x22)==0);
 assert(mem->read(0,held,0,&byte,1,0)==ACX_STALE);
 assert(mem->unmap(0,held,pointer)==ACX_STALE); /* valid replacement revokes it */
 pool.size=sizeof pool;assert(!mem->pool(0,0,&pool));unsigned total=pool.total_bytes;
 acx_handle a,b,c,d;assert(!mem->allocate(0,1,48,16,&a));assert(!mem->allocate(0,1,64,16,&b));
 assert(!mem->allocate(0,1,80,16,&c));
 assert(!mem->map(0,b,0,64,&pointer));uintptr_t old_address=(uintptr_t)pointer;
 assert(!mem->unmap(0,b,pointer)&&!mem->free(0,b));
 assert(!mem->allocate(0,1,32,16,&d)&&d!=b);
 assert(!mem->map(0,d,0,32,&pointer)&&(uintptr_t)pointer==old_address);
 assert(!mem->unmap(0,d,pointer)&&!mem->free(0,a)&&!mem->free(0,c)&&!mem->free(0,d));
 assert(mem->free(0,d)==ACX_STALE);
 assert(!mem->allocate(0,1,total,16,&a));
 assert(mem->allocate(0,1,1,16,&failed)==ACX_NO_MEMORY);
 assert(!mem->free(0,a));
 acx_handle tiny[16];for(unsigned i=0;i<16;i++)assert(!mem->allocate(0,1,1,1,&tiny[i]));
 pool.size=sizeof pool;assert(!mem->pool(0,0,&pool)&&pool.max_allocation==0&&pool.live_allocations==16);
 assert(mem->allocate(0,1,1,16,&failed)==ACX_NO_SPACE);
 byte=255;assert(!mem->write(0,tiny[5],0,&byte,1,0));assert(!mem->free(0,tiny[5]));
 acx_handle stale=tiny[5];assert(!mem->allocate(0,1,1,1,&tiny[5])&&stale!=tiny[5]);
 assert(!mem->read(0,tiny[5],0,&byte,1,0)&&byte==0);
 assert(mem->read(0,stale,0,&byte,1,0)==ACX_STALE);
 for(unsigned i=0;i<16;i++)assert(!mem->free(0,tiny[i]));
 assert(mem->allocate(0,1,0,16,&failed)==ACX_INVALID);
 assert(mem->allocate(0,1,1,3,&failed)==ACX_INVALID);
 assert(mem->allocate(0,1,1,32,&failed)==ACX_INVALID);
 pool.size=sizeof pool;assert(!mem->pool(0,0,&pool)&&pool.free_bytes==total&&pool.max_allocation==total);
 /* A module can legitimately consume the entire arena with static state. */
 uint32_t declared=acc_u32(file_bytes+44);put32(file_bytes+44,AC_RAM_MAX);
 put32(file_bytes+16,acc_fnv(file_bytes+32,file_size-32));upload(file_bytes,file_size);activate();
 assert(cp_read(0x22)==0);pool.size=sizeof pool;assert(!mem->pool(0,0,&pool)&&!pool.total_bytes);
 assert(mem->allocate(0,1,1,16,&failed)==ACX_NO_MEMORY);
 put32(file_bytes+44,declared);put32(file_bytes+16,acc_fnv(file_bytes+32,file_size-32));
 upload(file_bytes,file_size);activate();assert(cp_read(0x22)==0);
 memory=cp_test_memory();memcpy(snapshot,cp_test_arena(),memory);
 upload(file_bytes,file_size);cp_write(0x24,0);assert(cp_read(0x23)==2);
 activate();assert(cp_read(0x22)==3&&!memcmp(snapshot,cp_test_arena(),memory));
 file_size++;assert(pc_store_stage("QL.apc",0,&hash,&length)==-2);file_size--;
 put32(file_bytes+8,129|0x80000000u);assert(pc_store_stage("QL.apc",0,&hash,&length)==-2);
 file_present=0;pc_bind(dock,1,"QL.dck");memcpy(dock+0xb1f8,"MBSTART!",8);pc_poll();
 request(19,1);assert(dock[0xb102]==0&&dock[0xb103]==0);
 assert(dock[0xb107]&64);assert(!(dock[0xb107]&32));
 assert(!memcmp(dock+0x8000,"ACL1",4));assert(acc_u32(dock+0x800c)==32768);
 assert(acc_u32(dock+0x8010)==212992&&acc_u32(dock+0x8024)==3);
 request(20,2);assert(!memcmp(dock+0x8000,"MEM1",4));
 assert(acc_u32(dock+0x8014)==total&&acc_u32(dock+0x8018)==total);
 assert(dock[0xb107]&128);
 /* Discovery does not clear the legacy core's retained error status. */
 cp_write(0x22,1);cp_poll();
 dock[0xb116]=0;dock[0xb117]=0x60;request(11,3);assert(dock[0xb103]==0);
 uint8_t saved[64];memcpy(saved,dock+0x8000,64);request(19,4);
 assert(dock[0xb103]==7&&!memcmp(saved,dock+0x8000,64));
 request(20,5);assert(dock[0xb103]==7&&!memcmp(saved,dock+0x8000,64));
 assert(cp_read(0x34)==0&&cp_read(0x35)==128&&cp_read(0x36)==0&&cp_read(0x37)==0);
 puts("PASS: 32KiB boundary, overflow latch, retention, companion-file route, native discovery, mailbox discovery and ownership");
 puts("PASS: arena tail allocation, alignment, mapping leases, bounds, fragmentation, slot exhaustion, zeroing and stale handles");
}
