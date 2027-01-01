/* Passat-style pages drawn inside the ARM guest. All measurements are virtual. */
#include <string.h>
typedef struct { unsigned offset; int w,h; } B8Sprite;
#include "b8_assets.h"
#ifdef VST_PQ_DIALS
#include "ui_assets.h"
#endif
static uint8_t *art;
static unsigned developerTaps;
static int settingsOffset;
#ifdef VST_PQ_DIALS
static int settingsClip, parentPanel[96];
static int nested(int p){
 switch(p){
 case 6:case 14:case 15:case 18:case 24:case 29:case 31:case 32:case 33:case 35:
 case 38:case 40:case 41:case 43:case 44:case 45:case 46:case 47:case 48:case 49:return 1;
 default:return 0;
 }
}
#endif
static int bpage, bstyle, option, individual[3]={2,2,2}, dialset[3]={1,0,2}, carColor;
static const char *modes[]={"Eco","Comfort","Normal","Sport","Individual"};
static const char *bnames[]={"Menu","Estado do veículo","Desde a partida","Monitor de desempenho","Modo de condução","Individual","Ajustes do veículo","Instrumentos","Simulador","Menu","Car-Net","Navegação","Trânsito","Cores da tela","Tela de inicialização","Laptimer","Home","Abertura"};
static const uint32_t vivid[]={0x00a6ff,0xff1837,0x00ff68,0xff6700,0xffffff,0x00ffe1,0xa641ff,0xff159d,0xffd000,0x00daff};
static uint32_t accents[10];
// -1 keeps the per-function palette. The choice is independent of the drive mode.
static int menuTone=-1, choosingTone;
static const uint32_t tones[]={
 0xff3032,0xff6725,0xffac23,0xffd544,0x82d647,0x21c67e,0x12c4cb,0x249bed,0x4762ee,0x9654ff,0xe53796,0xf2f4ff,
 0xb90e23,0xc53b13,0xc37a14,0xc39728,0x4e9e23,0x048e58,0x018388,0x0069ba,0x3546bb,0x6937b8,0xb51c66,0x9da6b5
#ifdef VST_UI23
 // The palette of the color page, named in pages23.h. Each is a different color.
 ,0xff1414,0xb02c4c,0xff7d6e,0xffc2a0,0xff6a00,0xb5623a,0xffa200,0xc2a050,
 0xffe600,0xfff2c8,0xc0f000,0x86903a,0xc2e0a0,0x1fd83a,0x009a5a,0x8cf8c8,
 0x00c8b0,0x2a7f8c,0x00e1ff,0xc8eeff,0x489bff,0x2450ff,0x8ba4b2,0xc0b0ff,
 0x865cff,0xc02aff,0x84489c,0xff3cf0,0xffb4d4,0xff2d8c,0xffffff,0xa8a8a8
#endif
};
#ifdef STUDIO_HD
#include "StudioHD.h"
#endif
#include "JLanguages.h"
static uint32_t fade(uint32_t a,uint32_t b,int k){
 if(k<0)k=0;if(k>255)k=255;
 uint32_t r=((a>>16)*(255-k)+(b>>16)*k)/255;
 uint32_t g=(((a>>8)&255)*(255-k)+((b>>8)&255)*k)/255;
 return (r<<16)|(g<<8)|(((a&255)*(255-k)+(b&255)*k)/255);
}
#include "VisualOptions.h"
static void sprite(B8Sprite s,int x,int y,int mask){
 if(!art || s.offset+4u*s.w*s.h>B8_BYTES)return;
#ifdef STUDIO_HD
 if(inkSprite(s,x,y,mask))return;
#endif
 const uint8_t *p=art+s.offset;
#ifdef VST_UI23
 // Most of a background is opaque: copy whole runs instead of blending.
 int recolor=s.offset==b8_ring.offset;
#endif
 for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++,p+=4){
#ifdef VST_UI23
  if(p[3]==255&&mask<0&&!recolor&&x+i>=0&&y+j>=0&&x+i<800&&y+j<480){
   int n=1,room=s.w-i<800-x-i?s.w-i:800-x-i;
   while(n<room&&p[4*n+3]==255)n++;
   uint8_t *d=pixels[y+j][x+i];
   for(int k=0;k<n;k++){d[3*k]=p[4*k];d[3*k+1]=p[4*k+1];d[3*k+2]=p[4*k+2];}
   i+=n-1;p+=4*(n-1);continue;
  }
#endif
  if(!p[3]||x+i<0||y+j<0||x+i>=800||y+j>=480)continue;
  if(mask>=0){alpha_px(x+i,y+j,mask,p[3]);continue;}
  int a=255-p[3];unsigned c=a?get(x+i,y+j):0;
  unsigned r=p[0]+(c>>16)*a/255,g=p[1]+((c>>8)&255)*a/255,b=p[2]+(c&255)*a/255;
  unsigned rgb=r<<16|g<<8|b;
#ifdef VST_PQ_DIALS
  if(s.offset==b8_ring.offset && b>r+32 && g>r+12)
    rgb=fade(0x010101*r,accents[bstyle],b-r);
#endif
  px(x+i,y+j,rgb);
 }
}
static void grad(int x,int y,int w,int h,int a,int b){
#ifdef STUDIO_HD
 if(x==0&&y==0&&w==800&&h>=393)inkCount=0;
#endif
 for(int j=0;j<h;j++)box(x,y+j,w,1,fade(a,b,j*255/h));
}
static void shineColor(int x,int y,int w,int strength,unsigned hue){
  int half=w/2;
 for(int i=-half;i<half;i++){
  int k=255-abs(i)*255/half; k=k*k/255;
  int xx=x+half+i;
  for(int j=-12;j<=12;j++){
   int m=13-abs(j);
   alpha_px(xx,y+j,hue,(unsigned)(k*strength*m*m/(169*255)));
  }
  px(xx,y,fade(0x28303b,hue,k));
  if(k>140)alpha_px(xx,y,0xe4f6ff,(k-140)*2);
 }
}
static void shine(int x,int y,int w,int strength){shineColor(x,y,w,strength,accents[bstyle]);}
static void bArrow(int x,int y,int dir){
#ifdef VST_PQ_DIALS
 sprite(dir<0?ui_back:ui_next,x-12,y-12,-1);
#else
 for(int i=-10;i<=10;i++)box(x+dir*(5-abs(i))-1,y+i,3,1,0xf4f4f4);
#endif
}
static void bBorder(int x,int y,int w,int h,unsigned c){
 box(x,y,w,1,c);box(x,y+h-1,w,1,c);box(x,y,1,h,c);box(x+w-1,y,1,h,c);
}
static int modeInfo;
static int facePQ[3]={0,1,0};
#ifdef VST_PQ_DIALS
// Widget layers come from the same HTML as the desktop preview. Each strip
// has an independently rendered state. The guest owns navigation and values.
static void drawPart(HTMLPart part){
 if(part.offset>B8_BYTES||part.runs>(B8_BYTES-part.offset)/6)return;
 const unsigned char *p=art+part.offset;
 int at=0;
 for(unsigned i=0;i<part.runs;i++,p+=6){
  int count=p[0]+(p[1]<<8)+((p[2]&127)<<16);
  if(at+count>part.w*part.h)return;
  if(p[2]&128){at+=count;continue;}
  unsigned rgb=p[3]+(p[4]<<8)+(p[5]<<16);
  // Only recolor accent pixels in control artwork. Leave photography,
  // logos, warning colors and the face artwork in their original palette.
  int r=rgb>>16,g=(rgb>>8)&255,b=rgb&255;
  if(part.y>=393){
    // Common neutral surface for all pre-rendered footers, with a subtle
    // tint on selected controls. Preserve the luminance of white glyphs.
    int low=r<g?r:g;if(b<low)low=b;
    int high=r>g?r:g;if(b>high)high=b;
    if(high-low>14&&low<40)rgb=fade(0x06070a,accents[bstyle],high>95?28:high/3);
    else if(high<40)rgb=0x06070a;
  }else if(rgb==0xe6ad3f)rgb=accents[bstyle];
  else if((bpage==24||bpage==25||bpage==28||bpage==45||bpage==46||bpage==47||bpage==48)
    && (bpage!=25||part.y>=300||b>135) && b>r+7 && g>r && 10*(g-r)>4*(b-r) && 10*(g-r)<9*(b-r))
     rgb=fade(0x010101*r,accents[bstyle],(b-r)*255/233);
  int x=at%part.w,y=at/part.w;
  at+=count;
  while(count--){
    int py=y+part.y;
    if(!settingsClip||(py>=104&&py<393)){
      unsigned color=rgb;
      if(py>=381&&py<393&&b>r+4&&b>g&&b<100&&bpage!=1&&bpage!=39)
        color=fade(0x06070a,accents[bstyle],(b-r)/2);
      px(x+part.x,py,color);
    }
    if(++x==part.w){x=0;y++;}
  }
 }
}
#endif
#ifdef VST_UI23
#include "DiscoverBase.h"
#endif
static void bBase(void){
#ifdef VST_UI23
 dpBase();return;
#endif
 grad(0,0,800,480,0x131418,0x030407);
#ifdef VST_PQ_DIALS
 int tm=((uiTime+(int)last)/60)%1440;
 drawPart(html_status[profile]);
 drawPart(html_hour[tm/60]);drawPart(html_minute[tm%60]);
#else
 grad(0,0,800,40,0x101115,0x040508);
 box(0,40,800,1,0x343538);
 // Running virtual clock, like the rest of the trip computer.
 int tm=((uiTime+(int)last)/60)%1440;
 char t[16];snprintf(t,sizeof t,"%02d:%02d",tm/60,tm%60);
 sprite(b8_mini_car,14,3,0xf2f3f5);
 vt(59,3,modes[profile],1,0xffffff);vc(400,2,t,1,0xfafafa);
 vt(686,2,"21,0 °C",1,0xf8f8fa);
#endif
}
static void top(void){
 bBase();
#ifdef VST_PQ_DIALS
 if(bpage==3){
   grad(0,42,800,351,0x030305,0x000000);
   bBorder(15,47,60,40,0x55585b);bArrow(45,67,-1);
   bBorder(725,47,60,40,0x55585b);bArrow(755,67,1);
   vc(400,47,bnames[3],1,0xffffff);
   return;
 }
#endif
 bBorder(16,49,61,53,0x737479);bArrow(47,75,-1);
 vc(400,52,bnames[bpage],2,0xffffff);
 bBorder(724,49,60,53,0x737479);bArrow(754,75,1);
}
static void item(int n,int count,const char*name,B8Sprite ic,int sel){
 int x=n*800/count,w=(n+1)*800/count-x;
 box(x,395,w,85,0x06070a);
 if(n)box(x,405,1,62,0x57595d);
 if(sel)grad(x+1,395,w-2,84,fade(0x06070a,accents[bstyle],24),fade(0x06070a,accents[bstyle],10));
 vc(x+w/2,399,name,0,0xffffff);sprite(ic,x+w/2-19,433,0xf7f7f8);
}
static void bFooter(void){
 box(0,393,800,1,fade(0x6c6d70,accents[bstyle],166));
 item(0,5,"Menu",b8_mini_pick,0);item(1,5,(bpage==1||bpage==2||bpage==3||bpage==40||bpage==41)?"Seleção":"Veículo",b8_mini_car,bpage==1);
 item(2,5,"Viagem",b8_mini_gas,bpage==2);item(3,5,"Sport",b8_mini_flag,bpage==3||bpage==7);
 item(4,5,"Ajustes",b8_mini_gear,bpage==6||bpage==8);
}
static void bHome(void){
#ifdef VST_UI23
 dpMenu();return;
#endif
 grad(0,0,800,480,0x080809,0x000000);
 const char *labels[]={"Rádio","Mídia","Car-Net","App-Connect","Telefone","Veículo","Navegação","Trânsito",
 "Som","Viagem","Sport","Modos","Cores","Ajustes","Home","Configuração"};
 B8Sprite ico[]={b8_radio,b8_media,b8_net,b8_connect,b8_phone,b8_auto,b8_navigation,b8_traffic,
 b8_sound,b8_journey,b8_performance,b8_sport,b8_lighting,b8_welcome,b8_instruments,b8_setup};
#if defined(STUDIO_HD) || defined(VST_PQ_DIALS)
 labels[13]="Manutenção";labels[15]="Ajustes";
#endif
 for(int i=0;i<8;i++){
  int cx=109+(i%4)*194,y=51+194*(i/4),j=i+8*(bpage==9);
  int x=cx-75;
  grad(x,y,150,111,0x38383b,0x0c0c0e);
  for(int k=0;k<110;k++){
    int col=fade(0x77777d,0x313239,k*2);
    px(x,y+k,col);px(x+149,y+k,col);
  }
  box(x,y,150,1,0x78797e);
  sprite(ico[j],cx-35,y+25,0xfafafc);
  // Function colors stay fixed when the driving profile changes.
  static const unsigned colors[]={0xf14728,0xf14728,0x3980ea,0xf14728,
      0x35bc8a,0xf2b438,0x3980ea,0x3980ea,
      0xf14728,0xf2b438,0xf2b438,0xf2b438,0x91979e,0xf2b438,0x91979e,0x91979e};
  unsigned hue=fade(0,menuTone==-1?colors[j]:menuTone==-2?vivid[bstyle]:tones[menuTone],102+brightness*17);
  box(x,y+109,150,3,hue);
  shineColor(x+1,y+111,148,222,hue);
  vc(cx,y+119,labels[j],1,0xf9f9fa);
 }

 for(int f=0;f<2;f++) {
   int selected=(f==(bpage==9));
   for(int u=-6;u<=6;u++)for(int v=-6;v<=6;v++)
     if(u*u+v*v<=34)px(388+24*f+u,450+v,selected?(menuTone==-1?0xffbf37:accents[bstyle]):0x636365);
 }
  bArrow(bpage==9?40:760,450,bpage==9?-1:1);
}
static void bNum(char* buf,int size,double v,int decimal){
 snprintf(buf,size,decimal==2?"%.2f":decimal?"%.1f":"%.0f",v);
 for(char *p=buf;*p;p++)if(*p=='.')*p=',';
}
static void bRow(int i,const char*label,const char*value,B8Sprite ic){
 int y=112+i*68;grad(22,y,756,62,0x33353a,0x16171a);
 bBorder(22,y,756,62,0x676a70);sprite(ic,40,y+13,0xeeeeef);
 vt(99,y+15,label,1,0xffffff);
 vt(722-measure(value,1),y+15,value,1,0xe1e3e5);bArrow(749,y+30,1);
}
#ifdef VST_PQ_DIALS
#include "pq_dials.h"
// Use the same local assets for the compact Home and gauge controls.
static void smallIcon(B8Sprite s,int cx,int cy,int w,int quarter,int mask){
 if(!s.w||!s.h||w<=0||s.offset+4u*s.w*s.h>B8_BYTES)return;
 int h=(s.h*w+s.w/2)/s.w;
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){
   int i=(2*x+1)*s.w/(2*w),j=(2*y+1)*s.h/(2*h);
   const uint8_t *p=art+s.offset+4*(j*s.w+i);
   if(!p[3])continue;
   int dx=x-w/2,dy=y-h/2;
   int xx=cx+(quarter==1?-dy:quarter==2?-dx:quarter==3?dy:dx);
   int yy=cy+(quarter==1?dx:quarter==2?-dy:quarter==3?-dx:dy);
   if(mask>=0){alpha_px(xx,yy,mask,p[3]);continue;}
   unsigned a=255-p[3],c=get(xx,yy);
   unsigned r=p[0]+(c>>16)*a/255,g=p[1]+((c>>8)&255)*a/255,b=p[2]+(c&255)*a/255;
   px(xx,yy,(r<<16)|(g<<8)|b);
 }
}
#ifdef VST_UI21
#include "Sport21.h"
#else
static void pqTexture(const unsigned char *src,int size,int cx,int cy,double angle){
 const double ca=cos(angle)/.93,sa=sin(angle)/.93;
 for(int y=-size/2;y<(size+1)/2;y++)for(int x=-size/2;x<(size+1)/2;x++){
   int u=(int)(x*ca+y*sa+size/2+.5),v=(int)(y*ca-x*sa+size/2+.5);
   if(u<0||v<0||u>=size||v>=size)continue;
   const unsigned char *p=src+4*(v*size+u);
   if(p[3])alpha_px(cx+x,cy+y,(p[0]<<16)|(p[1]<<8)|p[2],p[3]);
 }
}
#endif
#endif
#ifdef VST_UI23
#include "DiscoverSport.h"
#endif
static void bDial(int n,int kind){
#ifdef VST_UI23
 dpDial(n,kind);return;
#endif
 int x=10+n*264;double r=response_factor(),v1=load*.0165*r+speed/360.;
 double rpm=800+speed*(14+4*r)+load*25*r,kw=load*1.18*r;
 double vv[]={v1,86+load*.23*r,kw,rpm,88+load*.08,0,kw*60000/(2*3.14159265359*rpm),speed,load,fuel_rate()};
 double max[]={2.5,160,200,8000,130,1.5,500,280,100,40};
 const char*name[]={"Pressão do turbo","Óleo","Potência","Rotação","Arrefecimento","Força G","Torque","Velocidade","Carga do motor","Consumo"};
 const char*unit[]={"bar","°C",powerUnit(),"rpm","°C","g",torqueUnit(),speedUnit(),"%","l/h"};
 int cy=230,cx=x+125;
#ifdef VST_PQ_DIALS
#ifdef VST_UI21
 cx=138+262*n;cy=222;
 // Both selectors share the same axis, clear of the bezel and the legend.
 if(sportBackdrop){
   smallIcon(ui_next,cx+105,111,24,3,-1);
   smallIcon(ui_next,cx+105,334,24,1,-1);
   if(kind==5)pqImage21(pqForce,254,cx,cy);
   else if(facePQ[n]==2)pqImage21(pqDial,231,cx,cy);
   else pqImage21(facePQ[n]==1?pqRed:pqBlack,254,cx,cy);
   return;
 }
 double lat,lon;
 sportValues(sportSampleAt-sportSince,vv,&lat,&lon);
#else
 cx=138+262*n;cy=241;
 smallIcon(ui_next,cx,108,27,3,-1);
 smallIcon(ui_next,cx+118,375,27,1,-1);
#endif
#endif
   if(kind==5){
#ifdef VST_UI21
     // The G-meter background is part of the static layer.
#elif defined(VST_PQ_DIALS)
     smallIcon(b8_gForce,cx,cy,220,0,-1);
#else
     sprite(b8_gForce,cx-119,cy-119,-1);
#endif
     double lateral=(load-30)*.0075,longitudinal=(speed-60)*.005;
#ifdef VST_UI21
     lateral=lat;longitudinal=lon;
#endif
     char grav[24];bNum(grav,24,sqrt(lateral*lateral+longitudinal*longitudinal),2);
#ifdef VST_UI21
     double len=hypot(lateral,longitudinal),gain=len>1.5?106./len:106./1.5;
     int mx=cx+(int)lround(lateral*gain),my=cy+(int)lround(longitudinal*gain);
     for(int dy=-7;dy<=7;dy++)for(int dx=-7;dx<=7;dx++){
       int d=dx*dx+dy*dy;
       if(d<49)alpha_px(mx+dx,my+dy,0xff2521,d<36?255:(49-d)*19);
     }
     vc(cx,cy+46,grav,1,0xffffff);vc(cx,cy+78,"g",0,0xffffff);
     vc(cx,355,"Força G",0,0xffffff);return;
#else
     vc(cx,cy-39,grav,3,0xffffff);vc(cx,cy+24,"g",1,0xffffff);
     int mx=cx+(int)(lateral*170.),my=cy-74+(int)(longitudinal*39.);
     for(int yy=-5;yy<=5;yy++)for(int xx=-5;xx<=5;xx++)if(xx*xx+yy*yy<=25)px(mx+xx,my+yy,0xfe3723);
     vc(cx,cy+120,"Força G",0,0xdde1e7);return;
#endif
   }

 int face=facePQ[n];
 double v=vv[kind],a=(-135.+270.*fmin(1.,v/max[kind]))*3.14159265359/180.;
#ifdef VST_UI21
 pqHand21(cx,cy,a);
#elif defined(VST_PQ_DIALS)
 if(face==2)pqTexture(pqDial,231,cx,cy,0);
 else smallIcon(face==1?b8_redscale:b8_scale,cx,cy,232,0,-1);
 pqTexture(pqHand,254,cx,cy,a);
#else
 sprite(face==1?b8_redscale:b8_scale,x,cy-125,-1);
 a+=3.14159265359/2;
 double co=cos(a),si=sin(a);
 for(int py=-110;py<=110;py++)for(int xx=-110;xx<=110;xx++){
   double t=co*xx+si*py;if(t<68.||t>109.)continue;
   double width=4.7-(t-68.)*.08-fabs(co*py-si*xx);
   if(width>0)alpha_px(cx+xx,cy+py,width>1.9?0xff7554:0xf51c07,(unsigned)(fmin(width,1.)*255));
 }
#endif
 // The needle follows the base value regardless of display units.
 double shown=kind==2?displayPower(v):kind==6?displayTorque(v):kind==7?displayDistance(v):v;
 char num[32];bNum(num,sizeof num,shown,kind==0?2:(kind==6&&(unitMask&2))||kind==9?1:0);
 int size=measure(num,2)<=103?2:1;vc(cx,cy-(size==2?37:31),num,size,0xffffff);
 vc(cx,cy+7,unit[kind],0,0xe5e9f1);
 const char *label=jText(name[kind]);
 B8Sprite icon=kind==1?b8_mini_oil:kind==4?b8_mini_coolant:(B8Sprite){0};
#ifdef VST_PQ_DIALS
 if(kind==2)icon=b8_mini_engine;
#ifdef VST_UI21
 int extra=icon.w?icon.w+5:0;
 int left=cx-(measure(label,0)+extra)/2;
 if(icon.w)sprite(icon,left,350,0xffffff);
 vt(left+extra,355,label,0,0xffffff);
#else
 int extra=icon.w?32:0;
 int left=cx-(measure(label,0)+extra)/2;
 if(icon.w)smallIcon(icon,left+13,374,27,0,0xffffff);
 vt(left+extra,361,label,0,0xffffff);
#endif
#else
 int z=measure(label,1)+(icon.w?44:0)>248?0:1;
 int left=cx-(measure(label,z)+(icon.w?44:0))/2;
 if(icon.w)sprite(icon,left,354,0xffffff);
 vt(left+(icon.w?44:0),z?355:359,label,z,0xffffff);
#endif
}


static void bButton(int x,int y,int w,int h,const char*t,int activeBtn){
 grad(x,y,w,h,activeBtn?0xd6dade:0x373940,activeBtn?0x909399:0x09090d);
 bBorder(x,y,w,h,activeBtn?0xffffff:0x6a6a6e);vc(x+w/2,y+(h-30)/2,t,1,activeBtn?0x07080b:0xf2f2f3);
}
#include "Personalization.h"
static void bShow(int);
static void bLaunch(const char*);
#include "Jetta.h"
static int inspection=0;
static unsigned alerts12=1u<<5; // Demonstration only. Oil service initially highlighted.
static int inspectKnown=63;
static int inspectRead;
static void transparentCar(int x,int y,int part){
 if(part<0||part>=6)return;
#ifdef STUDIO_HD
 // Browser mode supplies the original full-resolution textures.
 sprite(b8_sedan,x,y,-1);
#else
 const unsigned char*body=art+b8_inspection.offset;
 // Green only for a part that was approved. Read or unread parts are silver.
 const int warn=(alerts12>>part)&1;
 const int look=warn?1:(inspectRead>>part&1)||!(inspectKnown>>part&1)?2:0;
 static const uint32_t finish[3][6]={
   {0x051310,0x076335,0x20b95a,0x61da8d,0xb3f4cc,0xf1fff8},
   {0x1a0f04,0x935502,0xeba609,0xffd031,0xffeb9d,0xfffbe4},
   {0x101214,0x4a4f55,0x8b9198,0xb9bec4,0xe0e3e6,0xffffff}};
 unsigned tone[16];
 for(int i=0;i<16;i++){
    const unsigned k=i<15?i/3:4;
    tone[i]=fade(finish[look][k],finish[look][k+1],(i-3*k)*85);
 }
 for(int w=0;w<223;w++){
   for(int u=0;u<468;u++,body+=4){
     const int xx=x+u,yy=y+27+w;
     if(xx<0||xx>=800||yy<0||yy>=480||!body[3])continue;
     const unsigned luma=(body[0]+2u*body[1]+body[2])>>2;
     if(body[3])alpha_px(xx,yy,0x010101u*luma,body[3]*3/4);
     if(part==2||part==3){
       // Follow the two visible sidewalls in the body photograph itself.
       // The detached wheel atlas uses a different camera angle.
       int rear=u>340;
       int dx=u-(rear?419:224),dy=w-(rear?137:179);
       dx+=dy/9;
       int radial=dx*dx*1000/(rear?900:1444)+dy*dy*1000/(rear?1600:2209);
       int rimX=dx-(rear?9:10);
       int rim=rimX*rimX*1000/(rear?289:484)+dy*dy*1000/(rear?900:1156);
       if(part==3){
         // Discs lie behind the spokes, concentric with the two visible hubs.
         if(rim>=38&&rim<=630)alpha_px(xx,yy,tone[5+luma/25],luma>140?95:218);
       }else if(radial<=965&&rim>=980)
         alpha_px(xx,yy,tone[4+luma/24],body[3]*4/5);
     }else if(part==0||part==1||part==4){
       const int channel=part==0?1:part==1?2:0;
       int peak=body[channel],a=body[(channel+1)%3],b=body[(channel+2)%3];
       int delta=peak-(a>b?a:b);
       int area=part==4?(u>=156&&u<=191&&w>=99&&w<=128):(u<195&&w>90&&w<185);
       if(area&&delta>5)
         alpha_px(xx,yy,tone[peak/16],delta>35?245:(delta-5)*8);
     }else{
       // Oil is indicated in the lower area of the engine in this view.
       int dx=u-106+(w-164)/3,dy=w-164;
       int green=(int)body[1]-((int)body[0]+body[2])/2;
       if(abs(dx)<32&&abs(dy)<15&&green>3)
         alpha_px(xx,yy,tone[5+luma/26],green>15?230:green*14);
     }
   }
 }
#endif
}
#ifdef VST_PQ_DIALS
// Use the very same top view as ParkPilot. Rotate the nose from left to up.
// Side is the driver's perspective looking forward, independent of steering.
static void tirePanel(int warn){
#ifdef VST_UI23
 const B8Sprite s=dpRoof;
#else
 const B8Sprite s=ui_roof;
#endif
 const int height=252,width=(s.h*height+s.w/2)/s.w;
 const int left=530-width/2,top=100;
 if(art && s.offset+4u*s.w*s.h<=B8_BYTES){
   for(int y=0;y<height;y++)for(int x=0;x<width;x++){
     // Average four premultiplied samples before compositing narrow trim.
     unsigned mix[4]={0};
     for(int j=1;j<=3;j+=2)for(int k=1;k<=3;k+=2){
       int sx=(4*y+j)*s.w/(4*height),sy=s.h-1-(4*x+k)*s.h/(4*width);
       const uint8_t *p=art+s.offset+4*(sy*s.w+sx);
       for(int ch=0;ch<4;ch++)mix[ch]+=p[ch];
     }
     if(!mix[3])continue;
     unsigned a=1020-mix[3],c=get(left+x,top+y);
     unsigned r=(mix[0]+(c>>16)*a/255)/4;
     unsigned g=(mix[1]+((c>>8)&255)*a/255)/4;
     unsigned b=(mix[2]+(c&255)*a/255)/4;
     px(left+x,top+y,(r<<16)|(g<<8)|b);
   }
 }
 static const char *const labels[]={"Dianteiro esquerdo","Dianteiro direito","Traseiro esquerdo","Traseiro direito"};
 for(int i=0;i<4;i++){
   int right=i%2,cx=right?699:360,cy=i<2?154:300;
   vc(cx,cy-48,labels[i],0,0xd0d3d9);
   int end=right?left+width-8:left+8;
   box(right?end:cx+55,cy,abs(end-(right?cx-55:cx+55)),1,0x858a90);
   box(end-2,cy-2,5,5,0xe1e4ea);
   if(havePSI){
     char v[12];snprintf(v,sizeof v,"%d",tirePSI[i]);
     int x=cx-(measure(v,3)+7+measure("PSI",0))/2;
     vt(x,cy-25,v,3,0xffffff);
     vt(x+measure(v,3)+7,cy+3,"PSI",0,0xc9cdd3);
   }else vc(cx,cy-24,"--",3,0x9b9fa4);
 }
 // Never infer a safe pressure or a per-wheel alarm from a generic flag.
 vc(530,361,havePSI?(warn?"Atenção aos pneus":"Pressões simuladas"):"Pressão individual indisponível",
    0,(warn&&havePSI)?0xffcf0a:0xc4c6ca);
}
#endif
// Bit per component with a confirmed reading. The preview simulates all.
// Bits that only have a measured value. White: neither approved nor failed.
static const char *inspectText;
static void jControls(void){
 bBase();
 const char *entries[]={"Climatronic","Inicialização","Idioma","Adicionar página","Páginas","Cores da tela","Manutenção","Veículo","Som"};
 if(bpage==22){
   vc(400,54,"Ajustes",2,0xffffff);bButton(608,48,176,54,"Unidades",0);
   for(int i=0;i<9;i++)bButton(15+(i%3)*259,111+i/3*92,250,81,i==2?(jLang==0?"Idioma   PT-BR":jLang==1?"English":"Español"):entries[i],0);
 }else{
   vc(400,50,"Manutenção",2,0xffffff);
#ifdef VST_PQ_DIALS
   if(inspection==2)tirePanel((alerts12>>2)&1);
   else
#endif
   transparentCar(289,89,inspection);
   static const char *const components[]={"Motor","Câmbio","Pneus","Freios","Bateria","Óleo"};
   for(int i=0;i<6;i++){
     int y=107+i*47;
     grad(12,y,247,45,i==inspection?0x525357:0x17191d,0x090a0b);
     vt(32,y+6,components[i],1,0xffffff);
     if(i==inspection)box(12,y,4,45,accents[bstyle]);
     for(int dy=-6;dy<=6;dy++)for(int dx=-6;dx<=6;dx++)if(dx*dx+dy*dy<=36)
       px(235+dx,y+22+dy,!(inspectKnown&(1<<i))?0x9399a1:alerts12&(1u<<i)?0xffcf0a:inspectRead&(1<<i)?0xffffff:(i==2?0x9399a1:0x16ec73));
   }
   if(inspection!=2){
     int warn=(alerts12>>inspection)&1;
     grad(267,346,525,46,0x161920,0x040608);
     if(inspection==0)vt(279,350,"EA888 Gen 3",1,0xe1e2e6);
     if(inspection==1)vt(279,350,"DSG 6 DQ250",1,0xe1e2e6);
     if(!(inspectKnown&(1<<inspection)))vc(inspection<=1?667:530,350,"Sem dados",1,0x9399a1);
     else if(inspectText)vc(inspection<=1?667:530,350,inspectText,1,warn?0xffcf0a:inspectRead&(1<<inspection)?0xffffff:0x16ec73);
     else vc(inspection<=1?667:530,350,warn?(inspection==5?((unitMask&4)?"Atenção   528 mi":"Atenção   850 km"):"Atenção"):"OK",1,warn?0xffcf0a:0x16ec73);
   }
 }
 bFooter();
}
#ifdef VST_PQ_DIALS
#include "JettaUI.h"
#ifdef VST_UI23
#include "DiscoverPro.h"
#endif
#endif
static void drawPanel(void){
#ifdef STUDIO_HD
 inkCount=0;
#endif
 if(!art||!fb)return;
 tick();
 updateHue();
 if(firstUntil>0) {
   if(last<firstUntil){startArt(0);return;}
   firstUntil=0;
 }
#ifdef VST_PQ_DIALS
#ifdef VST_UI23
 if(!dpDraw()){
  // Never substitute the old interface on a new page ID.
  fprintf(stderr,"VST-B8: UNHANDLED DISCOVER PAGE %d\n",bpage);
  dpTitle("Discover Pro");
  vc(400,206,"Função indisponível.",1,0xffffff);
 }
 return;
#endif
 if(bpage==1||bpage==13||bpage==24||bpage==2||bpage==11||bpage==12||bpage==16||bpage==22||bpage>=25){render16();return;}
#endif
 if(bpage==24){
   bBase();vc(400,54,"Unidades",2,0xffffff);bButton(16,48,135,54,"Voltar",0);
   const char*labels[]={"Potência","Torque","Distância"};
   const char*options[]={"CV","kW","Nm","kgfm","km","mi"};
   for(int i=0;i<3;i++){
     int y=116+89*i;
     vt(38,y+17,labels[i],1,0xffffff);
     for(int j=0;j<2;j++)bButton(372+j*202,y,188,66,options[i*2+j],((unitMask>>i)&1)==j);
   }
   bFooter();return;
 }
 if(bpage==22||bpage==23){jControls();return;}
 if(bpage==18){jClimate();return;}
 if(bpage==19){jRadio();return;}
 if(bpage==20||bpage==21){jPages();return;}
 if(bpage==17){startArt(0);return;}
 if(bpage>=13&&bpage<=16){
    if(bpage==16)bBase();else top();
    if(bpage==13)jDisplayColors();else if(bpage==14)startDraw();else if(bpage==15)lapDraw();else tileDraw();
    bFooter();return;
 }
 if(bpage==0||bpage==9){bHome();return;}
 if(bpage>=10){
   const char *titles[]={"Car-Net","Navegação","Trânsito"};
   const char *unavailable[]={"Serviços online indisponíveis nesta simulação.","Sem mapas de navegação na unidade 187C.","Sem fonte de dados de trânsito na simulação."};
   grad(0,0,800,480,0x131418,0x030407); // clear the footer before alpha compositing
   vt(27,13,titles[bpage-10],2,0xffffff);
   box(0,67,800,1,accents[bstyle]);
   bBorder(724,9,60,46,0x88898c);bArrow(754,32,-1);
   sprite(bpage==10?b8_net:bpage==11?b8_navigation:b8_traffic,365,110,0xe8ebef);
   vc(400,199,unavailable[bpage-10],1,0xffffff);
   bButton(270,270,260,62,"App-Connect",0);
   bFooter();return;
 }

 top();char a[40],b[40],c[40],d[40];
 if(bpage==1){
   sprite(b8_sedan,283,109,-1);
   vt(82,193,"Jetta TSI  MK6.5",0,0xe0e2e5);
   if(!(alerts12&1)){
   for(int i=0;i<7;i++)box(40+i,136+i,3,3,0x16ec73);
   for(int i=0;i<14;i++)box(46+i,142-i,3,3,0x16ec73);
   }else vt(41,119,"!",1,0xffcf0a);
   vt(83,120,(alerts12&1)?"Motor":"Motor OK",1,(alerts12&1)?0xffcf0a:0xffffff);
   vt(83,158,(unitMask&4)?"Revisão   528 mi":"Revisão   850 km",0,(alerts12&32)?0xffcf0a:0xffffff);
   bButton(26,233,243,53,"Manutenção",0);
   bBorder(26,304,243,53,0x727479);
   sprite(b8_mini_flag,37,313,0xfcfcff);
   vt(82,314,"Modo de condução",0,0xffffff);
 }else if(bpage==2){
   double flow=fuel_rate();
   bNum(a,40,displayDistance(dist),2);bNum(b,40,flow>0?displayDistance(speed/flow):0,1);bNum(c,40,fuel>0?displayDistance(dist/fuel):0,1);bNum(d,40,fuel,2);
   vt(57,123,a,2,0xffffff);vt(166,133,distanceUnit(),1,0xffffff);
   vt(57,168,d,1,0xffffff);vt(166,168,"l",1,0xffffff);
   char speedbuf[24];snprintf(speedbuf,sizeof speedbuf,"%.0f %s",displayDistance(speed),speedUnit());vc(400,142,speedbuf,2,0xffffff);
   vt(578,123,c,2,0xffffff);vt(690,133,(unitMask&4)?"mi/l":"km/l",1,0xffffff);
   vt(578,168,"Instantâneo",0,0xd4d5d9);vt(699,166,b,1,0xffffff);
   grad(0,355,800,30,0x303238,0x5c5e66);
   for(int x=-185;x<=185;x++)for(int y=-8;y<=8;y++){
     int shade=215-x*x/160-y*y*3;
     if(shade>0)alpha_px(232+x,358+y,0,shade);
   }
   sprite(b8_side,36,219,-1);
   bButton(544,278,223,57,"Zerar viagem",0);
 }else if(bpage==3){
   for(int i=0;i<3;i++)bDial(i,dialset[i]);
 }else if(bpage==4){
   B8Sprite icons[]={b8_eco,b8_comfort,b8_normal,b8_sport,b8_individual};
   grad(0,0,800,393,0x101114,0x040506);
   B8Sprite scenery[]={b8_scene0,b8_scene1,b8_scene2,b8_scene3,b8_scene4};
   sprite(scenery[profile],0,73,-1);
   for(int y=255;y<304;y++)for(int x=0;x<800;x++)alpha_px(x,y,0x060709,5*(y-254));
   vt(35,19,"DCC / Modo de condução",2,0xf8f8f9);
   bBorder(620,18,80,45,modeInfo?accents[bstyle]:0x95969a);
   vc(660,22,"i",1,0xf7f7fb);
   bBorder(711,18,56,45,0x95969a);
   for(int i=-9;i<=9;i++){box(738+i,40+i,3,2,0xffffff);box(738-i,40+i,3,2,0xffffff);}
   box(12,71,776,2,fade(0x84868a,accents[bstyle],192));
   for(int i=0;i<5;i++){
     int sel=profile==i,cx=105+i*147,w=130,x=cx-w/2,y=109;
     for(int r=0;r<130;r++)for(int u=x;u<x+w;u++)
        alpha_px(u,y+r,sel?0x060708:0x0a0d12,sel?190:148+r/3);
     bBorder(x,y,w,130,0xe0e2e6);
     sprite(icons[i],cx-35,125,sel?0xffdb13:0xffffff);
     box(x+10,190,w-20,1,0xb2b6bd);
     vc(cx,197,modes[i],i==4?0:1,sel?0xffe15b:0xffffff);
     if(sel)box(x,y+125,w,5,0xffd119);
   }
   const char*texts[]={"Menor consumo","Condução confortável","Condução equilibrada","Resposta esportiva","Perfil personalizado"};
   if(modeInfo){
     const char*info[]={"Resposta mais suave do motor.","Resposta gradual para viagens.","Resposta equilibrada do motor.","O motor reage mais rápido.","Ajuste cada sistema."};
     vt(30,317,info[profile],1,0xedf0f4);
   }else vt(30,317,texts[profile],1,0xedf0f4);
   bButton(520,302,268,61,"Ajustar Individual",0);
 }else if(bpage==5){
   const char*keys[]={"Motor","Direção","Climatização"};
   grad(0,0,800,393,0x111215,0x030406);
   vt(30,16,"Individual",2,0xffffff);
   bBorder(715,12,63,47,0x78797e);bArrow(746,35,-1);
   box(0,68,800,2,accents[bstyle]);
   for(int i=0;i<3;i++){
     int y=76+73*i;
     vt(32,y+17,keys[i],1,0xffffff);
     grad(400,y+4,355,59,0x222328,0x0b0b0f);
     bBorder(400,y+4,355,59,0x77787c);
     vt(418,y+17,modes[individual[i]],1,0xf5f6fa);
     for(int k=0;k<10;k++)box(711+k,y+30+k,19-2*k,1,0xf6f6f7);
     box(12,y+68,774,1,0x505156);
   }
   bButton(22,310,288,58,"Restaurar padrão",0);
 }else if(bpage==6){

   bRow(0,"Modo de condução",modes[profile],b8_mini_flag);
   bRow(1,"Cores da tela",colors[bstyle],b8_sun);
   bRow(2,"Climatronic","Ajustar",b8_mini_car);
   bRow(3,"Ajustes do sistema","",b8_mini_gear);
 }else if(bpage==8){
   snprintf(a,40,"%.0f %s",displayDistance(speed),speedUnit());snprintf(b,40,"%d %%",load);
   for(int i=0;i<2;i++){
     int y=120+i*82;
     vt(43,y+16,i?"Carga do motor":"Velocidade",1,0xefefef);
     bButton(365,y,83,62,"-",0);vc(557,y+16,i?b:a,1,0xffffff);
     bButton(665,y,83,62,"+",0);
   }
   bButton(43,304,280,62,paused?"Retomar":"Pausar",0);
   bButton(430,304,319,62,"Restaurar parâmetros",0);
 }
 bFooter();
}
#ifdef VST_UI21
// Only the standalone emulator uses the spare buffer to cache the static
// dial artwork. Preserve the clock, popup, title, and bottom bar separately.
#ifdef VST_B8_PREVIEW
#define SPORT_STRIDE (800*3)
#else
#define SPORT_STRIDE fix.line_length
#endif
static void sportFrame(double now,int first){
 const size_t start=94*SPORT_STRIDE,length=(393-94)*SPORT_STRIDE;
 if(first)memcpy(saved+start,fb+start,length);
 else memcpy(fb+start,saved+start,length);
 sportSampleAt=now;
 for(int i=0;i<3;i++)bDial(i,dialset[i]);
}
#endif
static void bDraw(void){
#ifdef VST_UI21
 sportBackdrop=bpage==3;
#endif
 drawPanel();
#ifdef VST_UI21
 sportBackdrop=0;
 if(bpage==3&&art&&fb&&firstUntil<=last)sportFrame(last,1);
#endif
#ifdef VST_PQ_DIALS
 if(!art||!fb||firstUntil>last)return;
#ifdef VST_UI23
 dpFinish();
#else
 if(bpage==18){bBorder(15,7,60,46,0x54555a);bArrow(45,30,-1);}
#ifdef VST_UI22
 if(!full22(bpage)&&bpage!=U_MEDIA&&bpage!=U_PHONE)
#endif
 if(bpage!=0&&bpage!=9&&bpage!=13&&bpage!=17&&bpage!=34&&bpage!=36&&bpage!=42)
   box(0,393,800,2,accents[bstyle]);
#endif
#ifdef VST_UI21
 drawVolume21(last);
#endif
#endif
}
static void bShow(int p){
#ifdef VST_UI22
 if(p!=bpage)enter22(p);
#ifdef VST_UI23
 if(p!=bpage)dpEnter(p);
#endif
#endif
#ifdef VST_UI21
 if(p==3&&p!=bpage)sportSince=last;
 if(p!=bpage)volumeUntil=0;
#endif
#ifdef VST_PQ_DIALS
 if(p!=bpage&&nested(p)&&bpage!=34&&!(nested(bpage)&&parentPanel[bpage]==p))parentPanel[p]=bpage;
#endif
 if(p!=13)choosingTone=0;
#ifdef VST_UI23
 if(p==16||p==25)fprintf(stderr,"VST-B8: LAYOUT %d %d\n",mediaPicker,dpHomeSlot());
#endif
 bpage=p;if(p!=4)modeInfo=0;updateHue();
 if(p==2)fprintf(stderr,"VST-B8: TRIP %.6f %.6f\n",dist,fuel);
 fprintf(stderr,"VST-B8: PAGE %d MODE %d SPEED %d LOAD %d\n",p,profile,speed,load);
 bDraw();
}
static void bLaunch(const char *key){
#ifdef VST_PQ_DIALS
 if(!strcmp(key,"SETUP"))settingsOffset=0;
 bShow(!strcmp(key,"MEDIA")?U_MEDIA:!strcmp(key,"PHONE")?U_PHONE:!strcmp(key,"SOUND")?U_AUDIO:!strcmp(key,"APP")?U_APP:!strcmp(key,"RADIO")?19:22);
#else
 active=0;radio=1;memcpy(fb,saved,fsize);
 fprintf(stderr,"VST-GUEST: native menu CLOSE\nVST-B8: KEY %s\n",key);
#endif
}
static void bTouch(int x,int y){
 if(!active){
    memcpy(saved,fb,fsize);active=1;radio=0;last=0;fprintf(stderr,"VST-GUEST: native menu OPEN\n");
    if(firstLaunch){
      firstLaunch=0;visualInit();
#ifdef VST_UI23
      dpInit();
#endif
#ifdef __arm__
      tick();firstUntil=last+2.8;
      fprintf(stderr,"VST-B8: SPLASH %d HUE %d\n",splash,bstyle);
#endif
    }
    bShow(0);return;
 }
 tick();
 if(x<0||x>=800||y<0||y>=480)return;
 firstUntil=0;
#ifdef VST_PQ_DIALS
#ifdef VST_UI23
 if(dpTap(x,y))return;
#endif
 if(bpage==22&&y<5&&x>=720){
#ifdef VST_UI22
   scroll22((x-760)*8);bShow(22);return;
#endif
   settingsOffset+=(x-760)*8;
   if(settingsOffset<0)settingsOffset=0;
   if(settingsOffset>462)settingsOffset=462;
   bShow(22);return;
 }
#ifdef VST_UI22
 if(!full22(bpage))
#endif
 if(nested(bpage)&&x<92&&((bpage==18&&y>=6&&y<58)||(bpage!=18&&y>=42&&y<103))){
   bShow(parentPanel[bpage]);return;
 }
 if(uiTouch(x,y))return;
#endif
 if(bpage==22&&x>=608&&y>=48&&y<103){developerTaps=0;bShow(24);return;}
 if(bpage==24&&y<393){
   if(y>=48&&y<103&&x>=16&&x<=151){bShow(22);return;}
   if(y>=116&&y<383&&(y-116)%89<66&&x>=372&&x<762&&(x-372)%202<188){
     int i=(y-116)/89,j=(x-372)/202;
     unitMask=(unitMask&~(1u<<i))|(j<<i);
     fprintf(stderr,"VST-B8: UNITS %u\n",unitMask);bShow(24);
   }
   return;
 }
 // Bench-only entry. Never expose simulated speed on normal settings pages.
 if(bpage==22&&y>=42&&y<108&&x>=200&&x<600){
   if(++developerTaps==7){developerTaps=0;bShow(8);}
   return;
 }
 developerTaps=0;
 if(bpage==22&&y<393){
   if(y<111||x<15)return;
   int r=(y-111)/92,c=(x-15)/259;
   if(c>=3||r>=3||(x-15)%259>=250||(y-111)%92>=81)return;
   int pick=r*3+c;
   if(pick==2){jLang=(jLang+1)%3;fprintf(stderr,"VST-B8: LANG %d\n",jLang);bShow(22);return;}
   if(pick==3||(pick==4&&!nPages)){newPage(1);return;}
   if(pick==8){bLaunch("SOUND");return;}
   const int target[]={18,14,22,21,20,13,23,1,0};
   bShow(target[pick]);return;
 }
 if(bpage==23&&y<393){
   if(x<265&&y>=107&&y<389)inspection=(y-107)/47;
   else if(x>=289&&x<757&&y>=116&&y<=339)alerts12^=1u<<inspection;
   bShow(23);return;
 }
 if(bpage==1&&((x>=280&&y>=110&&y<393)||(x>=26&&x<269&&y>=233&&y<286))){inspection=0;bShow(23);return;}
 if(bpage==18){jClimateTap(x,y);return;}
 if(bpage==19){jRadioTap(x,y);return;}
 if(bpage==20||bpage==21){jPagesTap(x,y);return;}
 if(bpage==17){bShow(x<160&&y>=393?0:14);return;}
 if(bpage==3&&y<106&&(x<90||x>709)){bShow(15);return;}
 if(bpage>=13 && bpage<=16){
    if(y>=393){
      static const int target[]={0,1,2,3,6};bShow(target[x/160]);return;
    }
    if(bpage==16){
      if(y>=362){tiles=(tiles+1)%3;visualSave();bShow(16);return;}
      if(y>=49){int slot=x<452?0:(y<206?1:2);bShow((tiles+slot)%3+1);}return;
    }
    if(bpage==13){
      if(y<104&&x<93){if(choosingTone){choosingTone=0;bShow(13);}else bShow(9);return;}
      jColorTap(x,y);bShow(13);return;
    }
    if(y<106){
      if(x<96||x>702){if(bpage==15)bShow(3);else bShow(9);}return;
    }
    if(bpage==14){
      if(y>=185&&y<255&&x>=463&&x<761){
        if(x<534)splash=(splash+6)%7;
        if(x>=691)splash=(splash+1)%7;
        visualSave();
      }
      if((y>=270&&y<=354&&x>=461)||(x<436&&y>113&&y<370)){bShow(17);return;}
    }
    if(bpage==15){if(x>=608&&x<749&&y>=176&&y<237){bShow(3);return;}lapTap(x,y);}
    bShow(bpage);return;
 }
 if(bpage==0||bpage==9){
    if(y>=420){
      bShow(x<400?0:9);return;
    }
    if(y<32)return;
    int j=x/200+4*(y>=227)+8*(bpage==9);
#ifdef VST_PQ_DIALS
    if(j==13){inspection=5;bShow(23);return;}
#endif
    static const int dest[]={19,-1,10,-1,-1,1,11,12, -1,2,3,4,13,22,16,-1};
    static const char *key[]={"RADIO","MEDIA","","APP","PHONE","","","", "SOUND","","","","","","","SETUP"};
    if(dest[j]>=0){if(dest[j]==5)profile=4;bShow(dest[j]);return;}
    bLaunch(key[j]);return;
 }
 if(y>=393){
    static const int target[]={0,1,2,3,6};
    bShow(target[x/160]);return;
 }
 if(bpage>=10){
   if(x>=720&&y<82){bShow(0);return;}
   if(y>=268&&y<343&&x>268&&x<533)bLaunch("APP");
   return;
 }
 if(bpage==4){
   if(y<73){
     if(x>=704){modeInfo=0;bShow(1);return;}
     if(x>=611){modeInfo=!modeInfo;bDraw();}
     return;
   }
   if(y>=105 && y<241 && x>=32 && x<767)profile=(x-32)/147;
   if(y>=300&&y<=366&&x>=520){modeInfo=0;profile=4;bShow(5);return;}
   bShow(4);return;
 }
 if(bpage==5){
   if(y<70&&x>693){bShow(4);return;}
   if(y>=310&&y<370&&x<315){for(int i=0;i<3;i++)individual[i]=2;}
   if(y>=76&&y<295){int r=(y-76)/73;individual[r]=(individual[r]+1)%4;}
   bShow(5);return;
 }
 if(y<107){
    if(x<91||x>=709){
      if(bpage==8)bShow(6);else if(bpage==6)bShow(1);
      else bShow(((bpage-1+(x<91?3:1))%4)+1);
    }
    return;
 }
 int row=(y-112)/68;
 if(bpage==1&&y>=295&&y<367&&x<286){bShow(4);return;}
 if(bpage==2&&y>=278&&y<335&&x>=544&&x<767){dist=0;fuel=0;fprintf(stderr,"VST-B8: RESET\n");}
 if(bpage==3){
   int n=x/267;
   if(y>=106&&y<350&&dialset[n]!=5){
#ifdef VST_PQ_DIALS
     facePQ[n]=(facePQ[n]+1)%3;
#else
     facePQ[n]=(facePQ[n]+1)%2;
#endif
   }else dialset[n]=(dialset[n]+(y<106?9:1))%10;
 }
 if(bpage==6&&y>=112){
   if(row==0){bShow(4);return;}
   if(row==1){bShow(13);return;}
   if(row==2){bShow(18);return;}
   if(row==3){bShow(22);return;}
 }else if(bpage==8){
   int delta=x>=365&&x<448?-10:x>=665&&x<748?10:0;
   if(y>=120&&y<182)speed+=delta;
   if(y>=202&&y<264)load+=delta;
   if(y>=304&&y<366){if(x<323)paused=!paused;if(x>=430){speed=65;load=35;paused=0;}}
   if(speed<0)speed=0;if(speed>160)speed=160;if(load<0)load=0;if(load>100)load=100;
 }
 bShow(bpage);
}

