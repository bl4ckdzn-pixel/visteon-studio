// Compare the framebuffer produced by the C renderer, without macOS window scaling.
#define main unused_old_main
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
static void capture(const char *name,int target){
 bShow(target);assert(active && bpage==target);
 char path[120];snprintf(path,sizeof path,"preview/%s.ppm",name);
 FILE *f=fopen(path,"wb");assert(f);
 fprintf(f,"P6\n800 480\n255\n");fwrite(pixels,1,sizeof pixels,f);fclose(f);
}
int main(void){
 FILE *f=fopen("font.raw","rb");assert(f&&fread(font,1,sizeof font,f)==sizeof font);fclose(f);
 art=malloc(B8_BYTES);f=fopen("arm.raw","rb");assert(f&&fread(art,1,B8_BYTES,f)==B8_BYTES);fclose(f);
 profile=2;
 capture("setup",22);bTouch(751,71);capture("setup1",22);bTouch(751,71);capture("setup2",22);
 capture("media",U_MEDIA);capture("sound",U_AUDIO);capture("volume",U_VOLUME);capture("balance",U_BALANCE);
 capture("queue",U_QUEUE);capture("phone",U_PHONE);capture("extra",U_EXTRA);capture("prefs",U_PREFS);
 capture("units34",24);capture("about",U_ABOUT);capture("lang",U_LANG);
 capture("app",U_APP);capture("appSet",U_INFO);
 for(int i=0;i<4;i++){char n[20];snprintf(n,sizeof n,"help%d",i);guide=i;capture(n,U_HELP);}
 for(int i=0;i<21;i++){
  char n[20];snprintf(n,sizeof n,"eq%d",i);for(int j=0;j<3;j++)bands[j]=i-10;capture(n,U_AUDIO);
 }
 for(int i=0;i<=100;i++){
   char n[20];snprintf(n,sizeof n,"vol%d",i);audioLevel=i;capture(n,U_VOLUME);
 }
 free(art);
 return 0;
}
