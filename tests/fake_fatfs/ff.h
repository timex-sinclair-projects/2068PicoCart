#pragma once
#include <stdio.h>
#include <stdint.h>
#include <dirent.h>
#include <strings.h>
typedef unsigned UINT;
typedef struct {int unused;} FATFS;
typedef struct {FILE *handle;} FIL;
#define FR_OK 0
#define FA_READ 1
static inline int f_mount(FATFS *fs,const char *name,int immediate){(void)fs;(void)name;(void)immediate;return 0;}
static inline int f_open(FIL *f,const char *name,int flags){(void)flags;f->handle=fopen(name,"rb");if(!f->handle){DIR*d=opendir(".");if(d){struct dirent*e;while((e=readdir(d)))if(!strcasecmp(e->d_name,name)){f->handle=fopen(e->d_name,"rb");break;}closedir(d);}}return f->handle?0:1;}
static inline unsigned f_size(FIL *f){long p=ftell(f->handle);fseek(f->handle,0,SEEK_END);long n=ftell(f->handle);fseek(f->handle,p,SEEK_SET);return (unsigned)n;}
static inline int f_read(FIL *f,void *out,unsigned n,UINT *got){*got=(UINT)fread(out,1,n,f->handle);return ferror(f->handle)?1:0;}
static inline int f_close(FIL *f){return fclose(f->handle);}
