#define VST_B8_PREVIEW
#define main previewOld
#include "../guest_vehicle/preview.c"
#undef main
#include <string.h>
static double last;
static int active=1,radio;
static uint8_t saved[sizeof pixels];
static size_t fsize=sizeof pixels;
#include "Dashboard.h"
static double response_factor(void){
 const double ratio[4]={.72,.88,1.,1.27};
 return profile==4?ratio[individual[0]]:ratio[profile];
}
int main(void){
 FILE*f=fopen("font.raw","rb");assert(f&&fread(font,1,sizeof font,f)==sizeof font);fclose(f);
 art=malloc(B8_BYTES);f=fopen("b8.raw","rb");assert(f&&fread(art,1,B8_BYTES,f)==B8_BYTES);fclose(f);
 assert(fabs(displayPower(73.549875)-100)<.0001);
 bpage=22;bTouch(700,75);assert(bpage==24);
 for(int i=0;i<3;i++)bTouch(644,146+89*i);
 assert(unitMask==7&&displayPower(100)==100&&fabs(displayTorque(98.0665)-10)<.0001&&fabs(displayDistance(1.609344)-1)<.0001);
 bpage=3;dialset[1]=6;bDraw();dialset[1]=0;bpage=24;
 for(int i=0;i<3;i++)bTouch(422,146+89*i);
 assert(unitMask==0);bTouch(50,70);assert(bpage==22);
 for(int i=0;i<=17;i++){if(i==7)continue;bpage=i;profile=i==4?3:i==5?4:2;bDraw();
 char name[64];snprintf(name,64,"preview/%d.ppm",i);
 f=fopen(name,"wb");assert(f);fprintf(f,"P6\n800 480\n255\n");fwrite(pixels,1,sizeof pixels,f);fclose(f);}
 for(int p=0;p<5;p++)for(int i=1;i<=17;i++){bpage=i;profile=p;dialset[2]=p;bDraw();}
 bpage=0;bTouch(302,310);assert(bpage==1);bTouch(90,260);assert(bpage==23);
 for(int k=0;k<6;k++){
    bTouch(115,129+47*k);assert(inspection==k);
    memcpy(saved,pixels,sizeof pixels);unsigned before=alerts12;
    bTouch(509,210);assert(alerts12==(before^(1u<<k)));
    unsigned changes=0;
    for(int y=115;y<340;y++)for(int x=289;x<757;x++){
        int j=3*(y*800+x);
        if(memcmp(saved+j,((uint8_t*)pixels)+j,3))changes++;
    }
    assert(changes>200);bTouch(509,210);assert(alerts12==before);
 }
 bTouch(200,435);assert(bpage==1);bTouch(110,330);assert(bpage==4);
 bTouch(673,153);assert(profile==4);bTouch(601,316);assert(bpage==5);
 bTouch(202,137);assert(individual[0]==3);bTouch(731,451);assert(bpage==6);
 bTouch(345,349);assert(bpage==22);
 for(int i=0;i<6;i++){bTouch(400,72);assert(bpage==22);}
 bTouch(400,72);assert(bpage==8);bTouch(710,146);assert(speed==75);
 bTouch(530,444);assert(bpage==3);int k0=dialset[0];bTouch(130,232);assert(facePQ[0]==1&&dialset[0]==k0);bTouch(39,438);assert(bpage==0);
 bTouch(510,123);assert(bpage==10);bTouch(751,35);assert(bpage==0);
 bTouch(492,320);assert(bpage==11);bTouch(60,428);assert(bpage==0);
 bTouch(707,325);assert(bpage==12);bTouch(60,428);assert(bpage==0);
 bTouch(723,451);assert(bpage==9);bTouch(503,132);assert(bpage==3);
 bTouch(759,79);assert(bpage==15);last=10;bTouch(410,145);last=15;bTouch(520,205);
 assert(lapCounter==1&&lapTimes[0]==5);bTouch(406,143);assert(!lapActive);bTouch(400,208);assert(!lapCounter);
 assert(visualRead("118612"));assert(!visualRead("118712"));assert(!visualRead("aaa"));
 bTouch(59,425);bTouch(712,453);bTouch(100,322);assert(bpage==13);bTouch(548,333);assert(!automatic&&!bstyle);
 bTouch(556,168);assert(brightness==2);bTouch(47,65);assert(bpage==9);
 bTouch(315,319);assert(bpage==22);bTouch(400,143);assert(bpage==14);bTouch(712,215);assert(!splash);bTouch(615,311);assert(bpage==17);
 bTouch(315,240);assert(bpage==14);bTouch(47,65);bTouch(520,333);assert(bpage==16);
 bTouch(394,374);assert(tiles==0);bTouch(59,425);bTouch(95,132);assert(bpage==19);bTouch(735,80);assert(station==948);
 bTouch(512,430);bTouch(81,230);assert(stations[0]==948);bTouch(52,435);
 bTouch(744,447);bTouch(311,302);bTouch(130,140);assert(bpage==18);
 // All pixels of the new climate panel must be independent of the menu behind it.
 memcpy(saved,pixels,sizeof pixels);
 memset(pixels,0x4e,sizeof pixels);bDraw();assert(!memcmp(saved,pixels,sizeof pixels));
 f=fopen("preview/18.ppm","wb");assert(f);fprintf(f,"P6\n800 480\n255\n");fwrite(pixels,1,sizeof pixels,f);fclose(f);
 // HVAC and palette must be independent. Check pixels at the four outlets.
 unsigned jets[4];int vents[]={274,386,422,521};
 for(int i=0;i<4;i++)jets[i]=get(vents[i],168);
 jFan=0;bDraw();for(int i=0;i<4;i++)assert(jets[i]!=get(vents[i],168));
 jFan=3;jTemp[1]=53;bDraw();assert(get(274,168)==jets[0]&&get(521,168)!=jets[3]);
 jTemp[1]=42;bDraw();assert(!memcmp(saved,pixels,sizeof pixels));
 bTouch(58,100);assert(jTemp[1]==43);bTouch(672,249);assert(!jSync&&jTemp[1]==42);
 jTemp[0]=34;bTouch(70,232);bTouch(70,232);assert(jTemp[0]==33);bTouch(70,103);assert(jTemp[0]==34);
 jTemp[1]=52;bTouch(686,103);bTouch(686,103);assert(jTemp[1]==53);bTouch(686,227);assert(jTemp[1]==52);
 bTouch(65,435);bTouch(715,440);bTouch(315,320);bTouch(110,235);assert(bpage==21);bTouch(112,221);bTouch(312,221);bTouch(680,435);assert(bpage==20&&counts[0]==2);
 bTouch(89,435);bTouch(715,446);bTouch(98,326);assert(bpage==13);
 assert(menuTone==-1);bTouch(440,32);assert(choosingTone);
 for(int i=0;i<24;i++){bTouch(52+63*(i%12),280+61*(i/12));assert(menuTone==i);}
 bTouch(150,102);assert(menuTone==-1);bTouch(45,30);assert(!choosingTone);
 for(int i=0;i<10;i++){bTouch(108+i*63,335);assert(manualHue==swatch[i]&&!automatic);}
 bTouch(493,238);assert(automatic);profile=2;updateHue();assert(bstyle==4);profile=0;updateHue();assert(bstyle==0);profile=3;updateHue();assert(bstyle==1);
 bTouch(59,425);
 for(int i=1;i<4;i++){bTouch(721,445);bTouch(308,320);bTouch(611,161);assert(jLang==i%3);for(int page=0;page<=23;page++){if(page==7)continue;bpage=page;bDraw();}bpage=0;}
 for(int i=0;i<5;i++){
   bShow(4);bTouch(105+i*147,135);assert(profile==i);
   if(i)assert(memcmp(saved,pixels,sizeof pixels));memcpy(saved,pixels,sizeof pixels);
 }
 bShow(0);bTouch(730,162);assert(!active);free(art);return 0;}
