#ifndef ACCELERATOR_V2_H
#define ACCELERATOR_V2_H
#include <stdint.h>
#include <stddef.h>
#define AC_ABI 2u
#define AC_INIT 1u
#define AC_RUN 2u
/* Stable generic services. No application, terrain, flight or renderer hooks. */
typedef struct {
 uint32_t abi,size;
 uint32_t (*micros)(void);
 void *(*copy)(void *,const void *,size_t);
 void *(*fill)(void *,int,size_t);
 int (*compare)(const void *,const void *,size_t);
 float (*sin_f)(float),(*cos_f)(float),(*tan_f)(float),(*exp_f)(float),(*sqrt_f)(float);
 float (*floor_f)(float),(*abs_f)(float),(*min_f)(float,float),(*max_f)(float,float);
 float (*ceil_f)(float);
} ac_services;
typedef struct {
 uint32_t abi,size,event;
 uint8_t *frame,*palette;
 uint32_t frame_bytes,palette_bytes,dt_ms,period_ms;
 const uint8_t *input;
 uint32_t input_bytes;
 uint8_t keys,quality;
 uint16_t reserved;
} ac_call;
#if UINTPTR_MAX == 0xffffffffu
_Static_assert(sizeof(ac_services)==64,"services ABI layout");
_Static_assert(sizeof(ac_call)==48,"call ABI layout");
#endif
typedef void (*ac_entry)(const ac_services *,ac_call *);
#endif
