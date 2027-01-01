// Discover Pro 9.2, Passat B8 (video lpcnutabAnA, 13:27 and 13:37). All geometry is in native screen pixels. Draw the
// dial plate once, then restore it for each sample (Dashboard.h, sportFrame).
static void dpFormatReading(char s[20],int kind,double value){
 snprintf(s,20,kind==0||kind==5?"%.2f":kind==9?"%.1f":"%.0f",value);
 if(s[0]=='-'&&!s[1+strspn(s+1,"0.")])memmove(s,s+1,strlen(s));
}

// Seven-segment display with mitred ends. Cache coverage instead of doing
// vector operations in the frame loop on the ARM CPU.
static void dpDigit(int x,int y,int n,int w,int h){
 static unsigned char glyph[11][39][22],ready;
 if(!ready){
  // The final glyph is the middle segment, used for signs and missing samples.
  static const unsigned segments[]={63,6,91,79,102,109,125,7,127,111,64};
  // centre, orientation, half length
  const int strokes[][4]={{21,3,0,19},{39,20,1,18},{39,56,1,18},
                          {21,73,0,19},{3,56,1,18},{3,20,1,18},{21,38,0,19}};
  for(int k=0;k<7;k++){
   const int *seg=strokes[k];
   for(int j=0;j<39;j++)for(int i=0;i<22;i++){
    int dx=abs(2*i-seg[0]),dy=abs(2*j-seg[1]);
    int across=seg[2]?dx:dy;
    int alpha=(7-across)*102,edge=(seg[3]+2-dx-dy)*98;
    if(alpha>edge)alpha=edge;
    if(alpha<=0)continue;
    for(int digit=0;digit<11;digit++)if(segments[digit]&(1<<k))
     glyph[digit][j][i]=alpha>255?255:alpha;
   }
  }
  ready=1;
 }
 // Use fractional coverage at each display size.
 for(int j=0;j<h;j++)for(int i=0;i<w;i++){
  int u=i*22*16/w,v=j*39*16/h,a=u>>4,b=v>>4;
  int c=a<21?a+1:a,d=b<38?b+1:b;
  int fx=u%16,fy=v%16;
  const unsigned char (*g)[22]=glyph[n];
  int alpha=((g[b][a]*(16-fx)+g[b][c]*fx)*(16-fy)+(g[d][a]*(16-fx)+g[d][c]*fx)*fy+128)>>8;
  if(alpha)alpha_px(x+i,y+j,0xfafafa,alpha);
 }
}
static void dpDigits(int x,int y,const char *s,int side){
 // Four-digit RPM readings need extra clearance at the edge of the LCD.
 int four=strlen(s)>=4&&!strchr(s,'.');
 int gap=side?3:4,h=side?31:39;
 int w=0,point=side?7:8,narrow=side?8:10,step=(side?21:26)-(four?2:0);
 for(const char *p=s;*p;p++)w+=*p=='.'?point:*p=='1'?narrow:step;
#ifdef VST_TELEMETRY
 // Allow a sign on -0.85 bar and five-digit RPM without hitting the bezel.
 int maxWidth=side?78:98;
 while(w-gap>maxWidth&&step>narrow){
  step--;
  for(const char *p=s;*p;p++)if(*p!='.'&&*p!='1')w--;
 }
#endif
 int left=x-(w-gap)/2;
 for(;*s;s++){
  if(*s=='.'){dpDot(left+1,y+h-3,2,0xffffff);left+=point;}
  else if(*s=='-'){dpDigit(left,y,10,step-gap,h);left+=step;}
  else if(*s>='0'&&*s<='9'){
   if(*s=='1')left-=step-narrow;
   dpDigit(left,y,*s-'0',step-gap,h);left+=step;
  }
 }
}
// The face of a dial never changes, and its square roots and arcs for every
// pixel cost more than the rest of the page. Each size is worked out once.
enum { PLATE_SIDE=2*127+1, PLATES=6 };
static struct plate { int radius,force; unsigned used; unsigned char lum[PLATE_SIDE][PLATE_SIDE],alpha[PLATE_SIDE][PLATE_SIDE]; } plates[PLATES];
static void plate_paint(struct plate *p,int force,int radius){
 // Radial profile of the outer chrome, the dark scale and the inset LCD.
 static const int profile[][2]={
  {0,59},{48,53},{58,46},{61,38},{63,31},{65,68},{66,135},{67,110},{69,49},
  {71,25},{74,18},{77,26},{85,38},{92,38},{101,36},{108,33},{113,22},
  {115,31},{116,84},{118,184},{119,229},{120,167},{121,86},{122,49}};
 int ramp[489],j=0;
 for(int i=0;i<=488;i++){
  while(profile[j+1][0]*4<i)j++;
  int t=i-profile[j][0]*4;
  ramp[i]=profile[j][1]+(profile[j+1][1]-profile[j][1])*t/(4*(profile[j+1][0]-profile[j][0]));
 }
 for(int y=-radius;y<=radius;y++)for(int x=-radius;x<=radius;x++){
  int d=x*x+y*y;if(d>radius*radius){p->alpha[y+radius][x+radius]=0;continue;}
  double r=sqrt(d)*122./radius;int lum=ramp[(int)(r*4+.5)];
  if(r>115)lum+=(-y*12+abs(x)*8)/120;
  if(r>=116&&r<119)lum=(lum+255)/2;
  else if(r<65)lum+=y/5;
  if(force){
   if(r>69&&r<99){
    if(r>88)lum-=13;
    if(r>89&&r<91)lum=20;
    if(r>94&&r<96)lum=48;
    if(r<86&&((x+y)&3)==0)lum+=6;
   }
   int axis=abs(x)<abs(y)?abs(x):abs(y);
   if(r>=59&&r<106){
    int width=(int)(13-(r-59)*.19);
    if(2*axis<=width)lum=202-axis*13;
    else if(2*axis<=width+2)lum=23;
   }
  }else if(r>=91&&r<=108){
   double a=fabs(atan2(x,-y))*57.29577951;
   int tick=(int)(a/6.+.5);
   if(tick<=21){
    double delta=fabs(a-tick*6.);
    int major=tick%3==0;
    double k=fmin(fmin(r-(major?91:96),108-r),((major?1.44:1.0)-delta)*1.8);
    if(k>0)lum+=(int)((major?205:164)*fmin(k,1.));
   }
  }
  if(lum>255)lum=255;
  p->lum[y+radius][x+radius]=lum;
  p->alpha[y+radius][x+radius]=r>121?(int)((122-r)*255):255;
 }
}
static void dpPlate(int cx,int cy,int force,int radius){
 static unsigned turn;
 struct plate *p=plates;
 if(radius<1||radius>127)return;
 force=!!force;
 for(int i=0;i<PLATES;i++){
  if(plates[i].radius==radius&&plates[i].force==force){p=plates+i;break;}
  if(plates[i].used<p->used)p=plates+i;
 }
 if(p->radius!=radius||p->force!=force){plate_paint(p,force,radius);p->radius=radius;p->force=force;}
 p->used=++turn;
 for(int y=0;y<=2*radius;y++)for(int x=0;x<=2*radius;x++){
  int a=p->alpha[y][x];unsigned rgb=p->lum[y][x]*0x010101;
  int sx=cx-radius+x,sy=cy-radius+y;
  if(a==255&&sx>=0&&sx<800&&sy>=0&&sy<480){
   const unsigned char *l=p->lum[y]+x,*o=p->alpha[y]+x;
   unsigned char *d=pixels[sy][sx];
   int n=1,room=2*radius+1-x<800-sx?2*radius+1-x:800-sx;
   while(n<room&&o[n]==255)n++;
   for(int k=0;k<n;k++)d[3*k]=d[3*k+1]=d[3*k+2]=l[k];
   x+=n-1;continue;
  }
  if(a==255)px(cx-radius+x,cy-radius+y,rgb);
  else if(a)alpha_px(cx-radius+x,cy-radius+y,rgb,a);
 }
}
static void dpNeedle(int cx,int cy,double angle,int force,int size){
 double sn=sin(angle),cs=cos(angle);
 int outer=(force?78:107)*size/122,inner=(force?70:57)*size/122;
 int center=(outer+inner)/2;
 int bx=(int)round(center*sn),by=-(int)round(center*cs);
 int radius=force?22:32;
 for(int y=by-radius;y<=by+radius;y++)for(int x=bx-radius;x<=bx+radius;x++){
  double along=x*sn-y*cs,across=x*cs+y*sn;
  double r=force?sqrt(x*x+y*y):along;
  double width=force?18.:6.5-(along-inner)*.08;
  if(force&&along<0)continue;
  double coverage=fmin(fmin(r-inner,outer-r),width-fabs(across));
  if(coverage<0)continue;
  int c=force?0xef201a:across< -1?0xdad9d8:across<1?0xffffff:0xf6f4ee;
  alpha_px(cx+x,cy+y,c,(int)fmin(255.,coverage*255.));
 }
}
// Each face uses the same screen-space centre and rim. PQ artwork has
// different transparent margins. Scale the visible dial, not its canvas.
static void dpPQPlate(int cx,int cy,int radius,int face){
 int size=face==2?231:254;
 int rim=face==2?89:121;
 const uint8_t *texture=face==2?pqDial:face==1?pqRed:pqBlack;
 int center=(size-1)*32768,step=rim*65536/radius;
 for(int y=-radius-2;y<=radius+2;y++){
  int v=center+y*step;
  for(int x=-radius-2;x<=radius+2;x++)
   pqSample21(texture,size,center+x*step,v,cx+x,cy+y);
 }
}
// Both Sport surfaces must use one sample for the digits and the needle.
static int dpEstimated; // power and torque computed, not reported by the car
#ifdef VST_TELEMETRY
// Readings arrive a few times per second. The hand travels to each one, the
// number below it is always the last reading. 1 puts the hand there at once.
static double dpHandStep=1;
static int dpHandsMoving;
static double dpHandAt[10];            // NAN: no reading before, nothing to travel from
static double dpHand(int kind,double target){
 double left=target-dpHandAt[kind];
 if(dpHandStep>=1||!(fabs(left)>=.002)){dpHandAt[kind]=target;return target;}
 dpHandsMoving=1;
 return dpHandAt[kind]+=left*dpHandStep;
}
#endif
static void dpSportReading(int cx,int cy,int radius,int side,int kind,double arc,double elapsed){
 const double limits[]={2.5,160,200,8000,130,1.5,500,280,100,40};
 const char *unit[]={"bar","°C",powerUnit(),"rpm","°C","g",torqueUnit(),speedUnit(),"%","l/h"};
 int y=cy-(side?19:24);
 if(dpEstimated&&(kind==2||kind==6)){
  char est[24];snprintf(est,sizeof est,"%s est.",unit[kind]);vc(cx,cy+(side?13:18),est,0,0xf7f7f7);
 }else vc(cx,cy+(side?13:18),unit[kind],0,0xf7f7f7);
#ifdef VST_TELEMETRY
 (void)elapsed;
 double v;
 // A G-vector cannot be inferred from the scalar vehicle signals.
 if(kind==5||!car_read_dial(kind,&v)||!isfinite(v)){
  dpHandAt[kind]=NAN;
  dpDigits(cx,y,"--",side);
  return;
 }
 // Gauge pressure can be below ambient. Clamp only the travel of the hand.
 double min=kind==0?-1.:kind==1||kind==4?-60.:0.;
 double fraction=dpHand(kind,fmax(0.,fmin(1.,(v-min)/(limits[kind]-min))));
 dpNeedle(cx,cy,arc*(2.*fraction-1.)*.01745329252,0,radius);
#else
 double values[10],lat,lon;
 sportValues(elapsed,values,&lat,&lon);
 double v=values[kind];
 if(kind==5){
  if(v>.001)dpNeedle(cx,cy,atan2(lat,-lon),1,radius);
 }else dpNeedle(cx,cy,arc*(2.*fmin(1.,v/limits[kind])-1.)*.01745329252,0,radius);
#endif
 double shown=kind==2?displayPower(v):kind==6?displayTorque(v):kind==7?displayDistance(v):v;
 char s[20];dpFormatReading(s,kind,shown);
 dpDigits(cx,y,s,side);
}
// 0..256: with the footer folded the dials grow a little and lose their arrows.
static int dpDialGrow;
static void dpDial(int slot,int kind){
 int cx=400+(slot-1)*(dpSportCompact?245:229);
 int cy=dpSportCompact?224:244+15*dpDialGrow/256;
 int radius=dpSportCompact?(slot==1?125:98):97+13*dpDialGrow/256;
 int side=slot!=1||!dpSportCompact;
 int face=facePQ[slot];
 if(sportBackdrop){
  if(!dpSportCompact){
   if(!dpDialGrow)dpInstrumentArrows(cx);
  }
  else{
   const char *names[]={"Pressão do turbo","Óleo","Potência","Rotação","Arrefecimento",
                        "Força G","Torque","Velocidade","Carga do motor","Consumo"};
   vc(cx,359,names[kind],0,0xdddddd);
  }
  if(face==3||kind==5)dpPlate(cx,cy,kind==5,radius);
  else dpPQPlate(cx,cy,radius,face);
  return;
 }
#ifdef VST_TELEMETRY
 // The fast Sport loop normally caches the header until the next minute.
 if(slot==0)dpStatusLine();
#endif
 dpSportReading(cx,cy,radius,side,kind,face==3?126.:135.,sportSampleAt-sportSince);
}
