#pragma once
#include <stdint.h>
#include "runtime_limits.h"
/* Versioned target envelopes around versioned modules. Each target rejects the
 * other magics and unsupported hardware/service requirements. */
#define ACC_HEADER 32u
#define ACC_PICOCART 1u
#define ACC_MEGABANK 2u
#define ACC_PICOVIDEO 3u
#define ACC_ECM 1u
#define ACC_FLIGHT 2u
#define ACC_DOCK_RAM 4u
#define ACC_BANK_RAM 8u
#define ACC_VIDEO_DIRECT 16u
#define ACC_TERRAIN_MESH 32u
#define ACC_COMPILED_PUSH 64u
#define ACC_MODULE_V2 128u
#define ACC_EXT_SERVICES 256u
#define ACC_MEMORY_SERVICES 512u
#define ACC_PICOCART_CAPS (ACC_ECM|ACC_DOCK_RAM|ACC_COMPILED_PUSH|ACC_MODULE_V2|ACC_EXT_SERVICES|ACC_MEMORY_SERVICES)
#define ACC_MEGABANK_CAPS (ACC_ECM|ACC_BANK_RAM|ACC_MODULE_V2)
static inline uint32_t acc_u32(const uint8_t*p){return p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static inline uint32_t acc_fnv(const uint8_t*p,unsigned n){uint32_t h=2166136261u;while(n--){h^=*p++;h*=16777619u;}return h;}
static inline int acc_header(const uint8_t*h,unsigned target,uint32_t capabilities,unsigned *length,uint32_t *checksum){
 const char *magic=target==ACC_PICOCART?"APC1":target==ACC_MEGABANK?"AMB1":"APV1";
 for(unsigned i=0;i<4;i++)if(h[i]!=(uint8_t)magic[i])return 0;
 if(h[4]!=1||h[5]||h[6]!=ACC_HEADER||h[7]||(acc_u32(h+8)&~capabilities))return 0;
 if((acc_u32(h+8)&ACC_MEMORY_SERVICES)&&!(acc_u32(h+8)&ACC_EXT_SERVICES))return 0;
 if(target!=ACC_PICOCART&&acc_u32(h+20))return 0;
 for(unsigned i=24;i<ACC_HEADER;i++)if(h[i])return 0;
 *length=acc_u32(h+12);*checksum=acc_u32(h+16);return *length>=9&&*length<=AC_MODULE_FILE_MAX-ACC_HEADER;
}
