/* Included after arena/module_memory/active and describe(). Only core 0 uses
 * this pool. Metadata is fixed; allocations never consume firmware heap. */
#define ARENA_SLOTS 16u
typedef struct { uint32_t offset,bytes,handle,lease; } arena_block;
static arena_block blocks[ARENA_SLOTS];
static uint32_t next_memory_handle=1;
static unsigned rounded(unsigned n){return (n+15u)&~15u;}
static unsigned tail_start(void){return active?rounded(module_memory):AC_RAM_MAX;}
static arena_block *find_block(acx_handle handle){
 if(!handle)return 0;
 for(unsigned i=0;i<ARENA_SLOTS;i++)if(blocks[i].handle==handle)return &blocks[i];
 return 0;
}
/* Enumerate every free gap, independent of handle-slot ordering. */
static void tail_stats(unsigned *free_bytes,unsigned *largest){
 unsigned at=tail_start();*free_bytes=*largest=0;
 while(at<AC_RAM_MAX){
  unsigned next=AC_RAM_MAX,end=at;
  for(unsigned i=0;i<ARENA_SLOTS;i++)if(blocks[i].handle&&blocks[i].offset>=at&&blocks[i].offset<next){
   next=blocks[i].offset;end=next+rounded(blocks[i].bytes);
  }
  unsigned gap=next-at;*free_bytes+=gap;if(gap>*largest)*largest=gap;
  if(next==AC_RAM_MAX)break;
  at=end;
 }
}
static acx_result memory_pool(void *context,uint32_t index,acx_pool_info *out){
 (void)context;if(!out)return ACX_INVALID;if(index)return ACX_RANGE;
 unsigned available,largest,count=0;tail_stats(&available,&largest);
 for(unsigned i=0;i<ARENA_SLOTS;i++)count+=blocks[i].handle!=0;
 const acx_pool_info value={.size=sizeof(value),.id=1,.flags=ACX_MEM_FAST|ACX_MEM_MAPPABLE,
 .total_bytes=AC_RAM_MAX-tail_start(),.free_bytes=available,
 .max_allocation=(count==ARENA_SLOTS||!next_memory_handle)?0:largest,.alignment=16,
 .max_allocations=ARENA_SLOTS,.live_allocations=count};
 return describe(out,out->size,&value,sizeof value);
}
static acx_result memory_allocate(void *context,uint32_t pool,uint32_t bytes,uint32_t alignment,acx_handle *out){
 (void)context;if(!out)return ACX_INVALID;*out=0;
 if(!active||pool!=1)return ACX_INVALID;
 if(!bytes||!alignment||alignment>16||(alignment&(alignment-1)))return ACX_INVALID;
 if(bytes>AC_RAM_MAX)return ACX_NO_MEMORY;
 arena_block *slot=0;for(unsigned i=0;i<ARENA_SLOTS;i++)if(!blocks[i].handle){slot=&blocks[i];break;}
 if(!slot||!next_memory_handle)return ACX_NO_SPACE;
 unsigned at=tail_start(),need=rounded(bytes);
 while(at<AC_RAM_MAX){
  unsigned next=AC_RAM_MAX,end=at;
  for(unsigned i=0;i<ARENA_SLOTS;i++)if(blocks[i].handle&&blocks[i].offset>=at&&blocks[i].offset<next){
   next=blocks[i].offset;end=next+rounded(blocks[i].bytes);
  }
  if(need<=next-at){
   *slot=(arena_block){at,bytes,next_memory_handle++,0};
   memset(arena+at,0,need);*out=slot->handle;return ACX_OK;
  }
  if(next==AC_RAM_MAX)break;
  at=end;
 }
 return ACX_NO_MEMORY;
}
static acx_result memory_free(void *context,acx_handle handle){
 (void)context;arena_block *b=find_block(handle);if(!b)return ACX_STALE;
 if(b->lease)return ACX_BUSY;
 memset(arena+b->offset,0,rounded(b->bytes));memset(b,0,sizeof *b);return ACX_OK;
}
static acx_result memory_read(void *context,acx_handle handle,uint32_t offset,void *out,uint32_t bytes,acx_ticket *ticket){
 (void)context;if(ticket)*ticket=0;arena_block *b=find_block(handle);if(!b)return ACX_STALE;
 if(offset>b->bytes||bytes>b->bytes-offset)return ACX_RANGE;
 if(bytes&&!out)return ACX_INVALID;
 if(bytes)memmove(out,arena+b->offset+offset,bytes);return ACX_OK;
}
static acx_result memory_write(void *context,acx_handle handle,uint32_t offset,const void *in,uint32_t bytes,acx_ticket *ticket){
 (void)context;if(ticket)*ticket=0;arena_block *b=find_block(handle);if(!b)return ACX_STALE;
 if(offset>b->bytes||bytes>b->bytes-offset)return ACX_RANGE;
 if(bytes&&!in)return ACX_INVALID;
 if(bytes)memmove(arena+b->offset+offset,in,bytes);return ACX_OK;
}
static acx_result memory_map(void *context,acx_handle handle,uint32_t offset,uint32_t bytes,void **out){
 (void)context;if(!out)return ACX_INVALID;*out=0;
 arena_block *b=find_block(handle);if(!b)return ACX_STALE;
 if(!bytes||offset>b->bytes||bytes>b->bytes-offset)return ACX_RANGE;
 if(b->lease)return ACX_BUSY;
 b->lease=offset+1;*out=arena+b->offset+offset;return ACX_OK;
}
static acx_result memory_unmap(void *context,acx_handle handle,void *pointer){
 (void)context;arena_block *b=find_block(handle);if(!b)return ACX_STALE;
 if(!b->lease||pointer!=arena+b->offset+b->lease-1)return ACX_INVALID;
 b->lease=0;return ACX_OK;
}
static const acx_memory_v1 memory_api={{ACX_VERSION,sizeof(acx_memory_v1),0},
 memory_pool,memory_allocate,memory_free,memory_read,memory_write,memory_map,memory_unmap};
void cp_memory_report(uint32_t words[8]){
 unsigned available,largest,count=0,mapped=0;tail_stats(&available,&largest);
 for(unsigned i=0;i<ARENA_SLOTS;i++)if(blocks[i].handle){count++;mapped+=blocks[i].lease!=0;}
 words[0]=AC_RAM_MAX-tail_start();words[1]=available;words[2]=largest;words[3]=16;
 words[4]=ACX_MEM_FAST|ACX_MEM_MAPPABLE;words[5]=module_memory;words[6]=count;words[7]=mapped;
}
