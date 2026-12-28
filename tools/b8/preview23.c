// Small offline regression against the local UI23 display atlas. No devices.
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
#ifndef VST_WEB23
// Check the visible shape, not the transparent padding of the sprite.
static void checkClimateIcon(int cx,int radius,int active){
 int minX=800,maxX=0,minY=480,maxY=0,lit=0;
 for(int y=440;y<477;y++)for(int x=cx-radius;x<=cx+radius;x++){
  unsigned color=get(x,y);
  if((color>>16)<25)continue;
  if((color>>16)>(color&255)+48)lit++;
  if(x<minX)minX=x;if(x>maxX)maxX=x;
  if(y<minY)minY=y;if(y>maxY)maxY=y;
 }
 assert(maxX>minX&&maxY>minY);
 assert(abs(minX+maxX-2*cx)<=1&&abs(minY+maxY-2*457)<=1);
 assert(active?lit>10:lit==0);
}
// Compare each outlet independently once the temperature and fan have
// settled. A change in the status bar must not count as a moving jet.
static void checkAirMotion(void){
 const DpCabin *c=&dpDashboard;
 const DpVent *groups[]={c->glass,c->face,c->feet};
 const int bits[]={DP_GLASS,DP_FACE,DP_FEET},counts[]={4,4,2};
 static uint8_t previous[sizeof pixels];
 int original=dpFlow;
 for(int mask=1;mask<=7;mask++){
  dpFlow=mask;
  dpAirFrame(last+1.+mask*.25,0);
  memcpy(previous,fb,sizeof previous);
  dpAirFrame(last+1.+mask*.25+.13,0);
  for(int g=0;g<3;g++)for(int i=0;i<counts[g];i++){
   const DpVent *v=groups[g]+i;
   int changed=0;
   for(int t=10;t<90;t++){
    int x=v->x+v->dx*t/100,y=v->y+v->dy*t/100;
    int offset=(800*y+x)*3;
    if(memcmp(previous+offset,fb+offset,3))changed++;
    if(!(mask&bits[g]))assert(!memcmp(saved+offset,fb+offset,3));
   }
   if(mask&bits[g])assert(changed>10);
  }
 }
 dpFlow=original;
}
static void readArt(const char *file,void *buf,size_t len){
 FILE *f=fopen(file,"rb");assert(f&&fread(buf,1,len,f)==len&&fgetc(f)==EOF);fclose(f);
}
int main(void){
 readArt("font.raw",font,sizeof font);
 art=malloc(B8_BYTES);assert(art);
 readArt("arm.raw",art,B8_BYTES);readArt("media5532.raw",mediaArt,sizeof mediaArt);
 char reading[20],expected[20];
 for(int n=0;n<=120;n++){
  dpFormatReading(reading,2,n);snprintf(expected,sizeof expected,"%d",n);
  assert(!strcmp(reading,expected));
 }
 dpFormatReading(reading,0,.29);assert(!strcmp(reading,"0.29"));
 dpFormatReading(reading,5,.04);assert(!strcmp(reading,"0.04"));
 profile=2;dpInit();unitMask=1;last=120;firstLaunch=0;
 for(int i=0;i<16;i++)if(dpMenuId[i]>=0){
  bShow(i<8?0:9);bTouch(100+i%4*200,132+(i/4%2)*194);
  assert(bpage==dpMenuId[i]);
 }
 bTouch(565,2);assert(bpage==16);
 bTouch(788,9);assert(bpage==U_HOME_EDIT);bTouch(536,101);assert(bpage==16&&dpSlots[1]==1);
 bTouch(670,311);assert(bpage==1);
 bTouch(752,76);assert(bpage==1&&dpTyres);
 bTouch(48,71);assert(bpage==1&&!dpTyres);
 bTouch(141,342);assert(bpage==1);
 bTouch(458,212);assert(bpage==23);bTouch(54,74);assert(bpage==1);
 assert(dpMessageCount()==0);alerts12=33;assert(dpMessageCount()==2);
 bTouch(141,342);assert(bpage==1);alerts12=0;
 bTouch(41,414);assert(bpage==U_VEHICLE);
 bTouch(125,191);assert(bpage==2);
 bTouch(20,2);assert(bpage==U_COMFORT&&dpPanelReturn==2);
 checkClimateIcon(302,18,0);checkClimateIcon(550,28,0);
 checkClimateIcon(614,22,0);checkClimateIcon(678,22,0);
 bTouch(60,440);bTouch(165,440);bTouch(702,440);
 assert(bpage==U_COMFORT&&dpPanelUntil==last+4.);
 bTouch(396,234);assert(bpage==U_COMFORT&&jFlow==0&&jFan==3);
 bTouch(573,221);assert(bpage==U_COMFORT&&jFlow==0&&jFan==3);
 assert((jAirColor(44)&255)>(jAirColor(44)>>16));
 assert((jAirColor(45)&255)<(jAirColor(45)>>16));
 int original=jTemp[1];
 bTouch(740,132);assert(jTemp[1]==original&&jSync);
 bTouch(540,2);assert(jTemp[1]==original+1&&jTemp[0]==original&&!jSync);
 bTouch(80,2);assert(dpFlow==DP_FEET&&!jAuto);
 bTouch(100,2);assert(dpFlow==(DP_FEET|DP_GLASS));
 bTouch(60,2);assert(dpFlow==7);
 bTouch(80,2);assert(dpFlow==(DP_FACE|DP_GLASS));
 bTouch(60,2);assert(dpFlow==DP_GLASS);
 bTouch(160,2);assert(jAuto&&dpFlow==DP_FACE);
 bTouch(380,2);assert(jSync&&jTemp[1]==original);
 bTouch(60,2);bTouch(80,2);assert(dpFlow==(DP_FACE|DP_FEET));
 bTouch(100,2);
 bTouch(140,2);assert(dpRecirc);
 bTouch(180,2);assert(!jAC&&jFan);
 bTouch(240,2);assert(dpRearUntil==last+600);
 checkClimateIcon(550,28,1);checkClimateIcon(614,22,1);checkClimateIcon(678,22,1);
 bTouch(220,2);assert(!jFan&&!dpRecirc&&dpRearUntil);
 dpAirFrame(last+.1,0);
 static uint8_t strip[800*46*3];
 memcpy(strip,fb+434*2400,sizeof strip);
 dpAirFrame(last+.62,0);assert(memcmp(strip,fb+434*2400,sizeof strip));
 checkClimateIcon(614,22,0);checkClimateIcon(678,22,1);
 assert(!dpClimateTimeout(last+3.999));
 assert(dpClimateTimeout(last+4.)&&bpage==2);
 assert(!dpClimateTimeout(last+599)&&dpRearUntil);
 assert(!dpClimateTimeout(last+600)&&!dpRearUntil);
 bTouch(220,2);bTouch(180,2);
 for(int j=0;j<8;j++)bTouch(330,2);
 assert(jFan==7&&!jAuto&&dpFlow==7);
 static uint8_t cabin[800*3*(434-48)];
 for(int view=0;view<2;view++){
  dpShowPanel(view?18:U_COMFORT);
  const DpCabin *c=&dpDashboard;
  // Both routes use the front photo without stretching or projection.
  assert(dpCabinFront.w==772&&dpCabinFront.h==386);
  if(view)assert(!memcmp(cabin,saved+48*800*3,sizeof cabin));
  else memcpy(cabin,saved+48*800*3,sizeof cabin);
  for(int phase=0;phase<4;phase++){
   dpAirFrame(last+.7+.1*phase,0);
   for(int y=-c->ry;y<=c->ry;y++)for(int x=-c->rx;x<=c->rx;x++){
    if(x*x*c->ry*c->ry+y*y*c->rx*c->rx>=c->rx*c->rx*c->ry*c->ry)continue;
    int off=3*(800*(c->wheelY+y)+c->wheelX+x);
    assert(!memcmp(fb+off,saved+off,3));
   }
  }
 }
 checkAirMotion();
 for(int j=0;j<8;j++)bTouch(275,2);
 assert(jFan==0);dpAirFrame(last+.7,0);
 assert(!memcmp(fb+48*2400,cabin,sizeof cabin));
 bTouch(160,2);assert(jAuto&&jFan==3);
 bTouch(20,2);assert(bpage==U_COMFORT);
 bTouch(255,2);assert(bpage==DP_SEATS&&dpHeat[0]==3&&!dpHeat[1]);
 assert(dpCabinSeats.w==800&&dpCabinSeats.h==342);
 unsigned hotLeft=get(241,230),coldRight=get(558,230);
 for(int i=0;i<3;i++){
  assert(get(290+i*52-52,456)==0xff392f);
  assert(get(510+i*52-52,456)==0x55595f);
 }
 assert(get(400,430)==dpAccent());
 // The bottom strip and the seats are indicators, not touch controls.
 bTouch(200,456);bTouch(600,456);
 assert(bpage==DP_SEATS&&dpHeat[0]==3&&!dpHeat[1]);
 static uint8_t driverOnly[800*3*480];
 memcpy(driverOnly,fb,sizeof driverOnly);
 bTouch(110,215);assert(bpage==DP_SEATS&&dpHeat[0]==3&&!dpHeat[1]);
 bTouch(305,2);bTouch(305,2);assert(dpHeat[0]==3&&dpHeat[1]==2);
 assert(get(562,456)==0xff392f&&get(510,456)==0xff392f&&get(458,456)==0x55595f);
 assert(hotLeft==get(241,230)&&coldRight!=get(558,230));
 int changed=0;
 for(int y=42;y<480;y++){
  int line=y*800*3;
  assert(!memcmp(driverOnly+line,fb+line,400*3));
  if(!memcmp(driverOnly+line+1200,fb+line+1200,400*3))continue;
  assert((y>=137&&y<=323)||y>=432);
  if(y>=432)changed++;
 }
 assert(changed>0);
 assert(!dpClimateTimeout(last+3.9));
 assert(dpClimateTimeout(last+4.1)&&bpage==2);
 for(int k=2;k>=0;k--){bTouch(255,2);assert(dpHeat[0]==k);}
 assert(bpage==DP_SEATS&&hotLeft!=get(241,230)&&coldRight!=get(558,230));
 bTouch(305,2);bTouch(305,2);assert(!dpHeat[0]&&!dpHeat[1]);
 assert(bpage==2&&jFan==3&&!dpClimateTimeout(last+4.1));
 bShow(19);bTouch(305,2);assert(bpage==DP_SEATS&&!dpHeat[0]&&dpHeat[1]==3);
 assert(dpClimateTimeout(last+4.1)&&bpage==19);
 for(int k=0;k<3;k++)bTouch(305,2);
 assert(bpage==19&&!dpHeat[0]&&!dpHeat[1]);
 // Switching from seats to airflow must retain the original page.
 bTouch(255,2);assert(bpage==DP_SEATS);
 last+=3;bTouch(330,2);assert(bpage==18&&dpPanelReturn==19);
 assert(!dpClimateTimeout(last+1.1));
 assert(dpClimateTimeout(last+4.)&&bpage==19);
 for(int k=0;k<3;k++)bTouch(255,2);
 assert(bpage==19&&!dpHeat[0]);
 bTouch(380,2);bTouch(440,2);assert(bpage==0);
 assert(!dpClimateTimeout(last+4.1)&&bpage==0);
 // Calibrated APP touches must not change the adjacent blower setting.
 int fanBeforeApp=jFan;
 for(int key=278;key<=281;key++){
  bTouch(20,2);bTouch(key,2);
  assert(bpage==U_APP&&jFan==fanBeforeApp);
 }
 bTouch(274,2);assert(bpage==18&&jFan==fanBeforeApp-1);
 bTouch(220,2);assert(!jFan);
 dpAirFrame(last+.7,0);
 memcpy(strip,fb+434*2400,sizeof strip);
 bTouch(380,2);dpAirFrame(last+.7,0);
 assert(!jFan&&memcmp(strip,fb+434*2400,sizeof strip));
 bTouch(220,2);bTouch(330,2);assert(jFan==fanBeforeApp);
 assert(dpClimateTimeout(last+4.1)&&bpage==U_APP);
 bShow(1);
 bTouch(74,440);bTouch(131,132);assert(bpage==U_OFFROAD);
 bTouch(74,440);bTouch(131,76);assert(bpage==3&&dialset[0]==0&&dialset[1]==2&&dialset[2]==5);
 bTouch(607,2);assert(dpSportCompact);bTouch(588,2);assert(!dpSportCompact);
 bTouch(606,2);assert(dpSportCompact);bTouch(587,2);assert(!dpSportCompact);
 bTouch(752,73);assert(bpage==15);
 bTouch(443,155);assert(lapActive);bTouch(443,155);assert(!lapActive);
 bTouch(40,72);assert(bpage==3);
 bTouch(139,215);assert(bpage==U_FACES);bTouch(128,158);assert(bpage==3&&facePQ[0]==0);
 bTouch(139,215);bTouch(128,100);assert(bpage==3&&facePQ[0]==3);
 bShow(2);bTouch(71,431);bTouch(151,248);assert(bpage==2);bTouch(744,72);assert(journey==1);
 bTouch(788,9);assert(bpage==DP_UNITS);bTouch(205,164);assert(bpage==2);
 assert(dpTrip(1).km==0&&dpTrip(0).km>0&&dpTrip(2).litres>0);
 bTouch(360,2);assert(bpage==22);
 bTouch(740,2);assert(dpFirst()==0);bTouch(770,447);assert(dpFirst()==10);
 bTouch(770,77);bTouch(151,305);assert(bpage==U_KEYS);bTouch(745,32);assert(bpage==22);
 bTouch(151,373);assert(bpage==24);
 bTouch(327,169);assert(unitMask==0);bTouch(743,31);assert(bpage==22);
 for(unsigned j=0;j<sizeof dpLists/sizeof dpLists[0];j++){
  const DpList *list=dpLists+j;
  if(list->count>6)assert(dpCount(list->page)==list->count);
  bShow(list->page);if(list->count>6)bTouch(769,465);
 }
 bShow(U_MEDIA);bTouch(70,442);assert(mediaPicker);bTouch(280,302);assert(mediaSource==2);
 bTouch(70,442);bTouch(111,314);assert(!mediaSource);
 bShow(U_BT);bTouch(200,235);assert(bpage==U_NAME);
 bTouch(67,158);bTouch(67,211);assert(!strcmp(draft22,"VW BT1Q"));
 bTouch(124,427);bTouch(671,427);assert(bpage==U_BT&&!strcmp(name22,"VW BT1"));
 strcpy(name22,"VW BT");
 bShow(19);
 for(int bank=0;bank<3;bank++){
  assert(band==bank);
  for(int i=0;i<6;i++){
   int pos=bank*6+i,old=stations[pos],tuned=station;
   bTouch(87+126*i,226);assert(station==(old?old:tuned)&&stations[pos]==station);
   stations[pos]=old;
  }
  bTouch(571,355);
 }
 assert(!band);station=947;
 bShow(19);bTouch(324,432);assert(bpage==DP_MANUAL);bTouch(720,269);assert(station==948);
 bTouch(742,22);assert(bpage==19);bTouch(191,430);assert(bpage==DP_STATIONS);
 bTouch(771,450);bTouch(197,439);assert(bpage==19&&station==1079);
 bShow(U_SOURCES);bTouch(768,463);assert(dpFirst()==2);
 bTouch(113,370);assert(bpage==U_MEDIA&&mediaSource==1);
 bShow(9);bTouch(285,143);assert(bpage==DP_IMAGES);
 bTouch(744,92);assert(dpRotation==1);
 bTouch(743,38);assert(dpRotation==0);
 bTouch(747,163);assert(dpShrink);
 bTouch(549,432);assert(dpImage==1&&!dpShrink);
 bTouch(432,441);assert(dpPlay);
 dpPhotoTime=last-6;bDraw();assert(dpImage==2);
 bTouch(412,444);assert(!dpPlay);
 bTouch(549,432);assert(dpImage==3);
 bTouch(549,432);assert(!dpImage);
 bTouch(304,432);assert(dpImage==3);
 bTouch(166,441);assert(dpSub==DP_PHOTO_LIST);
 bTouch(144,230);assert(dpImage==2&&bpage==DP_IMAGES);
 assert(dpCarHeight(dpProfile,DP_REFUEL_WIDTH)==115);
 assert(dpCarHeight(dpProfile,DP_TRIP_WIDTH)==63);
 assert(342-dpCarHeight(dpProfile,DP_REFUEL_WIDTH)>174+35);
 assert(267+DP_REFUEL_WIDTH/2<550);
 assert(dpCarHeight(dpFront,414)<182);
 assert(dpPaint(32)==32&&dpPaint(255)<175);
 for(int v=1;v<256;v++)assert(dpPaint(v)>=dpPaint(v-1));
 bTouch(744,437);assert(bpage==DP_SURFACE);
 bTouch(751,34);assert(bpage==DP_IMAGES);
 bShow(1);bTouch(730,447);assert(bpage==6);
 bTouch(117,96);assert(bpage==4);
 const B8Sprite scenes[]={dpScene0,dpScene1,dpScene2,dpScene3,dpScene4};
 for(int i=0;i<5;i++){
  bTouch(143+i*135,314);assert(bpage==4&&profile==i);
  assert(scenes[i].w==780&&scenes[i].h==342);
  for(int r=10;r<174;r+=38)for(int c=18;c<770;c+=101){
   const uint8_t *p=art+scenes[i].offset+4*(r*780+c);
   assert(p[3]==255&&get(c+10,r+62)==(unsigned)(p[0]<<16|p[1]<<8|p[2]));
  }
 }
 bTouch(210,312);assert(profile==4); // gap between profiles
 bTouch(150,230);assert(profile==4&&bpage==4);
 bTouch(464,32);assert(modeInfo);bTouch(464,32);assert(!modeInfo);
 bTouch(534,354);assert(profile==3);
 bTouch(603,31);assert(bpage==5);
 bTouch(743,32);assert(bpage==4);
 bTouch(748,29);assert(bpage==6);
 bShow(U_SOUND_SETUP);bTouch(170,167);assert(bpage==U_AUDIO);
 bTouch(157,135);assert(bands[0]>0);bTouch(745,29);assert(bpage==U_SOUND_SETUP);
 bTouch(158,238);assert(bpage==U_BALANCE);bTouch(480,312);assert(bands[3]&&bands[4]);
 bTouch(422,435);assert(!bands[3]&&!bands[4]);bTouch(750,30);assert(bpage==U_SOUND_SETUP);
 bShow(11);bTouch(749,437);assert(bpage==DP_SURFACE);
 bTouch(174,97);assert(dpSub==DP_ROUTE_OPTIONS);bTouch(750,25);assert(dpSub==DP_NAV_OPTIONS);
 bTouch(750,25);assert(bpage==11);
 profile=2;dpChangeImage(0);dpSub=DP_PHOTO_LIST;
 // Exercise every allocated Discover page, including nested dialogs.
 // ID 50 is a gap in the shared page table.
 if(getenv("VST_FRAME_SAMPLES")){
  nPages=1;current=0;counts[0]=2;pages[0][0]=0;pages[0][1]=4;
  isNew=1;slot16=0;choice=C_VISIBLE;unitMask=1;dpAudioShortcut=19;
  for(int page=0;page<=DP_UNITS;page++){
   if(page==50)continue;
   bShow(page);
   if(page==3)sportFrame(sportSince+2.7,0);
   char name[44];snprintf(name,sizeof name,"sample-%d.ppm",page);
   FILE *f=fopen(name,"wb");assert(f);fprintf(f,"P6\n800 480\n255\n");
   assert(fwrite(fb,1,sizeof pixels,f)==sizeof pixels);fclose(f);
  }
 }
 free(art);puts("UI23 routes, units, scrolling, widgets, counters and source selection OK");
}
#endif
