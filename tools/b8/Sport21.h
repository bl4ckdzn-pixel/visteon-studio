// PQ P0478T artwork, in its original pixel grid. No resizing via the menu atlas.
// The rotation pivot lies between the two middle pixels of a 254px square.
static void pqImage21(const uint8_t *src,int size,int cx,int cy){
 for(int y=0;y<size;y++)for(int x=0;x<size;x++,src+=4){
  if(!src[3])continue;
  unsigned rgb=src[0]<<16|src[1]<<8|src[2];
  if(src[3]==255)px(cx+x-size/2,cy+y-size/2,rgb);
  else alpha_px(cx+x-size/2,cy+y-size/2,rgb,src[3]);
 }
}

// PQ textures have straight alpha. Interpolate with alpha-weighted RGB
// so scaling a dial or rotating a pointer cannot leave a white fringe.
static inline void pqSample21(const uint8_t *src,int size,int u,int v,int x,int y){
 int fx=(u>>8)&255,fy=(v>>8)&255;
 const uint8_t *p=src+4*((v>>16)*size+(u>>16));
 unsigned sum=0,red=0,green=0,blue=0;
 for(int i=0;i<4;i++){
  const uint8_t *t=p+4*((i&1)+(i/2)*size);
  unsigned weight=(i&1?fx:256-fx)*(i&2?fy:256-fy)*t[3];
  sum+=weight;red+=weight*t[0];green+=weight*t[1];blue+=weight*t[2];
 }
 if(!sum)return;
 uint32_t rgb=(red/sum)<<16|(green/sum)<<8|(blue/sum);
 alpha_px(x,y,rgb,(sum+32768)>>16);
}

// The rotating pointer occupies only a small part of its bounding box.
static void pqHand21(int cx,int cy,double angle){
 const int c=(int)lround(cos(angle)*65536.),s=(int)lround(sin(angle)*65536.);
 // Texture 01764 is non-empty only at [118,136) x [35,80).
 int bx=cx+(int)lround(69.5*s/65536.),by=cy-(int)lround(69.5*c/65536.);
 for(int y=by-27;y<=by+27;y++){
  int start=bx-27,dx=(2*(start-cx)+1),dy=2*(y-cy)+1;
  int u=(253*65536+dx*c+dy*s)/2,v=(253*65536+dy*c-dx*s)/2;
  for(int x=start;x<=bx+27;x++,u+=c,v-=s){
   if(u<117*65536||u>=136*65536||v<34*65536||v>=80*65536)continue;
   pqSample21(pqHand,254,u,v,x,y);
  }
 }
}

#ifndef VST_VMF_ONLY
// Accelerated demonstration, confined to the QEMU instruments. The trip
// computer, physical inputs, and the other pages never receive these samples.
static double sportSince, sportSampleAt;
static int sportBackdrop;
static void sportValues(double t,double v[10],double *lateral,double *longitudinal) {
 double phase=t*(2.*3.14159265359/9.6);
 double pedal=.5-.5*cos(phase);
 double boost=.5-.5*cos(phase-.22);
 double road=.5-.5*cos(phase-1.12);
 double rpm=1250.+4260.*road;
 double torque=50.+242.*pedal;
 v[0]=.12+1.52*boost;
 v[1]=96.-4.*cos(phase*.5);
 v[2]=rpm*torque*3.14159265359/30000.;
 v[3]=rpm;
 v[4]=90.-2.*cos(phase*.5-.3);
 *lateral=.28*sin(phase*2.);
 *longitudinal=.36*sin(phase-1.12);
 v[5]=hypot(*lateral,*longitudinal);
 v[6]=torque;
 v[7]=28.+96.*road;
 v[8]=12.+84.*pedal;
 v[9]=1.3+v[2]*.21;
}
#endif
