// Function screens and secondary menus for the 9.2" simulator.
// All labels are drawn at run time from the same MIB type atlas.
#include "DiscoverImages.h"

static void dpHalf(int i,const char *label,int enabled){
 int x=26+375*(i%2),y=rowY22(i/2);
 dpGray(x,y,367);text22(x+13,y,340,label,enabled?0x171717:0x646464);
}
static void dpSubmenu(void){
 switch(dpSub){
 case DP_PHOTO_LIST:
  dpTitle("Seleção");
  for(int i=0;i<DP_SHOTS;i++)check22(i,dpShots[i],i==dpImage);
  break;
 case DP_PHOTO_SOURCE:
  dpTitle("Fonte");
  plain22(0,"Imagens do Jetta");
  for(int i=0;i<4;i++)row22(i+1,dpSourceName[i+1],PLAIN22,NULL,0,0);
  break;
 case DP_PHOTO_OPTIONS:{
  dpTitle("Configurações de imagens");
  char time[16];snprintf(time,sizeof time,"%d s",dpSeconds);
  drop22(0,"Tempo de exibição",time);
  check22(1,"Repetir apresentação de slides",dpLoop);break;
 }
 case DP_PHOTO_TIME:
  dpTitle("Tempo de exibição");
  for(int i=0;i<3;i++)check22(i,i==0?"3 s":i==1?"5 s":"10 s",dpSeconds==(i==0?3:i==1?5:10));
  break;
 case DP_NAV_OPTIONS:{
  dpTitle("Configurações de navegação");
  const char *items[]={"Opções de rota","Mapa","Gerenciar memória","Instruções de navegação",
                       "Informações da rota","Informações da versão","Configurações avançadas","Avisos de trânsito"};
  for(int i=0;i<8;i++)dpHalf(i,items[i],i!=6);
  break;
 }
 case DP_ROUTE_OPTIONS:
  dpTitle("Opções de rota");check22(0,"Evitar trânsito",detour);
  check22(1,"Exibir informações da rota",dpMapPanel);break;
 case DP_TV_OPTIONS:
  dpTitle("Configurações de TV");
  row22(0,"Busca de emissoras",PLAIN22,NULL,0,0);
  row22(1,"Formato da imagem",DROP22,"16:9",0,0);break;
 }
}
static void dpSubTap(int x,int y){
 int r=slot22(y);
 if(y<63&&x>=700){
  if(dpSub==DP_PHOTO_TIME)dpOpen(DP_PHOTO_OPTIONS);
  else if(dpSub==DP_ROUTE_OPTIONS)dpOpen(DP_NAV_OPTIONS);
  else bShow(dpStack[DP_SURFACE]);
  return;
 }
 if(r<0)return;
 switch(dpSub){
 case DP_PHOTO_LIST:if(r<DP_SHOTS){dpChangeImage(r);bShow(DP_IMAGES);}return;
 case DP_PHOTO_SOURCE:if(!r)bShow(DP_IMAGES);return;
 case DP_PHOTO_OPTIONS:
  if(!r)dpOpen(DP_PHOTO_TIME);
  if(r==1){dpLoop=!dpLoop;bShow(bpage);}return;
 case DP_PHOTO_TIME:
  if(r<3){dpSeconds=r==0?3:r==1?5:10;dpOpen(DP_PHOTO_OPTIONS);}return;
 case DP_NAV_OPTIONS:
  switch(r*2+(x>=400)){
  case 0:case 4:dpOpen(DP_ROUTE_OPTIONS);break;
  case 1:bShow(11);break;
  case 2:bShow(U_DEST);break;
  case 3:dpSelector=0;bShow(DP_VOLUME);break;
  case 5:bShow(U_SYSTEM);break;
  case 7:bShow(12);break;
  }return;
 case DP_ROUTE_OPTIONS:
  if(!r){detour=!detour;routeKm=routeRun=0;}else if(r==1)dpMapPanel=!dpMapPanel;
  bShow(bpage);return;
 }
}
// Apps: the page around fills in what each one can do now. on: worth a tap.
static struct { const char *line[2],*action; int on; } dpApps[3];
static int dpDisc(int x,int y,int r){return x*x+y*y<=r*r;}
static int dpRing(int x,int y,int r,int w){return dpDisc(x,y,r) && !dpDisc(x,y,r-w);}
// One sample, 8 units per pixel, origin at the centre of the symbol.
static int dpAppInk(int app,int x,int y){
 if(app==0){
  if(!dpDisc(x,y,272))return 0;
  for(int i=0;i<3;i++)
   if(dpRing(x+24,y-304,428-i*84,34-i*4) && y<304 && abs(x)<200-i*36)return 0;
  return 1;
 }
 if(app==1)
  return (dpRing(x,y*6/5,280,34) && !dpDisc(x+112,y-236,72) && !dpDisc(x-112,y-236,72)) ||
         dpDisc(x+112,y-236,56) || dpDisc(x-112,y-236,56) ||
         dpDisc(x+88,y+48,32) || dpDisc(x-88,y+48,32) || (y>50 && dpRing(x,y-16,136,26));
 int sx=abs(x-40),sy=abs(y+48),px0=abs(x+168),py0=abs(y-48);
 if(px0<=132 && py0<=212)return px0<=104 && py0<=184?0:px0>76 || py0>156;
 return (sx<=240 && sy<=176 && (sx>212 || sy>148)) || (abs(x-64)<=100 && abs(y-196)<=14);
}
// Smooth line icons: 4 x 4 samples per pixel, millimetric units of one pixel.
static double dpBoxLine(double x,double y,double w,double h,double r,double t){
 double a=fabs(x)-w+r,b=fabs(y)-h+r,o=hypot(a>0?a:0,b>0?b:0)+fmin(fmax(a,b),0)-r;
 return fabs(o)-t;
}
static double dpSegment(double x,double y,double x0,double y0,double x1,double y1,double t){
 double dx=x1-x0,dy=y1-y0,k=((x-x0)*dx+(y-y0)*dy)/(dx*dx+dy*dy);k=k<0?0:k>1?1:k;
 return hypot(x-x0-k*dx,y-y0-k*dy)-t;
}
static int dpLineInk(int icon,double x,double y){
 switch(icon){
 case 0:{ // phone to screen
  double phone=dpBoxLine(x+33,y-5,15,29,5,1.7),screen=dpBoxLine(x-15,y+6,36,23,4,1.7);
  if(phone<0||dpSegment(x,y,-36,27,-30,27,1.5)<0)return 1;
  if(fabs(x+33)<20&&fabs(y-5)<34)return 0;
  if(dpSegment(x,y,-6,-6,28,-6,1.7)<0||dpSegment(x,y,18,-15,28,-6,1.7)<0||dpSegment(x,y,18,3,28,-6,1.7)<0)return 1;
  return screen<0;}
 case 1:return dpSegment(x,y,-11,0,11,0,1.3)<0||dpSegment(x,y,0,-11,0,11,1.3)<0||dpBoxLine(x,y,16,16,3,1)<0;      // add
 case 2:return dpSegment(x,y,-12,12,-9,3,1)<0||dpSegment(x,y,-12,12,-3,9,1)<0||dpSegment(x,y,-9,3,7,-13,1)<0||
               dpSegment(x,y,-3,9,13,-7,1)<0||dpSegment(x,y,7,-13,13,-7,1)<0||dpSegment(x,y,3,-9,9,-3,1)<0;          // edit
 case 3:return dpSegment(x,y,-10,-10,10,10,1.4)<0||dpSegment(x,y,10,-10,-10,10,1.4)<0;                                // cancel
 case 4:return dpSegment(x,y,-13,-10,13,-10,1.1)<0||dpSegment(x,y,-4,-14,4,-14,1.1)<0||dpSegment(x,y,-10,-10,-8,14,1.1)<0||
               dpSegment(x,y,10,-10,8,14,1.1)<0||dpSegment(x,y,-8,14,8,14,1.1)<0||dpSegment(x,y,-3,-5,-3,9,1)<0||dpSegment(x,y,3,-5,3,9,1)<0; // clear
 case 5:return dpSegment(x,y,-13,1,-4,10,1.6)<0||dpSegment(x,y,-4,10,14,-10,1.6)<0;                                   // save
 case 6:for(int i=-1;i<2;i++)for(int j=-1;j<2;j++)if(dpBoxLine(x-i*11,y-j*11,3.4,3.4,1,.9)<0)return 1;return 0;       // menu
 case 7:return dpSegment(x,y,0,-44,-32,36,1.8)<0||dpSegment(x,y,0,-44,32,36,1.8)<0||dpSegment(x,y,-32,36,0,20,1.8)<0||dpSegment(x,y,32,36,0,20,1.8)<0;
 case 8:return dpSegment(x,y,0,-40,-46,36,1.8)<0||dpSegment(x,y,0,-40,46,36,1.8)<0||dpSegment(x,y,-46,36,46,36,1.8)<0||
               dpSegment(x,y,0,-14,0,12,1.8)<0||hypot(x,y-24)<3;
 }
 return 0;
}
static void dpLineIcon(int icon,int cx,int cy,double scale,unsigned color){
 int half=(int)(56*scale);
 for(int y=-half;y<half;y++)for(int x=-half;x<half;x++){
  int n=0;for(int j=0;j<4;j++)for(int i=0;i<4;i++)n+=dpLineInk(icon,(x+i/4.+.125)/scale,(y+j/4.+.125)/scale);
  if(n)alpha_px(cx+x,cy+y,color,n*255/16);
 }
}
static void dpBarItem(int n,int count,const char *name,int icon){
 int x=n*800/count,w=(n+1)*800/count-x;
 if(n)box(x,403,1,64,0x4a4a4a);
 vc(x+w/2,402,name,0,0xffffff);
 if(icon<0)mediaIcon(OEM_GEARS,x+w/2-29,433,58,39,-1);else dpLineIcon(icon,x+w/2,452,1.,0xf4f4f4);
}
static void dpAppIcon(int app,int cx,int cy,unsigned color){
 for(int y=-36;y<36;y++)for(int x=-36;x<36;x++){
  int n=0;
  for(int j=1;j<8;j+=2)for(int i=1;i<8;i+=2)n+=dpAppInk(app,8*x+i,8*y+j);
  if(n)alpha_px(cx+x,cy+y,color,n*255/16);
 }
}
static void dpTV(void){
 static const char *const names[]={"Spotify","Waze","Espelhar iPhone"};
 dpBase();
 vc(400,51,"Aplicativos",2,0xffffff);
 for(int i=0;i<3;i++){
  int x=26+254*i,on=dpApps[i].on;
  grad(x,112,240,258,0x1d232b,0x070a0e);box(x,112,240,2,on?mediaColor():0x5a5d63);
  dpAppIcon(i,x+120,164,on?mediaColor():0x6c7076);
  vc(x+120,208,names[i],1,on?0xffffff:0x9399a1);
  for(int k=0;k<2;k++)if(dpApps[i].line[k])vc(x+120,250+28*k,dpApps[i].line[k],0,on?0xbdbdbd:0x9399a1);
  if(dpApps[i].action)vc(x+120,328,dpApps[i].action,1,on?mediaColor():0x9399a1);
 }
 box(0,393,800,1,mediaColor());
 vc(62,402,"Fonte",0,0xf4f4f4);sprite(dpArtNote,33,433,0xf4f4f4);box(123,403,1,64,0x4a4a4a);
 setupIcon22();
}
// Set by a host whose footer folds: takes the picture below the bar.
static void (*dpUnderFooter)(void);
static void dpMap(void){
 dpBase();map16(0);
 if(dpUnderFooter)for(int j=0;j<39;j++){   // the city goes on below the bar
  const uint8_t *c=art+ui_city.offset+4*800*(346-j);
  for(int x=0;x<800;x++,c+=4)px(x,389+j,c[0]<<16|c[1]<<8|c[2]);
 }
 if(bpage==12){
  for(int y=42;y<393;y++)for(int x=0;x<292;x++)alpha_px(x,y,0x030405,223);
  vt(25,60,"Trânsito",1,0xffffff);box(16,103,260,1,0x444444);
  vt(25,116,"R. Augusta",1,0xffffff);vt(25,160,"4 min",0,0xffc22b);
  box(16,208,260,1,0x444444);
  bBorder(20,236,250,56,0x818181);vc(145,248,detour?"Cancelar desvio":"Desvio",1,0xffffff);
 }
 if(dpUnderFooter){
  if(bpage==12)for(int y=393;y<428;y++)for(int x=0;x<292;x++)alpha_px(x,y,0x030405,223);
  dpUnderFooter();
 }
 box(0,393,800,87,0);box(0,393,800,1,0x2873cf);
 const char *titles[]={"Destino","Meus dest.","POIs","Vista","Mídia",routeRun?"Pausar":"Iniciar","Ajustes"};
 B8Sprite icons[]={dpArtMarker,b8_mini_flag,dpArtPOI,ui_compassVW,dpArtNote,ui_mode,dpArtGears};
 for(int i=0;i<7;i++){
  int cx=(2*i+1)*800/14;
  vc(cx,402,titles[i],0,0xffffff);
  if(i==4||i==6||i==0||i==2)sprite(icons[i],cx-icons[i].w/2,433,0xffffff);
  else smallIcon(icons[i],cx,452,35,0,0xffffff);
  if(i!=6)box((i+1)*800/7,404,1,64,0x515151);
 }
}
static void dpMapTap(int x,int y){
 if(y<42){if(x<170)bShow(0);return;}
 if(y>=393){
  switch(x*7/800){
  case 0:case 1:case 2:bShow(U_DEST);break;
  case 3:bShow(bpage==11?12:11);break;
  case 4:bShow(U_MEDIA);break;
  case 5:if(routeKm>=routeLength())routeKm=0;routeRun=!routeRun;routeStart=dist;bShow(11);break;
  case 6:dpOpen(DP_NAV_OPTIONS);break;
  }return;
 }
 if(bpage==12){
  if(x<292&&y>212&&y<=315){detour=!detour;routeRun=0;routeKm=0;}
  bShow(11);
 }else bShow(U_DEST);
}
static void dpEQ(void){
 dpTitle("Graves - Médios - Agudos");
 const char *name[]={"Graves","Médios","Agudos"};
 for(int i=0;i<3;i++){
  int cx=154+246*i,y=233-10*bands[i];
  vc(cx,75,name[i],1,0xffffff);
  box(cx-3,126,6,214,0x545454);
  box(cx-3,y>233?233:y,6,abs(233-y),mediaColor());
  for(int k=-10;k<=10;k+=2)box(cx-32,233+k*10,k?14:24,1,0xaaaaaa);
  grad(cx-27,y-9,54,18,0xfefefe,0x777777);box(cx-24,y,48,2,mediaColor());
  char val[12];snprintf(val,sizeof val,"%d",bands[i]);
  vc(cx,342,val,1,0xffffff);
  bButton(cx+48,123,49,50,"+",0);bButton(cx+48,292,49,50,"-",0);
 }
 dpGray(26,409,748);vc(400,422,"Restaurar padrão",1,0x151515);
}
// The console sits on the balance axis. Keep the full front and rear
// seats, tinting only this layer so the heating view stays in colour.
static void dpBalanceCabin(void){
 const B8Sprite s=dpCabinBalance;
 for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++){
  const uint8_t *p=art+s.offset+4*(y*s.w+x);
  if(!p[3])continue;
  int grey=(54*p[0]+183*p[1]+19*p[2])/p[3];
  int edge=x<s.w/2?x:s.w-1-x;
  int opacity=p[3]*(edge<32?edge:32)*140/(255*32);
  alpha_px(400-s.w/2+x,62+y,0x010101*grey,opacity);
 }
}
enum { DP_BAL_X=400, DP_BAL_Y=270, DP_BAL_DX=30, DP_BAL_DY=19 };
static void dpBalance(void){
 dpTitle("Balanço - Fader");
 bBorder(490,6,210,49,0xc2c3c5);
 vc(595,13,"Centralizar",1,0xffffff);
 grad(0,62,800,208,0x050507,0x212224);
 grad(0,270,800,210,0x212224,0x050507);
 dpBalanceCabin();
 // Grid, cursor and touch map share the same scale, including the end stops.
 for(int j=-10;j<=10;j+=2){
  int a=j?23:72;
  for(int y=80;y<=460;y++)alpha_px(DP_BAL_X+j*DP_BAL_DX,y,0xffffff,a);
  for(int x=100;x<=700;x++)alpha_px(x,DP_BAL_Y+j*DP_BAL_DY,0xffffff,a);
 }
 int x=DP_BAL_X+bands[3]*DP_BAL_DX,y=DP_BAL_Y+bands[4]*DP_BAL_DY;
 box(x-1,62,2,418,mediaColor());box(84,y-1,633,2,mediaColor());
 dpDot(x,y,18,0x141619);dpDot(x,y,16,0xffffff);dpDot(x,y,13,mediaColor());
 bArrow(48,DP_BAL_Y,-1);bArrow(752,DP_BAL_Y,1);
}
static void dpMixTap(int x,int y){
 if(bpage==U_BALANCE){
  if(y<62){
   if(x<482||x>=708)return;
   bands[3]=bands[4]=0;
  }else if((x<96||x>=704)&&abs(y-DP_BAL_Y)<=36){
   bands[3]=bound16(bands[3]+(x<96?-1:1));
  }else{
   bands[3]=bound16((int)round((double)(x-DP_BAL_X)/DP_BAL_DX));
   bands[4]=bound16((int)round((double)(y-DP_BAL_Y)/DP_BAL_DY));
  }
 }else if(y>=408){
  if(bpage==U_VOLUME)audioLevel=65;
  else bands[0]=bands[1]=bands[2]=0;
 }else if(bpage==U_AUDIO&&y>=110&&y<=350&&x>=31&&x<769){
  int i=(x-31)/246,dx=x-(154+246*i);
  if(dx<44)bands[i]=bound16((int)round((233-y)/10.));
  else if(y<185||y>275)bands[i]=bound16(bands[i]+(y<185?1:-1));
 }else if(bpage==U_VOLUME&&y>=220&&y<=310)audioLevel=(int)fmax(0,fmin(100,(x-124)/5.52));
 audioChange();
}
static void dpColors(void){
 dpTitle(choosingTone?"Tema do menu":"Brilho e cores da tela");
 for(int i=0;i<2;i++){
  int x=26+375*i;
  dpGray(x,128,365);text22(x+55,128,287,i?"Manual":"Automático",0x151515);
  if((choosingTone?menuTone==-1:automatic)==!i)mediaIcon(OEM_TICK,x+7,138,39,39,0x181818);
 }
 for(int i=0;i<(choosingTone?24:10);i++){
  int w=choosingTone?62:75,k=choosingTone?i:swatch[i];
  int x=32+i%(choosingTone?12:10)*w,y=214+(i/12)*66;
  box(x,y,w-10,51,choosingTone?tones[k]:vivid[k]);
  if(k==(choosingTone?menuTone:bstyle)){
   bBorder(x-3,y-3,w-4,57,0xffffff);bBorder(x-4,y-4,w-2,59,0xffffff);
  }
 }
 if(!choosingTone){
  vt(32,299,"Brilho",0,0xf0f0f0);
  box(160,313,495,7,0x525252);box(160,313,55*brightness,7,dpAccent());
  grad(149+55*brightness,301,22,30,0xffffff,0x777777);
  char level[12];snprintf(level,sizeof level,"%d%%",10*(brightness+1));vc(725,301,level,0,0xffffff);
  dpGray(26,394,748);vc(400,406,"Tema do menu",1,0x151515);
 }
}
static void dpMore(void){
 dpTitle("Mais funções");
 const char *items[]={"Think Blue. Trainer","Laptimer","HOME","Dados de condução","Sport","Páginas personalizadas","Ajustes"};
 for(int i=0;i<7;i++)dpHalf(i,items[i],1);
}
static void dpSim(void){
 dpTitle("Simulação do veículo");
 for(int i=0;i<2;i++){
  char n[48];snprintf(n,sizeof n,"-     %d %s     +",i?load:(int)displayDistance(speed),i?"%":speedUnit());
  row22(i,i?"Carga do motor":"Velocidade",VALUE22,n,0,1);
 }
 plain22(2,paused?"Retomar":"Pausar");plain22(3,"Restaurar parâmetros");
}
static void dpReadings(void){
 dpTitle("Selecionar instrumento");
 for(int i=0;i<10;i++){
  dpHalf(i,read16[i],1);
  if(i==dialset[slot16])mediaIcon(OEM_TICK,344+375*(i%2),rowY22(i/2)+11,39,39,0x151515);
 }
 plain22(5,"Unidades");
}
// Passat MY19, fig. 127. Keep up to 30 five-second samples from this trip.
static int dpTip;
static const char *dpEcoMean;   // média lida do carro; sem ela a página é o simulador
static void dpThinkBlue(void){
 static int samples[30],count;
 static double recorded=-1;
 int score=(int)fmax(0,round(100-load*.68-fmax(0,speed-90)*.45));
 DpTrip trip=dpTrip(0);
 if(recorded>trip.seconds){count=0;recorded=-1;}
 if(recorded<0||trip.seconds-recorded>=5){
  if(count==30){memmove(samples,samples+1,29*sizeof(int));count--;}
  samples[count++]=score;recorded=trip.seconds;
 }
 if(dpEcoMean)count=score=0;
 dpBase();dpVehicleTitle("Think Blue. Trainer.");
 sprite(score>=60?dpArtSideDial:dpArtIdleDial,29,108,-1);
 sprite(score>=60?dpArtSideDial:dpArtIdleDial,523,108,-1);
 char value[40];
 snprintf(value,sizeof value,"%d",score);
 int left=153-(measure(value,3)+measure("/100",0)+6)/2;
 if(dpEcoMean){vc(153,199,"--",3,0xffffff);vc(153,263,"Sem dados",0,0xdadada);}
 else{vt(left,199,value,3,0xffffff);vt(left+measure(value,3)+6,224,"/100",0,0xffffff);}
 if(dpEcoMean)snprintf(value,sizeof value,"%s",dpEcoMean);
 else if(trip.litres>.0001)bNum(value,sizeof value,displayDistance(trip.km/trip.litres),1);
 else strcpy(value,"--");
 vc(647,199,value,3,0xffffff);
 vc(647,263,unitMask&4?"Ø mi/l":"Ø km/l",0,0xdadada);
 dpDot(400,232,110,0x767676);dpDot(400,232,108,0xd9dcdf);
 dpDot(400,232,105,0x292929);
 // Cache the segment number and radius rather than computing angles each frame.
 static unsigned char slot[199*199],radius[199*199];
 static int ready;
 for(int y=-99;y<=99;y++)for(int x=-99;x<=99;x++){
  int i=(y+99)*199+x+99;
  if(!ready){
   int deg=(int)(atan2(x,-y)*57.2957795+540)%360;
   slot[i]=deg%12<2?30:deg/12;
   radius[i]=(int)sqrt(x*x+y*y);
  }
  int r=radius[i],k=slot[i];
  if(r<46||r>98)continue;
  int active=k<count&&r<=48+samples[k]*47/100;
  int c=active?(k==count-1?0xf6f6f6:0x009fda):k==30?0x151515:0x212121;
  if((k==7||k==8||k==21||k==22)&&r>=91)c=0x00a7e3;
  px(400+x,232+y,c);
 }
 ready=1;dpDot(400,232,46,0x00a8e2);dpDot(400,232,43,0x262626);
 if(!dpEcoMean)sprite(speed>110?dpArtRevs:load>70?dpArtEconomy:dpArtCoast,364,196,0xffffff);
 bBorder(298,345,205,41,0x959595);sprite(dpArtEcoText,335,346,-1);
 if(dpTip){
  box(120,173,560,122,0x101010);bBorder(120,173,560,122,0x858585);
  vc(400,187,"Think Blue.",1,0x00a7e3);
  vc(400,241,"Mantenha uma velocidade constante.",0,0xffffff);
 }
}
// Volante e bússola não têm leitura nesta central. Óleo, água e velocidade só
// aparecem com um valor confirmado. No simulador valem os números de exemplo.
static int dpOffroadRead(int k,double *v){
#ifdef VST_TELEMETRY
 static const int kind[]={-1,-1,CAR_OIL,CAR_COOLANT,CAR_SPEED};
 if(kind[k]<0||!car_read_dial(kind[k],v)||!isfinite(*v))return 0;
 if(k==4)*v=displayDistance(*v);
#endif
 return 1;
}
static void dpOffroad(void){
 dpBase();vc(400,53,"Indicação off-road",1,0xffffff);
 double vals[]={0,heading16,86+load*.23*response_factor(),88+load*.08,displayDistance(speed)};
 for(int i=0;i<3;i++){
  int down=15*dpDialGrow/256;             // no arrows to leave room for
  int cx=171+229*i,k=offroad[i],x=cx-103,y=141+down;
  int ok=dpOffroadRead(k,&vals[k]);
  if(!dpDialGrow)dpInstrumentArrows(cx);
  if(k==0){
   sprite(dpArtSteeringRing,x,y,-1);sprite(dpArtSteeringWheel,x,y,-1);
   sprite(dpArtSteeringInner,x,y,-1);if(ok)sprite(dpArtPointers,x,y,dpAccent());
  }else if(k==1){
   sprite(dpArtCompassFrame,x,y,-1);sprite(dpArtCompassFace,x,y,-1);
   const char *directions[]={"N","L","S","O"};
   for(int j=0;j<36&&ok;j++){
    double a=(j*10-heading16)*.01745329252,sn=sin(a),cs=cos(a);
    if(j%9==0)vc(cx+(int)round(sn*70),231+down-(int)round(cs*70),directions[j/9],0,0xffffff);
    else for(int r=60;r<=(j%3?68:76);r++)dpDot(cx+(int)round(sn*r),244+down-(int)round(cs*r),1,0xcdcdcf);
   }
   if(ok)sprite(dpArtNorth,x,y,dpAccent());
  }else{
   sprite(k==4?dpArtMeter:dpArtThermometer,x,y,-1);
   if(ok)dpNeedle(cx,244+down,k==4?(vals[4]/280.-.5)*4.4:(vals[k]-90)*.035,0,97);
   if(k==4)vc(cx,292+down,speedUnit(),0,0xffffff);
   else sprite(k==2?dpArtOilTemp:dpArtCoolant,cx-27,281+down,0xffffff);
  }
  char a[32]="--";
  if(ok){bNum(a,sizeof a,vals[k],0);if(k!=4)strcat(a,"°");}
  vc(cx,226+down,a,1,0xffffff);
 }
 dpFooter();
}
#include "DiscoverClimate.h"
static void dpLap(void){
 double now=elapsed();char val[30],cent[6];
 sprite(dpArtStopwatch,91,127,-1);needle(206,242,fmod(now,60)/60,70,101);
 lapText(val,now);strcpy(cent,val+6);val[5]=0;
 vc(206,189,val,1,0xffffff);dpDigits(206,233,cent,0);
 int x=385,y=128;
 bBorder(x,y,348,117,0xeeeeee);box(x,y+58,348,1,0xeeeeee);
 box(x+116,y,1,117,0xeeeeee);box(x+232,y+58,1,59,0xeeeeee);
 sprite(lapActive?dpArtTimerPause:dpArtTimerPlay,416,130,0xffffff);
 double delta=fmax(0,now-lapSplit);
 char timer[48];lapText(val,delta);
 snprintf(timer,sizeof timer,"%02d:%s",(int)(delta/3600),val);
 vc(617,138,timer,1,0xffffff);
 sprite(dpArtTimerReset,416,188,lapActive?0x727274:0xffffff);
 sprite(dpArtTimerNew,532,188,lapActive?0xffffff:0x727274);
 smallIcon(b8_mini_flag,675,215,39,0,0xffffff);
 for(int i=0;i<2&&lapCounter>(unsigned)i;i++){
  snprintf(val,sizeof val,"Volta %u",lapCounter-i);vt(399,261+43*i,val,0,0xffffff);
  lapText(val,lapTimes[i]);dpRight(728,261+43*i,val,0,lapBest==lapTimes[i]?0x76e065:0xffffff);
 }
 if(lapBest>0){lapText(val,lapBest);vt(399,347,"Melhor",0,0x91d77b);dpRight(728,347,val,0,0xffffff);}
}
static void dpLapTap(int x,int y){
 if(x<385||x>=733||y<128||y>=245)return;
 if(y<186){if(x<501)lapTap(400,129);}
 else if(x>=617){bShow(3);return;}
 else lapTap(x<501?400:540,200);
 bShow(15);
}
static int dpDetail(void){
 char s[90];
 switch(bpage){
 case 4:dpDriving();break;
 case 5:{
  dpTitle("Individual");
  const char *labels[]={"Motor","Direção","Climatização"};
  for(int i=0;i<3;i++)row22(i,labels[i],VALUE22,"--",0,0);
  plain22(3,"Restaurar padrão");vt(46,352,"A central não envia estes ajustes ao carro.",0,0xcccccc);break;
 }
 case 8:dpSim();break;
 case 11:case 12:dpMap();break;
 case 13:dpColors();break;
 case 14:dpTitle("Tela de inicialização");startDraw();break;
 case 17:startArt(0);break;
 case 18:dpClimate();break;
 case DP_SEATS:dpSeats();break;
 case 20:case 21:jPages();break;
 case 23:jControls();break;
 case U_AUDIO:dpEQ();break;
 case U_BALANCE:dpBalance();break;
 case U_VOLUME:
  dpTitle("Volume");snprintf(s,sizeof s,"%d",audioLevel);vc(400,141,s,3,0xffffff);
  box(124,260,552,8,0x565656);box(124,260,552*audioLevel/100,8,mediaColor());
  grad(111+552*audioLevel/100,246,26,36,0xffffff,0x686868);
  dpGray(26,409,748);vc(400,421,"Restaurar padrão",1,0x151515);break;
 case U_HELP:
  dpTitle(systems16[guide]);dpLineIcon(0,159,205,1.,0xffffff);
  vt(263,135,dpHelpText?dpHelpText:"Conecte o dispositivo à entrada USB.",1,0xffffff);
  vt(263,196,dpHelpNote?dpHelpNote:"Verifique a compatibilidade do telefone.",0,0xcccccc);
  plain22(5,"Informações do App-Connect");break;
 case U_READINGS:dpReadings();break;
 case U_ABOUT:dpTitle("Informações do sistema");plain22(0,"Visteon Studio MIB2");plain22(1,"Discover Pro    UI23.1");break;
 case U_EXTRA:dpMore();break;
 case U_DEST:
  dpTitle("Meus destinos");
  for(int i=0;i<5;i++)check22(i,places16[i],i==routeStop);
  plain22(5,"Trânsito");break;
 case U_OFFROAD:dpOffroad();break;
 case U_COMFORT:dpClimate();break;
 case DP_TV:dpTV();break;
 case DP_SURFACE:dpSubmenu();break;
 case DP_IMAGES:dpPhoto();break;
 case U_PHONE:phone22();break;
 case U_SCAN:
  dpTitle(deviceMode==0?"Aparelhos Bluetooth":deviceMode==1?"Aparelhos pareados":"Histórico de conexões");
  if(!deviceMode&&!deviceResults22){
   box(26,69,748,330,0xd5d6d8);
   vt(48,93,"Buscando aparelhos...",1,0x151515);vt(48,136,"Áudio Bluetooth interrompido.",1,0x151515);
   vt(48,220,"Ative o Bluetooth e a visibilidade no aparelho.",0,0x171717);
   dpGray(26,409,748);vc(400,421,"Resultados",1,0x151515);
  }else vt(32,99,"Nenhum aparelho disponível.",1,0xeeeeee);
  break;
 case U_BT:
  dpTitle("Configurações de Bluetooth");
  check22(0,"Bluetooth",btEnabled);
  row22(1,"Visibilidade",DROP22,visibility22[visible22],0,btEnabled);
  row22(2,"Nome",VALUE22,name22,0,btEnabled);
  for(int i=0;i<2;i++){
   int x=26+362*i;dpGray(x,273,357);
   text22(x+18,273,326,i?"Buscar aparelhos":"Aparelhos pareados",btEnabled?0x191919:0x646464);
  }
  row22(4,"Áudio Bluetooth (A2DP/AVRCP)",CHECK22,NULL,btAudio,btEnabled);
  break;
 case U_SLEEP:{
  box(0,0,800,480,0);if(!dpOpts[6])break;
  sprite(ui_spotlight,0,0,-1);sprite(ui_shadow,0,280,-1);sprite(ui_face,257,97,-1);
  int sec=(uiTime+(int)last+dpClockOffset+86400)%86400;
  struct clock_frame hands[]={ui_hour[sec/720%60],ui_minute[sec/60%60],ui_second[sec%60]};
  for(int i=0;i<3;i++)sprite(hands[i].sprite,257+hands[i].x,97+hands[i].y,-1);
  break;
 }
 default:return 0;
 }
 return 1;
}
static int dpDetailTap(int x,int y){
 int r=slot22(y);
 if(bpage==7){if(x>=700&&y<63)bShow(3);else if(r==0)bShow(U_READINGS);return 1;}
 if(bpage==DP_SURFACE){dpSubTap(x,y);return 1;}
 if(bpage==DP_IMAGES){dpPhotoTap(x,y);return 1;}
 if(bpage==DP_TV){
  if(x>=665&&y>=393)dpOpen(DP_TV_OPTIONS);
  else if(x<120&&y>=393)bShow(U_MEDIA);
  else if(y<=42&&x<180)bShow(0);
  return 1;
 }
 if(bpage==11||bpage==12){dpMapTap(x,y);return 1;}
 if(bpage==4){dpDrivingTap(x,y);return 1;}
 if(bpage==17){bShow(14);return 1;}
 if(bpage==13){
  if(y<63&&x>=701){if(choosingTone)choosingTone=0;else{bShow(dpStack[13]);return 1;}}
  else if(y>=128&&y<188){
   if(choosingTone)menuTone=x<400?-1:7;
   else{automatic=x<400;menuTone=automatic?-1:-2;}
  }else if(choosingTone){
   if(y>=214&&y<346&&x>=32&&x<776)menuTone=(x-32)/62+12*((y-214)/66);
  }else if(y>=214&&y<265&&x>=32&&x<782){manualHue=swatch[(x-32)/75];automatic=0;menuTone=-2;}
  else if(y>287&&y<352&&x>=149&&x<720)brightness=(int)fmin(9,fmax(0,round((x-160)/55.)));
  else if(y>=394)choosingTone=1;
  visualSave();bShow(13);return 1;
 }
 if(bpage==5||bpage==8||bpage==14||bpage==U_AUDIO||bpage==U_BALANCE||bpage==U_VOLUME||
    bpage==U_HELP||bpage==U_READINGS||bpage==U_ABOUT||bpage==U_EXTRA||bpage==U_DEST){
  if(y<63&&x>=(bpage==U_BALANCE?708:701)){bShow(dpStack[bpage]);return 1;}
  switch(bpage){
  case 5:
   if(r>=0&&r<3)individual[r]=(individual[r]+1)%4;
   if(r==3)for(int i=0;i<3;i++)individual[i]=2;
   bShow(5);break;
  case 8:{
   int delta=x<540?-10:10;
   if(r==0)speed=(int)fmin(160,fmax(0,speed+delta));
   if(r==1)load=(int)fmin(100,fmax(0,load+delta));
   if(r==2)paused=!paused;
   if(r==3){speed=65;load=35;paused=0;}
   bShow(8);break;
  }
  case 14:
   if(y>=188&&y<=252&&x>=462){if(x<=536||x>=691)splash=(splash+(x<=536?6:1))%7;visualSave();dpPersonalSave();bShow(14);}
   else if(x>=463&&x<762&&y>=324&&y<382){strcpy(draft22,dpDriver);bShow(U_NAME);}
   else if((x>=22&&x<432&&y>=121&&y<367)||(x>=463&&x<762&&y>=257&&y<315))bShow(17);
   break;
  case U_AUDIO:case U_BALANCE:case U_VOLUME:dpMixTap(x,y);break;
  case U_HELP:if(r==5)bShow(U_INFO);break;
  case U_READINGS:
   if(r>=0&&r<5){setReading(slot16,r*2+(x>=400));bShow(3);}
   if(r==5)bShow(24);
   break;
  case U_EXTRA:{
   const int items[]={U_ECO,15,16,2,3,20,22};
   int i=r*2+(x>=400);
   if(i>=0&&i<7)page16(items[i]);
   break;
  }
  case U_DEST:
   if(r>=0&&r<5){routeStop=r;routeKm=routeRun=0;bShow(11);}
   if(r==5)bShow(12);
   break;
  }
  return 1;
 }
 if(bpage==U_ECO&&y>=42&&y<393&&(dpTip||(x>=545&&x<750&&y>=338&&y<383))){
  dpTip=!dpTip;bShow(U_ECO);return 1;
 }
 if(bpage==23&&y>=103&&y<393){
  if(x<265&&y>=107&&y<389)inspection=(y-107)/47;
  else if(x>=289&&x<757&&y>=116&&y<=339)alerts12^=1u<<inspection;
  bShow(23);return 1;
 }
 return 0;
}
