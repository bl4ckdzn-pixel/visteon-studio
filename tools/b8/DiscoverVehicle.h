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
static inline void dpSampleSprite(B8Sprite a,int u,int v,int sx,int sy,int exterior){
  int fx=u&255,fy=v&255;
  const uint8_t *src=art+a.offset+4*((v>>8)*a.w+(u>>8));
  unsigned sum[4]={0};
  for(int t=0;t<4;t++){
   unsigned weight=(t&1?fx:256-fx)*(t&2?fy:256-fy);
   const uint8_t *p=src+4*((t&1)+a.w*(t>>1));
   for(int k=0;k<4;k++)sum[k]+=weight*p[k];
  }
  unsigned alpha=(sum[3]+32768)>>16;
  if(!alpha)return;
  unsigned bg=get(sx,sy),color=0;
  int metal=exterior&&sum[0]<=sum[1]+(16u<<16);
  for(int k=0;k<3;k++){
   unsigned val=(sum[k]+32768)>>16;
   if(metal)val=dpPaint(val);
   val+=((bg>>(16-8*k))&255)*(255-alpha)/255;
   color=(color<<8)|(val>255?255:val);
  }
  px(sx,sy,color);
}
static void dpSpriteAt(B8Sprite a,int left,int top,int w,int h,int turn){
 int exterior=a.offset==dpFront.offset||a.offset==dpRear.offset||a.offset==dpProfile.offset;
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
  int u=x*(a.w-1)*256/w,v=y*(a.h-1)*256/h;
  int dx=x-w/2,dy=y-h/2;
  int sx=left+w/2+(turn==1?-dy:turn==2?-dx:turn==3?dy:dx);
  int sy=top+h/2+(turn==1?dx:turn==2?-dy:turn==3?-dx:dy);
  dpSampleSprite(a,u,v,sx,sy,exterior);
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
