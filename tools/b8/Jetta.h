// Standalone virtual cockpit. No vehicle interfaces or hardware I/O.
static const int swatch[]={4,1,3,8,2,5,9,0,6,7};
static int swatchAt(void){for(int i=0;i<10;i++)if(swatch[i]==bstyle)return i;return 0;}
static void jMenuPalette(void){
 grad(0,0,800,393,0x101011,0);
 bBorder(15,10,62,49,0x858589);bArrow(46,35,-1);
 vt(99,15,"Tema do menu",2,0xffffff);
 bButton(22,81,368,58,"Colorido",menuTone<0);
 bButton(409,81,368,58,"Cor única",menuTone>=0);
 static const uint32_t sample[]={0xfa4122,0x388aea,0x32b98b,0xf5bc34};
 for(int i=0;i<4;i++){
    int x=23+i*191;
    grad(x,155,180,72,0x38383b,0x0c0c0e);
    sprite(i==0?b8_radio:i==1?b8_navigation:i==2?b8_phone:b8_auto,x+55,162,0xffffff);
    unsigned c=menuTone<0?sample[i]:tones[menuTone];
    box(x,225,180,3,c);shineColor(x,227,180,215,c);
 }
 for(int i=0;i<24;i++){
    int x=26+63*(i%12),y=259+61*(i/12);
    grad(x,y,54,46,tones[i],fade(tones[i],0,32));
    if(menuTone==i){bBorder(x-4,y-4,62,54,0xffffff);bBorder(x-3,y-3,60,52,0xffffff);}
 }
}
static void jDisplayColors(void){
 if(choosingTone){jMenuPalette();return;}
 grad(0,0,800,393,0x18191c,0x010204);
 bBorder(15,10,62,49,0x858589);bArrow(46,35,-1);
 vt(94,15,"Cores da tela",2,0xf8f8fa);
 bButton(346,9,188,51,"Tema do menu",0);
 bButton(550,9,233,51,automatic?"Automático":"Manual",0);
 unsigned c=accents[bstyle];
 box(0,67,800,3,c);shine(0,70,800,168);
 // Miniature radio with live display color, independent of the cabin.
 grad(23,90,386,174,0x24272c,0x030409);bBorder(23,90,386,174,0x707279);
 sprite(b8_radio,50,130,0xffffff);vt(152,123,"FM",1,c);vt(152,156,"94,7 MHz",2,0xffffff);
 for(int i=0;i<41;i++)box(55+i*8,211,2,i%5?7:14,0xa4a7ad);
 box(193,203,4,30,c);box(24,241,384,4,c);shine(24,244,384,218);
 vc(606,82,colors[bstyle],2,c);
 vt(452,128,"Intensidade",0,0xf8f8fa);
 char level[12];snprintf(level,sizeof level,"%d%%",10*(brightness+1));vc(728,128,level,0,0xffffff);
 sprite(b8_sun,450,167,0xf8f8fa);
 for(int i=0;i<10;i++)grad(498+i*27,164,24,40,i<=brightness?c:0x46474b,i<=brightness?fade(c,0,70):0x24252a);
 bButton(451,222,149,50,"Auto",automatic);
 bButton(612,222,152,50,"Manual",!automatic);
 vt(23,285,"Selecionar cor",0,0xf5f5f6);
 bButton(19,319,59,54,"",0);bArrow(48,346,-1);bButton(721,319,59,54,"",0);bArrow(750,346,1);
 for(int i=0;i<10;i++){
   int x=88+63*i,h=swatch[i];grad(x,324,60,44,vivid[h],fade(vivid[h],0,18));
   if(h==bstyle){bBorder(x-3,318,66,56,0xffffff);bBorder(x-2,319,64,54,0xffffff);bBorder(x-1,320,62,52,0x090b0c);}
 }
}
static void jColorTap(int x,int y){
 if(choosingTone){
   if(y>=81&&y<140&&x>=22&&x<390)menuTone=-1;
   else if(y>=81&&y<140&&x>=409&&x<777&&menuTone<0)menuTone=7;
   else if(x>=22&&x<778&&y>=251&&y<373)menuTone=(x-22)/63+12*((y-251)/61);
   return;
 }
 if(y<=68&&x>=346&&x<535){choosingTone=1;return;}
 if(y<=68&&x>=545){
    automatic=!automatic;
 }else if(y>=307&&y<390){
    int i=x<88?(swatchAt()+9)%10:x>=718?(swatchAt()+1)%10:(x-88)/63;
    manualHue=swatch[i];automatic=0;
 }else if(y>=144&&y<218&&x>=498&&x<768){brightness=(x-498)/27;}
 else if(y>=218&&y<280&&x>=442){automatic=x<606;}
 visualSave();
}
static int jTemp[2]={42,42},jFan=3,jSync=1,jAuto=1,jAC=1,jFlow=0;
// Dedicated 800x480 shortcuts. The engine reuses the last framebuffer,
// so inactive keys need an opaque backdrop just like the selected ones.
static void jStroke(int x,int y,int u,int v){
 int a=u-x,b=v-y,n=abs(a)>abs(b)?abs(a):abs(b);
 if(!n)n=1;
 for(int i=0;i<=n;i++)box(x+i*a/n-1,y+i*b/n-1,3,3,0xf4f5f7);
}
static void jClimateSymbols(void){
 for(int i=0;i<6;i++){
  double a=i*1.04719755+1.57079633;
  double x=cos(a),y=sin(a);
  jStroke(300,451,300+(int)round(x*17),451+(int)round(y*17));
  for(int j=-1;j<=1;j+=2)jStroke(300+(int)round(9*x),451+(int)round(9*y),
   300+(int)round(13*x-5*j*y),451+(int)round(13*y+5*j*x));
 }
 for(int i=0;i<4;i++){
   int dx=i==0?1:i==2?-1:0,dy=i==1?1:i==3?-1:0;
   for(int j=3;j<17;j++){
    int w=j<9?j/2:j<14?5:18-j;
    for(int k=1;k<=w*2;k++)px(500+j*dx-k*dy,451+j*dy+k*dx,0xf4f5f7);
   }
 }
 box(498,449,5,5,0xf4f5f7);
 for(int j=-1;j<=1;j+=2){
  jStroke(700-15*j,451-7*j,700+15*j,451-7*j);
  jStroke(700+15*j,451-7*j,700+9*j,451-13*j);
  jStroke(700+15*j,451-7*j,700+9*j,451-j);
 }
}
// Half-degree set points between LOW and HIGH. Keep the two zones independent.
static unsigned jAirColor(int temp){
#ifdef VST_UI23
 // Simulator convention from VW Golf MY16 p. 261. Units are half degrees.
 const unsigned col[]={0x127bff,0x1cb4ff,0x43c5ff,0xff4940,0xff2928};
 const int stop[]={33,41,44,45,53};
#else
 const unsigned col[]={0x007aff,0x00d5ff,0xffde70,0xff7e21,0xff202e};
 const int stop[]={33,40,45,49,53};
#endif
 for(int i=1;i<=4;i++)if(temp<=stop[i])
   return fade(col[i-1],col[i],255*(temp-stop[i-1])/(stop[i]-stop[i-1]));
 return col[4];
}
static void jVent(int x,int y,int dx,int dy,int zone){
 unsigned c=jAirColor(jTemp[zone]);
 // Sample along the flow rather than along y alone. The footwell vents
 // are nearly horizontal, so vertical scanlines left visible gaps.
 int count=(abs(dx)+abs(dy))*2;
 for(int k=0;k<count;k++){
   int cx=x+dx*k*(2*count-k)/(count*count),cy=y+dy*k/count;
   int spread=4+(7+jFan)*k/count;
   int alpha=(225+4*jFan)*(count-k)/count;
   for(int line=-1;line<=1;line++){
     int xx=cx+(abs(dy)>=abs(dx)?line*spread:0);
     int yy=cy+(abs(dy)<abs(dx)?line*spread:0);
     for(int v=-3;v<=3;v++)for(int u=-3;u<=3;u++){
       int d=u*u+v*v;
       if(d<=9)alpha_px(xx+u,yy+v,c,alpha*(10-d)/85);
     }
     alpha_px(xx,yy,fade(c,0xffffff,line?40:130),alpha);
     alpha_px(xx+1,yy,fade(c,0xffffff,55),alpha*3/4);
   }
 }
}
#ifdef CLIMATE19
static void jCabin(void){
 sprite(ui_cabin19,142,66,-1);
 if(!jFan)return;
 // Positions on the 1254 x 637 cabin image, before scaling.
 static const int vents[3][6][5]={
  {{232,281,-85,222,0},{583,275,-110,218,0},{697,275,109,218,1},{1007,281,82,222,1}},
  {{482,489,-120,67,0},{777,489,116,67,1}},
  {{390,207,-37,-151,0},{484,212,-19,-145,0},{579,212,-6,-83,0},
   {686,212,6,-83,1},{782,212,17,-145,1},{874,209,31,-148,1}}};
 for(int i=0;i<6;i++){
   const int *v=vents[jFlow][i];if(!v[0])break;
   jVent(142+516*v[0]/1254,66+262*v[1]/637,516*v[2]/1254,262*v[3]/637,v[4]);
 }
}
static void jClimate(void){
 grad(0,0,800,393,0x131418,0x030407);
 vc(400,11,"Climatronic",2,0xffffff);box(0,65,800,1,0x55595d);
 bButton(685,10,100,45,jFan?"ON":"OFF",0);
 if(jFan)box(686,52,98,3,accents[bstyle]);
 jCabin();
 for(int i=0;i<2;i++){
   int x=i?747:52;char t[28];
   if(jTemp[i]==33||jTemp[i]==53)strcpy(t,jTemp[i]==33?"LOW":"HIGH");
   else snprintf(t,sizeof t,"%d,%d°",jTemp[i]/2,jTemp[i]%2*5);
   box(x-52,66,105,262,0x08090b);
   bButton(x-40,104,80,58,"+",0);vc(x,175,t,2,jAirColor(jTemp[i]));bButton(x-40,232,80,58,"-",0);
 }
 box(0,327,800,1,0x444444);
 bButton(169,338,72,45,"-",0);sprite(ui_fan,253,347,0xffffff);
 for(int i=0;i<7;i++){
   unsigned col=i<jFan?accents[bstyle]:0x35363c;
   grad(292+38*i,348,26,24,i<jFan?fade(col,0xffffff,58):col,col);
 }
 bButton(559,338,72,45,"+",0);
 const B8Sprite flow[]={ui_frontVW,ui_feetVW,ui_windVW};
 const B8Sprite icons[]={b8_mini_pick,ui_clima,ui_fan,ui_sim,flow[jFlow]};
 const char *names[]={"Menu","A/C","AUTO","SYNC","Saída de ar"};
 const int on[]={0,jAC&&jFan,jAuto&&jFan,jSync,0};
 for(int i=0;i<5;i++){
   item(i,5,names[i],(B8Sprite){0},on[i]);
   if(i==4){
     sprite(icons[i],655,452-icons[i].h/2,0xffffff);
     vc(741,435,jFlow==0?"Frente":jFlow==1?"Pés":"Vidro",1,0xffffff);
   }else sprite(icons[i],80+160*i-icons[i].w/2,452-icons[i].h/2,0xf7f7f8);
   if(on[i])box(i*160+1,477,158,3,accents[bstyle]);
 }
}
static void jClimateTap(int x,int y){
 if(y>=393){
   if(x<160){bShow(0);return;}
   if(x<320){jAC=!jAC;if(!jFan)jFan=3;}
   else if(x<480){jAuto=!jAuto||!jFan;if(jAuto){jAC=1;jFan=3;jFlow=0;}}
   else if(x<640){jSync=!jSync;if(jSync)jTemp[1]=jTemp[0];}
   else{jFlow=(jFlow+1)%3;jAuto=0;if(!jFan)jFan=3;}
 }else if(y<66&&x>=685&&x<785)jFan=jFan?0:3;
 else if(y>=328){
   if(x>=169&&x<241){if(jFan)jFan--;jAuto=0;}
   else if(x>=286&&x<552){jFan=1+(x-286)/38;jAuto=0;}
   else if(x>=559&&x<631){if(jFan<7)jFan++;jAuto=0;}
 }else if((x<105||x>=695)&&((y>=104&&y<162)||(y>=232&&y<290))){
   int s=x>=695;jTemp[s]+=y<162?1:-1;
   if(jTemp[s]>53)jTemp[s]=53;if(jTemp[s]<33)jTemp[s]=33;
   if(s)jSync=0;if(jSync)jTemp[1]=jTemp[0];
 }
 bShow(18);
}
#else
static void jCabin(int x,int y){
 sprite(b8_cabin,x,y,-1);
 if(!jFan)return;
 if(!jFlow){
    jVent(x+74,y+92,-27,73,0);jVent(x+186,y+90,-33,73,0);
    jVent(x+222,y+90,32,73,1);jVent(x+321,y+92,26,73,1);
 }else if(jFlow==1){
    jVent(x+154,y+160,-38,20,0);jVent(x+247,y+160,37,20,1);
 }else{
    jVent(x+124,y+68,-12,-48,0);jVent(x+155,y+69,-6,-46,0);
    jVent(x+187,y+69,-2,-26,0);jVent(x+222,y+69,2,-26,1);
    jVent(x+252,y+69,5,-46,1);jVent(x+282,y+69,10,-48,1);
 }
}
static void jClimate(void){
 grad(0,393,800,87,0x08090b,0x030407);
 box(0,393,800,1,fade(0x6c6d70,accents[bstyle],166));
 grad(0,0,800,393,0x12151a,0x010204);vc(400,11,"Climatronic",2,0xfafafa);box(0,58,800,2,accents[bstyle]);
 jCabin(200,75);
 for(int i=0;i<2;i++){
   int x=i?620:24;char t[28];if(jTemp[i]==33||jTemp[i]==53)strcpy(t,jTemp[i]==33?"LOW":"HIGH");else snprintf(t,sizeof t,"%d,%d °C",jTemp[i]/2,jTemp[i]%2*5);
   bButton(x,80,154,52,"+",0);vc(x+77,155,t,2,jAirColor(jTemp[i]));bButton(x,218,154,52,"-",0);
 }
 bButton(20,305,145,59,jFan?"Desligar":"Ligar",0);
 bButton(183,305,72,59,"-",0);
 for(int i=0;i<7;i++)grad(272+38*i,314,33,40,i<jFan?0xffffff:0x333337,i<jFan?accents[bstyle]:0x1c1d1f);
 bButton(548,305,72,59,"+",0);
 bButton(637,305,143,59,jFlow==0?"Frente":jFlow==1?"Pés":"Vidro",0);
 item(0,4,"Menu",b8_mini_pick,0);item(1,4,"A/C",(B8Sprite){0},jAC&&jFan);item(2,4,"AUTO",(B8Sprite){0},jAuto&&jFan);
 item(3,4,"SYNC",(B8Sprite){0},jSync);jClimateSymbols();
}
static void jClimateTap(int x,int y){
 if(y>=393){
   if(x<200){bShow(0);return;}
   if(x<400){jAC=!jAC;if(!jFan)jFan=3;}
   else if(x<600){jAuto=!jAuto||!jFan;if(jAuto){jAC=1;jFan=3;jFlow=0;}}
   else {jSync=!jSync;if(jSync)jTemp[1]=jTemp[0];}
 }else if(y>=293){
   if(x<175)jFan=jFan?0:3;
   else if(x<261){if(jFan)jFan--;jAuto=0;}
   else if(x<540){jFan=1+(x-261)/40;jAuto=0;}
   else if(x<631){if(jFan<7)jFan++;jAuto=0;}
   else {jFlow=(jFlow+1)%3;jAuto=0;if(!jFan)jFan=3;}
 }else if(y>=64&&(x<190||x>=610)&&(y<=147||y>=202)){
   int s=x>=610;jTemp[s]+=y<149?1:-1;
   if(jTemp[s]>53)jTemp[s]=53;if(jTemp[s]<33)jTemp[s]=33;
   if(s)jSync=0;if(jSync)jTemp[1]=jTemp[0];
 }
 bShow(18);
}
#endif
static int band=0,memoryMode=0,station=947,stations[18]={887,921,947,985,1017,1033,1051,1079};
#ifdef VST_UI22
static int seek22,scan22;
static double scanTime22;
static void fmSetup22(void);
static void tune22(int direction){
 static const int available[]={887,921,947,985,1017,1033,1051,1079};
 int best=0,wrap=0;
 for(int i=0;i<(seek22&&!scan22?(int)(sizeof stations/sizeof stations[0]):8);i++){
   int f=seek22&&!scan22?stations[i]:available[i];
   if(!f)continue;
   if(!wrap||direction*(f-wrap)<0)wrap=f;
   if(direction*(f-station)>0&&(!best||direction*(f-best)<0))best=f;
 }
 if(best||wrap)station=best?best:wrap;
}
#endif
static void jRadio(void){
#ifdef VST_UI22
 if(scan22&&last-scanTime22>4){tune22(1);scanTime22=last;}
#endif
 bBase();char s[24];
 snprintf(s,24,"%d,%d MHz",station/10,station%10);vc(400,54,s,3,0xffffff);
 bArrow(51,83,-1);bArrow(749,83,1);
 vc(400,128,memoryMode?"Escolha uma posição":"FM   ·   Simulação",0,0xcbcdd0);
 for(int i=0;i<5;i++){
   int n=band*5+i,x=15+154*i;
   grad(x,174,151,104,0x101217,0x191a1f);snprintf(s,24,"%d",n+1);vc(x+75,193,s,2,0xffffff);
   if(stations[n])snprintf(s,24,"%d,%d",stations[n]/10,stations[n]%10);else snprintf(s,24,"Livre");
   bButton(x,269,151,46,s,stations[n]==station);
 }
 for(int i=0;i<3;i++)box(151+168*i,352,161,4,i==band?accents[bstyle]:0x42444a);
 item(0,5,"Menu",b8_mini_pick,0);item(1,5,"Anterior",(B8Sprite){0},0);item(2,5,"Próxima",(B8Sprite){0},0);
 item(3,5,memoryMode?"Cancelar":"Memorizar",(B8Sprite){0},memoryMode);
#ifdef VST_UI22
 item(4,5,"Ajustes",b8_mini_gear,0);
 if(scan22)vc(400,323,"Scan",0,0xffffff);
#else
 item(4,5,"Som",b8_mini_speaker,0);
#endif
 bArrow(239,451,-1);bArrow(399,451,1);
 if(memoryMode){jStroke(550,441,570,461);jStroke(570,441,550,461);}
 else {
   jStroke(549,437,571,437);jStroke(549,437,549,465);jStroke(571,437,571,465);
   jStroke(549,465,560,457);jStroke(571,465,560,457);
 }
}
static void jRadioTap(int x,int y){
#ifdef VST_UI22
 if(y>=393&&x>=640){fmSetup22();return;}
 scan22=0;
 if(y<166&&(x<140||x>660)){tune22(x<140?-1:1);bShow(19);return;}
#endif
 if(y>=393){
  if(x<160){bShow(0);return;}
  if(x<320)band=(band+2)%3;else if(x<480)band=(band+1)%3;else if(x<640)memoryMode=!memoryMode;else {bLaunch("SOUND");return;}
 }else if(y>315){if(x>=151&&x<655)band=(x-151)/168;}
 else if(y>=166&&x>=15&&x<785){int n=band*5+(x-15)/154;if(memoryMode||!stations[n]){stations[n]=station;memoryMode=0;}else station=stations[n];}
 else if(x<140||x>660){station+=x<140?-1:1;if(station>1080)station=875;if(station<875)station=1080;}
 bShow(19);
}
static const char*widgets[]={"Veículo","Rádio FM","Clima","Condução","Turbo","Óleo","Potência","Giro","Velocidade","Consumo","Água","Força G"};
static const int destWidget[]={1,19,18,4,3,3,3,3,2,2,3,3};
static int pages[30][4],counts[30],nPages,current,editing[4],nEditing,isNew;
static void newPage(int add){
 if(add&&nPages==30){bShow(20);return;}
 nEditing=add?0:counts[current];isNew=add;
 for(int i=0;i<nEditing;i++)editing[i]=pages[current][i];
 bShow(21);
}
static unsigned dpAccent(void);static void dpLight(void);static void dpBarItem(int n,int count,const char *name,int icon);
static void jPages(void){
 bBase();char str[48];
 if(bpage==21){
   snprintf(str,sizeof str,"%s    %d / 4",jText(isNew?"Adicionar página":"Editar página"),nEditing);vc(400,55,str,2,0xffffff);
   for(int i=0;i<12;i++){
     int k=0;for(int j=0;j<nEditing;j++)if(editing[j]==i)k=j+1;
     if(k)snprintf(str,sizeof str,"%d  %s",k,jText(widgets[i]));else snprintf(str,sizeof str,"%s",widgets[i]);
     bButton(14+i%4*195,112+i/4*90,185,78,str,k>0);
   }
   box(0,393,800,87,0);box(0,393,800,2,dpAccent());
   dpBarItem(0,3,"Cancelar",3);dpBarItem(1,3,"Limpar",4);dpBarItem(2,3,"Salvar página",5);dpLight();return;
 }
 snprintf(str,sizeof str,"%s   %d / %d",jText("Minha página"),current+1,nPages);vc(400,51,str,2,0xffffff);bArrow(52,75,-1);bArrow(748,75,1);
 int n=counts[current];
 for(int i=0;i<n;i++){
   int w=n==1?770:380,h=n<=2?274:134,x=15+i%2*390,y=110+i/2*140,k=pages[current][i];
   if(n==3&&!i)h=274;if(n==3&&i==2)x=405;
   grad(x,y,w,h,0x26282e,0x040509);bBorder(x,y,w,h,0x5a5e64);shine(x,y+h-1,w,120);
   vt(x+14,y+5,widgets[k],0,0xe1e2e5);
   double r=response_factor(),v[]={0,station/10.,jTemp[0]/2.,0,load*.0165*r+speed/360.,86+load*.23*r,load*1.18*r,800+speed*(14+4*r)+load*25*r,speed,speed/fuel_rate(),88+load*.08,hypot((load-30)*.0075,(speed-60)*.005)};
   v[6]=displayPower(v[6]);v[8]=displayDistance(v[8]);v[9]=displayDistance(v[9]);
   const char*units[]={"","MHz","°C","","bar","°C",powerUnit(),"rpm",speedUnit(),unitMask&4?"mi/l":"km/l","°C","g"};
   if(!k&&h>200)sprite(b8_panelCar,x+w/2-121,y+69,-1);
   else if(!k||k==3)vc(x+w/2,y+h/2-6,k?modes[profile]:"Jetta TSI",2,0xffffff);
   else if(k==2&&(jTemp[0]==33||jTemp[0]==53))vc(x+w/2,y+h/2-8,jTemp[0]==33?"LOW":"HIGH",2,0xffffff);
   else {char num[24];bNum(num,24,v[k],k==4||k==11?2:k==9||k<=2?1:0);snprintf(str,sizeof str,"%s %s",num,units[k]);vc(x+w/2,y+h/2-8,str,2,0xffffff);}
 }
 item(0,4,"Menu",b8_mini_pick,0);item(1,4,"Editar",b8_mini_gear,0);item(2,4,"Adicionar página",b8_mini_flag,0);item(3,4,"Ajustes",b8_mini_gear,0);
}
static void jPagesTap(int x,int y){
 if(bpage==21){
  if(y>=393){
   if(x<267){bShow(nPages?20:0);return;}
   if(x<534)nEditing=0;
   else if(nEditing){if(isNew){if(nPages>=30)return;current=nPages++;}counts[current]=nEditing;for(int i=0;i<nEditing;i++)pages[current][i]=editing[i];bShow(20);return;}
  }else if(y>=112&&y<382&&x>=14&&x<794){
   int id=(y-112)/90*4+(x-14)/195,at=0;
   while(at<nEditing&&editing[at]!=id)at++;
   if(at<nEditing){for(int j=at+1;j<nEditing;j++)editing[j-1]=editing[j];nEditing--;}
   else if(nEditing<4)editing[nEditing++]=id;
  }bShow(21);return;
 }
 if(!nPages){newPage(1);return;}
 if(y>=393){if(x<200)bShow(0);else if(x<600)newPage(x>=400);else bShow(22);return;}
 if(y<110){current=(current+nPages+(x<400?-1:1))%nPages;bShow(20);return;}
 int n=counts[current],idx=n==1?0:n==3?(x<400?0:(y<250?1:2)):(x>=400)+2*(n==4&&y>=250);
 if(idx<n)bShow(destWidget[pages[current][idx]]);
}
