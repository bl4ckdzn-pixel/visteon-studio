// Feedback for the last physical control. The same strip sits just above
// either footer, clear of the air jets and of the heated cushions.
static int dpNoticeKey;
static void dpAirSymbol(B8Sprite s,int x,int y,unsigned ink){
 if(s.offset!=ui_frontVW.offset){sprite(s,x,y,ink);return;}
 // The source glyph combines dash and footwell. Only draw the upper
 // arrow and the occupant here. Feet have their own independent icon.
 for(int j=0;j<s.h;j++)for(int i=j<21?11:0;i<s.w;i++)
  alpha_px(x+i,y+j,ink,art[s.offset+4*(j*s.w+i)+3]);
}
static const char *dpNoticeLang(const char *pt,const char *en,const char *es){
 return jLang==1?en:jLang==2?es:pt;
}
static void dpTemperatureText(char text[24],int t){
 if(t<33)strcpy(text,"-- °C");           // setpoint not reported by the car
 else if(t==33||t==53)strcpy(text,t==33?"LO":"HI");
 else snprintf(text,24,"%d,%d °C",t/2,t%2*5);
}
// Three ribbons grow or retract with the blower. Travelling crests stay
// visible after the speed transition and move faster at higher settings.
static void dpWindStreaks(int x,int cy,int fan16,double elapsed){
 const int length=21+fan16;
 int phase=(int)(elapsed*(50+fan16));
 for(int i=-1;i<=1;i++){
  int span=length*(i?4:5)/5;
  for(int t=0;t<span;t++){
   int centre=cy*256+i*(5*256+6*256*t*t/(span*span));
   int wave=(phase+18*i-t)&63;
   int brightness=wave<24?240-10*wave:0;
   int a=t<8?t*31:t>span-9?(span-t)*28:255;
   unsigned c=fade(0x669bcb,0xffffff,brightness);
   for(int row=centre/256-1;row<=centre/256+2;row++){
    int coverage=384-abs(centre-row*256);
    if(coverage>0)alpha_px(x+t,row,c,coverage>=256?a:a*coverage/256);
   }
  }
 }
}
static void dpPropertyNotice(int bottom,double stamp,int fan16,int reported){
 const int k=dpNoticeKey;
 if(!k||k==20)return;
 const char *name="",*state=NULL;
 B8Sprite symbol=dpArtFan;
 int on=1,feminine=0,wind=0,ax=19,ay=19,w=27;
 char temperature[24];
 switch(k){
 case 60:case 80:
  on=!!(dpFlow&(k==60?DP_FACE:DP_FEET))&&jFan;
  name=k==60?dpNoticeLang("DIFUSOR DO PAINEL","DASH VENTS","DIFUSOR FRONTAL")
            :dpNoticeLang("DIFUSOR DOS PÉS","FOOTWELL VENTS","DIFUSOR DE PIES");
  symbol=k==60?ui_frontVW:ui_feetVW;ax=17;ay=14;w=34;
  break;
 case 100:
  name=dpNoticeLang("DESEMBAÇADOR DIANTEIRO","FRONT DEFROST","DESEMPAÑADOR DELANTERO");
  on=jFan&&(dpFlow&DP_GLASS);symbol=dpArtFrontGlass;ay=17;w=37;
  break;
 case 140:
  name=dpNoticeLang("RECIRCULAÇÃO","RECIRCULATION","RECIRCULACIÓN");
  on=dpRecirc;feminine=1;symbol=dpArtRecirc;ax=26;ay=21;w=49;
  break;
 case 160:name="AUTO";on=jAuto&&jFan;break;
 case 180:name="A/C";on=jAC&&jFan;symbol=ui_clima;ax=15;ay=17;w=30;break;
 case 220:name=dpNoticeLang("CLIMATIZAÇÃO","CLIMATE","CLIMATIZACIÓN");on=jFan;feminine=1;break;
 case 240:
  name=dpNoticeLang("DESEMBAÇADOR TRASEIRO","REAR DEFROST","DESEMPAÑADOR TRASERO");
  on=dpRearUntil>stamp;symbol=dpArtRearGlass;ay=20;w=33;
  break;
 case 255:case 305:
  name=k==255?dpNoticeLang("BANCO DO MOTORISTA","DRIVER SEAT HEATING","ASIENTO DEL CONDUCTOR")
             :dpNoticeLang("BANCO DO PASSAGEIRO","PASSENGER SEAT HEATING","ASIENTO DEL PASAJERO");
  on=dpHeat[k==305];symbol=k==255?dpArtClimateHeatLeft:dpArtClimateHeatRight;
  ax=k==255?35:36;ay=23;w=25;
  break;
 case 275:case 330:
  name=dpNoticeLang("VENTILAÇÃO","FAN","VENTILACIÓN");
  on=jFan;feminine=1;wind=jFan||fan16;
  break;
 case 380:name="SYNC";on=jSync;symbol=ui_sim;ax=17;ay=13;w=34;break;
 case 405:case 465:case 500:case 540:{
  int side=k>=500;
  if(dpOldSync&&!jSync){
   name="SYNC";on=0;symbol=ui_sim;ax=17;ay=13;w=34;
  }else{
   name=jSync?"SYNC":side?dpNoticeLang("PASSAGEIRO","PASSENGER","PASAJERO")
                         :dpNoticeLang("MOTORISTA","DRIVER","CONDUCTOR");
   dpTemperatureText(temperature,jTemp[side]);state=temperature;
   symbol=k==405||k==500?dpArtArrowDown:dpArtArrowUp;w=31;
  }
  break;
 }
 default:return;
 }
 // A single property from the PQ receiver can be known even when the
 // rest of the Climatronic display (for example fan power) is unavailable.
 if(reported>=0){on=reported;wind=k==330&&on;}
 if(!state)state=on?dpNoticeLang(feminine?"LIGADA":"LIGADO","ON",feminine?"ACTIVADA":"ACTIVADO")
                   :dpNoticeLang(feminine?"DESLIGADA":"DESLIGADO","OFF",feminine?"DESACTIVADA":"DESACTIVADO");
 int nameWidth=measure(name,0);
 int width=w+13+nameWidth+9+(wind?133:measure(state,0));
 int x=400-width/2,cy=bottom-22;
 // Feather only the background so every legend and icon stays crisp.
 for(int y=bottom-48;y<bottom;y++){
  int alpha=y<bottom-40?28*(y-bottom+48):224;
  for(int col=x-70;col<800-x+70;col++){
   int edge=70+width/2-abs(col-400);
   alpha_px(col,y,0x030405,edge<48?alpha*edge/48:alpha);
  }
 }
 unsigned accent=on?0xffc342:0xb8bdc4;
 dpAirSymbol(symbol,x+w/2-ax,cy-ay,accent);
 x+=w+13;
 vt(x,cy-14,name,0,0xffffff);
 x+=nameWidth+9;
 if(wind)dpWindStreaks(x,cy,fan16,stamp-dpChangeAt);
 else vt(x,cy-14,state,0,accent);
}
static void dpControlNotice(int bottom,double stamp,int fan16){
 dpPropertyNotice(bottom,stamp,fan16,-1);
}
