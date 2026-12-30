// Finds the cart on the drive and builds its 64 KB dock image, or several for a banked cart.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define BANK_SIZE 65536
#define MAX_BANKS 6            // 384 KB: what the RP2350's SRAM has room for

typedef struct {
    uint8_t data[BANK_SIZE];   // bank 0
    bool loaded;               // `data` is filled in
    uint8_t banks;             // 64 KB banks in the cart; 1 = an ordinary cart
    uint8_t chunks;            // bit n: chunk n of bank 0 holds cartridge data
    uint8_t ram[MAX_BANKS];    // per bank, bit n: chunk n is RAM (the 2068 may write it)
    char name[64];
} cart_image_t;

// Rescans the drive. Returns true when the chosen cart differs from the one in `img`
// (by name, size and date) and has been loaded into it. `boot` picks the remembered cart.
// Without `with_data` the file is only checked: img->data is left alone, img->loaded is false.
bool loader_scan(cart_image_t *img, bool boot, bool with_data);

// Cart files found by the last scan, sorted by name. Returns how many (up to max).
int loader_list(char (*names)[64], int max);

// Loads the named cart from the last scan into `img` and makes it the current cart
// (remembered across power cycles).
bool loader_load_name(const char *name, cart_image_t *img);

// Reads all banks of the named cart into mem[0..MAX_BANKS-1], and its description into `img`
// (not its data). `mem` may include img->data.
bool loader_load_banks(const char *name, cart_image_t *img, uint8_t *const *mem);

// The current cart's file name ("" if none).
const char *loader_current(void);
