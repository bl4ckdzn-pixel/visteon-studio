// UI23. A local simulator of the illustrated 9.2" Discover Pro. The clock,
// driving data, radio and settings have no access to the physical vehicle.
static int dpStack[96],dpScroll[96],dpOpts[24],dpSelector,dpImage,dpView=1;
#include "DiscoverVehicle.h"
static int dpPlay,dpAudioShortcut=19;
static int dpSlots[2]={0,3};
static const int dpModules[]={25,1,26,2,DP_COMPASS,DP_IMAGES,19};
static const char *dpPanels[]={"Mídia","Estado do veículo","Telefone","Desde a partida","Bússola","Imagens","Rádio"};
static const char *dpJourneys[]={"Desde a partida","Desde o abastecimento","Longo tempo"};
static const char *dpSourceName[]={"Jukebox","CD/DVD","Cartão SD 1","Cartão SD 2","USB","Áudio Bluetooth","AUX","WLAN"};
static const int dpSources[]={-1,-1,-1,-1,0,2,1,-1};
static const int dpMenuId[]={19,25,10,27,26,1,11,12,DP_TV,DP_IMAGES,22,-1,54,-1,-1,-1};
static const char *dpVehicleNames[]={"Sport","Offroad","Dados de condução","Think Blue. Trainer","Estado do veículo"};
static const int dpVehicleId[]={3,U_OFFROAD,2,U_ECO,1};
typedef struct {double km,litres,seconds;} DpTrip;
static DpTrip dpOrigin[3];
static DpTrip dpTrip(int n){
 DpTrip v={fmax(0,dist-dpOrigin[n].km),fmax(0,fuel-dpOrigin[n].litres),fmax(0,driveSeconds-dpOrigin[n].seconds)};
 return v;
}
static int dpRange(void){
 return fuel>.001&&dist>0?(int)(floor(displayDistance(fmax(0,18-fuel)*dist/fuel)/5)*5):-1;
}
static void dpInit(void){
 alerts12=0;dpTyres=0;
 dpHeat[0]=dpHeat[1]=dpRecirc=0;dpRearUntil=dpPanelUntil=0;dpPanelReturn=0;
 dpFlow=DP_FACE;dpLastFan=3;
 offroad[0]=0;offroad[1]=1;offroad[2]=3;
 dialset[0]=0;dialset[1]=2;dialset[2]=5;
 for(int i=0;i<3;i++)facePQ[i]=3;
 memset(dpOpts,0,sizeof dpOpts);
 dpOpts[0]=dpOpts[1]=dpOpts[2]=dpOpts[4]=dpOpts[6]=dpOpts[7]=1;
 strcpy(name22,"VW BT");
}
static int dpCount(int p){
 switch(p){case 22:return 16;case U_SOURCES:case U_VOLUME_SETUP:case U_MEDIA_SETUP:case DP_STATIONS:return 8;case U_SCREEN_SETUP:return 10;default:return 0;}
}
static void dpEnter(int p){
 if(p<0||p>=96||bpage<0||bpage>=96)return;
 if(bpage==DP_IMAGES)dpPlay=0;
 if(p==3)dpSportCompact=0;
 if(dpStack[bpage]!=p||p==0||p==9||bpage==0||bpage==9||p==U_READINGS||(p==4&&bpage!=5)) {
  dpStack[p]=bpage;
  dpScroll[p]=0;
 }
 if(p==1&&bpage!=23)dpTyres=0;
 if(p==19||p==U_MEDIA)dpAudioShortcut=p;
 if(p==1||p==2||p==3||p==U_ECO||p==U_OFFROAD)dpView=p;
}
static void dpTitle(const char *s){
 box(0,0,800,480,0);
 int left=26;
 if(bpage==U_SCAN&&!deviceMode&&!deviceResults22){
  mediaIcon(OEM_SPINNER+54*54*4*((int)(last*10)%12),17,4,54,54,0x20a35b);left=85;
 }
 if(bpage==U_SOURCES){mediaIcon(OEM_NOTE,19,12,58,39,-1);left=84;}
 vt(left,10,s,2,0xffffff);box(0,61,800,1,dpAccent());
 bBorder(719,6,52,49,0xc2c3c5);
 mediaIcon(bpage==U_SOURCES||bpage==U_VEHICLE?OEM_CLOSE:OEM_BACK,726,11,39,39,-1);
}
static void dpRail(void){
 int n=dpCount(bpage);if(n<=6)return;
 int h=400*6/n,top=69+(400-h)*dpScroll[bpage]/((n-6)*68);
 box(765,69,3,400,0x393939);box(764,top,5,h,dpAccent());
}
static int dpFirst(void){return (dpScroll[bpage]+34)/68;}
static void dpRight(int x,int y,const char *s,int size,int color){
 vt(x-measure(jText(s),size),y,s,size,color);
}
static void dpFooter(void){
 box(0,393,800,87,0);
 box(0,393,800,2,dpAccent());
 const char*names[]={"Seleção","Rádio","Mídia","Ajustes"};
 B8Sprite icons[]={dpArtSelection,dpArtRadioSmall,dpArtNote,dpArtGears};
 for(int i=0;i<4;i++){
  if(i==2)continue;
  if(i==1&&dpAudioShortcut==U_MEDIA){names[1]=names[2];icons[1]=icons[2];}
  int x=i==3?733:68+135*i;
  vc(x,402,names[i],0,0xffffff);sprite(icons[i],x-29,433,0xffffff);
  if(i<3)box(x+67,404,1,64,0x515151);
 }
}
static void dpCompass(int cx,int cy,int r){
 for(int i=0;i<360;i++){
  double t=i*.01745329252;
  for(int j=r-(i%45?1:9);j<=r;j++)
   px(cx+(int)round(sin(t)*j),cy+(int)round(cos(t)*j),0xbfbfbf);
 }
 vc(cx,cy-r+10,"N",0,0xffffff);vc(cx,cy+r-36,"S",0,0xffffff);
 vc(cx-r+20,cy-12,"O",0,0xffffff);vc(cx+r-20,cy-12,"L",0,0xffffff);
 smallIcon(ui_navigation,cx,cy,36,heading16/90,0xe8e8e8);
}
static void dpHome(void){
 dpBase();map16(1);
 for(int slot=0;slot<2;slot++){
  int y=42+slot*219,k=dpSlots[slot],cx=672;
  B8Sprite icon[]={ui_note,b8_mini_car,ui_phone,b8_mini_car,ui_compassVW,b8_auto,b8_radio};
  grad(545,y,255,217,0x101011,0x020202);
  grad(545,y,255,40,0x212123,0x060606);
  if(k==5)dpPhotoIcon(569,y+20);else smallIcon(icon[k],569,y+20,26,0,0xffffff);
  vc(683,y+7,dpPanels[k],0,0xffffff);
  box(545,y+40,255,1,0x303030);
  char value[48];
  if(k==0){
   sprite(mediaSource==1?dpArtHomeAux:mediaSource==2?dpArtHomeBT:dpArtHomeAudio,cx-49,y+44,-1);
   if(!mediaSource&&transport.duration)snprintf(value,sizeof value,"Faixa %02d",transport.number);
   else snprintf(value,sizeof value,"%s",mediaNames[mediaSource]);
   vc(cx,y+149,value,0,0xffffff);
   vc(cx,y+173,transport.playing?"Reproduzindo":"Selecionar fonte",0,0xb8b8bb);
  }else if(k==1){
   dpCar(dpFront,cx,y+137,158);
   int n=dpMessageCount();
   if(n)dpStatusIcon(573,y+73,n);
   if(n)snprintf(value,sizeof value,"%d %s",n,jText(n==1?"mensagem":"mensagens"));
   vc(cx,y+157,n?value:"Nenhum registro.",0,0xffffff);
  }else if(k==2){
   for(int i=0;i<2;i++){
    grad(551+123*i,y+53,119,126,0x2d2d2e,0x080808);
    smallIcon(ui_plus,610+i*123,y+96,30,0,0xffffff);vc(610+i*123,y+137,"Favorito",0,0xfafafa);
   }
  }else if(k==3){
   DpTrip q=dpTrip(0);int m=(int)(q.seconds/60);
   sprite(dpArtFuel,558,y+46,0xffffff);
   if(dpRange()<0)strcpy(value,"--");else snprintf(value,sizeof value,"%d %s",dpRange(),distanceUnit());
   dpRight(777,y+54,value,1,0xffffff);
   vt(563,y+113,"Tempo",0,0xe3e3e3);snprintf(value,sizeof value,"%d:%02d h",m/60,m%60);dpRight(777,y+113,value,0,0xffffff);
   vt(563,y+153,"Distância",0,0xe3e3e3);meter16(value,displayDistance(q.km),0,distanceUnit());dpRight(777,y+153,value,0,0xffffff);
  }else if(k==4)dpCompass(cx,y+119,69);
  else if(k==5)dpCar(dpProfile,cx,y+153,224);
  else{snprintf(value,sizeof value,"%d,%d MHz",station/10,station%10);vc(cx,y+69,"FM",0,0xbdbdbd);vc(cx,y+102,value,1,0xffffff);}
  for(int j=0;j<7;j++)dpDot(cx-39+13*j,y+205,3,j==k?0x57a8f3:0x545456);
 }
 box(543,42,2,438,0x232323);box(545,259,255,2,0x555556);
}
enum { DP_REFUEL_WIDTH=336, DP_TRIP_WIDTH=184 };
static void dpTripPage(void){
 dpBase();
 dpVehicleTitle(dpJourneys[journey]);
 DpTrip q=dpTrip(journey);
 const int refuel=journey==1,top=128;
 char text[48];int m=(int)(q.seconds/60);
 meter16(text,displayDistance(q.km),0,distanceUnit());
 dpRight(310,top,text,1,0xffffff);
 snprintf(text,sizeof text,"%d:%02d h",m/60,m%60);
 dpRight(310,top+46,text,1,0xffffff);
 for(int i=0;i<2;i++){
  if(!i)meter16(text,q.seconds>0?displayDistance(q.km*3600/q.seconds):0,0,speedUnit());
  else if(q.litres>.0001)meter16(text,displayDistance(q.km/q.litres),1,unitMask&4?"mi/l":"km/l");
  else strcpy(text,"--");
  vt(456,top+46*i,"Média",1,0xffffff);
  vt(456+measure(jText("Média"),1)+11,top+46*i,text,1,0xffffff);
 }
 sprite(dpArtRoad,0,294,-1);
 // Keep the tyres on the road and leave the range and fuel icon clear.
 dpCar(dpProfile,267,340,refuel?DP_REFUEL_WIDTH:DP_TRIP_WIDTH);
 if(dpRange()<0)strcpy(text,"--");else snprintf(text,sizeof text,"%d %s",dpRange(),distanceUnit());
 dpRight(707,295,text,1,0xffffff);
 sprite(dpArtFuel,716,287,0xffffff);
 dpFooter();
}
static void dpRadio(void){
 if(scan22&&last-scanTime22>4){tune22(1);scanTime22=last;}
 dpBase();char s[40];snprintf(s,sizeof s,"%d,%d MHz",station/10,station%10);
 vc(400,52,s,2,0xffffff);
 for(int i=0;i<2;i++){int x=i?752:48;bBorder(x-26,48,52,49,0xc1c1c1);bArrow(x,72,i?1:-1);}
 vc(400,103,memoryMode?"Selecione uma memória":scan22?"Scan":"FM",0,0xd2d2d3);
 for(int i=0;i<6;i++){
  int n=band*6+i,cx=87+i*126,selected=stations[n]==station;
  int w=selected?124:118,x=cx-w/2,y=selected?157:162;
  dpSpriteAt(dpArtStationTile,x-10,y-10,w+20,selected?147:139,0);
  snprintf(s,sizeof s,"%d",n+1);dpRight(x+w-7,y+4,s,0,0xf5f5f6);
  if(stations[n])snprintf(s,sizeof s,"%d,%d",stations[n]/10,stations[n]%10);
  else strcpy(s,"Livre");
  box(x,245,w,selected?2:1,dpAccent());
  shineColor(x,246,w,selected?214:105,dpAccent());
  vc(cx,265,s,0,stations[n]?0xffffff:0xa8abae);
 }
 for(int i=0;i<3;i++)dpDot(379+i*21,355,5,band==i?0xffffff:0x55565a);
 const char *caps[]={"Faixa","Emissoras","Manual",memoryMode?"Cancelar":"Memorizar","Ajustes"};
 B8Sprite icons[]={dpArtFM,dpArtList,dpArtManual,ui_save,dpArtGears};
 for(int i=0;i<5;i++){
  int x=i==4?735:65+130*i;
  vc(x,402,caps[i],0,0xffffff);
  if(i==3)smallIcon(icons[i],x,452,35,0,0xffffff);
  else sprite(icons[i],x-29,432,0xffffff);
  if(i<4)box(x+64,404,1,65,0x484848);
 }
 box(0,393,800,1,dpAccent());
}
static int dpSourceAvailable(int i){
 return dpSources[i]>=0&&(dpSources[i]!=2||(btEnabled&&btAudio));
}
static void dpSource(int i,int x,int y,int w){
 int c=dpSourceAvailable(i)?0xffffff:0x626262;
 const uint8_t *ico[]={OEM_NOTE,OEM_NOTE,OEM_SD_LIST,OEM_SD_LIST,OEM_USB_LIST,OEM_BT_LIST,OEM_AUX_LIST,OEM_NOTE};
 if(i==7)smallIcon(b8_mini_wifi,x+29,y+28,34,0,c);
 else if(i==1){
  dpDot(x+29,y+28,16,c);dpDot(x+29,y+28,14,0);
  dpDot(x+29,y+28,5,c);dpDot(x+29,y+28,2,0);
 }else mediaIcon(ico[i],x+7,y+8,i==0?58:39,39,c);
 vt(x+61,y+15,dpSourceName[i],0,c);
 box(x+6,y+57,w-12,1,0x505050);
}
static void dpPicker(void){
 int top=160+(int)fmax(0,80*(1-(last-pickerStart)/pickerMove));
 box(15,top,483,396-top,0);
 for(int i=0;i<8;i++)if(top+59*(i/2)+58<397)dpSource(i,16+i%2*241,top+59*(i/2),241);
 box(256,top+6,1,390-top,0x97999c);bBorder(15,top,483,397-top,0xd8d9db);
 for(int i=0;i<11;i++){box(54+i,396+i,23-i*2,1,0);px(54+i,396+i,0xc7c7c7);px(76-i,396+i,0xc7c7c7);}
}
static void dpSelectSource(int i,int browse){
 if(!dpSourceAvailable(i))return;
 selectSource22(dpSources[i]==0?1:dpSources[i]==1?3:2,browse);
}
#include "DiscoverSettings.h"
static int dpHomeSlot(void){return dpSlots[0]==0?1:dpSlots[1]==0?2:0;}
static void dpHomeChange(int slot,int k){
 if(dpSlots[1-slot]==k)dpSlots[1-slot]=dpSlots[slot];
 dpSlots[slot]=k;bShow(16);
}
static void dpMedia(void){
 mediaPage22();
 if(!mediaPicker&&!mediaSource&&transport.duration){
  box(0,42,500,219,0);
  char s[36];snprintf(s,sizeof s,"Faixa %02d",transport.number);
  dpRight(479,74,s,1,0xffffff);
  dpRight(479,114,"USB",0,0xbdbdbd);
 }
}
static const int dpStationList[]={887,921,947,985,1017,1033,1051,1079};
static void dpApp(void){
 dpBase();vc(400,75,"App-Connect",2,0xffffff);
 vc(400,151,"Conecte um dispositivo via USB.",1,0xeeeeee);
 const B8Sprite apps[]={dpArtAndroid,dpArtCarPlay,dpArtMirror};
 for(int i=0;i<3;i++)sprite(apps[i],77+251*i,246,-1);
 box(0,393,800,1,dpAccent());vc(70,403,"Informações",0,0xffffff);sprite(ui_info,53,435,-1);
 setupIcon22();
}
static int dpDraw(void);
static void dpSelect(void){
 // Keep the selected page visible behind the menu, including on a redraw.
 int p=selectionOrigin;
 if(p!=1&&p!=2&&p!=3&&p!=15&&p!=23&&p!=U_OFFROAD&&p!=U_ECO)p=1;
 bpage=p;
 if(p==3)sportBackdrop=1;
 dpDraw();
 if(p==3){sportBackdrop=0;for(int i=0;i<3;i++)bDial(i,dialset[i]);}
 if(p==23)dpFooter();
 if(p==U_ECO)dpFooter();
 bpage=U_VEHICLE;
 for(int y=0;y<393;y++)for(int x=0;x<800;x++)alpha_px(x,y,0,78);
 box(16,45,310,349,0x050608);
 for(int i=0;i<5;i++){
  int y=45+i*348/5;
  if(dpVehicleId[i]==p)grad(17,y+1,308,69,0x303a48,0x0a101a);
  text22(30,y+5,284,dpVehicleNames[i],0xffffff);
  box(17,y,308,1,0x97999e);
 }
 bBorder(16,45,310,349,0xc3c4c7);
 for(int i=0;i<10;i++){box(57+i,393+i,21-2*i,1,0x08090a);px(57+i,393+i,0xbdbec0);px(77-i,393+i,0xbdbec0);}
}
#include "DiscoverExtras.h"
static int dpDraw(void){
 if(dpDetail())return 1;
 const DpList *list=dpList();
 if(list){dpRows(list);return 1;}
 char s[72];
 switch(bpage){
 case 0:case 9:dpMenu();break;
 case 1:dpState();dpFooter();break;
 case 2:dpTripPage();break;
 case 7:dpTitle("Sport");plain22(0,"Selecionar instrumento");break;
 case 3:
  dpBase();
  if(dpSportCompact){bArrow(48,72,-1);bArrow(752,72,1);}
  else dpVehicleTitle("Monitor de desempenho");
  grad(0,100,800,161,0x030305,0x151516);grad(0,261,800,132,0x1a1b1c,0x030304);
  for(int i=0;i<3;i++){if(!dpSportCompact)dpInstrumentArrows(171+229*i);bDial(i,dialset[i]);}
  dpFooter();break;
 case 15:dpBase();dpVehicleTitle("Laptimer");dpLap();dpFooter();break;
 case 16:dpHome();break;
 case 19:dpRadio();break;
 case U_MEDIA:dpMedia();break;
 case U_QUEUE:
  dpTitle("Seleção");vt(30,74,"USB",0,0xc8c9cc);
  if(transport.duration){snprintf(s,sizeof s,"Faixa %02d",transport.number);vt(46,146,s,1,0xffffff);}
  else vc(400,201,"Nenhuma mídia disponível.",1,0xffffff);
  box(24,393,752,1,mediaColor());vt(35,421,"Abrir arquivos",1,0xffffff);break;
 case U_SOURCES:
  dpTitle("Fontes");
  for(int i=0;i<6;i++)dpSource(dpFirst()+i,26,rowY22(i),719);
  dpRail();break;
 case U_VEHICLE:dpSelect();break;
 case U_APP:dpApp();break;
 case U_HOME_EDIT:
  dpTitle(editSlot?"Painel inferior":"Painel superior");
  for(int i=0;i<7;i++){
   int x=24+(i%2)*377,y=73+i/2*71;
   dpGray(x,y,370);text22(x+19,y,290,dpPanels[i],0x171717);
   if(dpSlots[editSlot]==i)mediaIcon(OEM_TICK,x+313,y+11,39,39,0x151515);
  }break;
 case DP_VOLUME:dpLevelPage();break;
 case DP_STATIONS:
  dpTitle("Emissoras FM");
  for(int i=0;i<6;i++){
   int f=dpStationList[dpFirst()+i];
   snprintf(s,sizeof s,"%d,%d MHz",f/10,f%10);check22(i,s,f==station);
  }dpRail();break;
 case DP_MANUAL:
  dpTitle("Sintonia manual");snprintf(s,sizeof s,"%d,%d MHz",station/10,station%10);vc(400,131,s,3,0xffffff);
  for(int i=0;i<=205;i++){
   int x=91+i*3;box(x,297-(i%10?13:27),1,i%10?13:27,0xbebfc0);
  }
  box(91+(station-875)*3,247,2,56,0xe71928);bArrow(49,279,-1);bArrow(751,279,1);
  vt(84,311,"87,5",0,0xffffff);vt(675,311,"108",0,0xffffff);break;
 // Shared instrument and hardware views already consume the Discover header,
 // touch grid, icon atlas and footer. No legacy HTML page is used by UI23.
 case U_ECO:dpThinkBlue();break;
 case U_PARK:render16();break;
 case U_INFO:case U_LANG:case U_CREDIT:case U_KEYS:case U_RESET:case U_NAME:case U_CHOICES:
  return page22();
 case DP_COMPASS:
  dpTitle("Bússola");dpCompass(400,259,163);break;
 default:return 0;
 }
 return 1;
}
static void dpFinish(void){
 switch(bpage){
 case 23:bArrow(46,71,-1);dpFooter();break;
 case U_ECO:dpFooter();break;
 }
 switch(bpage){
 case 1:case 2:case 3:case 11:case 12:case 15:case 19:case 20:case 21:
 case 23:case U_MEDIA:case U_PHONE:case U_APP:case U_ECO:case U_OFFROAD:
 case DP_IMAGES:case DP_TV:
  if(!(bpage==U_MEDIA&&mediaPicker))box(0,393,800,1,dpAccent());
  dpLight();break;
 }
}
static void dpReturn(void){
 int target=dpStack[bpage];
 if(bpage==U_VEHICLE)target=selectionOrigin;
 if(bpage==U_HOME_EDIT)target=16;
 if(bpage==U_BT)target=btOrigin;
 if(bpage==U_SCAN)target=parentPanel[U_SCAN];
 if(bpage==U_QUEUE||bpage==U_SOURCES)target=U_MEDIA;
 if(bpage==U_CHOICES)target=choiceOrigin;
 if(bpage==U_SOUND_SETUP)target=soundOrigin;
 if(bpage==U_NAME)target=U_BT;
 if(bpage==U_INFO&&target!=U_HELP)target=U_APP;
 bShow(target);
}
static void dpRadioTap(int x,int y){
 scan22=0;
 if(y<42){if(x<190)bShow(0);return;}
 if(y<157){if(x<139||x>661)tune22(x<139?-1:1);else bShow(DP_MANUAL);}
 else if(y<327){
  if(x<24||x>=780)return;
  int n=band*6+(x-24)/126;
  if(memoryMode||!stations[n]){stations[n]=station;memoryMode=0;}
  else station=stations[n];
 }else if(y<393){
  if(x<345)band=(band+2)%3;else if(x>455)band=(band+1)%3;
  else band=x<390?0:x>410?2:1;
 }else{
  if(x<130){bShow(DP_BAND);return;}
  if(x<260){bShow(DP_STATIONS);return;}
  if(x<390){bShow(DP_MANUAL);return;}
  if(x<520)memoryMode=!memoryMode;
  if(x>=665){bShow(U_FM_SETUP);return;}
 }
 if(bpage==19)bShow(19);
}
static int dpTap(int x,int y){
 if(y<5&&dpPhysicalKey(x))return 1;
 if(dpPanelVisible()){
  // Even the former footer coordinates are read-only. Hardware navigation
  // dismisses the indication before applying its action to the source page.
  if(y>=5)return 1;
  dpHidePanel();
 }
 const DpList *list=dpList();
 int n=dpCount(bpage),r=slot22(y);
 if(n>6&&((y<5&&x>=720)||(x>=747&&y>=68))){
  int max=(n-6)*68,v=y<5?dpScroll[bpage]+(x-760)*8:(y-87)*max/350;
  dpScroll[bpage]=v<0?0:v>max?max:v;
  bShow(bpage);return 1;
 }
 if(y<5){
  if(abs(x-588)<=5||abs(x-607)<=4){
   int compact=x>=603;
   if(bpage==3&&dpSportCompact!=compact){dpSportCompact=compact;bShow(3);}
   return 1;
  }
  if(x>=560&&x<580){bShow(16);return 1;}
  if(x>=480&&x<560){soundOrigin=0;bShow(U_SOUND_SETUP);return 1;}
  if(x>=320&&x<400){dpScroll[22]=0;bShow(22);dpStack[22]=0;return 1;}
  if(x>=400&&x<480){bShow(bpage==0?9:0);return 1;}
  return 0;
 }
 if(last<volumeUntil&&y<volumeHeight()){volumeUntil=0;bShow(bpage);return 1;}
 if(dpDetailTap(x,y))return 1;
 if(bpage==U_BT && y>=63){
  if(x<26||x>745)return 1;
  if(r==0){btEnabled=!btEnabled;bShow(U_BT);}
  else if(btEnabled){
   if(r==1)openChoice22(C_VISIBLE);
   if(r==2){strcpy(draft22,name22);bShow(U_NAME);}
   if(r==3)devices22(x<386?1:0);
   if(r==4){btAudio=!btAudio;bShow(U_BT);}
  }
  return 1;
 }
 if((list||full22(bpage)||bpage>=64||bpage==U_VEHICLE||bpage==U_HOME_EDIT||bpage==U_QUEUE)&&y<63&&x>=701){dpReturn();return 1;}
 if(list){
  if(x>=26&&x<745)dpRowTap(list,r,x);
  return 1;
 }
 if(bpage==0||bpage==9){
  if(y>=420){bShow(x<400?0:9);return 1;}
  if(y<29)return 1;
  int col=x<220?0:x<400?1:x<580?2:3;
  int i=8*(bpage==9)+col+(y>=227?4:0),target=dpMenuId[i];
  if(target>=0){bShow(target==1?dpView:target);if(target==U_SOUND_SETUP)soundOrigin=9;}
  return 1;
 }
 if(bpage==16){
  if((abs(x-747)<=4||abs(x-788)<=4)&&(abs(y-9)<=4||abs(y-20)<=4||abs(y-32)<=4)){
   editSlot=x<770?0:1;
   if(y<15)bShow(U_HOME_EDIT);
   else dpHomeChange(editSlot,(dpSlots[editSlot]+(y<27?1:6))%7);
  }else if(y<42){if(x<164)bShow(0);}
  else if(x<544)bShow(11);
  else bShow(dpModules[dpSlots[y<261?0:1]]);
  return 1;
 }
 if(bpage==U_HOME_EDIT){
  int i=(y-73)/71*2+(x>=400);
  if(y>=73&&y<357&&i<7)dpHomeChange(editSlot,i);
  return 1;
 }
 if(bpage==1||bpage==2||bpage==3||bpage==15||bpage==23||bpage==U_ECO||bpage==U_OFFROAD){
  if(y>=393){
   if(x<135){selectionOrigin=bpage;bShow(U_VEHICLE);}
   else if(x<270)bShow(dpAudioShortcut);else if(x>=665)bShow(6);
   return 1;
  }
  if(y<42&&x<165){bShow(0);return 1;}
  if(bpage==1){
   if(y>=42&&y<=105&&(abs(x-48)<47||abs(x-752)<47)){dpTyres=!dpTyres;bShow(1);}
   else if(y>105&&(x>=307||(x>=24&&y>=110&&y<=(alerts12?210:155)))){
    inspection=dpTyres?2:0;
    while(!dpTyres&&alerts12&&inspection<5&&!(alerts12&(1u<<inspection)))inspection++;
    bShow(23);
   }
   return 1;
  }
  if(bpage==23&&x<93&&y>=42&&y<=103){bShow(1);return 1;}
  if(bpage==2&&x>770&&y<15){bShow(DP_UNITS);return 1;}
  if(bpage==2&&y>=42){
   if(y<104&&(x<100||x>=700)){journey=(journey+(x<400?2:1))%3;bShow(2);}
   return 1;
  }
  if((bpage==3||bpage==15)&&y>=42&&y<99){
   if(x<96||x>=705)bShow(bpage==3?15:3);
   return 1;
  }
  if(bpage==U_ECO&&y>=42&&y<104){
   if(x<100||x>=700)bShow(x<100?2:1);
   return 1;
  }
  if(bpage==15&&y>=100){dpLapTap(x,y);return 1;}
  if(bpage==U_OFFROAD&&y>=100){
   int i=x<286?0:x<515?1:2;
   offroad[i]=(offroad[i]+(y>355?4:1))%5;bShow(U_OFFROAD);return 1;
  }
  if(bpage==3&&y>=100){
   slot16=x<286?0:x<515?1:2;
   if(y>=134&&y<355)bShow(U_FACES);
   else{
    int v=dialset[slot16];
    do{v=(v+(y<134?1:9))%10;}while(v==dialset[0]||v==dialset[1]||v==dialset[2]);
    setReading(slot16,v);bShow(3);
   }
   return 1;
  }
 }
 if(bpage==U_VEHICLE){
  if(x>=16&&x<326&&y>=45&&y<393)bShow(dpVehicleId[((y-45+1)*5-1)/348]);
  else bShow(selectionOrigin);
  return 1;
 }
 if(bpage==U_MEDIA&&mediaPicker){
  mediaPicker=0;
  if(y>=160&&y<396&&x>=15&&x<498){
   int i=(y-160)/59*2+(x>=256);
   if(dpSourceAvailable(i)){dpSelectSource(i,0);return 1;}
  }
  bShow(U_MEDIA);return 1;
 }
 if(bpage==U_SOURCES){
  int i=r+dpFirst();
  if(r>=0&&i<8)dpSelectSource(i,1);
  return 1;
 }
 if(bpage==U_QUEUE){if(y>=392)music16("open",0);return 1;}
 if(bpage==U_APP){
  if(y>=393&&x<155)bShow(U_INFO);
  else if(y>=393&&x>=665)bShow(22);
  else if(y>=226&&y<379){guide=x<284?0:x<511?1:2;bShow(U_HELP);}
  else if(y<42&&x<180)bShow(0);
  return 1;
 }
 if(bpage==19){dpRadioTap(x,y);return 1;}
 if(bpage==DP_STATIONS){if(r>=0){station=dpStationList[dpFirst()+r];bShow(19);}return 1;}
 if(bpage==DP_MANUAL){
  if(y>=221&&y<336){
   int next=x<91?station-1:x>706?station+1:875+(x-91)/3;
   station=next<875?1080:next>1080?875:next;bShow(bpage);
  }return 1;
 }
 if(bpage==DP_VOLUME){
  if(y>=226&&y<300){
   int *v=dpLevels[dpSelector];
   int next=x<=110?*v-5:x>=690?*v+5:(x-135)*100/530;
   *v=next<0?0:next>100?100:next;bShow(bpage);
  }
  return 1;
 }
 if(bpage==DP_TV||bpage==DP_COMPASS)return 1;
 if(bpage==U_RESET&&r==1){dpInit();fprintf(stderr,"VST-B8: DISPLAY 111\n");dpSlots[0]=0;dpSlots[1]=3;unitMask=1;dpClockOffset=0;dpClock12=0;}
 if(bpage==U_LANG&&r>=0&&r<3){
  jLang=r;fprintf(stderr,"VST-B8: LANG %d\n",jLang);dpReturn();return 1;
 }
 return 0;
}
