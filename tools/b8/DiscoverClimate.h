#include "DiscoverSeats.h"
// Front camera at the original aspect ratio. All vent origins are in
// screen pixels relative to the 772 × 386 image centred below the title.
// The outlets are known but the blower stage was not reported.
static int dpClimateBack;   // the page shows a back button, the pop-up does not
static int dpFanUnknown;
static void dpClimateCabin(void){
 sprite(dpCabinFront,(800-dpCabinFront.w)/2,48,-1);
}
typedef struct {
 int x,y,dx,dy,halfWidth,zone;
} DpVent;
typedef struct {
 int wheelX,wheelY,rx,ry;
 DpVent face[4],feet[2],glass[4];
} DpCabin;
static const DpCabin dpDashboard={
 248,241,96,85,
 {{152,195,-42,96,20,0},{374,190,-18,94,20,0},
  {439,190,42,94,20,1},{651,197,40,96,20,1}},
 {{297,320,-44,65,23,0},{510,320,46,65,23,1}},
 {{193,160,-21,-79,19,0},{315,156,-10,-80,19,0},
  {486,156,10,-80,19,1},{607,160,21,-79,19,1}}
};
static int dpTween(double stamp){
 double u=(stamp-dpChangeAt)/.58;
 return u<=0?0:u>=1?255:(int)(255*u*u*(3-2*u));
}
static unsigned dpAirTint(int temp){
 if(temp<33)temp=44;                       // not known: neutral
 if(!jAC&&temp<=44)return 0xb9dcf3;
 return fade(jAirColor(temp),temp<=44?0x005de6:0xe31c0f,132);
}
static unsigned dpJetColor(int zone,int mix){
 return fade(dpAirTint(dpOldTemp[zone]),dpAirTint(jTemp[zone]),mix);
}
// Filled, translucent direction arrows. The centre ridge and moving
// highlight belong to the same silhouette. Speed follows the fan setting.
static void dpAirJet(const DpVent *v,int phase,int fan16,int mix){
 unsigned color=dpJetColor(v->zone,mix);
 // Rotate each arrow in its own local coordinates so diagonal jets
 // retain a symmetric head. Fixed point keeps the per-pixel work small.
 int scale=1856+4*fan16;
 int dx=v->dx*scale/2304,dy=v->dy*scale/2304;
 int length=(int)hypot(dx,dy);
 int ax=dx*256/length,ay=dy*256/length;
 int w=v->halfWidth;
 // Advance two overlapping arrowheads along the jet. A new one grows
 // out of the vent while the preceding one dissolves at the far end.
 const int spacing=164;
 int lead=256-spacing+((phase&255)*spacing>>8);
 for(int y=(dy<0?dy:0)-w;y<=(dy>0?dy:0)+w;y++){
  for(int x=(dx<0?dx:0)-w;x<=(dx>0?dx:0)+w;x++){
   int along=x*ax+y*ay;
   if(along<0||along>=length*256)continue;
   int t=along/length,normal=x*ay-y*ax,d=abs(normal);
   if(d>w*256)continue;
   // A continuous, tapered trail connects each moving tip to its vent.
   // The three fine streaks brighten as the next wave travels past.
   int trail=w*(130+t/6);
   if(d<trail){
    int ridge=abs(d-trail*2/3);
    if(d<ridge)ridge=d;
    int crest=abs(lead-t);
    if(crest>spacing/2)crest=abs(crest-spacing);
    int glow=ridge<400?(400-ridge)/5:0;
    int alpha=(95+glow-crest/2)*(256-t)/256;
    alpha_px(v->x+x,v->y+y,fade(color,0xbdddff,glow),
             trail-d<256?alpha*(trail-d)/256:alpha);
   }
   for(int tip=lead;tip>t;tip-=spacing){
    int back=tip-t;
    if(back>=spacing)continue;
    int envelope=tip<80?tip*3:tip>192?(256-tip)*4:240;
    int half=back<60?w*back*256/60:w*(124+(spacing-back)/4);
    int edge=half-d;
    if(edge<=0)continue;
    int opacity=envelope*(344+fan16)/480;
    if(back>60)opacity=opacity*(spacing-back)/(spacing-60);
    if(t<30)opacity=opacity*(t+10)/40;
    int highlight=back<70?48-back/2:10;
    int k=highlight+(normal<0?21:2)+(edge<350?28:0);
    if(d<220)k+=27;
    alpha_px(v->x+x,v->y+y,fade(color,0xd6ecff,k),edge<256?opacity*edge/256:opacity);
   }
  }
 }
}
// Keep all paint, including arrow tips and antialiasing, behind the
// steering wheel. Copy the opaque foreground back from the clean cabin.
static void dpWheel(size_t stride){
#ifdef VST_B8_PREVIEW
 const int bytes=3;
#else
 const int bytes=v.bits_per_pixel/8;
#endif
 const DpCabin *c=&dpDashboard;
 for(int d=-c->ry;d<=c->ry;d++){
  int half=(int)(c->rx*sqrt(1.-(double)(d*d)/(c->ry*c->ry)))+1;
  size_t at=(c->wheelY+d)*stride+(c->wheelX-half)*bytes;
  memcpy(fb+at,saved+at,(2*half+1)*bytes);
 }
}
// The strip is read-only. Lay out just the functions that are running,
// with the heated seats pinned to the side of their respective occupant.
static int dpAirMoving(double now){
 return dpAirAt<dpChangeAt+.58 || now<dpChangeAt+.58;
}
static void dpIndicator(B8Sprite glyph,int x,int y,int anchorX,int anchorY,unsigned ink){
 dpAirSymbol(glyph,x-anchorX,y-anchorY,ink);
}
static void dpAirStatus(int fan16,int mix,double stamp){
 const unsigned amber=0xffc342,white=0xf3f5fa;
 const int cy=457,baseline=cy-14;
 box(0,434,800,2,dpAccent());
 // A short pulse in the separator acknowledges the change even when the
 // last indicator disappears. The confirmation stays above the strip.
 if(mix<255&&(dpOldFan!=jFan||dpOldSync!=jSync||dpOldAC!=jAC)){
  int half=400*(255-mix)/255;
  box(400-half,434,2*half,2,fade(white,dpAccent(),mix));
 }
 for(int i=0;i<2;i++)if(dpHeat[i]){
  dpIndicator(i?dpArtClimateHeatRight:dpArtClimateHeatLeft,i?772:28,cy,i?36:35,23,amber);
  dpHeatScale(i,i?729:71,cy,10);
 }
 // Reserve an icon slot only for an active outlet. Rear glass heating
 // works independently of the fan, as do the seat elements above.
 struct {int active;B8Sprite art;int ax,ay,width;} icons[]={
  {jFan&&(dpFlow&DP_FACE),ui_frontVW,17,14,54},
  {jFan&&(dpFlow&DP_FEET),ui_feetVW,17,14,54},
  {jFan&&dpRecirc,dpArtRecirc,26,21,70},
  {jFan&&(dpFlow&DP_GLASS),dpArtFrontGlass,19,17,56},
  {dpRearUntil>stamp,dpArtRearGlass,19,20,54}
 };
 const int count=sizeof icons/sizeof icons[0];
 int meter=51+(12*fan16+8)/16;
 int width=jFan?(jAuto?78:0)+(jAC?60:0)+meter+(jSync?78:0):0;
 for(int i=0;i<count;i++)if(icons[i].active)width+=icons[i].width;
 int x=400-width/2;
 if(jFan){
  if(jAuto){vc(x+39,baseline,"AUTO",0,white);x+=78;}
  if(jAC){
   vc(x+30,baseline,"A/C",0,white);
   int half=dpOldAC?24:24*mix/255;
   box(x+30-half,436,2*half,3,amber);
   x+=60;
  }
  dpIndicator(dpArtFan,x+21,cy,19,19,white);
  for(int i=0;i<7&&!dpFanUnknown&&16*i<fan16;i++){
   int h=5+3*i,pulse=16-abs(fan16-8-i*16);
   if(dpOldFan!=jFan&&mix<255&&pulse>0)h+=pulse/3;
   box(x+43+12*i,cy+12-h,9,h,fade(0,white,16*(fan16-i*16)));
  }
  x+=meter;
  if(jSync){
   vc(x+39,baseline,"SYNC",0,white);
   int half=dpOldSync?32:32*mix/255;
   box(x+39-half,436,2*half,3,amber);
   x+=78;
  }
 }
 for(int i=0;i<count;i++)if(icons[i].active){
  dpIndicator(icons[i].art,x+icons[i].width/2,cy,icons[i].ax,icons[i].ay,amber);
  x+=icons[i].width;
 }
}
static void dpZoneText(int mix){
 for(int i=0;i<2;i++){
  int cx=i?(dpClimateBack?651:721):79;
  char temp[24];
  dpTemperatureText(temp,jTemp[i]);
  vc(cx,7,temp,1,jFan?0xffffff:0xabaeb5);
  if(mix<255&&dpOldTemp[i]!=jTemp[i]&&dpOldSync==jSync){
   int dir=jTemp[i]>dpOldTemp[i]?1:-1,rise=dir*(mix-128)/17;
   for(int k=-5;k<=5;k++)for(int t=0;t<2;t++)
    alpha_px(cx+(i?-75:75)+k,23-rise+dir*abs(k)+t,dpJetColor(i,255),255-abs(mix*2-255));
  }
 }
}
static void dpAirFrame(double stamp,int fresh){
#ifdef VST_B8_PREVIEW
 const size_t stride=800*3;
#else
 const size_t stride=fix.line_length;
#endif
 if(fresh)memcpy(saved,fb,480*stride);
 else memcpy(fb,saved,480*stride);
 int mix=dpTween(stamp);
 int fan16=16*dpOldFan+(jFan-dpOldFan)*16*mix/255;
 dpAirStatus(fan16,mix,stamp);
 dpZoneText(mix);
 dpControlNotice(434,stamp,fan16);
 double dt=stamp-dpAirAt;dpAirAt=stamp;
 if(!jFan)return;
 const DpCabin *c=&dpDashboard;
 if(dt>0)dpAirPhase=fmod(dpAirPhase+dt*(.44+.2*fan16/16.),1.);
 int phase=(int)(dpAirPhase*256);
 if(dpFlow&DP_GLASS)for(int i=0;i<4;i++)dpAirJet(c->glass+i,phase+70-(i%2)*12,fan16,mix);
 if(dpFlow&DP_FACE)for(int i=0;i<4;i++)dpAirJet(c->face+i,phase-(i%2)*16,fan16,mix);
 if(dpFlow&DP_FEET)for(int i=0;i<2;i++)dpAirJet(c->feet+i,phase+140,fan16,mix);
 dpWheel(stride);
}
static void dpClimate(void){
 box(0,0,800,480,0);
 vc(400,7,"Climatização",1,0xffffff);
 dpClimateCabin();
 dpAirFrame(last,1);
}
