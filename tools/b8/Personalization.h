// Passat B8 / Golf 7.5 / Jetta Mk7. All controls here target QEMU only.
static double lapBase,lapRun,lapSplit,lapTimes[2],lapBest;
static unsigned lapCounter;
static int lapActive;
static double elapsed(void){return lapBase+(lapActive?fmax(0,last-lapRun):0);}
static void lapText(char *s,double n){
 int v=(int)fmod(fmax(n,0)*100,360000);
 snprintf(s,30,"%02d:%02d.%02d",v/6000,(v/100)%60,v%100);
}
static void needle(int cx,int cy,double frac,int start,int stop){
 double a=frac*6.283185307-1.570796327,co=cos(a),si=sin(a);
 for(int py=-stop;py<=stop;py++)for(int xx=-stop;xx<=stop;xx++){
   double r=co*xx+si*py;
   if(r<start||r>stop)continue;
   double w=3.1-(r-start)*.035-fabs(co*py-si*xx);
   if(w>0)alpha_px(cx+xx,cy+py,w>1.7?0xff705c:0xf5300e,(unsigned)(fmin(w,1.)*255));
 }
}
static void lapDraw(void){
 double now=elapsed();
 char val[30],label[30],cent[30];
 sprite(b8_scale,42,108,-1);needle(167,233,fmod(now,60)/60,72,108);
 lapText(val,now);snprintf(cent,30,"%s",val+6);val[5]=0;
 vc(167,178,val,1,0xe9edf1);vc(167,208,cent,3,0xffffff);
 bButton(332,114,138,62,lapActive?"Pausa":lapBase>0?"Retomar":"Iniciar",0);
 lapText(val,now-lapSplit);bBorder(469,114,280,62,0xa5a5ae);vc(609,121,val,2,0xffffff);
 if(lapActive){bBorder(332,175,138,58,0x414146);vc(401,190,"Zerar",1,0x85858a);}else bButton(332,175,138,58,"Zerar",0);bButton(469,175,140,58,"Volta",0);bButton(608,175,141,58,"Sport",0);
 for(int i=0;i<2;i++){
  if(lapCounter>(unsigned)i){snprintf(label,30,"Volta %02u",lapCounter-i);lapText(val,lapTimes[i]);}
  else{snprintf(label,30,"Volta");snprintf(val,30,"--:--.--");}
  vt(347,243+44*i,label,1,0xdce1ec);vt(529,243+44*i,val,1,lapBest>0&&lapTimes[i]==lapBest?0x76e065:0xffffff);
 }
 if(lapBest>0){lapText(val,lapBest);vt(347,337,"Melhor",1,0x91d77b);vt(529,337,val,1,0xffffff);}
}
static void lapTap(int x,int y){
 double total=elapsed();
 if(y>=106&&y<176&&x>=332&&x<470){
    if(lapActive){lapBase=total;lapActive=0;}
    else{lapRun=last;lapActive=1;}
 }else if(y>=176&&y<237){
    
    if(x>=332&&x<469&&!lapActive){lapBase=lapSplit=lapBest=lapTimes[0]=lapTimes[1]=0;lapCounter=0;}
    if(x>=469&&x<609&&lapActive&&total-lapSplit>.05){
      lapTimes[1]=lapTimes[0];lapTimes[0]=total-lapSplit;lapCounter++;
      if(!lapBest||lapTimes[0]<lapBest)lapBest=lapTimes[0];
      lapSplit=total;fprintf(stderr,"VST-B8: LAP %u %.3f\n",lapCounter,lapTimes[0]);
    }
 }
}
static void startArt(int small){
 B8Sprite full[]={b8_start0,b8_start1,b8_start2,b8_start3,b8_start4,b8_start5,b8_start0};
 B8Sprite thumb[]={b8_thumb0,b8_thumb1,b8_thumb2,b8_thumb3,b8_thumb4,b8_thumb5,b8_thumb0};
 if(small)sprite(thumb[splash],22,121,-1);else sprite(full[splash],0,0,-1);
#ifdef VST_UI23
 if(*dpDriver||splash==6){
  const char *prefix=jText("BEM-VINDO DE VOLTA");
  char greeting[84];
  snprintf(greeting,sizeof greeting,"%s%s%s!",prefix,*dpDriver?", ":"",dpDriver);
  if(small){
   grad(22,310,410,57,0x070707,0);
   if(measure(greeting,0)<=396)vc(227,325,greeting,0,0xf2f4f6);
   else{vc(227,310,prefix,0,0xd2d4d7);vc(227,336,dpDriver,0,0xffffff);}
  }else{
   grad(0,389,800,91,0x070707,0);
   int size=measure(greeting,2)<=748?2:measure(greeting,1)<=748?1:0;
   vc(400,410+(2-size)*4,greeting,size,0xf2f4f6);
  }
 }
#else
 if(splash==6){
  if(small){grad(22,320,410,47,0x070707,0x000000);vc(227,326,"BEM-VINDO DE VOLTA, DEMO 01!",0,0xe2e4e9);}
  else{grad(0,390,800,90,0x070707,0);vc(400,399,"BEM-VINDO DE VOLTA, DEMO 01!",2,0xf2f4f6);}
 }
#endif
}
static void startDraw(void){
 startArt(1);bBorder(22,121,410,246,0x7d7f84);
#ifdef VST_UI23
 vc(609,125,splash==6?"Saudação":starts[splash],2,0xffffff);
#else
 vc(609,125,starts[splash],2,0xffffff);
#endif
 bButton(464,190,68,57,"",0);bArrow(498,218,-1);
 bButton(693,190,68,57,"",0);bArrow(727,218,1);
 char val[32];snprintf(val,32,"%d / 7",splash+1);vc(611,201,val,1,0xffffff);
#ifdef VST_UI23
 bButton(463,257,299,58,"Visualizar",0);
 bButton(463,324,299,58,"Nome do perfil",0);
#elif defined(STUDIO_HD)
 bButton(463,264,299,51,"Visualizar",0);
 bButton(463,324,299,51,"Nome do perfil",0);
#else
 bButton(463,280,299,64,"Visualizar",0);
#endif
}
static void tileDraw(void){
 // Configurable Discover Pro layout. The same three destinations can change position.
 int part[3]={tiles,(tiles+1)%3,(tiles+2)%3};
 for(int i=0;i<3;i++){
   int x=i?456:11,y=i==2?208:49,w=i?331:436,h=i?153:312,k=part[i];
   grad(x,y,w,h,0x232429,0x030405);
   if(k==0){
     sprite(b8_panelCar,x+w/2-121,y+(i?3:68),-1);
     if(!i)vc(x+w/2,y+235,"Nenhum registro.",1,0xf1f4fc);
   }else if(k==1){
     char a[40],z[40];bNum(a,40,displayDistance(dist),2);snprintf(z,40,"%.0f %s",displayDistance(speed),speedUnit());
     vc(x+w/2,y+(i?39:95),a,2,0xffffff);vc(x+w/2,y+(i?84:140),distanceUnit(),0,0xd5dae5);
     if(!i)vc(x+w/2,y+215,z,1,0xffffff);
   }else{
     char v[40];bNum(v,40,load*.0165*response_factor()+speed/360.,2);

     vc(x+w/2,y+(i?39:95),v,2,0xffffff);vc(x+w/2,y+(i?84:140),"bar",0,0xffffff);
     if(!i)vc(x+w/2,y+211,modes[profile],1,0xf6f6fa);
   }
   const char*label[]={"Veículo","Viagem","Sport"};
   vt(x+17,y+6,label[k],0,0xffffff);bBorder(x,y,w,h,0x5c5c60);shine(x+1,y+h-1,w-2,136);
 }
 vc(400,363,"Trocar disposição",0,0xf5f7ff);bArrow(547,375,1);
}

