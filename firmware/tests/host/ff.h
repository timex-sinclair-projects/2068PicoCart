// Enough of FatFs, over stdio, to run loader.c on a computer. The "drive" is a folder.
#pragma once
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
typedef unsigned UINT; typedef uint32_t FSIZE_t; typedef int FRESULT; typedef int FATFS;
enum { FR_OK, FR_ERR }; enum { FA_READ = 1, AM_DIR = 0x10, AM_HID = 2, AM_SYS = 4 };
typedef struct { FILE *f; FSIZE_t size; } FIL;
typedef struct { DIR *d; } FDIR;
typedef struct { char fname[256]; FSIZE_t fsize; uint16_t fdate, ftime; uint8_t fattrib; } FILINFO;
extern const char *drive;
static inline char *at(const char *n) { static char p[1024]; snprintf(p, sizeof p, "%s/%s", drive, n); return p; }
static inline FRESULT f_mount(FATFS *a, const char *b, int c) { (void)a; (void)b; (void)c; return FR_OK; }
static inline FRESULT f_open(FIL *f, const char *n, int m) {
    (void)m; f->f = fopen(at(n), "rb"); if (!f->f) return FR_ERR;
    fseek(f->f, 0, SEEK_END); f->size = (FSIZE_t)ftell(f->f); rewind(f->f); return FR_OK; }
static inline FRESULT f_close(FIL *f) { fclose(f->f); return FR_OK; }
static inline FRESULT f_read(FIL *f, void *b, UINT n, UINT *got) { *got = (UINT)fread(b, 1, n, f->f); return FR_OK; }
static inline FSIZE_t f_tell(FIL *f) { return (FSIZE_t)ftell(f->f); }
static inline FSIZE_t f_size(FIL *f) { return f->size; }
static inline FRESULT f_lseek(FIL *f, FSIZE_t p) { return fseek(f->f, p, SEEK_SET) ? FR_ERR : FR_OK; }
static inline FRESULT f_opendir(FDIR *d, const char *p) { d->d = opendir(at(p)); return d->d ? FR_OK : FR_ERR; }
static inline FRESULT f_closedir(FDIR *d) { closedir(d->d); return FR_OK; }
static inline FRESULT f_readdir(FDIR *d, FILINFO *i) {
    struct dirent *e = readdir(d->d); struct stat s;
    memset(i, 0, sizeof *i); if (!e) return FR_OK;
    strncpy(i->fname, e->d_name, 255); if (stat(at(e->d_name), &s)) return FR_ERR;
    i->fsize = (FSIZE_t)s.st_size; i->fattrib = S_ISDIR(s.st_mode) ? AM_DIR : 0;
    i->fdate = (uint16_t)(s.st_mtime >> 17); i->ftime = (uint16_t)(s.st_mtime >> 1); return FR_OK; }
#define DIR FDIR
