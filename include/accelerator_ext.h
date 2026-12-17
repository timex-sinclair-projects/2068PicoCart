/* ACX 1.0: implemented discovery, SYSTEM v1 and MEMORY v1 contracts.
 * Other interfaces remain optional and are not advertised by runtime v2.3. */
#ifndef ACCELERATOR_EXT_H
#define ACCELERATOR_EXT_H
#include "accelerator_v2.h"
#include <stddef.h>
#define ACX_VERSION 0x00010000u
#define ACX_REQUIRED_CAP 0x00000100u /* proposed envelope allocation */
#define ACX_MEMORY_REQUIRED_CAP 0x00000200u /* experimental MEMORY requirement */
typedef uint32_t acx_handle;
typedef uint32_t acx_ticket;
typedef int32_t acx_result;
enum { ACX_OK=0, ACX_PENDING=1, ACX_AGAIN=2,
 ACX_UNSUPPORTED=-1, ACX_INVALID=-2, ACX_RANGE=-3, ACX_NO_MEMORY=-4,
 ACX_STALE=-5, ACX_BUSY=-6, ACX_IO_ERROR=-7, ACX_CANCELLED=-8,
 ACX_NO_SPACE=-9, ACX_CONFLICT=-10 };
enum { ACX_SYSTEM=1, ACX_MEMORY=2, ACX_ASSETS=3, ACX_STORAGE=4,
 ACX_VIDEO=5, ACX_DRAW=6, ACX_AUDIO=7, ACX_INPUT=8, ACX_STATE=9 };
typedef struct { uint32_t version,size; void *context; } acx_table;
typedef struct {
 ac_services legacy;
 const void *(*query)(uint32_t interface_id,uint32_t major,uint32_t *table_bytes);
} acx_services;
static inline const acx_services *acx_services_available(const ac_services *s) {
 return s && s->abi==AC_ABI && s->size>=sizeof(acx_services)
   ? (const acx_services *)s : NULL;
}
/* All native descriptors begin with size; caller zeroes unknown/reserved fields. */
typedef struct {
 uint32_t size,flags,max_module_file_bytes,module_arena_bytes;
 uint32_t max_packet_bytes,max_transaction_bytes,max_jobs,max_command_bytes;
 uint32_t max_asset_read_bytes,max_storage_io_bytes,max_surfaces,max_audio_frames;
 uint32_t legacy_input_bytes,legacy_output_bytes,legacy_palette_bytes,stack_budget_bytes;
} acx_limits;
enum { ACX_INV_HOST_TIME=1u,ACX_INV_DEADLINE=2u,ACX_INV_SIM_TIME=4u };
typedef struct {
 uint32_t size,flags,invocation_id,session_id;
 uint64_t host_now_us,deadline_us,simulation_start_ns,simulation_end_ns;
} acx_invocation;
typedef struct {
 uint32_t size,state; int32_t result; uint32_t completed_bytes;
 uint64_t completed_time_us;
} acx_completion;
typedef struct {
 acx_table base;
 acx_result (*limits)(void *,acx_limits *);
 acx_result (*invocation)(void *,acx_invocation *);
 uint64_t (*now_us)(void *);
 acx_result (*poll)(void *,acx_ticket,acx_completion *);
 acx_result (*cancel)(void *,acx_ticket);
 acx_result (*release_ticket)(void *,acx_ticket);
} acx_system_v1;
/* The unoccupied tail of this activation's arena. No firmware malloc is used. */
enum { ACX_MEM_FAST=1u,ACX_MEM_EXTERNAL=2u,ACX_MEM_READONLY=4u,
 ACX_MEM_MAPPABLE=8u,ACX_MEM_EXECUTABLE=16u };
typedef struct {
 uint32_t size,id,flags,total_bytes,free_bytes,max_allocation,alignment;
 uint32_t sequential_bytes_per_s,random_read_latency_ns,measurement_flags;
 uint32_t max_allocations,live_allocations;
} acx_pool_info;
typedef struct {
 acx_table base;
 acx_result (*pool)(void *,uint32_t index,acx_pool_info *);
 acx_result (*allocate)(void *,uint32_t pool,uint32_t bytes,uint32_t alignment,acx_handle *);
 acx_result (*free)(void *,acx_handle);
 acx_result (*read)(void *,acx_handle,uint32_t offset,void *,uint32_t bytes,acx_ticket *);
 acx_result (*write)(void *,acx_handle,uint32_t offset,const void *,uint32_t bytes,acx_ticket *);
 /* Native-only mapping lease; persists across calls until unmap/deactivation. */
 acx_result (*map)(void *,acx_handle,uint32_t offset,uint32_t bytes,void **);
 acx_result (*unmap)(void *,acx_handle,void *);
} acx_memory_v1;

_Static_assert(sizeof(acx_limits)==64,"resource limits v1 layout");
_Static_assert(sizeof(acx_invocation)==48,"invocation v1 layout");
#if UINTPTR_MAX==0xffffffffu
_Static_assert(offsetof(acx_services,query)==64,"ABI-2 service prefix");
_Static_assert(sizeof(acx_services)==68,"extended discovery table");
_Static_assert(sizeof(acx_system_v1)==36,"SYSTEM v1 table");
_Static_assert(sizeof(acx_memory_v1)==40,"MEMORY v1 table");
#endif
#endif
