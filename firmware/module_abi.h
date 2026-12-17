#ifndef MB_MODULE_ABI_H
#define MB_MODULE_ABI_H
#include <stdint.h>
/* Native ABI 1: Thumb ARMv8-M softfp, freestanding position-independent code.
 * No globals, BSS, absolute references, SDK calls or retained callback pointers.
 * Routine runs on core 0, returns before controller housekeeping continues.
 * State is 4096 bytes of 16-byte-aligned scratch, zeroed on activation. Resident services are optional.
 */
typedef struct {
 void (*step)(uint8_t keys,unsigned dt_ms);
 void (*render)(uint8_t *frame,unsigned quality);
} mb_services;
typedef struct {
 uint8_t *frame;
 uint8_t *scratch;
 uint32_t scratch_bytes;
 uint32_t dt_ms;
 uint8_t keys;
 uint8_t quality;
} mb_call;
typedef void (*mb_entry)(const mb_services *,mb_call *);
#endif
