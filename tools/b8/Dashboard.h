/* Passat-style pages drawn inside the ARM guest. All measurements are virtual. */
#include <string.h>
typedef struct { unsigned offset; int w,h; } B8Sprite;
#include "b8_assets.h"
static uint8_t *art;
static int bpage, bstyle, option, individual[3]={2,2,2}, dialset[3]={1,0,2}, carColor;
static const char *modes[]={"Eco","Comfort","Normal","Sport","Individual"};
static const char *bnames[]={"Menu","Estado do veículo","Desde a partida","Monitor de desempenho","Modo de condução","Individual","Ajustes do veículo","Instrumentos","Simulador","Menu","Car-Net","Navegação","Trânsito","Cores da tela","Tela de inicialização","Laptimer","Home","Abertura"};
static const uint32_t vivid[]={0x00a6ff,0xff1837,0x00ff68,0xff6700,0xffffff,0x00ffe1,0xa641ff,0xff159d,0xffd000,0x00daff};
static uint32_t accents[10];
// -1 keeps the per-function palette. The choice is independent of the drive mode.
static int menuTone=-1, choosingTone;
static const uint32_t tones[24]={
 0xff3032,0xff6725,0xffac23,0xffd544,0x82d647,0x21c67e,0x12c4cb,0x249bed,0x4762ee,0x9654ff,0xe53796,0xf2f4ff,
 0xb90e23,0xc53b13,0xc37a14,0xc39728,0x4e9e23,0x048e58,0x018388,0x0069ba,0x3546bb,0x6937b8,0xb51c66,0x9da6b5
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
 for(int j=0;j<s.h;j++)for(int i=0;i<s.w;i++,p+=4){
  if(!p[3]||x+i<0||y+j<0||x+i>=800||y+j>=480)continue;
  if(mask>=0){alpha_px(x+i,y+j,mask,p[3]);continue;}
  int a=255-p[3];unsigned c=a?get(x+i,y+j):0;
  unsigned r=p[0]+(c>>16)*a/255,g=p[1]+((c>>8)&255)*a/255,b=p[2]+(c&255)*a/255;
  px(x+i,y+j,r<<16|g<<8|b);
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
 for(int i=-10;i<=10;i++)box(x+dir*(5-abs(i))-1,y+i,3,1,0xf4f4f4);
}
static void bBorder(int x,int y,int w,int h,unsigned c){
 box(x,y,w,1,c);box(x,y+h-1,w,1,c);box(x,y,1,h,c);box(x+w-1,y,1,h,c);
}
static int modeInfo;
static void bBase(void){
 grad(0,0,800,480,0x131418,0x030407);
 grad(0,0,800,40,0x101115,0x040508);
 box(0,40,800,1,0x343538);
 // Running virtual clock, like the rest of the trip computer.
 int tm=(14*60+9+(int)(last/60.))%1440;
 char t[16];snprintf(t,sizeof t,"%02d:%02d",tm/60,tm%60);
 sprite(b8_mini_car,14,3,0xf2f3f5);
 vc(400,2,t,1,0xfafafa);
 vt(686,2,"21,0 °C",1,0xf8f8fa);
}
static void top(void){
 bBase();
 bBorder(16,49,61,53,0x737479);bArrow(47,75,-1);
 vc(400,52,bnames[bpage],2,0xffffff);
 bBorder(724,49,60,53,0x737479);bArrow(754,75,1);
}
static void item(int n,int count,const char*name,B8Sprite ic,int sel){
 int x=n*800/count,w=(n+1)*800/count-x;
 if(n)box(x,405,1,62,0x57595d);
 if(sel)grad(x+1,395,w-2,84,fade(0x060709,accents[bstyle],44),0x040406);
 vc(x+w/2,399,name,0,0xffffff);sprite(ic,x+w/2-19,433,0xf7f7f8);
}
static void bFooter(void){
 box(0,393,800,1,fade(0x6c6d70,accents[bstyle],166));shine(0,393,800,105);
 item(0,5,"Menu",b8_mini_pick,0);item(1,5,"Veículo",b8_mini_car,bpage==1);
 item(2,5,"Viagem",b8_mini_gas,bpage==2);item(3,5,"Sport",b8_mini_flag,bpage==3||bpage==7);
 item(4,5,"Ajustes",b8_mini_gear,bpage==6||bpage==8);
}
static void bHome(void){
 grad(0,0,800,480,0x080809,0x000000);
 const char *labels[]={"Rádio","Mídia","Car-Net","App-Connect","Telefone","Veículo","Navegação","Trânsito",
 "Som","Viagem","Sport","Modos","Cores","Ajustes","Home","Configuração"};
 B8Sprite ico[]={b8_radio,b8_media,b8_net,b8_connect,b8_phone,b8_auto,b8_navigation,b8_traffic,
 b8_sound,b8_journey,b8_performance,b8_sport,b8_lighting,b8_welcome,b8_instruments,b8_setup};
#ifdef STUDIO_HD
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
  unsigned hue=fade(0,menuTone<0?colors[j]:tones[menuTone],102+brightness*17);
  box(x,y+109,150,3,hue);
  shineColor(x+1,y+111,148,222,hue);
  vc(cx,y+119,labels[j],1,0xf9f9fa);
 }

 for(int f=0;f<2;f++) {
   int selected=(f==(bpage==9));
   for(int u=-6;u<=6;u++)for(int v=-6;v<=6;v++)
     if(u*u+v*v<=34)px(388+24*f+u,450+v,selected?(menuTone<0?0xffbf37:tones[menuTone]):0x636365);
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
static void bDial(int n,int kind){
 int x=10+n*264;double r=response_factor(),v1=load*.0165*r+speed/360.;
 double vv[]={v1,86+load*.23*r,load*1.18*r,800+speed*(14+4*r)+load*25*r,88+load*.08};
 double max[]={2.5,160,160,8000,130};
 const char*name[]={"Pressão do turbo","Óleo","Potência","Rotação","Arrefecimento"};
 const char*unit[]={"bar","°C","kW","rpm","°C"};
 B8Sprite ic[]={b8_mini_turbo,b8_mini_oil,b8_mini_flag,b8_mini_stopwatch,b8_mini_coolant};
 int cy=230,cx=x+125;
   if(kind==5){
     sprite(b8_gForce,cx-119,cy-119,-1);
     double lateral=(load-30)*.0075,longitudinal=(speed-60)*.005;
     char grav[24];bNum(grav,24,sqrt(lateral*lateral+longitudinal*longitudinal),2);
     vc(cx,cy-39,grav,3,0xffffff);vc(cx,cy+24,"g",1,0xffffff);
     int mx=cx+(int)(lateral*170.),my=cy-74+(int)(longitudinal*39.);
     for(int yy=-5;yy<=5;yy++)for(int xx=-5;xx<=5;xx++)if(xx*xx+yy*yy<=25)px(mx+xx,my+yy,0xfe3723);
     vc(cx,355,"Força G",1,0xdde1e7);return;
   }

 sprite(kind==3?b8_redscale:b8_scale,x,cy-125,-1);
 double v=vv[kind],a=(135.+270.*fmin(1.,v/max[kind]))*3.14159265359/180.;
 double co=cos(a),si=sin(a);
 for(int py=-110;py<=110;py++)for(int xx=-110;xx<=110;xx++){
   double t=co*xx+si*py;if(t<68.||t>109.)continue;
   double width=4.7-(t-68.)*.08-fabs(co*py-si*xx);
   if(width>0)alpha_px(cx+xx,cy+py,width>1.9?0xff7554:0xf51c07,(unsigned)(fmin(width,1.)*255));
 }
 char num[32];bNum(num,32,v,kind==0?2:0);
 if(kind!=0&&kind!=2)sprite(ic[kind],cx-19,159,0xe3e6ed);vc(cx,(kind==0||kind==2)?192:200,num,3,0xffffff);
 vc(cx,249,unit[kind],1,0xe5e9f1);vc(cx,355,name[kind],1,0xe2e4e8);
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
#ifndef STUDIO_HD
#include "PartAtlas.h"
#endif
static void transparentCar(int x,int y,int part){
 if(part<0||part>=6)return;
#ifdef STUDIO_HD
 // Browser mode supplies the original full-resolution textures.
 sprite(b8_sedan,x,y,-1);
#else
 const unsigned char*data=inspectionParts[part];
 const unsigned char*metal=inspectionParts[6];
 unsigned remain=metal[0],vMetal=metal[1];metal+=2;
 const unsigned char*body=art+b8_inspection.offset;
 const int warn=(alerts12>>part)&1;
 static const uint32_t finish[2][6]={
   {0x051310,0x076335,0x20b95a,0x61da8d,0xb3f4cc,0xf1fff8},
   {0x1a0f04,0x935502,0xeba609,0xffd031,0xffeb9d,0xfffbe4}};
 unsigned tone[16];
 for(int i=0;i<16;i++){
    const unsigned k=i<15?i/3:4;
    tone[i]=fade(finish[warn][k],finish[warn][k+1],(i-3*k)*85);
 }
 unsigned n=0;
 for(;data[0]&&n<468u*223u;data+=2){
   unsigned len=data[0],v=data[1];
   for(unsigned j=0;j<len&&n<468u*223u;j++,n++,body+=4){
     const int xx=x+(int)(n%468u),yy=y+27+(int)(n/468u);
     if(!remain&&*metal){remain=*metal++;vMetal=*metal++;}
     const unsigned ghost=remain?vMetal:0;
     if(remain)remain--;
     if(xx<0||xx>=800||yy<0||yy>=480)continue;
     const unsigned luma=(body[0]+2u*body[1]+body[2])>>2;
     if(body[3])alpha_px(xx,yy,0x010101u*luma,body[3]*3/4);
     if(part==0||part==1||part==4){
       const int channel=part==0?1:part==1?2:0;
       int peak=body[channel],a=body[(channel+1)%3],b=body[(channel+2)%3];
       int delta=peak-(a>b?a:b);
       if(n%468<195&&n/468>90&&n/468<185&&delta>5)
         alpha_px(xx,yy,tone[peak/16],delta>35?245:(delta-5)*8);
     }else{
       if(ghost)alpha_px(xx,yy,0x010101u*(30+(ghost&15)*15),(ghost>>4)*3);
       if(v)alpha_px(xx,yy,tone[v&15],(v>>4)*17);
     }
   }
 }
#endif
}
static void jControls(void){
 bBase();
 const char *entries[]={"Climatronic","Inicialização","Idioma","Adicionar página","Páginas","Cores da tela","Simulador","Veículo","Som"};
 if(bpage==22){
   vc(400,54,"Ajustes",2,0xffffff);
   for(int i=0;i<9;i++)bButton(15+(i%3)*259,111+i/3*92,250,81,i==2?(jLang==0?"Idioma   PT-BR":jLang==1?"English":"Español"):entries[i],0);
 }else{
   vc(400,50,"Manutenção",2,0xffffff);
   transparentCar(289,89,inspection);
   static const char *const components[]={"Motor","Câmbio","Rodas","Freios","Bateria","Óleo"};
   for(int i=0;i<6;i++){
     int y=107+i*47;
     grad(12,y,247,45,i==inspection?0x525357:0x17191d,0x090a0b);
     vt(32,y+6,components[i],1,0xffffff);
     if(i==inspection)box(12,y,4,45,accents[bstyle]);
     for(int dy=-6;dy<=6;dy++)for(int dx=-6;dx<=6;dx++)if(dx*dx+dy*dy<=36)
       px(235+dx,y+22+dy,alerts12&(1u<<i)?0xffcf0a:0x16ec73);
   }
   int warn=(alerts12>>inspection)&1;
   grad(267,346,525,46,0x161920,0x040608);
   if(inspection==0)vt(279,350,"EA888 Gen 3",1,0xe1e2e6);
   if(inspection==1)vt(279,350,"DSG 6 DQ250",1,0xe1e2e6);
   vc(inspection<=1?667:530,350,warn?(inspection==5?"Atenção   850 km":"Atenção"):"OK",1,warn?0xffcf0a:0x16ec73);
 }
 bFooter();
}
static void bDraw(void){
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
   vt(83,158,"Revisão   850 km",0,(alerts12&32)?0xffcf0a:0xffffff);
   bButton(26,233,243,53,"Manutenção",0);
   bBorder(26,304,243,53,0x727479);
   sprite(b8_mini_flag,37,313,0xfcfcff);
   vt(82,314,"Modo de condução",0,0xffffff);
 }else if(bpage==2){
   double flow=fuel_rate();
   bNum(a,40,dist,2);bNum(b,40,flow>0?speed/flow:0,1);bNum(c,40,fuel>0?dist/fuel:0,1);bNum(d,40,fuel,2);
   vt(57,123,a,2,0xffffff);vt(166,133,"km",1,0xffffff);
   vt(57,168,d,1,0xffffff);vt(166,168,"l",1,0xffffff);
   char speedbuf[24];snprintf(speedbuf,sizeof speedbuf,"%d km/h",speed);vc(400,142,speedbuf,2,0xffffff);
   vt(578,123,c,2,0xffffff);vt(690,133,"km/l",1,0xffffff);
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
     bBorder(x,y,w,130,sel?0xffd119:0xe0e2e6);
     sprite(icons[i],cx-35,125,sel?0xffdb13:0xffffff);
     box(x+10,190,w-20,1,sel?0xffd119:0xb2b6bd);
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
   bRow(3,"Parâmetros da simulação",paused?"Pausada":"Ativa",b8_mini_stopwatch);
 }else if(bpage==8){
   snprintf(a,40,"%d km/h",speed);snprintf(b,40,"%d %%",load);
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
static void bShow(int p){
 if(p!=13)choosingTone=0;
 bpage=p;if(p!=4)modeInfo=0;updateHue();
 if(p==2)fprintf(stderr,"VST-B8: TRIP %.6f %.6f\n",dist,fuel);
 fprintf(stderr,"VST-B8: PAGE %d MODE %d SPEED %d LOAD %d\n",p,profile,speed,load);
 bDraw();
}
static void bLaunch(const char *key){
 active=0;radio=1;memcpy(fb,saved,fsize);
 fprintf(stderr,"VST-GUEST: native menu CLOSE\nVST-B8: KEY %s\n",key);
}
static void bTouch(int x,int y){
 if(!active){
    memcpy(saved,fb,fsize);active=1;radio=0;last=0;fprintf(stderr,"VST-GUEST: native menu OPEN\n");
    if(firstLaunch){
      firstLaunch=0;visualInit();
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
 if(bpage==22&&y<393){
   if(y<111||x<15)return;
   int r=(y-111)/92,c=(x-15)/259;
   if(c>=3||r>=3||(x-15)%259>=250||(y-111)%92>=81)return;
   int pick=r*3+c;
   if(pick==2){jLang=(jLang+1)%3;fprintf(stderr,"VST-B8: LANG %d\n",jLang);bShow(22);return;}
   if(pick==3||(pick==4&&!nPages)){newPage(1);return;}
   if(pick==8){bLaunch("SOUND");return;}
   const int target[]={18,14,22,21,20,13,8,1,0};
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
 if(bpage==3){int n=x/267;dialset[n]=(dialset[n]+(y<159?5:1))%6;}
 if(bpage==6&&y>=112){
   if(row==0){bShow(4);return;}
   if(row==1){bShow(13);return;}
   if(row==2){bShow(18);return;}
   if(row==3){bShow(8);return;}
 }else if(bpage==8){
   int delta=x>=365&&x<448?-10:x>=665&&x<748?10:0;
   if(y>=120&&y<182)speed+=delta;
   if(y>=202&&y<264)load+=delta;
   if(y>=304&&y<366){if(x<323)paused=!paused;if(x>=430){speed=65;load=35;paused=0;}}
   if(speed<0)speed=0;if(speed>160)speed=160;if(load<0)load=0;if(load>100)load=100;
 }
 bShow(bpage);
}

