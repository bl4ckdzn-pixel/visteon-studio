// Presentation units only. Internal telemetry remains in kW, Nm and km.
static unsigned unitMask;
static int uiTime=50760;
static double displayDistance(double km){return (unitMask&4)?km/1.609344:km;}
static double displayPower(double kw){return (unitMask&1)?kw:kw/.73549875;}
static double displayTorque(double nm){return (unitMask&2)?nm/9.80665:nm;}
static const char *distanceUnit(void){return (unitMask&4)?"mi":"km";}
static const char *speedUnit(void){return (unitMask&4)?"mph":"km/h";}
static const char *powerUnit(void){return (unitMask&1)?"kW":"CV";}
static const char *torqueUnit(void){return (unitMask&2)?"kgfm":"Nm";}
static const char *colors[]={"Azul","Vermelho","Verde","Laranja","Branco","Turquesa","Roxo","Rosa","Dourado","Azul-claro"};
static int automatic,brightness=8,splash,tiles,manualHue;
#ifdef VST_UI23
#include "DiscoverPersonal.h"
#endif
static double firstUntil;
static int firstLaunch=1;
static const char*starts[]={"Volkswagen","GTI","R","R-Line","GTE","Alltrack","Demo 01"};

static const int automaticColor[]={0,9,4,1,6};
static void updateHue(void){
 bstyle=automatic&&profile!=4?automaticColor[profile]:manualHue;
 for(int i=0;i<10;i++)accents[i]=fade(0,vivid[i],102+brightness*17);
 if(menuTone>=0)accents[bstyle]=fade(0,tones[menuTone],102+brightness*17);
#ifdef VST_UI23
 else if(menuTone==-1)accents[bstyle]=0x489bff;   // one blue everywhere, same as dpAccent
#endif
}
static int visualRead(const char*t){
 if(!t || strspn(t,"0123456789")!=6 || t[1]>'1'|| t[3]>'6' || t[4]>'1'|| t[5]>'2')return 0;
 manualHue=t[0]-48;automatic=t[1]-48;brightness=t[2]-48;splash=t[3]-48;carColor=t[4]-48;tiles=t[5]-48;
 updateHue();return 1;
}
// Optional bench input. Only a complete set in FL, FR, RL, RR order qualifies.
static int tirePSI[4],havePSI;
static int readPSI(const char *s){
 int sample[4];
 for(int i=0;i<4;i++){
  size_t n=strspn(s,"0123456789");
  if(!n||n>2)return 0;
  sample[i]=atoi(s);s+=n;
  if(i<3){if(*s!=',')return 0;s++;}
 }
 if(*s && *s!=' ' && *s!='\n')return 0;
 memcpy(tirePSI,sample,sizeof sample);return 1;
}
static void visualInit(void){
#ifdef __arm__
 char buf[2049];int file=open("/proc/cmdline",O_RDONLY);
 if(file>=0){
  int n=read(file,buf,sizeof(buf)-1);close(file);
  if(n>0){buf[n]=0;
   char *psi=strstr(buf," vst.psi=");
   havePSI=psi&&readPSI(psi+9);
   char *clockArg=strstr(buf,"vst.clock=");
   if(clockArg){int raw=atoi(clockArg+10);if(raw>=0&&raw<86400)uiTime=raw;}
   char *units=strstr(buf,"vst.units=");
   if(units&&units[10]>='0'&&units[10]<='7')unitMask=units[10]-'0';
   char *theme=strstr(buf,"vst.theme=");
   if(theme){int t=atoi(theme+10);if(t>=-2&&t<24)menuTone=t;}
   char*p=strstr(buf,"vst.mib=");if(p)visualRead(p+8);
   char *lang=strstr(buf,"vst.lang=");if(lang&&lang[9]>=48&&lang[9]<=50)jLang=lang[9]-48;
#ifdef VST_UI23
   char *personal=strstr(buf,"vst.personal=");
   if(personal){
    personal+=sizeof("vst.personal=")-1;
    personal[strcspn(personal," \r\n")]=0;
    dpPersonalRead(personal);
   }
#endif
  }
 }
#endif
}
static void visualSave(void){
 updateHue();fprintf(stderr,"VST-B8: THEME %d\n",menuTone);fprintf(stderr,"VST-B8: VISUAL %d%d%d%d%d%d\n",manualHue,automatic,brightness,splash,carColor,tiles);
}

