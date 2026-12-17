/* Optional ACX STORAGE v1 and trusted module-generated Z80 stream v1.
 * Existing ABI-2 prefixes and legacy PUSH commands are unchanged. */
#ifndef ACCELERATOR_IO_H
#define ACCELERATOR_IO_H
#include "accelerator_ext.h"
#define ACX_MODULE_PUSH 0x50555348u /* experimental private interface: PUSH */
enum {ACX_END=3};
enum {ACX_STORAGE_READ=1,ACX_STORAGE_WRITE=2,ACX_STORAGE_CREATE=4,ACX_STORAGE_DIRECTORY=8};
typedef struct {uint32_t size,flags,max_transfer,max_path,max_open,max_directory_records;} acx_storage_limits;
typedef struct {uint32_t size,flags,bytes;char name[96];} acx_storage_entry;
typedef struct {
 acx_table base;
 acx_result (*limits)(void *,acx_storage_limits *);
 acx_result (*claim)(void *,uint32_t flags,acx_handle *lease);
 acx_result (*release)(void *,acx_handle lease);
 acx_result (*list)(void *,acx_handle lease,const char *directory,uint32_t *cursor,acx_storage_entry *);
 acx_result (*stat)(void *,acx_handle lease,const char *path,acx_storage_entry *);
 acx_result (*open)(void *,acx_handle lease,const char *path,uint32_t flags,acx_handle *);
 acx_result (*read)(void *,acx_handle,uint32_t offset,void *,uint32_t bytes,uint32_t *done);
 acx_result (*write)(void *,acx_handle,uint32_t offset,const void *,uint32_t bytes,uint32_t *done);
 acx_result (*flush)(void *,acx_handle);
 acx_result (*close)(void *,acx_handle);
} acx_storage_v1;
typedef struct {uint32_t size,max_code,max_write_budget,flags;} acx_push_limits;
typedef struct {uint32_t size,state,token,completed_token,aborted_token;} acx_push_status;
typedef struct {
 acx_table base;
 acx_result (*limits)(void *,acx_push_limits *);
 /* bytes already contain DI, body, LD SP,(saved_sp), JP saved_sp+2.
  * They remain immutable in the module arena until ACK or abort. */
 acx_result (*submit)(void *,const void *code,uint32_t bytes,uint32_t saved_sp,uint32_t *token);
 acx_result (*status)(void *,acx_push_status *);
} acx_module_push_v1;
#endif
