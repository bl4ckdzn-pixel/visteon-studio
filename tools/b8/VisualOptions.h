// Guest preferences contain only visual choices. All vehicle values remain virtual.
static const char *colors[]={"Azul","Vermelho","Verde","Laranja","Branco","Turquesa","Roxo","Rosa","Dourado","Azul-claro"};
static int automatic,brightness=8,splash,tiles,manualHue;
static double firstUntil;
static int firstLaunch=1;
static const char*starts[]={"Volkswagen","GTI","R","R-Line","GTE","Alltrack","Gabriel"};

static const int automaticColor[]={0,9,4,1,6};
static void updateHue(void){
 bstyle=automatic&&profile!=4?automaticColor[profile]:manualHue;
 for(int i=0;i<10;i++)accents[i]=fade(0,vivid[i],102+brightness*17);
 if(menuTone>=0&&bpage!=13)accents[bstyle]=fade(0,tones[menuTone],102+brightness*17);
}
static int visualRead(const char*t){
 if(!t || strspn(t,"0123456789")!=6 || t[1]>'1'|| t[3]>'6' || t[4]>'1'|| t[5]>'2')return 0;
 manualHue=t[0]-48;automatic=t[1]-48;brightness=t[2]-48;splash=t[3]-48;carColor=t[4]-48;tiles=t[5]-48;
 updateHue();return 1;
}
static void visualInit(void){
#ifdef __arm__
 char buf[2049];int file=open("/proc/cmdline",O_RDONLY);
 if(file>=0){
  int n=read(file,buf,sizeof(buf)-1);close(file);
  if(n>0){buf[n]=0;char*p=strstr(buf,"vst.mib=");if(p)visualRead(p+8);char *lang=strstr(buf,"vst.lang=");if(lang&&lang[9]>=48&&lang[9]<=50)jLang=lang[9]-48;}
 }
#endif
}
static void visualSave(void){
 updateHue();fprintf(stderr,"VST-B8: VISUAL %d%d%d%d%d%d\n",manualHue,automatic,brightness,splash,carColor,tiles);
}

