// The wide panel and the two stacked panels have different aspect ratios.
// The same selections are used for the settings page and the HOME gestures.
enum { DP_MAIN_SLOT=2, DP_HOME_OVERVIEW=3 };
static const char *dpMainNames[]={"Navegação","Sport","Modo de condução","Relógio"};
static const int dpMainLinks[]={11,3,4,DP_CLOCK};
static const char *dpSlotTitles[]={"Painel superior","Painel inferior","Painel principal"};
static int dpHomeChoices(int slot){return slot==DP_MAIN_SLOT?4:7;}
static int dpSelectedPanel(int slot){return slot==DP_MAIN_SLOT?dpMainPanel:dpSlots[slot];}
static const char *dpChoiceLabel(int slot,int i){
 return slot==DP_MAIN_SLOT?dpMainNames[i]:dpPanels[i];
}
static void dpHomeChange(int slot,int k){
 if(slot==DP_MAIN_SLOT)dpMainPanel=k;
 else{
  if(dpSlots[1-slot]==k)dpSlots[1-slot]=dpSlots[slot];
  dpSlots[slot]=k;
 }
 dpPersonalSave();
 if(bpage==U_HOME_EDIT&&dpStack[U_HOME_EDIT]==22){
  editSlot=DP_HOME_OVERVIEW;bShow(U_HOME_EDIT);
 }else bShow(16);
}
static void dpHomeMain(void){
 if(!dpMainPanel){map16(1);return;}
 const int cx=271;
 grad(0,42,543,131,0x09090a,0x212226);
 grad(0,173,543,306,0x212226,0x030304);
 grad(0,42,543,40,0x212123,0x060606);
 vc(cx,49,dpMainNames[dpMainPanel],0,0xffffff);
 box(0,82,543,1,0x39393c);
 if(dpMainPanel==1){
  double values[10],lat,lon;
  sportValues(last-sportSince,values,&lat,&lon);
  int k=dialset[1];
  const double limits[]={2.5,160,200,8000,130,1.5,500,280,100,40};
  double v=values[k];
  dpPlate(cx,244,k==5,127);
  if(k==5){
   if(v>.001)dpNeedle(cx,244,atan2(lat,-lon),1,127);
  }else dpNeedle(cx,244,126.*(2.*fmin(1.,v/limits[k])-1.)*.01745329252,0,127);
  char digits[20];
  dpFormatReading(digits,k,k==2?displayPower(v):k==6?displayTorque(v):k==7?displayDistance(v):v);
  dpDigits(cx,220,digits,0);
  vc(cx,262,readingUnit(k),0,0xf7f7f7);
  vc(cx,390,read16[k],1,0xffffff);
 }else if(dpMainPanel==2){
  static const B8Sprite scenes[]={dpScene0,dpScene1,dpScene2,dpScene3,dpScene4};
  dpVehicleSprite(scenes[profile],0,86,543,238);
  box(0,324,543,2,dpAccent());
  sprite(dpProfileIcon(),cx-48,329,0xffffff);
  vc(cx,407,modes[profile],1,0xffffff);
 }else{
  sprite(ui_face,cx-143,124,-1);
  int sec=(uiTime+(int)last+dpClockOffset+86400)%86400;
  struct clock_frame hands[]={ui_hour[sec/720%60],ui_minute[sec/60%60],ui_second[sec%60]};
  for(int i=0;i<3;i++)sprite(hands[i].sprite,cx-143+hands[i].x,124+hands[i].y,-1);
 }
 for(int i=0;i<4;i++)dpDot(cx-19+13*i,466,3,i==dpMainPanel?0x57a8f3:0x545456);
}
static void dpHomeEditor(void){
 if(editSlot==DP_HOME_OVERVIEW){
  dpTitle("Personalizar HOME");
  for(int i=0;i<3;i++){
   int slot=(i+2)%3;
   row22(i,dpSlotTitles[slot],DROP22,dpChoiceLabel(slot,dpSelectedPanel(slot)),0,1);
  }
  plain22(3,"Visualizar HOME");plain22(4,"Restaurar painéis");return;
 }
 dpTitle(dpSlotTitles[editSlot]);
 for(int i=0;i<dpHomeChoices(editSlot);i++){
  int x=24+(i%2)*377,y=73+i/2*71;
  dpGray(x,y,370);text22(x+19,y,290,dpChoiceLabel(editSlot,i),0x171717);
  if(dpSelectedPanel(editSlot)==i)mediaIcon(OEM_TICK,x+313,y+11,39,39,0x151515);
 }
}
static void dpHomeEditorTap(int x,int y){
 if(editSlot==DP_HOME_OVERVIEW){
  int r=slot22(y);
  if(r<0||x<26||x>=745)return;
  if(r<3)editSlot=(r+2)%3;
  else if(r==3){bShow(16);return;}
  else if(r==4){dpMainPanel=0;dpSlots[0]=0;dpSlots[1]=3;dpPersonalSave();}
  bShow(U_HOME_EDIT);return;
 }
 if(x<24||x>=771||(x-24)%377>=370||y<73||(y-73)%71>=60)return;
 int i=(y-73)/71*2+(x>=400);
 if(i<dpHomeChoices(editSlot))dpHomeChange(editSlot,i);
}
static void dpHomeTap(int x,int y){
 if((abs(x-701)<=4||abs(x-747)<=4||abs(x-788)<=4)&&(abs(y-9)<=4||abs(y-20)<=4||abs(y-32)<=4)){
  editSlot=x<725?DP_MAIN_SLOT:x<770?0:1;
  int count=dpHomeChoices(editSlot);
  if(y<15)bShow(U_HOME_EDIT);
  else dpHomeChange(editSlot,(dpSelectedPanel(editSlot)+(y<27?1:count-1))%count);
 }else if(y<42){if(x<164)bShow(0);}
 else if(x<544)bShow(dpMainLinks[dpMainPanel]);
 else bShow(dpModules[dpSlots[y<261?0:1]]);
}
