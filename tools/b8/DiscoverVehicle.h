// Discover Pro 9.2, VW Arteon quick guide p. 62, figure QM8007.
// Use the vehicle from the local Jetta artwork, preserving its aspect ratio.
static int dpTyres;
static int stateUnknown; // no door or bonnet reading, so nothing to conclude
static int dpMessageCount(void){
 int n=0;
 for(int i=0;i<6;i++)n+=(alerts12>>i)&1;
 return n;
}
static void dpStatusIcon(int x,int y,int n){
 sprite(n?dpArtWarning:dpArtCheck,x-19,y-19,-1);
}
// Interpolate the premultiplied pixel values before
// compositing to avoid broken edges at the smaller Discover dimensions.
// Compress silver highlights on the car in display space. Keep the black
// level, red lenses, cabin and all UI colours independent of this light.
static unsigned dpPaint(unsigned c){
 if(c<=40)return c;
 unsigned v=c-40;
 return 40+(v*(512-v)+256)/512;
}
// One scaled pixel, premultiplied: r, g, b, alpha.
static inline void dpSamplePixel(B8Sprite a,int u,int v,int exterior,uint8_t *out){
  int fx=u&255,fy=v&255;
  const uint8_t *src=art+a.offset+4*((v>>8)*a.w+(u>>8));
  const uint8_t *below=src+4*a.w;
  out[0]=out[1]=out[2]=out[3]=0;
  if(!(src[3]|src[7]|below[3]|below[7]))return;
  unsigned sum[4]={0};
  for(int t=0;t<4;t++){
   unsigned weight=(t&1?fx:256-fx)*(t&2?fy:256-fy);
   const uint8_t *p=src+4*((t&1)+a.w*(t>>1));
   for(int k=0;k<4;k++)sum[k]+=weight*p[k];
  }
  out[3]=(sum[3]+32768)>>16;
  if(!out[3])return;
  int metal=exterior&&sum[0]<=sum[1]+(16u<<16);
  for(int k=0;k<3;k++){
   unsigned val=(sum[k]+32768)>>16;
   out[k]=metal?dpPaint(val):val;
  }
}
static inline void dpBlendPixel(const uint8_t *s,int sx,int sy){
  if(!s[3]||(unsigned)sx>=800||(unsigned)sy>=480)return;
  uint8_t *d=pixels[sy][sx];
  if(s[3]==255){d[0]=s[0];d[1]=s[1];d[2]=s[2];return;}
  for(int k=0;k<3;k++){unsigned v=s[k]+d[k]*(255-s[3])/255;d[k]=v>255?255:v;}
}
// Pictures keep their size from one frame to the next. Scaling them again
// costs more than the rest of the page, so the last ones are kept ready.
enum { SCALED_BYTES=4<<20, SCALED=48 };
static uint8_t scaled_bytes[SCALED_BYTES];
static struct { unsigned offset;int w,h;size_t at,size; } scaled[SCALED];
static size_t scaled_next;
static int scaled_turn;
static const uint8_t *dpScaled(B8Sprite a,int w,int h,int exterior){
 static const uint8_t *from;
 if(from!=art){from=art;memset(scaled,0,sizeof scaled);}
 size_t size=(size_t)w*h*4;
 if(w<1||h<1||w>1024||size>SCALED_BYTES/2)return 0;
 for(int i=0;i<SCALED;i++)
  if(scaled[i].size&&scaled[i].offset==a.offset&&scaled[i].w==w&&scaled[i].h==h)return scaled_bytes+scaled[i].at;
 if(scaled_next+size>SCALED_BYTES)scaled_next=0;
 size_t at=scaled_next;
 for(int i=0;i<SCALED;i++)
  if(scaled[i].at<at+size&&at<scaled[i].at+scaled[i].size)scaled[i].size=0;
 // The processor of the unit has no division instruction: one per column.
 static int column[1024];
 for(int x=0;x<w;x++)column[x]=x*(a.w-1)*256/w;
 uint8_t *o=scaled_bytes+at;
 for(int y=0;y<h;y++)for(int x=0,v=y*(a.h-1)*256/h;x<w;x++,o+=4)dpSamplePixel(a,column[x],v,exterior,o);
 int i=scaled_turn++%SCALED;
 scaled[i].offset=a.offset;scaled[i].w=w;scaled[i].h=h;scaled[i].at=at;scaled[i].size=size;
 scaled_next=at+size;
 return scaled_bytes+at;
}
static void dpSpriteAt(B8Sprite a,int left,int top,int w,int h,int turn){
 int exterior=a.offset==dpFront.offset||a.offset==dpRear.offset||a.offset==dpProfile.offset;
 const uint8_t *ready=dpScaled(a,w,h,exterior);
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
  uint8_t one[4];const uint8_t *s=one;
  if(ready){s=ready;ready+=4;if(!s[3])continue;}
  else dpSamplePixel(a,x*(a.w-1)*256/w,y*(a.h-1)*256/h,exterior,one);
  int dx=x-w/2,dy=y-h/2;
  int sx=left+w/2+(turn==1?-dy:turn==2?-dx:turn==3?dy:dx);
  int sy=top+h/2+(turn==1?dx:turn==2?-dy:turn==3?-dx:dy);
  dpBlendPixel(s,sx,sy);
 }
}
static void dpVehicleSprite(B8Sprite a,int left,int top,int w,int h){
 dpSpriteAt(a,left,top,w,h,0);
}
// All views use the aspect ratio of the art, independently of the host window.
// Anchor the bottom of the tyres, not the centre of a padded image.
static int dpCarHeight(B8Sprite view,int w){
 return (view.h*w+view.w/2)/view.w;
}
static void dpCar(B8Sprite view,int cx,int floorY,int w){
 int h=dpCarHeight(view,w);
 int spread=w/25;
 for(int y=-spread;y<spread;y++)for(int x=-w/2;x<w/2;x++){
  int a=256-1024*x*x/(w*w)-256*y*y/(spread*spread);
  if(a>0)alpha_px(cx+x,floorY-spread/2+y,0,a*3/5);
 }
 dpVehicleSprite(view,cx-w/2,floorY-h+2,w,h);
}
static void dpReflection(int left,int right,int y,int height){
 for(int i=0;i<height;i++)for(int x=left;x<right;x++){
  int edge=x-left<right-1-x?x-left:right-1-x;
  int alpha=(edge<32?edge:32)*2*(height-i)/height;
  alpha_px(x,y+i,get(x,y-1-i),alpha);
 }
}
static void dpState(void){
 dpBase();
 grad(0,42,800,135,0x040405,0x202024);
 grad(0,177,800,216,0x1a1a1f,0);
 dpVehicleTitle(dpTyres?"Pressão dos pneus":"Estado do veículo");
 if(dpTyres){
  vt(28,144,"Pneus",1,0xffffff);
  vt(28,198,havePSI?"Simulação":"Sem dados",0,0xcdcdcd);
  tirePanel((alerts12>>2)&1);
  return;
 }
 int n=dpMessageCount();
 bBorder(24,110,298,45,0xceced0);
 if(n||!stateUnknown)dpStatusIcon(47,132,n);
 if(!n)vt(75,114,stateUnknown?"Sem dados.":"Nenhum registro.",1,stateUnknown?0xb4b6bd:0xffffff);
 else{
  const char *parts[]={"Motor","Câmbio","Pneus","Freios","Bateria","Óleo"};
  int first=0;while(first<5&&!(alerts12&(1u<<first)))first++;
  char s[32];snprintf(s,sizeof s,"%d %s",n,jText(n==1?"mensagem":"mensagens"));
  vt(75,114,s,1,0xffffff);vt(75,174,parts[first],0,0xe0e0e0);
  bArrow(294,132,1);
 }
 // The floor extends beneath the car when the desktop dock collapses.
 dpCar(dpFront,539,313,414);
 dpReflection(332,746,313,80);
}
