// Native Jetta bench pages. No command here closes the guest panel.
// The host provides faceplate events through the reserved first scan line.
enum { U_MEDIA=25,U_PHONE,U_APP,U_AUDIO,U_INFO,U_SOURCES,U_BT,U_DEST,U_HOME_EDIT,U_SLEEP,U_HELP,U_READINGS,U_FACES,U_ABOUT,U_VEHICLE,U_OFFROAD,U_ECO,U_PARK,U_EXTRA,U_PREFS,U_QUEUE,U_LANG,U_BALANCE,U_VOLUME,U_COMFORT };
static int developer16,sensor[8],offroad[]={0,1,2},heading16=147;
static int source,guide,journey,editSlot,slot16,resumePage,homeSlots[]={11,19,26};
static int bands[]={0,0,0,0,0},routeStop=1,routeRun,detour;
static double routeKm,routeStart;
static const char *places16[]={"Casa","Trabalho","Estacionamento","Posto de combustível","Centro"};
static const char *sources16[]={"USB","Bluetooth","Cartão SD","AUX"};
static const char *systems16[]={"Android Auto","Apple CarPlay","MirrorLink","App-Connect"};
static const char *read16[]={"Pressão do turbo","Óleo","Potência","Rotação","Arrefecimento","Força G","Torque","Velocidade","Carga do motor","Consumo"};
static const char *readingUnit(int n){
 const char *units[]={"bar","°C",powerUnit(),"rpm","°C","g",torqueUnit(),speedUnit(),"%","l/h"};
 return units[n];
}
static void uiTitle(const char *label,int next){
 bBase();bBorder(15,47,60,49,0x66676b);bArrow(45,72,-1);vc(400,51,label,2,0xffffff);
 if(next){bBorder(725,47,60,49,0x66676b);bArrow(755,72,1);}
 box(0,103,800,1,0x545558);
}
static void uiList(int i,const char *name,const char *value,B8Sprite icon){
 int y=104+58*i;
 sprite(icon,18,y+12,-1);vt(69,y+12,name,1,0xffffff);
 vt(724-measure(value,0),y+17,value,0,0xbbbdc2);bArrow(766,y+29,1);
 box(0,y+57,800,1,0x48494b);
}
static void meter16(char *out,double value,int decimals,const char *unit){
 char num[32];bNum(num,sizeof num,value,decimals);snprintf(out,48,"%s %s",num,unit);
}
static double routeLength(void){
 const double lengths[]={2.8,5.9,4.2,3.4,6.4};
 return lengths[routeStop]+(detour?.6:0);
}
static void map16(int compact){
 const int dx[]={165,706,557,378,704},dy[]={118,70,225,51,269};
 const int x=dx[routeStop],y=dy[routeStop];
 int path[][2]={{79,287},{226,287},{226,detour?234:170},{detour?378:226,detour?234:170},{detour?378:226,170},{x,170},{x,y}};
 if(routeRun){routeKm+=fmax(0,dist-routeStart);routeStart=dist;if(routeKm>=routeLength()){routeKm=routeLength();routeRun=0;}}
 double len=0;
 for(int i=1;i<7;i++)len+=abs(path[i][0]-path[i-1][0])+abs(path[i][1]-path[i-1][1]);
 double left=len*routeKm/routeLength();
 int mx=79,my=287;
 for(int i=1;i<7;i++){
   int vx=path[i][0]-mx,vy=path[i][1]-my,d=abs(vx)+abs(vy);
   if(left<d){heading16=vx>0?90:vx<0?270:vy>0?180:0;mx+=vx*left/d;my+=vy*left/d;break;}
   left-=d;mx+=vx;my+=vy;
 }
 int ox=compact?4:0,oy=compact?83:41,w=compact?449:800,h=compact?264:351;
#ifdef VST_UI23
 if(compact){ox=0;oy=42;w=543;h=351;}
#endif
 int sx=compact?(int)fmax(0,fmin(800-w,mx-w/2)):0,sy=compact?(int)fmax(0,fmin(351-h,my-h/2)):0;
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
   const unsigned char *c=art+ui_city.offset+4*((sy+j)*800+sx+i);
#ifdef VST_UI23
   // Keep the navigation line continuous where it meets the old orange guide.
   if(c[0]>196&&c[1]<166&&c[2]<100){px(ox+i,oy+j,accents[bstyle]);continue;}
#endif
   px(ox+i,oy+j,(c[0]<<16)|(c[1]<<8)|c[2]);
 }
 for(int i=1;i<7;i++){
   int x1=path[i-1][0],x2=path[i][0],y1=path[i-1][1],y2=path[i][1];
   int ax=fmax(0,fmin(x1,x2)-sx-4),ay=fmax(0,fmin(y1,y2)-sy-4);
   int bx=fmin(w,fmax(x1,x2)-sx+4),by=fmin(h,fmax(y1,y2)-sy+4);
   if(bx>ax&&by>ay)box(ox+ax,oy+ay,bx-ax,by-ay,accents[bstyle]);
 }
 smallIcon(ui_navigation,ox+mx-sx,oy+my-sy,34,heading16/90,0xffffff);
 if(x-sx>=19&&x-sx<w-19&&y-sy>=36&&y-sy<h)sprite(b8_mini_flag,ox+x-sx-19,oy+y-sy-35,-1);
 char eta[88],distance[48];double remain=routeLength()-routeKm;
 meter16(distance,displayDistance(remain),1,distanceUnit());
 if(speed)snprintf(eta,sizeof eta,"%s   %d min",distance,(int)ceil(60*remain/speed)+(!detour&&remain>0?4:0));
 else snprintf(eta,sizeof eta,"%s",distance);
 if(compact){
#ifdef VST_UI23
  grad(0,393,w,87,0x1e1f20,0);
  box(0,393,w,2,0x2b8cc6);
  smallIcon(ui_navigation,34,436,33,0,0xffffff);
  vt(66,403,places16[routeStop],1,0xffffff);
  vt(66,442,"Demonstração sem GPS",0,0xb3b3b4);
  vt(523-measure(eta,0),409,eta,0,0xffffff);
  if(mx-sx<w-70||my-sy>60){
    box(477,56,50,44,0x090a0b);bBorder(477,56,50,44,0x777777);
    vc(502,66,"N",0,0xffffff);
  }
  return;
#endif
  box(4,347,w,42,0x08090b);
  smallIcon(ui_mode,30,366,22,0,0xffffff);
  vt(51,353,places16[routeStop],0,0xffffff);vt(436-measure(eta,0),353,eta,0,0xffffff);
  if(mx-sx<w-60||my-sy>60){
    for(int i=-19;i<=19;i++)for(int j=-19;j<=19;j++){
      int r=i*i+j*j;
      if(r<=361)alpha_px(420+i,113+j,r>=324?0xcccccc:0x08090b,207);
    }
    vc(420,102,"N",0,0xffffff);
  }
 }else{
#ifdef VST_UI23
  if(dpMapPanel&&bpage==11)
#endif
  {box(12,54,314,78,0x08090b);box(12,54,4,78,accents[bstyle]);vt(28,57,places16[routeStop],1,0xffffff);vt(28,99,eta,0,0xffffff);}
  box(533,344,254,38,0x08090b);vc(660,349,"Demonstração sem GPS",0,0xffffff);
 }
}
static const int tileIds[]={11,25,26,19,2,1,3};
static const char *tileLabels[]={"Navegação","Mídias","Telefone","Rádio","Viagem","Veículo","Sport"};
static int tileIdx(int id){for(int i=0;i<7;i++)if(tileIds[i]==id)return i;return 0;}
static void homeRadio(int x,int y,int w,int h){
 int cx=x+w/2,cy=y+h/2+18,active=-1;
 for(int i=0;i<15;i++)if(stations[i]==station){active=i;break;}
 char v[32];snprintf(v,sizeof v,"%d,%d",station/10,station%10);
 int half=measure(v,2)/2;
 vc(cx,cy-48,v,2,0xffffff);
 vt(cx-half-37,cy-31,"FM",0,0xe3e3e4);
 vt(cx+half+6,cy-31,"MHz",0,0xe3e3e4);
 for(int d=-1;d<=1;d+=2){
   int bx=cx+d*(w/2-31);bBorder(bx-23,cy-29,47,58,0x515255);
   bArrow(bx,cy,d);
 }
 int span=w-138,l=cx-span/2;
 for(int i=0;i<=40;i++){
   int hh=i%5?10:20;
   box(l+span*i/40,cy+20-hh,1,hh,0x96999e);
 }
 box(l,cy+20,span+1,1,0xa0a0a4);
 box(l+(station-875)*span/205-1,cy-3,3,25,accents[bstyle]);
 vt(l,cy+23,"87,5",0,0xe2e2e2);vt(l+span-30,cy+23,"108",0,0xe2e2e2);
 if(active>=0){snprintf(v,sizeof v,"Memória %d",active+1);vc(cx,cy+23,v,0,0xffffff);}
}
static void home16(void){
 bBase();
 B8Sprite icons[]={ui_compassVW,ui_note,ui_phone, b8_radio,ui_mode,b8_mini_car,ui_speed};
 for(int i=0;i<3;i++){
   int x=i?457:4,y=i==2?220:46,w=i?339:449,h=i?169:343,k=tileIdx(homeSlots[i]);
   if(!i&&!k)map16(1);
   else if(k==3)homeRadio(x,y,w,h);
   else{
     char a[56]="",b[56]="";
     switch(k){
     case 0:snprintf(a,sizeof a,"%s",places16[routeStop]);meter16(b,displayDistance(routeLength()-routeKm),1,distanceUnit());break;
     case 1:snprintf(a,sizeof a,"Selecionar fonte");snprintf(b,sizeof b,"%s",sources16[source]);break;
     case 2:snprintf(a,sizeof a,"Conectar telefone");snprintf(b,sizeof b,"Bluetooth   Desconectado");break;
     case 4:meter16(a,displayDistance(dist),1,distanceUnit());meter16(b,displayDistance(speed),0,speedUnit());break;
     case 5:snprintf(a,sizeof a,"%s",alerts12?"Manutenção":"Nenhum registro");break;
     case 6:meter16(a,86+load*.23*response_factor(),0,"°C");meter16(b,load*.0165*response_factor()+speed/360.,2,"bar");break;
     }
     int cy=y+h/2+20;
     smallIcon(k==2?ui_phoneUSB:icons[k],x+42,cy,k==2?44:36,0,0xffffff);
     box(x+70,cy-33,1,66,0x46484c);
     vt(x+81,cy-31,a,measure(a,1)<w-90?1:0,0xffffff);vt(x+81,cy+7,b,0,0xc0c3c7);
   }
   grad(x,y,w,38,0x232428,0x08090a);
   smallIcon(icons[k],x+24,y+19,24,0,0xffffff);
   vt(x+45,y+6,tileLabels[k],0,0xffffff);bArrow(x+w-23,y+19,1);bBorder(x,y,w,h,0x4c4c50);
 }
 item(0,5,"Menu",b8_mini_pick,0);item(1,5,"Personalizar",ui_list,0);item(2,5,"Trocar disposição",ui_house,0);
 item(3,5,"Sport",ui_speed,0);item(4,5,"Ajustes",ui_gear,0);
}
static void trip16(void){
 const char *titles[]={"Desde a partida","Desde abastecimento","Modo autoescola"};
 uiTitle(titles[journey],1);
 const char *names[]={"Distância","Tempo",journey==2?"Velocidade média":"Consumo médio",journey==2?"Consumo médio":"Instantâneo","Autonomia"};
 char v[5][48],sp[48];const char *eff=unitMask&4?"mi/l":"km/l";
 double avg=fuel>0?dist/fuel:0,km=dist+(journey==1?128:0);
 int mins=(int)(driveSeconds/60)+(journey==1?145:0);
 meter16(v[0],displayDistance(km),1,distanceUnit());
 snprintf(v[1],48,"%d:%02d h",mins/60,mins%60);
 meter16(v[2],displayDistance(journey==1?km/(fuel+10):avg),1,eff);
 if(journey==2){meter16(v[2],displayDistance(dist*3600/fmax(1,driveSeconds)),0,speedUnit());meter16(v[3],displayDistance(avg),1,eff);}
 else meter16(v[3],fuel_rate(),1,"l/h");
 meter16(v[4],displayDistance(fmax(0,floor((18-fuel)*avg/5)*5)),0,distanceUnit());
 meter16(sp,displayDistance(speed),0,speedUnit());
 sprite(ui_speed,19,120,-1);vt(68,120,"Velocidade",1,0xffffff);vt(405-measure(sp,2),113,sp,2,0xffffff);
 box(425,104,1,289,0x525256);box(16,168,393,1,0x454549);
 sprite(b8_side,12,215,-1);box(0,360,425,2,0x55565a);
 B8Sprite icons[]={ui_mode,ui_timer,ui_fuel,ui_fuel,ui_fuel};
 for(int i=0;i<5;i++){
   int y=104+i*58;sprite(icons[i],436,y+11,-1);vt(478,y+16,names[i],0,0xe0e1e5);
   int z=measure(v[i],1)+measure(names[i],0)>294?0:1;vt(785-measure(v[i],z),y+(z?12:16),v[i],z,0xffffff);
   box(426,y+57,374,1,0x414246);
 }
}
static void sleep16(void);
#include "HTMLControls.h"
#ifdef VST_UI21
#include "Volume21.h"
#endif
// DOM metric order differs from the native telemetry indexes.
static const int metric17[]={1,0,2,4,3,5,7,8,9,6};
static int selectionOrigin=1;
static void colors17(void){
 bBase();bBorder(15,50,60,46,0x54555a);bArrow(45,73,-1);
 vc(choosingTone?400:332,53,choosingTone?"Tema do menu":"Cores da tela",2,0xffffff);
 if(!choosingTone)bButton(615,50,170,46,"Tema do menu",0);
 else bButton(705,50,80,46,"Menu",0);
 box(0,103,800,1,0x4c4c50);
 bButton(32,128,362,58,choosingTone?"Colorido":"Automático",choosingTone?menuTone==-1:automatic);
 bButton(406,128,362,58,choosingTone?"Cor única":"Manual",choosingTone?menuTone!=-1:!automatic);
 if(choosingTone&&menuTone==-1)return;
 for(int i=0;i<(choosingTone?24:10);i++){
  int x=32+(choosingTone?63*(i%12):75*i),y=214+(choosingTone?66*(i/12):0),w=choosingTone?49:61;
  box(x,y,w,52,choosingTone?tones[i]:vivid[swatch[i]]);
  if(choosingTone?menuTone==i:bstyle==swatch[i]){
   bBorder(x-4,y-4,w+8,60,0xffffff);bBorder(x-5,y-5,w+10,62,0xffffff);
  }
 }
 if(!choosingTone){
  vt(32,298,"Intensidade",0,0xffffff);
  box(187,315,495,6,0x505157);box(187,315,brightness*55,6,accents[bstyle]);
  box(180+brightness*55,306,14,24,0xffffff);
  char level[12];snprintf(level,sizeof level,"%d%%",10*(brightness+1));vc(736,298,level,0,0xffffff);
 }
}
// Same 224-degree origin and 12-degree divisions as the reference.
// Cache angles once, so telemetry updates only change the fill threshold.
static void thinkBlue(int score){
 static unsigned char progress[245*245];
 static int ready;
 for(int y=-122;y<=122;y++)for(int x=-122;x<=122;x++){
   int d=x*x+y*y;
   if(d>122*122)continue;
   if(d<=114*114){
     unsigned c=d>=111*111?0x656771:d>=108*108?0xd4d6df:d>=104*104?0x42acf5:
        d>88*88?fade(0x080910,0x339de8,(d-88*88)/23):fade(0x262934,0x080910,d/21);
     px(140+x,246+y,c);px(660+x,246+y,c);
   }
   unsigned c;
   if(d>120*120)c=0xffffff;
   else if(d>106*106)c=0xacafb8;
   else if(d>77*77){
     int i=(y+122)*245+x+122;
     if(!ready){
       double angle=atan2((double)x,-(double)y)*57.295779513+360;
       int fraction=(int)((angle+136)*2)%720;
       progress[i]=(int)angle%12==0?255:fraction*200/720;
     }
     c=progress[i]==255?0x10101b:progress[i]<2*score?0x408cca:0x696b77;
   }else if(d>73*73)c=0x242532;
   else if(d>70*70)c=0xa5a7ae;
   else c=y<0?fade(0x727681,0x20222a,(70+y)*255/70):fade(0x17191f,0x565964,y*255/70);
   px(400+x,246+y,c);
 }
 ready=1;
}
static void render16(void){
 char a[72];
 if(htmlPage())return;
 switch(bpage){
 case 2:trip16();break;
 case 11:
  bBase();map16(0);item(0,5,"Menu",b8_mini_pick,0);item(1,5,"Destinos",ui_list,0);
  item(2,5,routeRun?"Pausar":"Iniciar rota",ui_navigation,routeRun);item(3,5,"Trânsito",ui_mode,0);item(4,5,"Ajustes",ui_gear,0);return;
 case 12:uiTitle("Trânsito",0);uiList(0,"R. Augusta","4 min",ui_mode);uiList(1,"Desvio",detour?"Ativado":"Desativado",ui_navigation);uiList(2,"Navegação","",ui_navigation);break;
 case 16:home16();return;
 case 13:colors17();return;
 case 1:
  bBase();
  if(alerts12){LAYOUT(stateVW);}
  else{LAYOUT(stateClear);}
  if(alerts12 && alerts12!=32){
   box(16,192,220,52,0x0b0b11);
   int first=0;while(first<5&&!(alerts12&(1u<<first)))first++;
   const char* parts[]={"Motor","Câmbio","Pneus","Freios","Bateria","Óleo"};
   vt(22,201,parts[first],0,0xffffff);
  }
  return;
 case U_VEHICLE:bBase();LAYOUT(vehicleList);return;
 case U_OFFROAD:{
  uiTitle("Informações Offroad",0);
  B8Sprite icons[]={ui_wheel,ui_compassVW,ui_oil,ui_thermo,ui_speed};
  double vals[]={0,heading16,86+load*.23*response_factor(),88+load*.08,displayDistance(speed)};
  for(int i=0;i<3;i++){
    int cx=133+267*i,k=offroad[i];sprite(b8_ring,cx-110,132,-1);
    meter16(a,vals[k],0,k<2?"°":k==4?speedUnit():"°C");
    vc(cx,201,a,measure(a,2)>152?1:2,0xffffff);sprite(icons[k],cx-18,257,-1);
    bArrow(cx-117,240,-1);bArrow(cx+117,240,1);
  }
  break;
 }
 case U_ECO:{
  uiTitle("Treino Think Blue.",0);
  int score=(int)fmax(0,round(100-load*.68-fmax(0,speed-90)*.45));
  thinkBlue(score);
  bNum(a,sizeof a,displayDistance(speed),0);
  vc(400,199,a,3,0xffffff);
  vc(400,262,speedUnit(),0,0xffffff);
  for(int i=0;i<2;i++){
    int cx=i?660:140;
    vc(cx,177,"Desde a partida",0,0xffffff);
    if(i){
      bNum(a,sizeof a,displayDistance(speed/fuel_rate()),1);
      vc(cx,215,a,3,0xffffff);
    }else{
      snprintf(a,sizeof a,"%d",score);
      int left=cx-(measure(a,3)+measure("/100",0))/2;
      vt(left,215,a,3,0xffffff);vt(left+measure(a,3),242,"/100",0,0xffffff);
    }
    vc(cx,287,i?(unitMask&4?"Ø mi/l":"Ø km/l"):"Blue Score",0,0xffffff);
  }
  break;
 }
 case U_PARK:{
  bBase();box(0,102,800,310,0);vc(400,51,"ParkPilot",2,0xffffff);
  sprite(ui_list,25,53,-1);sprite(ui_close,738,52,-1);
#ifdef VST_UI23
  sprite(dpRoof,180,256-dpRoof.h/2,-1);
#else
  sprite(ui_roof,180,150,-1);
#endif
  for(int i=0;i<8;i++){
   int x=sectors[i].x,y=sectors[i].y;
   sprite(sectors[i].base,x,y,-1);
   if(sensor[i]){
    struct clock_frame cell=sectors[i].frame[sectors[i].n-sensor[i]];
    sprite(cell.sprite,x+cell.x,y+cell.y,-1);
   }
  }
  box(0,412,800,1,0x646569);sprite(ui_warning,243,426,-1);
  vt(296,429,"Observe o percurso!",1,0xffffff);
  if(developer16)bButton(662,423,124,46,"Limpar",0);
  return;
 }

 case U_COMFORT:
  uiTitle("Consumidores de conforto",0);
  uiList(0,"Climatronic",jFan?"Ligado":"Desligado",ui_gear);
  snprintf(a,sizeof a,"%d / 7",jFan);uiList(1,"Ventilação",a,ui_gear);
  uiList(2,"A/C",jAC&&jFan?"Ligado":"Desligado",ui_gear);
  break;
 case U_DEST:uiTitle("Destinos",0);for(int i=0;i<5;i++)uiList(i,places16[i],routeStop==i?"Selecionado":"",ui_navigation);break;
 case U_HOME_EDIT:
  snprintf(a,sizeof a,"Home   ·   Janela %d",editSlot+1);uiTitle(a,1);
  for(int i=0;i<7;i++)bButton(14+i%3*260,122+i/3*87,249,72,tileLabels[i],homeSlots[editSlot]==tileIds[i]);break;
 case U_SLEEP:{
  box(0,0,800,480,0);sprite(ui_spotlight,0,0,-1);sprite(ui_shadow,0,280,-1);sprite(ui_face,257,97,-1);
  int sec=uiTime+(int)last;
  struct clock_frame hands[]={ui_hour[sec/720%60],ui_minute[sec/60%60],ui_second[sec%60]};
  for(int i=0;i<3;i++)sprite(hands[i].sprite,257+hands[i].x,97+hands[i].y,-1);
  return;
 }
 case U_FACES:
  bBase();drawPart(html_faceTitle[slot16]);drawPart(html_skin[0]);
  if(facePQ[slot16])drawPart(html_skin[facePQ[slot16]]);
  return;
 case U_READINGS:
  bBase();drawPart(html_readTitle[slot16]);drawPart(html_metric[0]);
  for(int i=1;i<10;i++)if(metric17[i]==dialset[slot16])drawPart(html_metric[i]);
  for(int i=0;i<3;i++)if(unitMask&(1<<i))drawPart(html_units17[i]);
  return;
 }
 bFooter();
}
static void setReading(int idx,int kind){
 for(int i=0;i<3;i++)if(i!=idx&&dialset[i]==kind)dialset[i]=dialset[idx];
 dialset[idx]=kind;
 fprintf(stderr,"VST-B8: READING %d %d\n",idx,kind);
}
static void sleep16(void){
 if(bpage==U_SLEEP)bShow(resumePage);
 else{resumePage=bpage;bShow(U_SLEEP);}
}
static int uiTouch(int x,int y){
 int row=y>=104&&y<393?(y-104)/58:-1;
 if(y<5){
   // QEMU host keys. Ordinary touches are clamped below this strip.
#ifdef VST_UI21
   if(x>=640&&x<720&&(x<664||x>=692)){
     volumeKey(x<664?-5:x>=707?5:0);
     drawVolume21(last);
     return 1;
   }
#endif
   int k=x/80;int dest[]={19,U_MEDIA,U_PHONE,U_APP,22,0,U_AUDIO,U_SLEEP,0,0};
#ifdef VST_UI22
   if(k==6){soundOrigin=0;bShow(U_SOUND_SETUP);return 1;}
   if(k==4)systemOrigin=0;
   mediaPicker=0;
#endif
   if(k==7)sleep16();
   else{if(k==4)settingsOffset=0;if(k==8){jLang=0;fprintf(stderr,"VST-B8: LANG 0\n");}bShow(dest[k]);}
   return 1;
 }
#ifdef VST_UI21
 if(last<volumeUntil&&y<volumeHeight()){volumeUntil=0;bShow(bpage);return 1;}
#endif
 if(bpage==U_SLEEP){sleep16();return 1;}
 if(htmlTouch(x,y))return 1;
 developerTaps=0;
 if(bpage==13){
  if(y<104){
   if(x<95){if(choosingTone)choosingTone=0;else{bShow(22);return 1;}}
   else if(choosingTone&&x>=705){bShow(0);return 1;}
   else if(x>=615)choosingTone=1;
  }else if(y>=128&&y<186){
   if(choosingTone){if(x<400)menuTone=-1;else if(menuTone==-1)menuTone=7;}
   else{automatic=x<400;menuTone=automatic?-1:-2;}
  }else if(choosingTone){
   if(menuTone!=-1&&x>=32&&x<774&&y>=214&&y<332)menuTone=(x-32)/63+12*((y-214)/66);
  }else if(y>=214&&y<266&&x>=32&&x<768){
   manualHue=swatch[(x-32)/75];automatic=0;menuTone=-2;
  }else if(y>=294&&y<=342&&x>=161&&x<=707)brightness=(x-160)/55;
  visualSave();bShow(13);return 1;
 }
 if(bpage==U_PARK){
   if(y<102)bShow(x<100?U_VEHICLE:1);
   else if(developer16){
    if(y>=412&&x>=660)memset(sensor,0,sizeof sensor);
    else if(y<412&&(x<180||x>=590)){
     int i=(x>=590?4:0)+(y<192?0:y<257?1:y<322?2:3);
     sensor[i]=(sensor[i]+1)%(sectors[i].n+1);
    }
    bShow(U_PARK);
   }return 1;
 }
 if(bpage==1){
  if(y>=393){
   if(x<134){selectionOrigin=1;bShow(U_VEHICLE);}
   else if(x<268)bShow(19);
   else if(x<402){inspection=5;bShow(23);}
   else if(x>=666)bShow(6);
  }else if(y>=91&&(x>=245||(x>=20&&x<=190&&y>=238&&y<=315))){
   inspection=0;while(inspection<5&&alerts12&&!(alerts12&(1u<<inspection)))inspection++;
   bShow(23);
  }
  return 1;
 }
 if(y>=393&&x>=160&&x<320&&(bpage==2||bpage==3||bpage==U_ECO||bpage==U_OFFROAD)){
   selectionOrigin=bpage;bShow(U_VEHICLE);return 1;
 }
 if(bpage==U_VEHICLE){
  const int ids[]={U_OFFROAD,2,U_ECO,1,3,U_PARK};
  bShow(x>=12&&x<347&&y>=110&&y<392?ids[(y-110)/47]:selectionOrigin);
  return 1;
 }
 if(bpage==U_READINGS){
  if(y<104){bShow(x>=700?0:U_FACES);}
  else if(x>=6&&x<794&&y>=110&&y<474){
   int k=(y>=292?5:0)+(x-6)*5/788;setReading(slot16,metric17[k]);bShow(3);
  }
  return 1;
 }
 if((bpage==U_OFFROAD||bpage==U_ECO)&&y<393){
   if(y<104)bShow(U_VEHICLE);
   else if(bpage==U_OFFROAD){int i=x/267;offroad[i]=(offroad[i]+(x%267<55?4:1))%5;bShow(U_OFFROAD);}
   return 1;
 }

 if(bpage==U_COMFORT&&y<393){if(y<104)bShow(U_EXTRA);else if(row<=2)bShow(18);return 1;}
 if(bpage==U_FACES){
   if(y>=393)bShow(x<400?U_READINGS:3);
   else if(y<104)bShow(x>=700?0:3);
   else{facePQ[slot16]=x/267;bShow(3);}
   return 1;
 }
 if(bpage==3&&y>=90&&y<393){
   slot16=x/267;
#ifdef VST_UI21
   if(y>=125&&y<355&&!(y>=308&&x>138+262*slot16+75))bShow(U_FACES);
#else
   if(y>=125&&y<355)bShow(U_FACES);
#endif
   else{int n=dialset[slot16];do{n=(n+(y<125?9:1))%10;}while(n==dialset[0]||n==dialset[1]||n==dialset[2]);setReading(slot16,n);bShow(3);}
   return 1;
 }
 if(y>=393){
   if(bpage==11){
     if(x<160)bShow(0);else if(x<320)bShow(U_DEST);else if(x<480){if(routeKm>=routeLength())routeKm=0;routeRun=!routeRun;routeStart=dist;bShow(11);}else bShow(x<640?12:22);
     return 1;
   }
   if(bpage==16&&x>=160&&x<480){
     editSlot=0;if(x>=320){int saved=homeSlots[0];homeSlots[0]=homeSlots[1];homeSlots[1]=homeSlots[2];homeSlots[2]=saved;}
     bShow(x<320?U_HOME_EDIT:16);return 1;
   }
   if(x>=640&&bpage!=0&&bpage!=9&&bpage!=18&&bpage!=19&&bpage!=20&&bpage!=21&&bpage!=17){settingsOffset=0;bShow(22);return 1;}
   return 0;
 }
 if(bpage==2){
   if(y<104){journey=(journey+(x<400?2:1))%3;bShow(2);}
   return 1;
 }
 if(bpage==16){
   int slot=x<455?0:y<218?1:2;
   int l=slot?457:4,t=slot==2?220:46,w=slot?339:449,h=slot?169:343;
   if(x<l||x>=l+w||y<t||y>=t+h)return 1;
   if(homeSlots[slot]==19&&abs(y-(t+h/2+18))<=31&&(x<l+58||x>=l+w-58)){
     station+=x<l+58?-1:1;
     if(station>1080)station=875;if(station<875)station=1080;
     bShow(16);
   }else bShow(homeSlots[slot]);
   return 1;
 }
 if(bpage==11){bShow(U_DEST);return 1;}
 if(bpage<25&&bpage!=12)return 0;
 if(y<104&&x<96){
  int back=bpage==U_READINGS?U_FACES:bpage==U_HOME_EDIT?16:bpage==U_HELP||bpage==U_INFO?U_APP:bpage==U_DEST||bpage==12?11:bpage==U_SOURCES?U_MEDIA:bpage==U_BT?U_PHONE:bpage==U_AUDIO||bpage==U_ABOUT?22:0;
  bShow(back);return 1;
 }
 switch(bpage){
 case U_DEST:if(row>=0){routeStop=row;routeKm=routeRun=0;bShow(11);}break;
 case 12:if(row==1){detour=!detour;routeKm=routeRun=0;bShow(12);}else if(row==2)bShow(11);break;
 case U_HOME_EDIT:
  if(y<104){editSlot=(editSlot+1)%3;bShow(U_HOME_EDIT);}
  else if(y>=122&&y<383&&x>=14&&x<794){int k=(y-122)/87*3+(x-14)/260;if(k<7){
    for(int i=0;i<3;i++)if(homeSlots[i]==tileIds[k])homeSlots[i]=homeSlots[editSlot];
    homeSlots[editSlot]=tileIds[k];bShow(16);
  }}break;
 }
 return 1;
}
