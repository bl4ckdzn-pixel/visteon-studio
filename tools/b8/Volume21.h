// Three-piece 5532 level rails decoded locally. Only the lab display uses these
// constants. Original HMI timing is not present in the artwork.
enum {V21_RAIL=48*11*4, V21_MUSIC=2*V21_RAIL, V21_MUTE=V21_MUSIC+39*39*4,
      V21_BYTES=V21_MUTE+39*27*4};
static uint8_t volumeArt[V21_BYTES];
static int lastAudible=65;
static double volumeAt,volumeUntil,volumeStart;
static const double volumeMove=.16,volumeHold=2.5;
static double volumeNow(double now){
 double t=(now-volumeAt)/volumeMove;
 if(now>=volumeUntil||t>=1)return audioLevel;
 return volumeStart+(audioLevel-volumeStart)*fmax(0.,t);
}
// Fit the floating rail to the actual header. The vehicle pages have a
// 42 px status line and essential controls immediately below it.
static int volumeHeight(void){
 switch(bpage){
#ifdef VST_UI23
  case U_COMFORT:case 18:return 48;
  case 10:case 20:case 21:return 62;
#else
  case 10:case 18:case 20:case 21:return 62;
#endif
  default:return 42;
 }
}
static void volumeKey(int change){
 if(bpage==U_SLEEP||bpage==U_PARK)return;
 volumeStart=volumeNow(last);
 if(audioLevel>0)lastAudible=audioLevel;
 audioLevel=change?(int)fmin(100,fmax(0,audioLevel+change)):(audioLevel?0:lastAudible);
 if(audioLevel>0)lastAudible=audioLevel;
 volumeAt=last;volumeUntil=last+volumeHold;
 // Do not redraw three dials before the first sample of an animation.
 if(bpage==U_VOLUME)audioChange();else sendMix();
}
static void volumeBlit(const uint8_t *src,int x,int y,int w,int h){
 for(int j=0;j<h;j++)for(int i=0;i<w;i++,src+=4){
   if(src[3])alpha_px(x+i,y+j,src[0]<<16|src[1]<<8|src[2],src[3]);
 }
}
// Repeat the original 28 px center. Preserve both end masks, but trim the
// six transparent columns outside each end so the meter reaches x=0 and 799.
static void volumeRail(int active,int length,int cy){
 const uint8_t *p=volumeArt+active*V21_RAIL;
 for(int y=0;y<11;y++){
  if(cy+y-5<0||cy+y-5>=volumeHeight())continue;
  for(int x=0;x<length;x++){
   int index;
   if(length>=8&&x<4)index=y*10+6+x;
   else if(length>=8&&x>=length-4)index=38*11+y*10+x-(length-4);
   else index=110+y*28+(x+24)%28;
   const uint8_t *src=p+4*index;
   if(!src[3])continue;
#ifdef VST_UI23
   uint32_t rgb=active?dpAccent():(src[0]<<16|src[1]<<8|src[2]);
#else
   uint32_t rgb=active?accents[bstyle]:(src[0]<<16|src[1]<<8|src[2]);
#endif
   alpha_px(x,cy+y-5,rgb,src[3]);
  }
 }
}
static void drawVolume21(double now){
 if(now>=volumeUntil||bpage==U_SLEEP||bpage==U_PARK)return;
 int h=volumeHeight(),cy=(h-3)/2;
 box(0,0,800,h,0x000000);
 if(audioLevel)volumeBlit(volumeArt+V21_MUSIC,381,cy-19,39,39);
 else volumeBlit(volumeArt+V21_MUTE,381,cy-13,39,27);
 volumeRail(0,800,h-2);
 volumeRail(1,(int)lround(volumeNow(now)*8.),h-2);
}
