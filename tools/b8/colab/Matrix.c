/* Headless Linux replay of Visteon Studio's ARM menu renderer.
 * Same C and RGBA atlas, controlled inputs. Runs entirely offline. */
#include "tools/b8/preview.c"
static uint64_t fingerprint(void) {
 uint64_t hash=1469598103934665603ULL;
 for (size_t i=0;i<sizeof pixels;i+=41) {hash^=fb[i];hash*=1099511628211ULL;}
 return hash;
}
static void save(const char *name){
 char path[110];snprintf(path,sizeof path,"frames/%s.ppm",name);
 FILE *p=fopen(path,"wb");assert(p);
 fprintf(p,"P6\n800 480\n255\n");
 assert(fwrite(pixels,1,sizeof pixels,p)==sizeof pixels);
 fclose(p);
}
static void loadAtlas(void){
 FILE*f=fopen("font.raw","rb");assert(f&&fread(font,1,sizeof font,f)==sizeof font);fclose(f);
 art=malloc(B8_BYTES);f=fopen("b8.raw","rb");assert(f&&fread(art,1,B8_BYTES,f)==B8_BYTES);fclose(f);
}
static void checkInputs(void){
 bpage=0;active=1;firstLaunch=0;profile=2;last=0;dist=2.8;fuel=.22;manualHue=0;automatic=0;brightness=8;
 assert(response_factor()==1.0); profile=3; assert(response_factor()==1.27);
 profile=4;individual[0]=1;assert(response_factor()==.88); individual[0]=2;profile=2;
 bDraw();save("01-menu");bTouch(310,305);assert(bpage==1);save("02-veiculo");
 bTouch(120,327);assert(bpage==4);bTouch(546,155);assert(profile==3);save("03-sport");
 bTouch(619,329);assert(bpage==5);save("04-individual");
 bTouch(372,439);assert(bpage==2);save("05-viagem");
 bTouch(564,439);assert(bpage==3);save("06-desempenho");
 bTouch(145,172);assert(dialset[0]==1);save("07-oleo");
 bTouch(756,69);assert(bpage==15);bTouch(421,123);assert(lapActive);last=57.84;
 bTouch(493,201);last=115.24;bTouch(493,201);last=118.31;bDraw();
 assert(lapCounter==2&&lapBest>57.39&&lapBest<57.41);save("08-cronometro");
 bTouch(398,140);assert(!lapActive);double t=elapsed();last=120;assert(elapsed()==t);
 bTouch(405,203);assert(lapCounter==0 && elapsed()==0);
 bTouch(66,434);bTouch(741,449);assert(bpage==9);save("09-menu-2");
 bTouch(121,320);assert(bpage==13);save("10-cores");
 bTouch(602,332);assert(manualHue==6&&!automatic);save("11-violeta");
 bTouch(494,244);assert(automatic&&profile==4&&bstyle==6);
 bTouch(45,76);bTouch(704,131);assert(bpage==4);bTouch(546,155);assert(profile==3&&bstyle==1);
 bTouch(66,434);bTouch(741,449);bTouch(121,320);assert(bpage==13);save("12-auto-sport");
 bTouch(45,76);assert(bpage==9);bTouch(260,312);assert(bpage==14);
 bTouch(723,225);save("13-gtiselecao");bTouch(604,312);assert(bpage==17);save("14-gti");bTouch(320,241);
 bTouch(488,210);bTouch(488,210);assert(splash==6);bTouch(590,302);save("15-gabriel");bTouch(232,212);
 bTouch(47,65);bTouch(520,299);assert(bpage==16);save("16-home");
 bTouch(426,375);assert(tiles==1);save("17-home2");
 bTouch(706,435);assert(bpage==6);save("18-ajustes");bTouch(280,340);assert(bpage==8);save("19-simulador");
 for(int i=0;i<=6;i++){splash=i;bpage=17;bDraw();char name[30];snprintf(name,sizeof name,"20-inicio-%d",i);save(name);}
 for(int i=0;i<10;i++){manualHue=i;automatic=0;bpage=13;bDraw();char name[30];snprintf(name,sizeof name,"21-cor-%d",i);save(name);}
}
int main(int argc,char**argv){
 loadAtlas();
 if(argc==1)checkInputs();
 else{
   int batch=atoi(argv[1]);assert(batch>=0&&batch<10);
   manualHue=batch;last=53;
   for(int p=0;p<=17;p++)if(p!=7){
     for(int m=0;m<5;m++)for(int param=0;param<3;param++){
      profile=m;speed=param*80;load=param*50;automatic=0;brightness=param*4;tiles=param;
      splash=(m+param+batch)%7;carColor=param%2;bpage=p;
      for(int d=0;d<3;d++)dialset[d]=(d+m+param+batch)%6;
      bDraw();uint64_t a=fingerprint();bDraw();assert(a==fingerprint());
      printf("%d,%d,%d,%d,%016llx\n",batch,p,m,param,(unsigned long long)a);
     }
   }
 }
 free(art);return 0;
}

