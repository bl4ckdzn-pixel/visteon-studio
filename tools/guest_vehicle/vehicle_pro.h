/* Original performance interface for QEMU. No ECU or CAN access. */
#define VBG 0x10151b
#define VCARD 0x1b242d
#define VLINE 0x36434e
#define VTEXT 0xf0f4f6
#define VMUTED 0xa5b5c1
#define VBLUE 0x65b9da
#define VORANGE 0xf4a86e
#define VGREEN 0x8ed3ad
static unsigned nextchar(const char **s){
 unsigned c=(unsigned char)*(*s)++;
 if(c>=0xc2&&c<=0xc3&&**s){c=((c&31)<<6)|((unsigned char)*(*s)++&63);}
 else if(c>=128){while(((unsigned char)**s&0xc0)==0x80)(*s)++;c='?';}
 return c>=32&&c<=255?c-32:'?'-32;
}
static int measure(const char*s,int z){int w=0;while(*s)w+=font[z*224+nextchar(&s)];return w;}
static void vt(int x,int y,const char*s,int z,uint32_t c){
#ifdef VST_UI23
 const int heights[]={28,37,45,62};
#else
 const int heights[]={24,32,45,58};
#endif
 while(*s){unsigned g=nextchar(&s),i=z*224+g;int a=font[i];const uint8_t *p=font+896+i*4096;
 for(int j=0;j<heights[z];j++)for(int k=0;k<a+2&&k<64;k++)if(p[j*64+k]&&x+k>=0&&x+k<800&&y+j>=0&&y+j<480)alpha_px(x+k,y+j,c,p[j*64+k]);
 x+=a;}
}
static void vc(int center,int y,const char*s,int z,uint32_t c){vt(center-measure(s,z)/2,y,s,z,c);}
#ifndef VST_VMF_ONLY
static void card(int x,int y,int w,int h){box(x,y,w,h,VCARD);box(x,y,w,1,VLINE);box(x,y+h-1,w,1,VLINE);}
static void vbut(int x,int y,int w,int h,const char*s,int sel){box(x,y,w,h,sel?0x2b4b59:0x26313b);box(x,y+h-2,w,2,sel?VBLUE:VLINE);vc(x+w/2,y+(h-24)/2,s,0,sel?VTEXT:VMUTED);}
// Precompute coverage once. Radial sampling avoids gaps on the outside of the dial.
typedef struct { int8_t x,y; uint8_t alpha; uint16_t sweep; } RingPixel;
static RingPixel ring[4200];
static unsigned ringCount;
static void prepRing(void){
 for(int y=-77;y<=77;y++)for(int x=-77;x<=77;x++){
  int rr=x*x+y*y;
  if(rr<58*58||rr>77*77)continue;
  double d=sqrt((double)rr),a=atan2(y,x)*57.295779513-135;
  if(a<0)a+=360;
  if(a>270)continue;
  double op=0;
  int k=(int)(a/15+.5);
  double diff=fabs(a-15*k);
  if(d>69 && d<77){op=d<70?d-69:d>76?77-d:1;}
  else if(d>=((k%3)?64:59)&&d<=67&&diff<1.05){op=(1.05-diff)*.72;}
  if(op>0&&ringCount<4200)ring[ringCount++]=(RingPixel){x,y,(uint8_t)(op*255),(uint16_t)(a*10)};
 }
}
static void dial(int x,const char *title,double value,double min,double max,const char *unit,uint32_t accent,const char *fmt){
 int cx=x+122,cy=246;char b[32];
 card(x,129,244,205);vc(cx,136,title,0,VMUTED);
 double fraction=(value-min)/(max-min);if(fraction<0)fraction=0;if(fraction>1)fraction=1;
 if(!ringCount)prepRing();
 unsigned sweep=(unsigned)(2700*fraction);
 for(unsigned i=0;i<ringCount;i++){
  const RingPixel *q=&ring[i];
  uint32_t color=q->sweep<=sweep?accent:0x415160;
  alpha_px(cx+q->x,cy+q->y,color,q->alpha);
 }
 snprintf(b,sizeof(b),fmt,value);for(char *c=b;*c;c++)if(*c==46)*c=44;vc(cx,212,b,3,VTEXT);vc(cx,265,unit,0,VMUTED);
 snprintf(b,sizeof(b),"%.0f",min);vt(x+28,303,b,0,VMUTED);
 snprintf(b,sizeof(b),max==2.5?"%.1f":"%.0f",max);for(char *c=b;*c;c++)if(*c==46)*c=44;vt(x+216-measure(b,0),303,b,0,VMUTED);
}
static void vehicleStat(int x,int y,int w,const char*name,const char*num,const char*unit,uint32_t accent){
 card(x,y,w,86);vt(x+12,y+7,name,0,VMUTED);vt(x+12,y+31,num,2,accent);vt(x+16+measure(num,2),y+46,unit,0,VMUTED);
}
static void draw_pro(void){
 if(!fb||!glyphs)return;tick();
 const char *profiles[]={"Eco","Normal","Esporte"};
 double response=response_factor();
 double boost=load*.0165*response+speed/360.;double rpm=800+speed*(14+4*response)+load*25*response;
 double oil=86+load*.23*response;double power=load*1.18*response;
 double liters=fuel_rate();char b[64];
 box(0,0,800,480,VBG);box(0,0,800,58,0x202b35);box(0,56,800,2,VLINE);
 icon32(ico1551,13,12,VBLUE);vt(54,14,"Veículo",1,VTEXT);
 vt(260,13,profiles[profile],1,VTEXT);vt(470,18,"DADOS SIMULADOS",0,VORANGE);vbut(692,8,96,42,"Voltar",0);
 const char *tabs[]={"Desempenho","Consumo","Condução","Informações"};
 for(int i=0;i<4;i++){int x=12+i*196;box(x,68,187,48,tab==i?0x283b48:0x202a33);vc(x+93,79,tabs[i],1,tab==i?VTEXT:VMUTED);box(x,114,187,3,tab==i?VBLUE:VLINE);}
 if(tab==0){
  dial(12,"PRESSÃO DO TURBO",boost,0,2.5,"bar",VBLUE,"%.2f");
  dial(278,"TEMPERATURA DO ÓLEO",oil,60,140,"°C",VORANGE,"%.0f");
  dial(544,"POTÊNCIA ESTIMADA",power,0,160,"kW",VGREEN,"%.0f");
  box(12,343,776,51,0x202c35);vt(24,353,"Velocidade",0,VMUTED);snprintf(b,sizeof(b),"%d km/h",speed);vt(156,350,b,1,VTEXT);vbut(310,345,80,44,"- 10",0);vbut(400,345,80,44,"+ 10",0);
  snprintf(b,sizeof(b),"%.0f rpm",rpm);vt(510,354,"Rotação",0,VMUTED);vt(603,350,b,1,VTEXT);
  box(12,403,776,51,0x202c35);vt(24,413,"Carga do motor",0,VMUTED);snprintf(b,sizeof(b),"%d %%",load);vt(188,411,b,1,VTEXT);vbut(310,405,80,44,"- 10",0);vbut(400,405,80,44,"+ 10",0);vbut(610,405,177,44,paused?"Retomar":"Pausar",paused);
 }else if(tab==1){
  card(12,129,376,232);vt(26,142,"CONSUMO INSTANTÂNEO",0,VMUTED);snprintf(b,sizeof(b),"%.1f",speed>0?speed/liters:0);vt(26,173,b,3,VTEXT);vt(28+measure(b,3),198,"km/l",0,VMUTED);
  for(int i=0;i<20;i++)box(27+i*17,266,13,20,i<speed/liters?VGREEN:VLINE);
  icon32(ico1576,181,300,VGREEN);vt(26,302,"0",0,VMUTED);vt(320,302,"20+",0,VMUTED);
  card(400,129,388,232);vt(414,142,"MÉDIA DA VIAGEM",0,VMUTED);snprintf(b,sizeof(b),"%.1f",fuel>0?dist/fuel:0);vt(414,173,b,3,VBLUE);vt(418+measure(b,3),198,"km/l",0,VMUTED);
  snprintf(b,sizeof(b),"%.2f km",dist);vt(414,255,"Percurso",0,VMUTED);vt(550,251,b,1,VTEXT);
  snprintf(b,sizeof(b),"%.3f L",fuel);vt(414,308,"Combustível",0,VMUTED);vt(550,304,b,1,VTEXT);
  vbut(12,380,220,55,"Zerar viagem",0);vt(252,391,"Cálculo a partir da velocidade e carga simuladas.",0,VMUTED);
 }else if(tab==2){
  const char *desc[]={"Resposta suave · menor consumo","Resposta equilibrada · uso diário","Resposta rápida · maior carga"};
  const uint32_t colors[]={VGREEN,VBLUE,VORANGE};
  for(int i=0;i<3;i++){int y=132+i*89;card(12,y,776,78);box(12,y,5,78,profile==i?colors[i]:VLINE);icon32(i==0?ico1584:i==1?ico1551:ico1570,28,y+23,colors[i]);vt(76,y+15,profiles[i],2,profile==i?VTEXT:VMUTED);vt(241,y+26,desc[i],0,VTEXT);vbut(640,y+17,131,43,profile==i?"Selecionado":"Selecionar",profile==i);}
  vt(20,413,"Perfis alteram apenas o modelo virtual; não modificam motor ou câmbio.",0,VMUTED);
 }else{
  card(12,130,776,55);icon32(ico1551,24,142,VBLUE);vt(70,138,"Jetta · ambiente de teste",1,VTEXT);vt(463,146,"Visteon 187C / SW 5532",0,VMUTED);
  snprintf(b,sizeof(b),"%d",speed);vehicleStat(12,197,244,"Velocidade",b,"km/h",VTEXT);
  snprintf(b,sizeof(b),"%.0f",rpm);vehicleStat(278,197,244,"Rotação",b,"rpm",VTEXT);
  snprintf(b,sizeof(b),"%.0f",oil);vehicleStat(544,197,244,"Óleo",b,"°C",VORANGE);
  snprintf(b,sizeof(b),"%.0f",88+load*.08);vehicleStat(12,295,244,"Líquido de arrefecimento",b,"°C",VTEXT);
  snprintf(b,sizeof(b),"%.1f",13.7+load*.003);vehicleStat(278,295,244,"Tensão",b,"V",VTEXT);
  snprintf(b,sizeof(b),"%.2f",boost);vehicleStat(544,295,244,"Pressão turbo",b,"bar",VBLUE);
  vt(20,412,"Fonte: modelo virtual local · CAN real desconectado",0,VORANGE);
 }
 box(12,468,776,1,VLINE);
}
#endif
