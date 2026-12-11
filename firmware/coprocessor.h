#ifndef COPROCESSOR_H
#define COPROCESSOR_H
#include <stdint.h>
#define CP_FRAME_BYTES 12288
#define CP_PROGRAM_MAX 16384
/* Core 1 exclusively calls read/write; core 0 exclusively calls poll. */
uint8_t cp_read(uint8_t reg);
void cp_write(uint8_t reg,uint8_t value);
void cp_poll(void);
const uint8_t *cp_frame_data(void);
uint32_t cp_time_us(void);
void cp_set_period(unsigned ms);
void cp_set_input(const uint8_t *bytes,unsigned length);
/* Core-0-only validation of the staged image; does not replace the active module. */
int cp_staged_valid(void);
uint32_t cp_staged_binding(void);
void terrain_reset(void);
void terrain_step(uint8_t keys, unsigned dt_ms);
void terrain_render(uint8_t *frame, unsigned quality);
void terrain_telemetry(float out[6]);
void terrain_palette(uint8_t *palette);
#ifdef CP_TIMING_WORK
void terrain_timing_work(uint32_t out[3]);
#endif
#endif
