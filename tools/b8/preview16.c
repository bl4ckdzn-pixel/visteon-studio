#define main unused_ui15
#define VST_B8_PREVIEW
#include "../guest_vehicle/preview.c"
#undef main
static double last,driveSeconds=168;
static int active=1,radio;
static uint8_t saved[sizeof pixels];
static size_t fsize=sizeof pixels;
#include "Dashboard.h"
static double response_factor(void){
 const double ratio[]={.72,.88,1.,1.27};
 return profile==4?ratio[individual[0]]:ratio[profile];
}
#ifdef __linux__
#include "../guest_vehicle/jetta_touch.h"
static void checkQEMUTaps(void){
 struct JettaTouch touch={0};
 // First touch, vertical move, two identical consecutive taps and horizontal move.
 int coordinates[][2]={{257,690},{209,690},{209,690},{209,690},{209,689}};
 for(int i=0;i<5;i++){
  for(int axis=0;axis<2;axis++)if(!i||coordinates[i][axis]!=coordinates[i-1][axis])
   assert(!jettaPress(&touch,(struct sample32){0,0,EV_ABS,ABS_MT_POSITION_X+axis,coordinates[i][axis]}));
  for(int release=0;release<=1;release++){
   assert(!jettaPress(&touch,(struct sample32){0,0,EV_SYN,SYN_MT_REPORT,0}));
   assert(jettaPress(&touch,(struct sample32){0,0,EV_SYN,SYN_REPORT,0})==!release);
   assert(touch.x==coordinates[i][0]&&touch.y==coordinates[i][1]);
  }
 }
}
#endif
int main(void){
#ifdef __linux__
 checkQEMUTaps();
#endif
 FILE *f=fopen("font.raw","rb");assert(f&&fread(font,1,sizeof font,f)==sizeof font);fclose(f);
 art=malloc(B8_BYTES);f=fopen("arm.raw","rb");assert(f&&fread(art,1,B8_BYTES,f)==B8_BYTES);fclose(f);
 profile=2;
 const int dest[]={19,25,10,27,26,1,11,12,28,2,3,4,13,23,16,22};
 for(int i=0;i<16;i++){
  bShow(i<8?0:9);bTouch(100+200*(i%4),130+190*((i/4)%2));
  assert(active&&bpage==dest[i]);
 }
 bTouch(400,184);assert(bpage==24);
 for(int i=0;i<3;i++)bTouch(644,146+89*i);
 assert(unitMask==7&&displayPower(100)==100&&fabs(displayTorque(98.0665)-10)<.0001&&displayDistance(1.609344)==1);
 bTouch(560,435);assert(bpage==22);bShow(3);
 for(int i=0;i<4;i++)bTouch(660,365);
 assert(dialset[2]==6);
 for(int i=0;i<10;i++){
  bTouch(140,230);assert(bpage==37);bTouch(140,438);assert(bpage==36);
  bTouch(75+159*(i%5),160+i/5*180);assert(bpage==3&&dialset[0]==metric17[i]);
 }
 bShow(22);settingsOffset=0;bTouch(796,2);assert(settingsOffset==288);
 bTouch(350,245);assert(bpage==18);bTouch(44,26);assert(bpage==22&&settingsOffset==288);
 bTouch(799,2);assert(settingsOffset==462);bTouch(721,2);bTouch(721,2);assert(!settingsOffset);
 bShow(6);bTouch(250,275);assert(bpage==18);bTouch(44,26);assert(bpage==6);
 bShow(13);bTouch(119,228);assert(menuTone==-2);
 for(int i=0;i<24;i++){
    menuTone=i; bShow(22); unsigned theme=accents[bstyle];
    bShow(18);assert(get(200,393)==theme);
    bShow(1);assert(get(200,393)==theme);
    bShow(28);assert(get(200,393)==theme);
 }
 menuTone=-1;
 for(int p=39;p<=49;p++)bShow(p);
 bShow(13);bTouch(624,233);assert(!automatic&&manualHue==0);bTouch(677,315);assert(brightness==9);bTouch(720,71);bTouch(601,155);bTouch(755,305);assert(menuTone==23);bTouch(90,153);assert(menuTone==-1);
 bShow(1);bTouch(520,215);assert(bpage==23&&inspection==5);bShow(1);bTouch(65,428);assert(bpage==U_VEHICLE);bTouch(150,314);assert(bpage==3);
 bShow(28);bTouch(210,140);assert(bands[0]==1);bTouch(343,350);assert(bands[1]<0);
 bTouch(500,430);assert(bpage==47);bTouch(300,218);assert(bands[3]>0);
 bTouch(700,430);assert(bpage==48);bTouch(680,312);assert(audioLevel==100);
 bTouch(746,66);assert(audioLevel==65);bShow(42);developer16=1;
 for(int i=0;i<8;i++)for(int j=0;j<13;j++)bTouch(i<4?88:682,140+75*(i%4));
 for(int i=0;i<3;i++){journey=i;bShow(2);}
 bShow(16);int tuned=station;
 bTouch(766,148);assert(bpage==16&&station!=tuned);
 bTouch(485,148);assert(bpage==16&&station==tuned);
 bTouch(622,113);assert(bpage==19);
 bShow(3);int initial=dialset[0];
 bTouch(138,106);assert(bpage==3&&dialset[0]!=initial);
 bTouch(256,374);assert(bpage==3&&dialset[0]==initial);
 for(int i=0;i<5;i++){routeStop=i;for(int j=0;j<2;j++){detour=j;routeKm=routeLength()*.5;bShow(11);bShow(16);}}
 for(int i=0;i<9;i++){bTouch(i*80+40,2);assert(active);}
 for(int p=25;p<=38;p++){bShow(p);bTouch(69,433);assert(active);}
 bShow(18);int was=jSync;bTouch(560,454);assert(jSync!=was&&bpage==18);
 was=jAC;bTouch(301,454);assert(jAC!=was&&bpage==18);
 was=jAuto;bTouch(400,454);assert(jAuto!=was&&bpage==18);
 int flow=jFlow;bTouch(728,454);assert(jFlow==(flow+1)%3);
 bTouch(708,29);assert(!jFan);bTouch(708,29);assert(jFan);
 int temp=jTemp[0];bTouch(52,130);assert(jTemp[0]==temp+1);
 bTouch(52,260);assert(jTemp[0]==temp);bTouch(80,454);assert(bpage==0);
 bShow(U_COMFORT);bTouch(432,233);assert(bpage==18);
 bShow(9);bTouch(310,291);assert(bpage==23&&inspection==5);
 bShow(9);bTouch(700,291);assert(bpage==22);
 for(int i=2;i>=0;i--){bShow(U_LANG);bTouch(100,134+55*i);assert(jLang==i&&bpage==22);}
 bShow(U_ECO);thinkBlue(0);assert(get(400,155)==0x10101b);
 thinkBlue(100);assert(get(410,155)==0x408cca);
 assert(!havePSI&&!readPSI("32,32,31")&&!readPSI("100,2,3,4")&&!readPSI("1,2,3,4x"));
 assert(readPSI("34,35,0,31 ")&&tirePSI[0]==34&&tirePSI[2]==0&&tirePSI[3]==31);
 havePSI=1;bShow(23);bTouch(111,222);assert(inspection==2);
 for(int lang=0;lang<3;lang++){
   jLang=lang;
   assert(measure(jText("Dianteiro esquerdo"),0)<=180);
   havePSI=0;drawPanel();unsigned noData[4]={0},data[4]={0};
   for(int pass=0;pass<2;pass++){
     havePSI=pass;drawPanel();
     for(int t=0;t<4;t++){
       int x=t%2?699:360,y=t<2?154:300;
       for(int row=y-23;row<y+30;row++)for(int col=x-48;col<x+48;col++)
         (pass?data:noData)[t]+=get(col,row)>0xc0c0c0;
       if(pass)assert(data[t]>noData[t]);
     }
   }
 }
 jLang=0;
 bShow(26);bTouch(395,225);assert(bpage==31);bTouch(45,72);assert(bpage==26);
 bShow(22);settingsOffset=0;bTouch(361,301);assert(bpage==31);
 bTouch(45,72);assert(bpage==22);
 profile=2;
 for(int i=0;i<24;i++){
   menuTone=i;bShow(4);
   assert(get(334,110)==0xe0e2e6&&get(374,190)==0xb2b6bd);
 }
#ifdef VST_UI21
 // Synthetic opaque masks for sanitizer coverage. QEMU tests load the
 // original local assets and check their real colors and edge coverage.
 memset(volumeArt,255,2*V21_RAIL);
 for(int t=-2;t<24;t++){
   menuTone=t;bShow(3);
   audioLevel=100;volumeUntil=9;drawVolume21(5);
   assert(get(0,40)==accents[bstyle]&&get(799,40)==accents[bstyle]);
   audioLevel=50;drawVolume21(5);
   assert(get(399,40)==accents[bstyle]&&get(400,40)==0xffffff);
   audioLevel=0;drawVolume21(5);assert(get(0,40)==0xffffff);
   for(int n=1;n<=8;n++)volumeRail(1,n,40);
   volumeUntil=0;
 }
 bShow(3);audioLevel=65;last=12;
 bTouch(713,2);assert(audioLevel==70&&bpage==3);
 assert(fabs(volumeNow(last+.08)-67.5)<.01);
 last+=.23;bTouch(652,2);assert(audioLevel==65);
 last+=.2;bTouch(700,2);assert(audioLevel==0);
 last+=.2;bTouch(700,2);assert(audioLevel==65);
 last+=.2;bTouch(300,30);assert(!volumeUntil&&bpage==3);
 audioLevel=100;bTouch(713,2);assert(audioLevel==100);
 audioLevel=0;bTouch(652,2);assert(audioLevel==0);
 last+=3;bDraw();assert(last>volumeUntil);
 bDraw();
 const int speedBefore=speed, loadBefore=load;
 for(int step=0;step<200;step++){
   double values[10],lat,lon;
   sportValues(step*.1,values,&lat,&lon);
   assert(values[1]>=92&&values[1]<=100&&values[0]>=0&&values[0]<=2.5);
   assert(values[2]>0&&values[2]<=200&&values[8]<=100);
   sportFrame(last+step*.1,0);
 }
 assert(speed==speedBefore&&load==loadBefore);
 for(int angle=0;angle<360;angle+=3)pqHand21(138,222,angle*3.14159265/180.);
 int previous=dialset[2];bTouch(765,334);assert(bpage==3&&previous!=dialset[2]);
 bShow(U_SLEEP);bTouch(713,2);assert(!audioLevel&&!volumeUntil);
 bShow(U_PARK);bTouch(713,2);assert(!audioLevel&&!volumeUntil);
 puts("UI21_OK");
#else
 puts("UI20_OK");
#endif
 free(art);return 0;
}
