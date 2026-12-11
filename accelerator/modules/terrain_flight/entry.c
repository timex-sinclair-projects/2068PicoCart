#include "accelerator_v2.h"
extern const ac_services *ac_runtime;
void terrain_reset(void);void terrain_palette(uint8_t*);void terrain_step(uint8_t,unsigned);void terrain_render(uint8_t*,unsigned);void terrain_frame_period(unsigned);
#ifndef FLIGHT_QUALITY
#define FLIGHT_QUALITY 4
#endif
__attribute__((section(".text.entry")))
void entry(const ac_services *api,ac_call *call){
 ac_runtime=api;
 if(call->event==AC_INIT){terrain_reset();terrain_palette(call->palette);return;}
 terrain_frame_period(call->period_ms);
 terrain_step(call->keys,call->dt_ms);
 terrain_render(call->frame,FLIGHT_QUALITY);
}
