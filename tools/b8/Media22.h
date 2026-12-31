// Native 800x480 renderer. Resource order matches tools/media_5532.py.
// No audio paths, file names or device IDs cross into the ARM process.
enum { M22_BUTTON=58*39*4, M22_PICK=8*M22_BUTTON, M22_ICON=M22_PICK+3*39*39*4,
       M22_MODE=M22_ICON+3*72*72*4, M22_BG=M22_MODE+2*54*39*4,
       M22_FG=M22_BG+542*15*4, M22_BYTES=M22_FG+36*15*4 };
#include "media22_assets.h"
static uint8_t mediaArt[OEM_BYTES];
enum { U_MEDIA_SETUP=51,U_PHONE_SETUP,U_FM_SETUP,U_SOUND_SETUP,U_VOLUME_SETUP,
       U_SCREEN_SETUP,U_KEYS,U_CREDIT,U_SYSTEM,U_RESET,U_NAME,U_SCAN,U_CHOICES };
static int btEnabled=1,btAudio=1;
static void devices22(int mode);
static const char *mediaNames[]={"USB","AUX","Bluetooth"};
static int mediaSource, mediaPicker;
static double pickerStart;
static const double pickerMove=.19;
static struct transport22 { int playing,position,duration,number; } transport;
static void music16(const char *,int);

// Fixed-width decimal feedback from the isolated QEMU frontend. Time in ms.
// A partial record never changes the displayed state.
static int mediaRecord(const char *line, size_t count){
 if(count!=25||line[0]!='M'||(line[1]!='0'&&line[1]!='1'))return 0;
 int v[3]={0};
 for(int i=2;i<25;i++){
   if(line[i]<'0'||line[i]>'9')return 0;
   int j=i<11?0:i<20?1:2;
   v[j]=v[j]*10+line[i]-'0';
 }
 if(v[0]>v[1]||(!v[1]&&(v[2]||line[1]=='1')))return 0;
 transport=(struct transport22){line[1]-'0',v[0],v[1],v[2]};
 return 1;
}
static void mediaIcon(const uint8_t *src,int x,int y,int w,int h,int tint){
 for(int j=0;j<h;j++)for(int i=0;i<w;i++,src+=4){
  if(!src[3])continue;
  int rgb=tint<0?(src[0]<<16|src[1]<<8|src[2]):tint;
  alpha_px(x+i,y+j,rgb,src[3]);
 }
}
static int mediaColor(void){
#ifdef VST_UI23
 return dpAccent();
#else
 return menuTone==-1?0xca0924:(int)accents[bstyle];
#endif
}
static void mediaProgress(void){
 char left[24]="0:00",right[24]="-:--";
 int t=transport.position/1000,remaining=(transport.duration-transport.position+999)/1000;
 if(transport.duration){
   snprintf(left,sizeof left,"%d:%02d",t/60,t%60);
   snprintf(right,sizeof right,"-%d:%02d",remaining/60,remaining%60);
 }
 int sz=measure(right,1)>114?0:1;
 vc(78,sz?338:342,left,sz,0xffffff);
 vc(727,sz?338:342,right,sz,0xffffff);
 mediaIcon(mediaArt+M22_BG,128,348,542,15,0x696b6e);
 int fill=transport.duration?(int)lround(529.*transport.position/transport.duration):0;
 const uint8_t *p=mediaArt+M22_FG;
 for(int y=0;y<15;y++)for(int x=0;x<fill;x++){
   int at=x<2?8*y+6+x:x==fill-1?28*15+y*8:8*15+y*20+(x-2)%20;
   alpha_px(134+x,348+y,mediaColor(),p[4*at+3]);
 }
}
static const int sourceOrder[]={-1,0,2,1};
static const char *quickLabels[]={"Cartão SD","USB","Bluetooth","AUX"};
static void selectSource22(int row,int browse){
 int next=sourceOrder[row];if(next<0 || (next==2&&(!btEnabled||!btAudio)))return;
 mediaSource=next;
 music16("source",mediaSource);
 if(browse&&!next){
   if(transport.duration){bShow(U_QUEUE);return;}
   music16("open",0);
 }
 bShow(U_MEDIA);
}
static void setupIcon22(void){
 vc(754,402,"Ajustes",0,0xffffff);
 mediaIcon(OEM_GEARS,725,433,58,39,-1);
}
static void picker22(void){
#ifdef VST_UI23
 dpPicker();return;
#endif
 // Anchor the pointer to the centre of Fonte. Keep all four hit areas in
 // the same order as the full browser, including the unavailable SD slot.
 double t=fmax(0.,fmin(1.,(last-pickerStart)/pickerMove));
 int y0=396-(int)lround(244*t*(2.-t));
 if(y0>=396)return;
 for(int i=0;i<4;i++){
   int y=y0+i*61;
   if(y>=396)break;
   int h=y>335?396-y:61,k=sourceOrder[i];
   int color=k<0||(k==2&&(!btEnabled||!btAudio))?0x656565:0xffffff;
   box(15,y,281,h,0);
   if(i)box(23,y,265,1,0x898989);
   if(h>=51)mediaIcon(k<0?OEM_SD:mediaArt+M22_PICK+k*39*39*4,32,y+11,39,39,color);
   if(h>=47)vt(87,y+14,quickLabels[i],1,color);
 }
 bBorder(15,y0,281,397-y0,0xb0b0b0);
 for(int i=0;i<12;i++){
   box(54+i,396+i,23-i*2,1,0);px(54+i,396+i,0xc5c5c5);px(76-i,396+i,0xc5c5c5);
 }
}
// Real source shown in place of the local USB player of the preview.
static int mediaLoaded22;
static const char *mediaName22,*mediaTitle22,*mediaMessage22;
static void mediaPage22(void){
 int usb=!mediaSource||mediaLoaded22,loaded=mediaLoaded22||(usb&&transport.duration),playing=loaded&&transport.playing;
 bBase();box(0,42,800,438,0);
#ifdef VST_UI23
 if(mediaSource==1){
  mediaIcon(OEM_SPOT,0,94,800,299,0x808183);
  sprite(dpArtAux,357,78,-1);
 }else{
#endif
 mediaIcon(OEM_SPOT,0,96,800,299,0x858585);
#ifdef VST_UI23
 sprite(mediaSource?dpArtWireless:dpArtAlbum,495,66,-1);
#else
 mediaIcon(!mediaSource?OEM_COVER:mediaSource==1?OEM_LINE_IN:OEM_WIRELESS,504,75,242,282,-1);
#endif
 if(usb&&loaded){
   char title[32];snprintf(title,sizeof title,"Faixa %02d",transport.number);
   vt(32,69,mediaName22?mediaName22:"USB",1,0xbebebe);
   vt(32,111,mediaTitle22?mediaTitle22:title,1,0xffffff);
   for(int i=0;i<2;i++){
     int x=34+74*i;
     bBorder(x,277,61,45,playMode==i+1?mediaColor():0x5a5b60);
     mediaIcon(mediaArt+M22_MODE+i*54*39*4,x+4,280,54,39,playMode==i+1?mediaColor():-1);
   }
   mediaProgress();
 }else{
   vt(30,175,mediaMessage22?mediaMessage22:usb?"Nenhuma mídia disponível.":mediaSource==1?"Entrada AUX indisponível.":"Nenhum telefone conectado.",1,0xffffff);
   if(mediaSource!=1){
     bBorder(30,286,328,48,0x7c7c7c);
     mediaIcon(usb?mediaArt+4*M22_BUTTON:OEM_SEARCH,38,290,usb?58:39,39,-1);
     vt(104,293,usb?"Abrir áudio":"Buscar aparelhos",1,0xffffff);
   }
 }
#ifdef VST_UI23
 }
 box(0,393,800,1,mediaColor());
#else
 box(0,395,800,1,mediaColor());
#endif
 const char *titles[]={"Fonte","Seleção","Anterior",playing?"Pausar":"Reproduzir","Próxima"};
 int icons[]={5+mediaSource,4,2,playing,3};
 for(int i=0;i<5;i++){
   int cx=65+i*121,enabled=i<2||loaded;
#ifdef VST_UI23
   if(mediaSource==1&&i>=2)break;
   box(130+i*121,407,1,66,0x696969);
#else
   box(cx+66-i,407,1,66,0x696969);
#endif
   vc(cx,404,titles[i],0,enabled?0xffffff:0x737373);
   mediaIcon(!i&&usb&&!loaded?OEM_NOTE:mediaArt+icons[i]*M22_BUTTON,cx-29,433,58,39,enabled?-1:0x737373);
 }
 setupIcon22();
 if(mediaPicker){
   for(int y=0;y<395;y++)for(int x=0;x<800;x++)alpha_px(x,y,0,136);
   picker22();
 }
}
static void mediaTouch22(int x,int y){
 if(mediaPicker){
   mediaPicker=0;
   if(x>=15&&x<296&&y>=152&&y<396)selectSource22((y-152)/61,0);
   bShow(U_MEDIA);return;
 }
 if(y>=393){
   if(x<131){mediaPicker=1;pickerStart=last-.07;bShow(U_MEDIA);}
   else if(x<252)bShow(!mediaSource&&transport.duration?U_QUEUE:U_SOURCES);
   else if(x>=690)bShow(U_MEDIA_SETUP);
   else if(!mediaSource&&transport.duration&&x<615)music16(x<373?"previous":x<494?"play":"next",0);
 }else if(y<42&&x<200)bShow(0);
 else if(mediaSource==2&&x>=30&&x<358&&y>=286&&y<334)devices22(0);
 else if(!mediaSource){
   if(!transport.duration){
     if(x>=30&&x<358&&y>=286&&y<334)music16("open",0);
   }else if(y>=269&&y<=329&&x>=29&&x<174){
     int mode=x<102?1:2;playMode=playMode==mode?0:mode;
     music16("mode",playMode);bShow(U_MEDIA);
   }else if(y>=330&&y<388&&x>=128&&x<670){
     music16("seek",x<134?0:x>=662?1000:(x-134)*1000/528);
   }else if(x>=504&&x<746&&y>=75&&y<320)music16("play",0);
   else if(x<490&&y>=60&&y<220)bShow(U_QUEUE);
 }
}
