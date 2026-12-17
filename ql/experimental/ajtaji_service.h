#pragma once
#include "ajtaji_compat.h"
#include "accelerator_ext.h"
/* Private experimental service. Not part of the stable ACX interface set. */
#define ACX_EXPERIMENTAL_AJTAJI 0x414a3638u
typedef struct {
 uint32_t version,size,cpu_bytes;
 void (*init)(M68kCpu*,void*,unsigned);
 void (*map_ql)(M68kCpu*,uint8_t*,uint8_t*);
 void (*reset)(M68kCpu*);
 void (*irq)(M68kCpu*,int);
 void (*step)(M68kCpu*);
 unsigned (*run)(M68kCpu*,unsigned,unsigned);
} aj_service;
extern const aj_service ajtaji_service;
