/* Reusable CPU-independent Z80 PUSH stream compiler. Experimental, native C API.
 * No guest CPU, palette policy, framebuffer allocation or device registers. */
#ifndef PUSH_PRESENTER_H
#define PUSH_PRESENTER_H
#include <stdint.h>
#include <stddef.h>
enum { PP_LINEAR=0, PP_TS_BITMAP=1 };
enum { PP_OK=0, PP_DONE=1, PP_INVALID=-1, PP_NO_SPACE=-2 };
typedef struct {
 const uint8_t *pixels,*previous; /* previous is optional, immutable, acknowledged */
 size_t pixels_bytes,previous_bytes;
 uint16_t rows,row_bytes,source_stride;
 uint16_t destination,destination_stride;
 uint8_t layout;
} pp_plane;
typedef struct {
 const pp_plane *planes;
 uint16_t plane_count,saved_sp; /* saved SP at HOME C000..DFFE; resume at +2 */
 uint8_t force;
} pp_frame;
typedef struct { uint16_t plane,row,column; uint8_t done; } pp_cursor;
typedef struct { size_t code_bytes; uint32_t written_bytes; uint8_t done; } pp_result;
/* Validate everything before making a frame available. Descriptors and both
 * images stay immutable until all batches are acknowledged or aborted. */
int pp_begin(const pp_frame *,pp_cursor *);
/* Compile one independently executable page. code is uploaded at DOCK 0000;
 * capacity <= 16368 prevents crossing into the reserved end of that region.
 * max_writes=0 means unlimited; otherwise >=2. Advances cursor transactionally
 * on success. Keep a copy of the old cursor until the Z80 acknowledges execution.
 * Never modifies pixels/history. Returns PP_DONE for the final page. */
int pp_compile(const pp_frame *,pp_cursor *,uint8_t *code,size_t capacity,
               uint32_t max_writes,pp_result *);
#endif
