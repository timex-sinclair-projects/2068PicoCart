// Runs the real loader.c and the real bus_core (cut out of main.c by run.sh) on a computer.
#include <assert.h>
#include <setjmp.h>
#include <stdbool.h>
#include <stdlib.h>
#include "loader.h"
#include "config.h"
#include "ff.h"
#undef DIR

const char *drive;
static char saved[64];
const char *config_cart(void) { return saved; }
void config_set_cart(const char *n) { strcpy(saved, n); }
bool disk_changed;

enum { PIN_MD0 = 16, PIN_ROSCS = 24, PIN_MREQ = 25, PIN_RD = 26, PIN_WR = 27 };
static uint8_t image[BANK_SIZE], more_banks[MAX_BANKS - 4][BANK_SIZE], bank_ram[MAX_BANKS];
static volatile uint8_t n_banks;
static volatile uint32_t bank_now, n_reads, n_writes, last_addr, mailbox;
static cart_image_t cart, staged, menu;
static uint8_t *bank_mem[MAX_BANKS] = {image, cart.data, staged.data, menu.data, more_banks[0], more_banks[1]};

// A fake GPIO block: each look at the pins moves the scripted bus cycles on.
typedef struct { bool wr; uint16_t a; uint8_t d; } cycle_t;
static const cycle_t *cyc; static int n_cyc, pos, step; static uint8_t got[64]; static jmp_buf done;
static uint32_t gpio_clr, gpio_set, gpio_oe_set, gpio_oe_clr;
#define IDLE (0xfu << 24)
static uint32_t pins(void) {
    if (pos == n_cyc) longjmp(done, 1);
    const cycle_t *c = &cyc[pos];
    if (step++ < 4) return (c->wr ? 1u << PIN_RD : 1u << PIN_WR) | (uint32_t)c->d << PIN_MD0 | c->a;
    got[pos++] = (uint8_t)(gpio_set >> PIN_MD0); step = 0;
    return IDLE;
}
#define M_ROSCS (1u << PIN_ROSCS)
#define M_MREQ (1u << PIN_MREQ)
#define M_RD (1u << PIN_RD)
#define M_WR (1u << PIN_WR)
#define M_MD (0xffu << PIN_MD0)
#define MAILBOX 0xbfff
#define BANK_REG 0xffff
#define BANK_KEY 0xb0
#define __not_in_flash_func(x) x
#define save_and_disable_interrupts() ((void)0)
#include "bus_core.inc"

static void run(const cycle_t *c, int n) { cyc = c; n_cyc = n; pos = step = 0; if (!setjmp(done)) bus_core(); }
#define RUN(...) do { static const cycle_t c_[] = {__VA_ARGS__}; run(c_, sizeof c_ / sizeof *c_); } while (0)
#define RD(a) {false, a, 0}
#define WR(a, d) {true, a, d}

static void put(const char *name, int banks, int cut) {       // bank b: chunk n is ROM full of b*16+n; chunk 6 RAM, chunk 5 empty
    FILE *f = fopen(at(name), "wb"); static uint8_t c[8192];
    for (int b = 0; b < banks; b++) {
        fputc(b, f);
        for (int n = 0; n < 8; n++) fputc(n == 5 ? 0 : n == 6 ? 3 : 2, f);
        for (int n = 0; n < 8; n++) if (n != 5) {
            memset(c, b * 16 + n, sizeof c);
            fwrite(c, 1, sizeof c - (b == banks - 1 && n == 7 ? (size_t)cut : 0), f);
        }
    }
    fclose(f);
}
static void serve(void) { memcpy(bank_ram, cart.ram, sizeof bank_ram); n_banks = cart.banks; bank_now = 0; }

int main(int argc, char **argv) {
    drive = argv[1];
    put("ONE.DCK", 1, 0); put("SIX.DCK", 6, 0); put("SEVEN.DCK", 7, 0); put("SHORT.DCK", 3, 1);
    loader_scan(&cart, true, true);

    assert(loader_load_name("ONE.DCK", &cart) && cart.banks == 1 && cart.loaded && cart.chunks == 0xdf && cart.ram[0] == 0x40);
    memcpy(image, cart.data, sizeof image); serve();
    RUN(RD(0x2000), WR(0xffff, 0xb1), RD(0x2000), WR(0x2000, 9), RD(0x2000), WR(0xc000, 9), RD(0xc000), RD(0xffff), RD(0xa000));
    assert(got[0] == 1 && got[2] == 1 && got[4] == 1 && got[6] == 9 && got[7] == 7 && got[8] == 0xff && bank_now == 0);

    assert(!loader_load_name("SEVEN.DCK", &staged) && !loader_load_name("SHORT.DCK", &staged));
    assert(loader_load_name("SIX.DCK", &cart) && cart.banks == 6);
    assert(loader_load_banks(cart.name, &cart, bank_mem) && cart.banks == 6 && !cart.loaded);
    serve();
    RUN(RD(0x0000), WR(0xffff, 0xb5), RD(0x0000), WR(0xc001, 0x77), RD(0xc001), WR(0xffff, 0xb6), RD(0xffff), WR(0xffff, 0x03),
        RD(0x8000), WR(0xffff, 0xb0), RD(0xc001), WR(0xffff, 0xb3), RD(0xe000), RD(0xa000), WR(0xbfff, 0x42));
    assert(got[0] == 0 && got[2] == 0x50 && got[4] == 0x77 && got[6] == 0x57 && got[8] == 0x54 && got[10] == 6);
    assert(got[12] == 0x37 && got[13] == 0xff && bank_now == 3 && mailbox == 0x142);

    // a file copied over meanwhile is noted without touching the banks
    uint8_t before = staged.data[0]; put("NEW.DCK", 2, 0);
    assert(loader_scan(&staged, false, false) && staged.banks == 2 && !staged.loaded && !strcmp(staged.name, "NEW.DCK"));
    assert(staged.data[0] == before && !strcmp(saved, "NEW.DCK"));

    for (int i = 2; i < argc; i++) {                           // real carts: the banks against the file itself
        const char *n = strrchr(argv[i], '/') + 1;
        assert(loader_load_name(n, &cart) && loader_load_banks(n, &cart, bank_mem));
        FILE *f = fopen(argv[i], "rb"); static uint8_t c[8192]; int h, b = 0;
        while (b < cart.banks && (h = fgetc(f)) != EOF) {
            uint8_t t[8]; assert(fread(t, 1, 8, f) == 8);
            for (int k = 0; k < 8; k++) if (t[k] & 2) {
                assert(fread(c, 1, 8192, f) == 8192);
                if (h == b) assert(!memcmp(c, bank_mem[b] + k * 8192, 8192));
            }
            b += h == b;
        }
        printf("%s: %d bank(s) match\n", n, cart.banks);
    }
    puts("all passed");
}
