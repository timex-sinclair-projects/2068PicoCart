#include "accelerator_v2.h"
const ac_services *ac_runtime;
float sinf(float x){return ac_runtime->sin_f(x);}
float cosf(float x){return ac_runtime->cos_f(x);}
float tanf(float x){return ac_runtime->tan_f(x);}
float expf(float x){return ac_runtime->exp_f(x);}
float sqrtf(float x){return ac_runtime->sqrt_f(x);}
float floorf(float x){return ac_runtime->floor_f(x);}
float fabsf(float x){return ac_runtime->abs_f(x);}
float fminf(float x,float y){return ac_runtime->min_f(x,y);}
float fmaxf(float x,float y){return ac_runtime->max_f(x,y);}
void *memcpy(void *d,const void*s,size_t n){return ac_runtime->copy(d,s,n);}
void *memset(void *d,int c,size_t n){return ac_runtime->fill(d,c,n);}
int memcmp(const void *a,const void*b,size_t n){return ac_runtime->compare(a,b,n);}

float ceilf(float x){return ac_runtime->ceil_f(x);}
