/* Triangle heightfield renderer. Included by terrain.c to share the terrain
 * function/palette. Two rolling vertex rows keep geometry SRAM bounded. */
typedef struct {float x,y,z,light,h,steep;} mesh_vertex;
typedef struct {float x,y,q,light,h,steep;} mesh_projected;
static mesh_vertex mesh_rows[2][65];
static mesh_vertex mesh_lerp(mesh_vertex a,mesh_vertex b,float t){
 mesh_vertex v={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t,
  a.light+(b.light-a.light)*t,a.h+(b.h-a.h)*t,a.steep+(b.steep-a.steep)*t};return v;
}
static mesh_projected mesh_project(mesh_vertex a){
 float q=1/a.z;mesh_projected v={128+140*a.x*q,96-145*a.y*q,q,a.light*q,a.h*q,a.steep*q};return v;
}
static float mesh_edge(mesh_projected a,mesh_projected b,float x,float y){return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);}
static void mesh_raster(mesh_vertex va,mesh_vertex vb,mesh_vertex vc,uint8_t *rgb,uint16_t *depth){
 mesh_projected a=mesh_project(va),b=mesh_project(vb),c=mesh_project(vc);
 float area=mesh_edge(a,b,c.x,c.y);if(fabsf(area)<.0001f)return;
 if(area<0){mesh_projected swap=b;b=c;c=swap;area=-area;}
 float left=fminf(a.x,fminf(b.x,c.x)),right=fmaxf(a.x,fmaxf(b.x,c.x));
 float top=fminf(a.y,fminf(b.y,c.y)),bottom=fmaxf(a.y,fmaxf(b.y,c.y));
 if(right<.5f||left>255.5f||bottom<.5f||top>191.5f)return;
 int x0=(int)ceilf(fmaxf(0,left-.5f)),x1=(int)floorf(fminf(255,right-.5f));
 int y0=(int)ceilf(fmaxf(0,top-.5f)),y1=(int)floorf(fminf(191,bottom-.5f));
 float inv=1/area,dx0=b.y-c.y,dx1=c.y-a.y,dx2=a.y-b.y;
 float dy0=c.x-b.x,dy1=a.x-c.x,dy2=b.x-a.x;
 float w0=mesh_edge(b,c,x0+.5f,y0+.5f),w1=mesh_edge(c,a,x0+.5f,y0+.5f),w2=mesh_edge(a,b,x0+.5f,y0+.5f);
 float qx=(dx0*a.q+dx1*b.q+dx2*c.q)*inv,qy=(dy0*a.q+dy1*b.q+dy2*c.q)*inv;
 float lx=(dx0*a.light+dx1*b.light+dx2*c.light)*inv,ly=(dy0*a.light+dy1*b.light+dy2*c.light)*inv;
 float hx=(dx0*a.h+dx1*b.h+dx2*c.h)*inv,hy=(dy0*a.h+dy1*b.h+dy2*c.h)*inv;
 float sx=(dx0*a.steep+dx1*b.steep+dx2*c.steep)*inv,sy=(dy0*a.steep+dy1*b.steep+dy2*c.steep)*inv;
 float qr=(w0*a.q+w1*b.q+w2*c.q)*inv,lr=(w0*a.light+w1*b.light+w2*c.light)*inv;
 float hr=(w0*a.h+w1*b.h+w2*c.h)*inv,sr=(w0*a.steep+w1*b.steep+w2*c.steep)*inv;
 for(int y=y0;y<=y1;y++){
  float e0=w0,e1=w1,e2=w2,q=qr,l=lr,h=hr,s=sr;
  for(int x=x0;x<=x1;x++){
   TIMING_WORK(1);
   if(e0>=-.001f&&e1>=-.001f&&e2>=-.001f&&q>0){
    unsigned index=y*256+x;float z=1/q;unsigned encoded=z>=2047?65535:(unsigned)(z*32);
    if(encoded<depth[index]){
     float world_h=h*z,steep=s*z,level=3+l*z*9;
     int bank=world_h>88?2:((world_h>68||steep>.65f)?0:1);
     if(z>330){bank=2;level=7+(level-7)*fmaxf(0,(650-z)/320);}
     int shade=shade_level(level,(unsigned)x,(unsigned)y,2);
     rgb[index]=pal[bank*16+(shade>>1)+(shade&1)*8];depth[index]=(uint16_t)encoded;
    }
   }
   e0+=dx0;e1+=dx1;e2+=dx2;q+=qx;l+=lx;h+=hx;s+=sx;
  }
  w0+=dy0;w1+=dy1;w2+=dy2;qr+=qy;lr+=ly;hr+=hy;sr+=sy;
 }
}
static void mesh_triangle(mesh_vertex a,mesh_vertex b,mesh_vertex c,uint8_t *rgb,uint16_t *depth){
 mesh_vertex source[3]={a,b,c},clipped[4];unsigned count=0;
 for(unsigned i=0;i<3;i++){
  mesh_vertex p=source[i],q=source[(i+1)%3];int inside=p.z>=1,next=q.z>=1;
  if(inside)clipped[count++]=p;
  if(inside!=next)clipped[count++]=mesh_lerp(p,q,(1-p.z)/(q.z-p.z));
 }
 for(unsigned i=1;i+1<count;i++)mesh_raster(clipped[0],clipped[i],clipped[i+1],rgb,depth);
}
static void mesh_render(uint8_t *rgb,uint16_t *depth,unsigned fast){
 unsigned columns=fast?33:65;
 float cs=cosf(heading),sn=sinf(heading),cp=cosf(pitch),sp=sinf(pitch),cr=cosf(roll),sr=sinf(roll);
 float fx=sn*cp,fy=sp,fz=cs*cp;
 float rx=cs*cr+sn*sp*sr,ry=-cp*sr,rz=-sn*cr+cs*sp*sr;
 float ux=cs*sr-sn*sp*cr,uy=cp*cr,uz=-sn*sr-cs*sp*cr;
 memset(depth,255,256*192*sizeof *depth);
 for(unsigned y=0;y<192;y+=2)for(unsigned x=0;x<256;x+=2){
  float vertical=((float)y+1-96)/145,lateral=((float)x+1-128)/140;
  int shade=shade_level(10-(fy+ry*lateral-uy*vertical)*6,x,y,2);
  uint8_t color=pal[48+(shade>>1)+(shade&1)*8];
  rgb[y*256+x]=rgb[y*256+x+1]=rgb[(y+1)*256+x]=rgb[(y+1)*256+x+1]=color;
 }
 unsigned row=0;
 /* Entire rows below this bound are behind the near plane for every
  * possible terrain height (8..113), including banked views. */
 float max_dy=sp>=0?113-altitude:8-altitude;
 float forward=fmaxf(-80,(1-max_dy*sp)/cp-4);
 for(;;){
  mesh_vertex *vertices=mesh_rows[row&1];float extent=80+fmaxf(0,forward)*1.3f;
  for(unsigned col=0;col<columns;col++){
   TIMING_WORK(8);
   float across=((float)col/((columns-1)*.5f)-1)*extent,dx=cs*across+sn*forward,dz=-sn*across+cs*forward;
   float wx=px+dx,wz=pz+dz,hx,hz,h=height_gradient(wx,wz,&hx,&hz),dy=h-altitude;
   mesh_vertex v={dx*rx+dy*ry+dz*rz,dx*ux+dy*uy+dz*uz,dx*fx+dy*fy+dz*fz,
    (.8f-.5f*hx-.35f*hz)/sqrtf(1+hx*hx+hz*hz),h,hx*hx+hz*hz};vertices[col]=v;
  }
  if(row){
   mesh_vertex *previous=mesh_rows[(row-1)&1];
   for(unsigned col=0;col+1<columns;col++){
    mesh_triangle(previous[col],previous[col+1],vertices[col],rgb,depth);
    mesh_triangle(previous[col+1],vertices[col+1],vertices[col],rgb,depth);
   }
  }
  if(forward>=650)break;
  forward=fminf(650,forward+(fast?4:3)+fmaxf(0,forward)*(fast?.06f:.04f));row++;
 }
 /* Original 128x96 color sampling in land interiors; retain single-pixel
  * geometry/coverage at every silhouette. No 64x48 framebuffer shortcut. */
 for(unsigned y=0;y<192;y+=2)for(unsigned x=0;x<256;x+=2){
  unsigned i=y*256+x;
  if(depth[i]!=65535&&depth[i+1]!=65535&&depth[i+256]!=65535&&depth[i+257]!=65535)
   rgb[i+1]=rgb[i+256]=rgb[i+257]=rgb[i];
 }
}
