#pragma once
#include "accelerator_format.h"
#define AC_HEADER 40u
#define AC_RAM_MAX AC_MODULE_RAM_MAX
static inline int ac_image_valid(const uint8_t *p,unsigned size){
 if(size<AC_HEADER||size>AC_MODULE_FILE_MAX||p[0]!='M'||p[1]!='B'||p[2]!='N'||p[3]!='2'||p[4]!=2||p[5]||p[6]!=1||p[7])return 0;
 unsigned image=acc_u32(p+8),memory=acc_u32(p+12),entry=acc_u32(p+16),count=acc_u32(p+20);
 if(image<2||(image&3)||image>memory||memory>AC_RAM_MAX||!(entry&1)||(entry&~1u)>=image||acc_u32(p+32)||acc_u32(p+36))return 0;
 if(image>size-AC_HEADER||count>(size-AC_HEADER-image)/4||size!=AC_HEADER+image+count*4)return 0;
 const uint8_t *body=p+AC_HEADER,*relocs=body+image;
 if(acc_fnv(body,image)!=acc_u32(p+24)||acc_fnv(relocs,count*4)!=acc_u32(p+28))return 0;
 unsigned previous=0;
 for(unsigned i=0;i<count;i++){
  unsigned off=acc_u32(relocs+i*4);
  if((off&3)||off>image-4||(i&&off<=previous)||acc_u32(body+off)>=memory)return 0;
  previous=off;
 }
 return 1;
}
