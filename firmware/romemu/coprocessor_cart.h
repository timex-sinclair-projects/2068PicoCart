#pragma once
#include <stdbool.h>
#include <stdint.h>
/* Core 0 only. The stock core-1 memory-serving path is unchanged. */
void pc_bind(uint8_t *image,bool coprocessor_cart,const char *cart_name);
void pc_poll(void);
bool pc_started(void);
bool pc_take_detach(void);
void pc_store_request(void);
/* Stages the selected .APC payload using FatFs. Returns 1 valid, 0 absent, negative error. */
int pc_store_stage(const char *name,uint32_t cart_hash,uint32_t *hash,unsigned *length);
