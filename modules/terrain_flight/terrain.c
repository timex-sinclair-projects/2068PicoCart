#include "coprocessor.h"
#include <math.h>
#include <string.h>
#ifdef AC_MODULE_BUILD
#define fabsf __builtin_fabsf
#define floorf __builtin_floorf
#define ceilf __builtin_ceilf
#define fminf __builtin_fminf
#define fmaxf __builtin_fmaxf
#define sqrtf __builtin_sqrtf
#endif
#ifdef CP_PROFILE_HUD
#ifdef AC_MODULE_BUILD
#include "accelerator_v2.h"
extern const ac_services *ac_runtime;
static uint32_t profile_us(void){return ac_runtime->micros();}
#elif defined(CP_DESKTOP)
#include <time.h>
static uint32_t profile_us(void){return (uint32_t)((double)clock()*1000000/CLOCKS_PER_SEC);}
#else
#include "pico/time.h"
#define profile_us time_us_32
#endif
#endif
#ifdef CP_TIMING_WORK
static uint32_t timing_work[3];
static unsigned timing_phase;
#define TIMING_WORK(n) (timing_work[timing_phase]+=(n))
void terrain_timing_work(uint32_t out[3]){memcpy(out,timing_work,sizeof timing_work);}
#else
#define TIMING_WORK(n) ((void)0)
#endif
static unsigned terrain_period_ms;
void terrain_frame_period(unsigned ms){terrain_period_ms=ms;}
static float px,pz,heading,altitude,pitch,speed,roll;
static uint8_t pal[64],color_error[256][64],palette_banks[256];
static unsigned hash(int x,int z){unsigned h=(unsigned)x*374761393u+(unsigned)z*668265263u;h=(h^(h>>13))*1274126177u;return h^(h>>16);}
static float noise(float x,float z){
 int ix=(int)floorf(x),iz=(int)floorf(z);float a=x-ix,b=z-iz;
 a=a*a*(3-2*a);b=b*b*(3-2*b);
 float h00=(hash(ix,iz)&65535)/65535.f,h10=(hash(ix+1,iz)&65535)/65535.f;
 float h01=(hash(ix,iz+1)&65535)/65535.f,h11=(hash(ix+1,iz+1)&65535)/65535.f;
 return (h00+(h10-h00)*a)*(1-b)+(h01+(h11-h01)*a)*b;
}
static float height(float x,float z){float broad=noise(x*.007f,z*.007f);
 float ridge=1-fabsf(2*noise(x*.016f+31,z*.016f-17)-1);
 return 8+broad*62+ridge*ridge*38+noise(x*.045f,z*.045f)*5;}
/* Analytic derivatives share the three noise evaluations with height. */
static float noise_gradient(float x,float z,float *gx,float *gz){
 int ix=(int)floorf(x),iz=(int)floorf(z);float a=x-ix,b=z-iz;
 float da=6*a*(1-a),db=6*b*(1-b);a=a*a*(3-2*a);b=b*b*(3-2*b);
 float h00=(hash(ix,iz)&65535)/65535.f,h10=(hash(ix+1,iz)&65535)/65535.f;
 float h01=(hash(ix,iz+1)&65535)/65535.f,h11=(hash(ix+1,iz+1)&65535)/65535.f;
 *gx=((h10-h00)*(1-b)+(h11-h01)*b)*da;
 *gz=((h01-h00)*(1-a)+(h11-h10)*a)*db;
 return (h00+(h10-h00)*a)*(1-b)+(h01+(h11-h01)*a)*b;
}
static float height_gradient(float x,float z,float *gx,float *gz){
 float ax,az,bx,bz,cx,cz;
 float broad=noise_gradient(x*.007f,z*.007f,&ax,&az);
 float n=noise_gradient(x*.016f+31,z*.016f-17,&bx,&bz);
 float detail=noise_gradient(x*.045f,z*.045f,&cx,&cz),ridge=1-fabsf(2*n-1);
 float factor=(n<.5f?152:-152)*ridge*.016f;
 *gx=62*.007f*ax+factor*bx+5*.045f*cx;
 *gz=62*.007f*az+factor*bz+5*.045f*cz;
 return 8+broad*62+ridge*ridge*38+detail*5;
}
void terrain_reset(void){px=0;pz=0;heading=0;altitude=125;pitch=0;speed=24;roll=0;}
void terrain_step(uint8_t k,unsigned dt){
 float t=dt*.001f;
 float target=((!!(k&2))-(!!(k&1)))*.85f;
 roll+=(target-roll)*(1-expf(-3*t));
 heading+=10*t*tanf(roll)/speed;
 pitch+=((!!(k&4))-(!!(k&8)))*t*.5f;
 if(pitch>.6f)pitch=.6f;
 if(pitch<-.6f)pitch=-.6f;
 if(k&16)speed+=t*5;else speed-=t;
 if(speed<10)speed=10;
 if(speed>60)speed=60;
 px+=sinf(heading)*cosf(pitch)*speed*t;pz+=cosf(heading)*cosf(pitch)*speed*t;altitude+=sinf(pitch)*speed*t;
 float ground=height(px,pz)+8;if(altitude<ground)altitude=ground;if(altitude>180)altitude=180;
}
void terrain_telemetry(float out[6]){out[0]=roll;out[1]=pitch;out[2]=heading;out[3]=altitude;out[4]=speed;out[5]=height(px,pz);}
typedef struct {uint32_t a,b,coverage;uint8_t valid,bits,attribute,pad;} fit_cache_entry;
static fit_cache_entry fit_cache[1024];
void terrain_palette(uint8_t *out){
 memset(fit_cache,0,sizeof fit_cache);memset(palette_banks,0,sizeof palette_banks);
 /* Sixteen different entries per bank, interleaved along each ramp:
  * even shades in INK, odd shades in PAPER. Neighboring shades can pair
  * without duplicating all eight entries. Cross-bank pairs remain illegal. */
 static const uint8_t ramp[4][16][3]={
  {{1,1,0},{2,1,0},{2,2,0},{3,2,0},{3,3,0},{4,3,0},{4,3,1},{4,4,1},{5,4,1},{5,4,2},{5,5,1},{6,5,2},{6,6,2},{7,6,2},{7,6,3},{7,7,2}},
  {{0,1,0},{0,2,0},{1,2,0},{1,3,0},{1,3,1},{2,3,1},{2,4,1},{2,4,2},{2,5,1},{3,5,1},{3,5,2},{3,6,2},{4,6,2},{4,7,2},{5,7,2},{6,7,0}},
  {{0,0,0},{0,0,1},{1,1,1},{1,2,1},{2,2,1},{3,3,1},{2,3,2},{3,3,2},{3,4,2},{4,4,2},{4,5,2},{5,5,2},{5,6,3},{6,6,3},{6,7,3},{7,7,3}},
  {{0,1,1},{0,2,1},{1,2,2},{2,2,2},{1,3,2},{2,3,3},{1,4,2},{2,4,3},{3,4,3},{4,4,3},{3,5,3},{4,5,3},{4,6,3},{5,6,2},{4,7,3},{5,7,3}}
 };
 for(unsigned b=0;b<4;b++)for(unsigned i=0;i<16;i++){
  const uint8_t *v=ramp[b][i];pal[b*16+(i>>1)+(i&1)*8]=(v[1]<<5)|(v[0]<<2)|v[2];
 }
 for(unsigned i=0;i<64;i++)palette_banks[pal[i]]|=1u<<(i/16);
 for(unsigned c=0;c<256;c++)for(unsigned i=0;i<64;i++){
  int v=pal[i],r=(int)((c>>2)&7)-((v>>2)&7),g=(int)(c>>5)-(v>>5),bl=(int)(c&3)-(v&3);
  color_error[c][i]=r*r+g*g+bl*bl*4;
 }
 memcpy(out,pal,64);
}
static const uint8_t bayer[16]={0,8,2,10,12,4,14,6,3,11,1,9,15,7,13,5};
static int shade_level(float value,unsigned x,unsigned y,unsigned stride){
 float threshold=stride?(bayer[((y/stride)&3)*4+((x/stride)&3)]+.5f)/16:.5f;
 int i=(int)floorf(value+threshold);return i<0?0:(i>15?15:i);
}
static unsigned off(unsigned x,unsigned y){return ((y&0xc0)<<5)|((y&7)<<8)|((y&0x38)<<2)|(x>>3);}
#ifdef CP_TRACE_TEST
static float (*trace_fixture)(float,float);
#endif
/* Bounds valid within the current noise cell; stop at the next cell
 * boundary before recomputing them. This keeps conservative marching fast. */
typedef struct {int x,z,valid;float h00,h10,h01,h11,bx,bz;} noise_cache_entry;
static noise_cache_entry noise_cache[128];
static noise_cache_entry *noise_entry(int ix,int iz){
 noise_cache_entry *entry=&noise_cache[((unsigned)ix*31u+(unsigned)iz)&127];
 if(!entry->valid||entry->x!=ix||entry->z!=iz){
  entry->x=ix;entry->z=iz;entry->valid=1;
  entry->h00=(hash(ix,iz)&65535)/65535.f;entry->h10=(hash(ix+1,iz)&65535)/65535.f;
  entry->h01=(hash(ix,iz+1)&65535)/65535.f;entry->h11=(hash(ix+1,iz+1)&65535)/65535.f;
  entry->bx=1.5f*fmaxf(fabsf(entry->h10-entry->h00),fabsf(entry->h11-entry->h01));
  entry->bz=1.5f*fmaxf(fabsf(entry->h01-entry->h00),fabsf(entry->h11-entry->h10));
 }
 return entry;
}
static __attribute__((unused)) float noise_cell(float x,float z,float rx,float rz,float *bx,float *bz,float *exit){
 int ix=(int)floorf(x),iz=(int)floorf(z);float a=x-ix,b=z-iz;
 if(rx<0 && a<.00001f){ix--;a+=1;}
 if(rz<0 && b<.00001f){iz--;b+=1;}
 noise_cache_entry *entry=noise_entry(ix,iz);
 float h00=entry->h00,h10=entry->h10,h01=entry->h01,h11=entry->h11;
 *bx=entry->bx;*bz=entry->bz;
 if(fabsf(rx)>.0000001f){float t=(rx>0?1-a:-a)/rx;if(t<*exit)*exit=t;}
 if(fabsf(rz)>.0000001f){float t=(rz>0?1-b:-b)/rz;if(t<*exit)*exit=t;}
 a=a*a*(3-2*a);b=b*b*(3-2*b);
 return (h00+(h10-h00)*a)*(1-b)+(h01+(h11-h01)*a)*b;
}
static __attribute__((unused)) float bounded_height(float x,float z,float rx,float rz,float *bound,float *exit){
 float ax,az,bx,bz,cx,cz;
 *exit=650;
 float broad=noise_cell(x*.007f,z*.007f,rx*.007f,rz*.007f,&ax,&az,exit);
 float n=noise_cell(x*.016f+31,z*.016f-17,rx*.016f,rz*.016f,&bx,&bz,exit);
 float detail=noise_cell(x*.045f,z*.045f,rx*.045f,rz*.045f,&cx,&cz,exit);
 float ridge=1-fabsf(2*n-1);
 float hx=62*.007f*ax+152*.016f*bx+5*.045f*cx;
 float hz=62*.007f*az+152*.016f*bz+5*.045f*cz;
 *bound=hx*fabsf(rx)+hz*fabsf(rz);
 return 8+broad*62+ridge*ridge*38+detail*5;
}
typedef struct {float a,b,rx,rz,h00,h10,h01,h11,bx,bz;} ray_noise;
static void ray_noise_init(ray_noise *n,float x,float z,float rx,float rz,float *exit){
 int ix=(int)floorf(x),iz=(int)floorf(z);float a=x-ix,b=z-iz;
 if(rx<0&&a<.00001f){ix--;a+=1;}
 if(rz<0&&b<.00001f){iz--;b+=1;}
 noise_cache_entry *e=noise_entry(ix,iz);
 n->a=a;n->b=b;n->rx=rx;n->rz=rz;n->h00=e->h00;n->h10=e->h10;n->h01=e->h01;n->h11=e->h11;n->bx=e->bx;n->bz=e->bz;
 if(fabsf(rx)>.0000001f){float t=(rx>0?1-a:-a)/rx;if(t<*exit)*exit=t;}
 if(fabsf(rz)>.0000001f){float t=(rz>0?1-b:-b)/rz;if(t<*exit)*exit=t;}
}
static float ray_noise_value(const ray_noise *n,float t){
 float a=n->a+n->rx*t,b=n->b+n->rz*t;a=a*a*(3-2*a);b=b*b*(3-2*b);
 return (n->h00+(n->h10-n->h00)*a)*(1-b)+(n->h01+(n->h11-n->h01)*a)*b;
}
/* Cubic value-noise has partial derivatives bounded by 1.5 per cell.
 * The three terrain terms bound |dh/dx| and |dh/dz| by 4.6365.
 * A clearance-based step using 5 per axis therefore cannot jump through
 * a narrow crest, unlike a minimum 2-world-unit distance step. */
static int trace_surface(float rx,float ry,float rz,float *distance){
 float d=0;
 if(altitude>113){
  if(ry>=0)return 0;
  d=(altitude-113)/(-ry);
 }
 float bound=5*(fabsf(rx)+fabsf(rz))+fabsf(ry);
 if(bound<.000001f)return 0;
 while(d<650){
  TIMING_WORK(4);
  ray_noise n[3];float exit=650-d,local=bound;
#ifdef CP_TRACE_TEST
  if(!trace_fixture)
#endif
  {
   float x=px+rx*d,z=pz+rz*d;
   ray_noise_init(n,x*.007f,z*.007f,rx*.007f,rz*.007f,&exit);
   ray_noise_init(n+1,x*.016f+31,z*.016f-17,rx*.016f,rz*.016f,&exit);
   ray_noise_init(n+2,x*.045f,z*.045f,rx*.045f,rz*.045f,&exit);
   float hx=62*.007f*n[0].bx+152*.016f*n[1].bx+5*.045f*n[2].bx;
   float hz=62*.007f*n[0].bz+152*.016f*n[1].bz+5*.045f*n[2].bz;
   local=hx*fabsf(rx)+hz*fabsf(rz)+fabsf(ry);
  }
  exit=fmaxf(exit,.0001f);
  float t=0,reciprocal=.9f/fmaxf(local,.000001f);
  for(;;){
   TIMING_WORK(1);
   float at=d+t,ray_height=altitude+ry*at;
   if(ry>0&&ray_height>113)return 0;
   float h;
#ifdef CP_TRACE_TEST
   if(trace_fixture)h=trace_fixture(px+rx*at,pz+rz*at);
   else
#endif
   {
    float broad=ray_noise_value(n,t),ridge=1-fabsf(2*ray_noise_value(n+1,t)-1);
    h=8+broad*62+ridge*ridge*38+ray_noise_value(n+2,t)*5;
   }
   float gap=ray_height-h;
   if(gap<=.002f){*distance=at;return 1;}
   float step=gap*reciprocal,cap=2+at*.025f;
   if(step>cap)step=cap;
   if(t+step>=exit)break;
   t+=step;
  }
  d+=exit;
 }

 return 0;
}
static uint8_t sample_ray(float rx,float ry,float rz,unsigned x,unsigned y,unsigned stride,int *hit){
 TIMING_WORK(1);
 int sky=shade_level(10-ry*6,x,y,stride);
 uint8_t color=pal[48+(sky>>1)+(sky&1)*8];float d;
 *hit=trace_surface(rx,ry,rz,&d);
 if(*hit){
    TIMING_WORK(8);
    float wx=px+rx*d,wz=pz+rz*d,h=height(wx,wz);
    float dx=(height(wx+2,wz)-height(wx-2,wz))*.25f,dz=(height(wx,wz+2)-height(wx,wz-2))*.25f;
    float light=(.8f-.5f*dx-.35f*dz)/sqrtf(1+dx*dx+dz*dz);
    float level=3+light*9;
    int bank=h>88?2:((h>68||dx*dx+dz*dz>.65f)?0:1);
    if(d>330){bank=2;level=7+(level-7)*(650-d)/320;}
    int shade=shade_level(level,x,y,stride);color=pal[bank*16+(shade>>1)+(shade&1)*8];
 }
 return color;
}
#ifdef CP_ENABLE_AA
static uint8_t average_grb(const uint8_t samples[4]){
 static const unsigned blue[4]={0,3,5,7};unsigned r=0,g=0,b=0;
 for(unsigned i=0;i<4;i++){r+=(samples[i]>>2)&7;g+=samples[i]>>5;b+=blue[samples[i]&3];}
 unsigned bi=0,best=~0u;
 for(unsigned i=0;i<4;i++){int e=(int)b-(int)(blue[i]*4);unsigned error=e*e;if(error<best){best=error;bi=i;}}
 return (((g+2)/4)<<5)|(((r+2)/4)<<2)|bi;
}
#endif
#ifdef CP_DIAGNOSTIC
uint8_t terrain_debug_hit[256*192],terrain_debug_coverage[256*192];
uint8_t terrain_debug_rgb[256*192];
#endif
#include "terrain_mesh.inc"
void terrain_render(uint8_t *frame,unsigned quality){
#ifdef CP_TIMING_WORK
 memset(timing_work,0,sizeof timing_work);timing_phase=0;
#endif
 static uint8_t rgb[256*192];
 static union {
  struct {uint8_t coverage[256*192],block_hit[128*96];} ray;
  uint16_t depth[256*192];
 } workspace;
 uint8_t *coverage=workspace.ray.coverage,*block_hit=workspace.ray.block_hit;
#if defined(CP_ENABLE_AA) || defined(CP_DIAGNOSTIC)
 static uint8_t hit[256*192];
#define SET_HIT(index,value) (hit[index]=(value))
#else
#define SET_HIT(index,value) ((void)0)
#endif
#ifdef CP_PROFILE_HUD
 uint32_t profile_start=profile_us(),base_us,edge_us;
#endif
 unsigned stride=quality==2?4:2;
 if(quality>=3){
  mesh_render(rgb,workspace.depth,quality==4);
  /* Forward conversion is safe: coverage writes are behind depth reads. */
  for(unsigned i=0;i<256*192;i++){unsigned land=workspace.depth[i]!=65535;coverage[i]=land*4;SET_HIT(i,land);}
#ifdef CP_PROFILE_HUD
  base_us=profile_us()-profile_start;
#endif
 }else{
#ifndef AC_MESH_ONLY
 float cs=cosf(heading),sn=sinf(heading),cp=cosf(pitch),sp=sinf(pitch),cr=cosf(roll),sr=sinf(roll);
 float fx=sn*cp,fy=sp,fz=cs*cp;
 float rightx=cs*cr+sn*sp*sr,righty=-cp*sr,rightz=-sn*cr+cs*sp*sr;
 float upx=cs*sr-sn*sp*cr,upy=cp*cr,upz=-sn*sr-cs*sp*cr;
 for(unsigned y=0;y<192;y+=stride)for(unsigned x=0;x<256;x+=stride){
  float lateral=((float)x+stride*.5f-128)/140,vertical=((float)y+stride*.5f-96)/145;
  float rx=fx+rightx*lateral-upx*vertical,ry=fy+righty*lateral-upy*vertical,rz=fz+rightz*lateral-upz*vertical;
  int surface;uint8_t color=sample_ray(rx,ry,rz,x,y,stride,&surface);
  block_hit[(y/stride)*(256/stride)+x/stride]=surface;
  for(unsigned yy=0;yy<stride;yy++)for(unsigned xx=0;xx<stride;xx++){rgb[(y+yy)*256+x+xx]=color;SET_HIT((y+yy)*256+x+xx,surface);coverage[(y+yy)*256+x+xx]=surface*4;}
 }
#ifdef CP_PROFILE_HUD
 base_us=profile_us()-profile_start;
#endif
#ifdef CP_TIMING_WORK
 timing_phase=1;
#endif
 /* Full display-resolution geometry only along silhouette blocks. Keep
  * classification separate so refinement cannot spread while scanning. */
 unsigned columns=256/stride,rows=192/stride;
 for(unsigned by=0;by<rows;by++)for(unsigned bx=0;bx<columns;bx++){
  unsigned v=block_hit[by*columns+bx];int edge=0;
  for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
   int nx=(int)bx+dx,ny=(int)by+dy;
   if(nx>=0&&ny>=0&&nx<(int)columns&&ny<(int)rows&&block_hit[ny*columns+nx]!=v)edge=1;
  }
  if(!edge)continue;
  for(unsigned yy=0;yy<stride;yy++)for(unsigned xx=0;xx<stride;xx++){
   unsigned x=bx*stride+xx,y=by*stride+yy;float u=((float)x+.5f-128)/140,w=((float)y+.5f-96)/145;
   int surface;rgb[y*256+x]=sample_ray(fx+rightx*u-upx*w,fy+righty*u-upy*w,fz+rightz*u-upz*w,x,y,0,&surface);
   SET_HIT(y*256+x,surface);coverage[y*256+x]=surface*4;
  }
 }
#ifdef CP_ENABLE_AA
 /* Four fixed, unjittered subpixel samples at the actual silhouette only.
  * Keep the center hit map immutable while finding neighboring edges. */
 for(unsigned y=0;y<192;y++)for(unsigned x=0;x<256;x++){
  unsigned index=y*256+x,v=hit[index];int edge=0;
  for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++){
   int nx=(int)x+dx,ny=(int)y+dy;
   if(nx>=0&&ny>=0&&nx<256&&ny<192&&hit[ny*256+nx]!=v)edge=1;
  }
  if(!edge)continue;
  uint8_t samples[4];unsigned land=0;
  for(unsigned sy=0;sy<2;sy++)for(unsigned sx=0;sx<2;sx++){
   float u=((float)x+.25f+.5f*sx-128)/140,w=((float)y+.25f+.5f*sy-96)/145;int surface;
   samples[sy*2+sx]=sample_ray(fx+rightx*u-upx*w,fy+righty*u-upy*w,fz+rightz*u-upz*w,x,y,0,&surface);land+=surface;
  }
  rgb[index]=average_grb(samples);coverage[index]=land;
 }
#endif
#endif /* AC_MESH_ONLY */
 } /* ray marcher */
#ifdef CP_DIAGNOSTIC
 memcpy(terrain_debug_rgb,rgb,sizeof rgb);
 memcpy(terrain_debug_hit,hit,sizeof hit);
 memcpy(terrain_debug_coverage,coverage,256*192);
#endif
#ifdef CP_PROFILE_HUD
 edge_us=quality>=3?0:profile_us()-profile_start-base_us;
#endif
#ifdef CP_TIMING_WORK
 timing_phase=2;
#endif
 /* Fit every 8x1 cell to an actual ULA+ bank and best two colors. */
 for(unsigned y=0;y<192;y++)for(unsigned x=0;x<256;x+=8){
  TIMING_WORK(1);
  if(y && !memcmp(rgb+y*256+x,rgb+(y-1)*256+x,8) && !memcmp(coverage+y*256+x,coverage+(y-1)*256+x,8)){
   unsigned o=off(x,y),previous=off(x,y-1);frame[o]=frame[previous];frame[6144+o]=frame[6144+previous];continue;
  }
  uint32_t colors0,colors1,cov_key=0;
  memcpy(&colors0,rgb+y*256+x,4);memcpy(&colors1,rgb+y*256+x+4,4);
  for(unsigned k=0;k<8;k++)cov_key|=(uint32_t)coverage[y*256+x+k]<<(k*3);
  if(quality==4)cov_key|=0x80000000u;
  unsigned cache_index=((colors0^(colors1<<7|colors1>>25)^cov_key)*2654435761u)>>22;
  fit_cache_entry *cached=fit_cache+cache_index;
  if(cached->valid&&cached->a==colors0&&cached->b==colors1&&cached->coverage==cov_key){
   unsigned o=off(x,y);frame[o]=cached->bits;frame[6144+o]=cached->attribute;continue;
  }
  unsigned count=0,partial=0;for(unsigned k=0;k<8;k++){unsigned c=coverage[y*256+x+k];count+=c;partial+=c>0&&c<4;}
  int boundary=(count!=0&&count!=32)||partial;
  unsigned fit_stride=boundary?1:stride;
  if(!boundary)for(unsigned k=0;k<8;k++)if(rgb[y*256+x+k]!=rgb[y*256+x+(k/stride)*stride]){fit_stride=1;break;}
  unsigned best=~0u,bestbank=0,besti=0,bestp=0,bits=0;
#ifndef CP_EXHAUSTIVE_FIT
  if(!boundary && fit_stride>=2){
   /* Exact partition search. At most four sampled colors: for every
    * assignment to INK/PAPER, choose the best entry independently.
    * This minimizes the same error as the 256-pair exhaustive search. */
   unsigned n=0,bestkey=~0u;uint8_t unique[4],weight[4]={0};
   for(unsigned k=0;k<8;k+=fit_stride){
    uint8_t color=rgb[y*256+x+k];unsigned j=0;while(j<n&&unique[j]!=color)j++;
    if(j==n){unique[n++]=color;}
    weight[j]++;
   }
   unsigned limit=1u<<n,allowed=15;
   if(quality==4){
    for(unsigned j=0;j<n;j++)allowed&=palette_banks[unique[j]];
    /* Keep a material's own ramp in ordinary interior cells. Silhouette
     * and mixed-material cells still search the complete legal palette. */
    allowed=allowed?(allowed&(~allowed+1u)):15;
   }
   uint16_t ink[16][8],paper[16][8];
   for(unsigned bank=0;bank<4;bank++){
    if(!(allowed&(1u<<bank)))continue;
    memset(ink[0],0,sizeof ink[0]);memset(paper[0],0,sizeof paper[0]);
    for(unsigned subset=1;subset<limit;subset++){
     TIMING_WORK(8);
     unsigned bit=__builtin_ctz(subset),previous=subset&(subset-1);
     const uint8_t *errors=color_error[unique[bit]]+bank*16;
     for(unsigned j=0;j<8;j++){
      ink[subset][j]=ink[previous][j]+errors[j]*weight[bit];
      paper[subset][j]=paper[previous][j]+errors[8+j]*weight[bit];
     }
    }
    for(unsigned subset=0;subset<limit;subset++){
     TIMING_WORK(16);
     unsigned complement=(limit-1)^subset,ii=0,pp=0;
     for(unsigned j=1;j<8;j++){
      if(ink[subset][j]<ink[subset][ii])ii=j;
      if(paper[complement][j]<paper[complement][pp])pp=j;
     }
     unsigned error=ink[subset][ii]+paper[complement][pp];
     unsigned key=(bank<<6)|(ii<<3)|pp;
     if(error<best || (error==best&&key<bestkey)){
      best=error;bestkey=key;bestbank=bank;besti=ii;bestp=pp;
     }
    }
   }
   for(unsigned k=0;k<8;k+=fit_stride){
    const uint8_t *errors=color_error[rgb[y*256+x+k]]+bestbank*16;
    bits=(bits<<fit_stride)|(errors[besti]<errors[8+bestp]?((1u<<fit_stride)-1):0);
   }
  }else
#endif
  for(unsigned b=0;b<4;b++)for(unsigned i=0;i<8;i++)for(unsigned p=0;p<8;p++){
   TIMING_WORK(8/fit_stride);
   unsigned err=0,mask=0,reverse=0,reverse_mask=0;
   for(unsigned k=0;k<8;k+=fit_stride){uint8_t c=rgb[y*256+x+k];unsigned di=color_error[c][b*16+i],dp=color_error[c][b*16+8+p];
    if(boundary){unsigned cov=coverage[y*256+x+k];
     if(cov==0||cov==4){unsigned land=cov==4;err+=land?di:dp;reverse+=land?dp:di;mask=(mask<<1)|land;reverse_mask=(reverse_mask<<1)|!land;}
     else{unsigned choose=di<dp;err+=choose?di:dp;reverse+=choose?di:dp;mask=(mask<<1)|choose;reverse_mask=(reverse_mask<<1)|choose;}
    }
    else{err+=di<dp?di:dp;mask=(mask<<fit_stride)|(di<dp?((1u<<fit_stride)-1):0);}
   }
   if(boundary&&reverse<err){err=reverse;mask=reverse_mask;}
   if(err<best){best=err;bestbank=b;besti=i;bestp=p;bits=mask;}
  }
  unsigned o=off(x,y);frame[o]=bits;frame[6144+o]=(bestbank<<6)|(bestp<<3)|besti;
  cached->a=colors0;cached->b=colors1;cached->coverage=cov_key;cached->bits=bits;cached->attribute=frame[6144+o];cached->valid=1;
 }
#ifdef CP_PROFILE_HUD
 uint32_t total=profile_us()-profile_start;
 unsigned values[4]={total/1000,base_us/1000,quality>=3?terrain_period_ms:edge_us/1000,(total-base_us-edge_us)/1000};
 static const uint8_t digits[10][7]={
  {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},
  {14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
  {2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
  {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},
  {14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
 };
 static const uint8_t period_label[7]={30,17,17,30,16,16,16};
 static const uint8_t labels[4][7]={
  {30,17,17,30,20,18,17}, /* R total */
  {30,17,17,30,17,17,30}, /* B base rays */
  {31,16,16,30,16,16,31}, /* E edge rays */
  {31,16,16,30,16,16,16}  /* F palette fit */
 };
 for(unsigned field=0;field<4;field++){
  unsigned v=values[field]>9999?9999:values[field],divisor=1000;
  for(unsigned column=0;column<8;column++){
   unsigned digit=0;if(column>=2&&column<6){digit=v/divisor;v%=divisor;divisor/=10;}
   for(unsigned row=0;row<8;row++){
    unsigned o=off((field*8+column)*8,row);
    unsigned glyph=row<7?(column==0?(field==2&&quality>=3?period_label[row]:labels[field][row]):(column>=2&&column<6?digits[digit][row]:0)):0;
    frame[o]=glyph<<2;frame[6144+o]=0xb8;
   }
  }
 }
#endif

}
