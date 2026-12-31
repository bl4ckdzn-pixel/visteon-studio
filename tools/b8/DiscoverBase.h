// Discover Pro MY18, adapted to the Visteon 800 × 480 framebuffer.
// Menu and Home are different surfaces. First page follows the Golf 7.5 Discover Pro (MY18, UK).
#ifdef VST_TELEMETRY
#include "../jetta_live/telemetry.h"
#endif
enum { DP_CLOCK=64,DP_WLAN,DP_VOICE,DP_ASSIST,DP_LOGO,DP_STATIONS,DP_IMAGES,
 DP_COMPASS,DP_TV,DP_BAND,DP_ADVANCED,DP_MANUAL,DP_SURFACE,DP_VOLUME,DP_UNITS,DP_SEATS };
enum { DP_FACE=1, DP_FEET=2, DP_GLASS=4 };
static int dpHeat[2],dpPanelReturn,dpRecirc,dpFlow=DP_FACE,dpLastFan=3;
static double dpPanelUntil,dpRearUntil;
static void bDraw(void);

static int dpMapPanel=1,dpSportCompact;
static int dpClock12,dpClockOffset,dpNavVol=60,dpVoiceVol=50,dpParking=35,dpSpeech=25;
static void dpTitle(const char *s);
static void dpPicker(void);
static int dpClockSeconds(void){
#ifdef VST_TELEMETRY
 int sec;
 return car_clock(&sec)&&sec>=0&&sec<86400?sec:-1;
#else
 return (uiTime+(int)last+dpClockOffset+86400)%86400;
#endif
}
#if defined(VST_TELEMETRY) && defined(VST_IN_PROCESS23)
static void status_icons23(int right);
#endif
static void dpStatusLine(void){
 grad(0,0,800,41,0x101113,0x020204);box(0,41,800,1,0x404042);
 int sec=dpClockSeconds();
 char time[32]="--:--";
 if(sec>=0){
  int t=sec/60,h=t/60;
  if(dpClock12)snprintf(time,sizeof time,"%d:%02d %s",h%12?h%12:12,t%60,h<12?"AM":"PM");
  else snprintf(time,sizeof time,"%02d:%02d",h,t%60);
 }
 vc(400,8,time,0,0xffffff);
 sprite(dpArtStatusCar,18,7,0xc3c5c7);
#ifdef VST_TELEMETRY
 // The current driving profile is not a measured vehicle signal.
 vt(art?52:18,8,"Veículo",0,0xe7e7e9);
 double outside;
 char temp[32]="-- °C";
 if(car_outside(&outside)&&isfinite(outside)){
  snprintf(temp,sizeof temp,"%.1f °C",outside);
  char *decimal=strchr(temp,'.');
  if(decimal&&jLang!=1)*decimal=',';
 }
 vt(780-measure(temp,0),8,temp,0,0xffffff);
#ifdef VST_IN_PROCESS23
 status_icons23(780-measure(temp,0));
#endif
#else
 vt(52,8,modes[profile],0,0xe7e7e9);
 vt(697,8,"21,0 °C",0,0xffffff);
#endif
}
static void dpBase(void){
 box(0,0,800,480,0);
 dpStatusLine();
}
static unsigned dpAccent(void){return menuTone==-1?0x489bff:accents[bstyle];}
static void dpLight(void){
 for(int x=215;x<585;x++){
  int a=185-abs(x-400);
  for(int y=0;y<10;y++)
   alpha_px(x,479-y,dpAccent(),a*a*(10-y)*(10-y)/15200);
 }
}
static void dpGray(int x,int y,int w){
 grad(x,y,w,60,0xc2c3c5,0xe6e7e8);
 box(x,y,w,1,0xf4f5f6);box(x,y+59,w,1,0x999a9b);
}
static void dpDot(int x,int y,int r,unsigned c){
 for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r)px(x+i,y+j,c);
}
static void dpVehicleTitle(const char *title){
 for(int i=0;i<2;i++){
  int cx=i?752:48;
  bBorder(cx-26,48,52,49,0xc1c1c1);bArrow(cx,72,i?1:-1);
 }
 vc(400,53,title,1,0xffffff);
}
static void dpInstrumentArrows(int cx){
 sprite(dpArtArrowUp,cx-19,96,0xffffff);
 sprite(dpArtArrowDown,cx-19,355,0xffffff);
}
static void dpPhotoIcon(int x,int y){
 sprite(dpArtPhotos,x-19,y-19,0xffffff);
}
static void smallIcon(B8Sprite s,int cx,int cy,int w,int quarter,int mask);
static B8Sprite dpProfileIcon(void){
 static const B8Sprite icons[]={dpMode0,dpMode1,dpMode2,dpMode3,dpMode4};
 return icons[profile];
}
static void dpMenu(void){
 const char *labels[]={"Rádio","Mídia","Car-Net","App-Connect","Telefone","Veículo","Navegação","Trânsito",
  "Aplicativos","Imagens","Ajustes","Modo de condução","Som","Climatização",0,0};
 const B8Sprite icon[]={dpArtRadio,dpArtMedia,dpArtOnline,dpArtConnect,dpArtPhone,dpArtCar,dpArtNav,dpArtTraffic,
  dpArtTV,dpArtPhoto,dpArtSetup,{0},dpArtSound,dpArtClimate,{0},{0}};
 box(0,0,800,480,0);
 for(int i=0;i<8;i++){
  int n=i+(bpage==9?8:0),x=55+180*(i%4),y=51+194*(i/4),cx=x+75;
  if(!labels[n])continue;
  grad(x,y,150,108,0x262729,0x080809);
  // Preserve the top edge used by the host's first-frame check.
  box(x,y,150,1,0x78797e);
  for(int j=0;j<108;j++){int c=fade(0x555557,0x141415,j*2);px(x,y+j,c);px(x+149,y+j,c);}
  if(n==11){
   // The profile artwork has extra transparent space below the road.
   smallIcon(dpProfileIcon(),cx,y+68,70,0,0);
   smallIcon(dpProfileIcon(),cx,y+66,70,0,0xddddde);
  }
  else sprite(icon[n],x,y,-1);
  unsigned hue=dpAccent();
  box(x,y+107,150,1,hue);shineColor(x,y+108,150,184,hue);
  vc(cx,y+119,labels[n],0,0xffffff);
 }
 for(int i=0;i<2;i++)dpDot(390+i*20,450,5,i==(bpage==9)?0xffffff:0x575757);
 dpLight();
}
