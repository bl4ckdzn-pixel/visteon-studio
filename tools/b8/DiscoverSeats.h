// Physical Climatronic buttons. A temporary indication must not push a
// vehicle page, reset the trip view or change the navigation stack.
static int dpOldFan=3,dpOldTemp[2]={42,42},dpOldSync=1,dpOldAC=1;
static double dpChangeAt=-1,dpAirAt,dpAirPhase;
#include "DiscoverNotice.h"
static int dpIsClimate(void){return bpage==U_COMFORT||bpage==18;}
static int dpPanelVisible(void){return bpage==DP_SEATS||dpIsClimate();}
static void dpPanelPage(int p){
 bpage=p;volumeUntil=0;
 fprintf(stderr,"VST-B8: PAGE %d MODE %d SPEED %d LOAD %d\n",p,profile,speed,load);
 bDraw();
}
static void dpHidePanel(void){
 dpPanelUntil=0;
 dpPanelPage(dpPanelReturn);
}
static void dpShowPanel(int p){
 // Switching between seat heat and air never stacks two timed pages.
 if(!dpPanelVisible())dpPanelReturn=bpage;
 dpPanelUntil=last+4.;
 dpPanelPage(p);
}
static int dpClimateTimeout(double now){
 int rear=dpRearUntil>0&&now>=dpRearUntil;
 if(rear)dpRearUntil=0;
 if(dpPanelVisible()&&dpPanelUntil>0&&now>=dpPanelUntil){dpHidePanel();return 1;}
 if(rear&&dpIsClimate()){bDraw();return 1;}
 return 0;
}
// The heating indication is independent of the retractable navigation dock.
// The compact readout always reserves the same place for each occupant.
static void dpHeatSymbol(int side,int cx,int y){
 int level=dpHeat[side];
 sprite(side?dpArtHeatRight:dpArtHeatLeft,cx-19,y-19,level?0xffc342:0x989ba1);
}
// The first active segment starts nearest the occupant's symbol.
static void dpHeatScale(int side,int cx,int y,int width){
 int dir=side?-1:1;
 for(int i=0;i<3;i++){
  int x=cx+dir*(i-1)*(width+6)-width/2;
  box(x,y-2,width,4,i<dpHeat[side]?0xff392f:0x55595f);
 }
}
static void dpSeats(void){
 dpBase();
 vc(400,47,"Aquecimento dos bancos",1,0xffffff);
 sprite(dpCabinSeats,0,88,-1);
 box(0,430,800,2,dpAccent());
 box(399,441,1,30,0x45464a);
 for(int i=0;i<2;i++){
  int level=dpHeat[i];
  const char *label=i?"Passageiro":"Motorista";
  vt(i?780-measure(label,0):20,442,label,0,level?0xffffff:0xb8b8ba);
  dpHeatSymbol(i,i?637:163,456);
  dpHeatScale(i,i?510:290,456,46);
  if(!level)continue;
  // Soft-edged heat in the cushion, retaining the original leather seams.
  // It fades in and then breathes slowly while the page is on screen.
  double rise=last<0?1:last>.5?1:last/.5;
  int glow=(int)(256*rise*(.86+.14*cos(last*3.14159265)));
  int cx=i?558:241;
  for(int dy=-93;dy<=93;dy++)for(int dx=-81;dx<=81;dx++){
   int u=dx*dx/30,v=dy*dy/40;
   int weight=255-(u*u+v*v)/168;
   if(weight<=0)continue;
   int b=get(cx+dx,230+dy)&255;
   int a=weight*(25+24*level)*(45+b)/27000*glow/256;
   alpha_px(cx+dx,230+dy,fade(0xfe2f00,0xff8415,b/2),a>190?190:a);
  }
 }
 dpControlNotice(430,last,0);
}
// AUTO is a bench approximation using the two set points and a simulated
// 22 °C cabin. A manual distribution or fan change leaves AUTO.
static void dpAutomatic(void){
 if(!jAuto||!jFan)return;
 int a=jTemp[0]-44,b=jTemp[1]-44,d=abs(a)>abs(b)?abs(a):abs(b);
 jFan=2+d/2;if(jFan>7)jFan=7;
 dpFlow=(a<=0||b<=0?DP_FACE:0)|(a>0||b>0?DP_FEET:0);
}
static void dpFan(int value){
 if(value<=0){if(jFan)dpLastFan=jFan;jFan=0;dpRecirc=0;}
 else jFan=value>7?7:value;
}
static int dpPhysicalKey(int x){
 // Physical buttons occupy a row unreachable through the glass. Allow for
 // rounding of the input coordinates on the ARM guest.
 const int codes[]={20,60,80,100,140,160,180,220,240,255,275,305,330,380,405,465,500,540};
 int k=0;
 for(int i=0;i<(int)(sizeof codes/sizeof codes[0]);i++){
  // FAN_DOWN (275) and APP (280) can both round down on the guest.
  int tolerance=codes[i]==275?2:4;
  if(abs(x-codes[i])<=tolerance){k=codes[i];break;}
 }
 if(!k)return 0;
 dpNoticeKey=k;
 if(k==255||k==305){
  int side=k==305;dpHeat[side]=(dpHeat[side]+3)%4;
  dpShowPanel(DP_SEATS);
  // Keep the final OFF confirmation visible before restoring the original page.
  if(!dpHeat[0]&&!dpHeat[1])dpPanelUntil=last+1.6;
  return 1;
 }
 dpOldAC=jAC;
 dpOldFan=jFan;dpOldSync=jSync;
 dpOldTemp[0]=jTemp[0];dpOldTemp[1]=jTemp[1];dpChangeAt=last;
 switch(k){
 case 20:dpShowPanel(U_COMFORT);return 1;
 case 60:case 80:case 100:{
  int mask=k==60?DP_FACE:k==80?DP_FEET:DP_GLASS;
  if(jAuto||!jFan)dpFlow=mask;
  else if(dpFlow!=mask)dpFlow^=mask;
  // A running blower needs at least one open outlet. A second press
  // on the sole manual outlet closes it and redirects the air.
  else dpFlow=mask==DP_FACE?DP_FEET:DP_FACE;
  jAuto=0;if(!jFan)dpFan(dpLastFan);
  break;
 }
 case 140:if(!jFan)dpFan(dpLastFan);dpRecirc=!dpRecirc;break;
 case 160:jAuto=1;jAC=1;if(!jFan)dpFan(dpLastFan);break;
 case 180:jAC=!jAC||!jFan;if(!jFan)dpFan(dpLastFan);break;
 case 220:dpFan(jFan?0:dpLastFan);break;
 case 240:dpRearUntil=dpRearUntil>last?0:last+600;break;
 case 275:case 330:jAuto=0;dpFan(jFan+(k==330?1:-1));break;
 case 380:jSync=!jSync;if(jSync)jTemp[1]=jTemp[0];break;
 default:{
  int side=k>=500,t=jTemp[side]+(k==405||k==500?-1:1);
  jTemp[side]=t<33?33:t>53?53:t;
  if(side)jSync=0;
  if(jSync)jTemp[1]=jTemp[0];
  break;
 }
 }
 dpAutomatic();
 // The panel preview key and a direct knob change use the same renderer.
 dpShowPanel(dpIsClimate()?bpage:18);
 return 1;
}
