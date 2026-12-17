/* Experimental PicoCart generic presenter wire v1 (firmware v2.6).
 * Little-endian integers, no native pointers. See docs/presenter-mailbox.md. */
#ifndef PRESENTER_MAILBOX_H
#define PRESENTER_MAILBOX_H
#include <stdint.h>
enum { PP_MB_PROBE=21,PP_MB_CONFIGURE=22,PP_MB_BEGIN=23,PP_MB_ACK=24,PP_MB_ABORT=25 };
enum { PP_MB_META=0xb130,PP_MB_CONFIG=0xb200,PP_MB_CONFIG_BYTES=80,
 PP_MB_MAX_PLANES=4,PP_MB_SOURCE_BYTES=12288,PP_MB_MAX_CODE=16368 };
enum { PP_MB_FORCE=1,PP_MB_CACHE=2,PP_MB_IDLE=0,PP_MB_MORE=1,PP_MB_LAST=2 };
typedef struct {
 uint8_t magic[4],version,plane_count,flags,reserved;
 uint16_t saved_sp,code_capacity,write_budget,reserved_word;
} pp_mb_header;
typedef struct {
 uint16_t source_offset,rows,row_bytes,source_stride,destination,destination_stride;
 uint8_t layout,reserved;
 uint16_t reserved_word;
} pp_mb_plane;
typedef struct {pp_mb_header header;pp_mb_plane plane[4];} pp_mb_config;
_Static_assert(sizeof(pp_mb_header)==16,"presenter header wire size");
_Static_assert(sizeof(pp_mb_plane)==16,"presenter plane wire size");
_Static_assert(sizeof(pp_mb_config)==80,"presenter configuration wire size");
#endif
