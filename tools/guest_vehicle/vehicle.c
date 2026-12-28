/* Original laboratory menu, executes as ARM code in the real guest HMI.
 * Activates on the 5532 radio when its visual signature matches. No CAN writes.
 * QEMU-only: Linux framebuffer and tslib. No modification to OEM HMI ELF.
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <linux/fb.h>
#include <math.h>
typedef struct {int x,y;unsigned pressure;struct timeval tv;} TS;
static int is_hmi=-1, fd=-1, active=0, radio=0, held=0, consume=0, tab=0, profile=1;
static int speed=65,load=35,paused=0;
static double dist, fuel, last=0;
#ifdef VST_PRO_VEHICLE
#define FONT_BYTES (4*224+4*224*64*64)
#else
#define FONT_BYTES (384*192)
#endif
static uint8_t *fb, *font, *saved;
static struct fb_var_screeninfo v;
static struct fb_fix_screeninfo fix;
static size_t fsize;
static int glyphs;
static const int pts[][2]={{300,408},{240,408},{224,408},{182,408},{88,408},{48,408},{322,446},{302,446},{206,442},{184,442},{80,448},{50,444},{68,444},{146,408},{312,446},{296,414},{218,414},{200,414}};
static int enabled(void) {
 if(is_hmi<0){char path[256];ssize_t n=readlink("/proc/self/exe",path,sizeof(path)-1);is_hmi=0;if(n>0){path[n]=0;char *b=strrchr(path,'/');is_hmi=b&&!strcmp(b,"/hmi");} if(is_hmi)fprintf(stderr,"VST-GUEST: ARM library loaded in HMI\n");}
 return is_hmi;
}
static int initfb(void) {
 if(fb)return glyphs&&saved;
 fd=open("/dev/fb0",O_RDWR);
 if(fd<0)return 0;
 if(ioctl(fd,FBIOGET_VSCREENINFO,&v)||ioctl(fd,FBIOGET_FSCREENINFO,&fix)||v.xres!=800||v.yres!=480||(v.bits_per_pixel!=16&&v.bits_per_pixel!=32)||v.xoffset||v.yoffset){close(fd);fd=-1;return 0;}
 fsize=(size_t)fix.line_length*480;if(fsize>fix.smem_len){close(fd);fd=-1;return 0;}
 void *p=mmap(0,fsize,PROT_READ|PROT_WRITE,MAP_SHARED,fd,0);if(p==MAP_FAILED){close(fd);fd=-1;return 0;}fb=p;saved=malloc(fsize);
 int f=open("/opt/vstudio/font.raw",O_RDONLY);
 if(f>=0){
  if(lseek(f,0,SEEK_END)==(off_t)FONT_BYTES){
   void *atlas=mmap(NULL,FONT_BYTES,PROT_READ,MAP_PRIVATE,f,0);
   if(atlas!=MAP_FAILED){font=atlas;glyphs=1;}
  }
  close(f);
 }
 fprintf(stderr,"VST-GUEST: framebuffer %u bpp, font=%d\n",v.bits_per_pixel,glyphs);
 return glyphs&&saved;
}
static uint32_t packed(uint32_t c){return (((c>>16)&255)>>(8-v.red.length))<<v.red.offset|(((c>>8)&255)>>(8-v.green.length))<<v.green.offset|((c&255)>>(8-v.blue.length))<<v.blue.offset;}
static void px(int x,int y,uint32_t c){if(x<0||x>=800||y<0||y>=480)return;uint8_t *p=fb+y*fix.line_length+x*(v.bits_per_pixel/8);uint32_t q=packed(c);if(v.bits_per_pixel==16)*(uint16_t*)p=q;else *(uint32_t*)p=q;}
static uint32_t get(int x,int y){uint8_t *p=fb+y*fix.line_length+x*(v.bits_per_pixel/8);uint32_t q=v.bits_per_pixel==16?*(uint16_t*)p:*(uint32_t*)p;uint32_t r=(q>>v.red.offset)&((1u<<v.red.length)-1),g=(q>>v.green.offset)&((1u<<v.green.length)-1),b=(q>>v.blue.offset)&((1u<<v.blue.length)-1);return (r*255/((1u<<v.red.length)-1))<<16|(g*255/((1u<<v.green.length)-1))<<8|(b*255/((1u<<v.blue.length)-1));}
static void box(int x,int y,int w,int h,uint32_t c){for(int i=y;i<y+h;i++)for(int j=x;j<x+w;j++)px(j,i,c);}
#ifdef VST_NATIVE_STYLE
#include "style_render.h"
#endif
static void text(int x,int y,const char*s,int scale,uint32_t c){if(!glyphs)return;for(;*s;s++,x+=14*scale){int n=(unsigned char)*s-32;if(n<0||n>=96)continue;int cx=(n%16)*24,cy=(n/16)*32;for(int i=0;i<32;i++)for(int j=0;j<18;j++)if(font[(cy+i)*384+cx+j]>120)for(int a=0;a<scale;a++)for(int b=0;b<scale;b++)px(x+j*scale+b,y+i*scale+a,c);}}
static void button(int x,int y,int w,int h,const char*s,int sel){box(x,y,w,h,sel?0x23445e:0x192735);box(x,y+h-3,w,3,sel?0x67b5de:0x3c4d5c);text(x+8,y+(h-32)/2,s,1,0xe1edf4);}
static void gauge(int x,int y,const char*title,double val,double max,const char*unit){char b[32];box(x,y,244,208,0x15222f);text(x+12,y+8,title,1,0xa4b6c4);
 for(int a=135;a<=405;a++){double k=a*3.14159265/180;uint32_t c=(a-135)<=270*val/max?0x67b5de:0x344656;for(int r=59;r<=66;r++)px(x+122+(int)(r*cos(k)),y+105+(int)(r*sin(k)),c);}
 snprintf(b,sizeof(b),max<5?"%.2f":"%.0f",val);text(x+122-(int)strlen(b)*14,y+76,b,2,0xf1f6fa);text(x+122-(int)strlen(unit)*7,y+142,unit,1,0x90a9b9);
}
#ifdef VST_B8
static double response_factor(void);
#else
static double response_factor(void){return profile==2?1.27:profile==0?.72:1;}
#endif
static double fuel_rate(void){return .8+speed*(.045+load*.0008*response_factor());}
/* The 5532 ARM guest uses a 32-bit libc. Do not pass the compiler's
 * host/time64 timeval layout across this ABI. Count monotonic time only. */
#include <time.h>
#if defined(__arm__) && defined(__linux__) && !defined(JETTA_STANDALONE)
#include <sys/syscall.h>
#endif
static double trip_now(void){
#if defined(__arm__) && defined(__linux__) && !defined(JETTA_STANDALONE)
 struct {int32_t sec,nsec;} raw={0,0};
 if(syscall(SYS_clock_gettime, CLOCK_MONOTONIC, &raw)) return 0;
 return raw.sec + raw.nsec / 1e9;
#else
 struct timespec ts={0};
 if(clock_gettime(CLOCK_MONOTONIC,&ts))return 0;
 return ts.tv_sec+ts.tv_nsec/1e9;
#endif
}
#ifdef VST_PQ_DIALS
static double driveSeconds=168;
#endif
static void tick(void){
 double now=trip_now(),t=last?now-last:0;last=now;
 if(!(t>0 && t<60)||paused)return;
#ifdef VST_PQ_DIALS
 driveSeconds+=t;
#endif
 dist+=speed*t/3600;fuel+=fuel_rate()*t/3600;
}
#ifdef VST_PRO_VEHICLE
#include "vehicle_pro.h"
#ifdef VST_B8
#include "../b8/Dashboard.h"
#include "../b8/Native.h"
static int bindAssets(void){
 if(art)return 1;
 int f=open("/opt/vstudio/b8.raw",O_RDONLY);if(f<0)return 0;
 void *p=MAP_FAILED;
 if(lseek(f,0,SEEK_END)==B8_BYTES)p=mmap(NULL,B8_BYTES,PROT_READ,MAP_PRIVATE,f,0);
 close(f); if(p==MAP_FAILED)return 0; art=p; profile=2;
#ifdef VST_PQ_DIALS
 dist=2.8;fuel=.22;
#endif
 fprintf(stderr,"VST-B8: READY\n");return 1;
}
static double response_factor(void){
 const double ratio[4]={.72,.88,1.,1.27};
 return profile==4?ratio[individual[0]]:ratio[profile];
}
static void draw(void){bDraw();}
#else
static void draw(void){draw_pro();}
#endif
#else
static void draw(void){
 if(!fb||!glyphs)return;
 tick();
 box(0,0,800,480,0x0e1823);box(0,0,800,58,0x172635);text(20,12,"VEICULO",1,0xf4f6f8);text(456,12,"LAB - SIMULADO",1,0x77bee3);button(692,7,96,42,"VOLTAR",0);
 const char *tabs[]={"ESPORTE","CONSUMO","PERFIS","INFO"};for(int i=0;i<4;i++)button(12+i*196,70,187,48,tabs[i],tab==i);
 double response=profile==2?1.27:profile==0?.72:1;
 double boost=load*.0165*response+speed/360.;double rpm=800+speed*(14+4*response)+load*25*response;double oil=86+load*.23*response;
 char b[64];
 if(tab==0){gauge(12,130,"PRESSAO TURBO",boost,2.5,"bar demo");gauge(278,130,"TEMP. OLEO",oil,140,"C");gauge(544,130,"ROTACAO",rpm,7000,"rpm");
 snprintf(b,sizeof(b),"VELOCIDADE %d km/h",speed);text(15,348,b,1,0xe5eff5);button(310,345,80,44,"-10",0);button(400,345,80,44,"+10",0);
 snprintf(b,sizeof(b),"CARGA %d%%",load);text(15,407,b,1,0xe5eff5);button(310,405,80,44,"-10",0);button(400,405,80,44,"+10",0);button(610,405,177,44,paused?"RETOMAR":"PAUSAR",paused);}
 else if(tab==1){gauge(12,130,"MEDIA L/100KM",dist>.001?fuel/dist*100:0,30,"L/100km");box(278,130,510,208,0x15222f);snprintf(b,sizeof(b),"DISTANCIA %.2f km",dist);text(292,150,b,1,0xf1f6fa);snprintf(b,sizeof(b),"COMBUSTIVEL %.3f L",fuel);text(292,208,b,1,0xf1f6fa);snprintf(b,sizeof(b),"MEDIA %.1f km/L",fuel>0?dist/fuel:0);text(292,266,b,1,0xf1f6fa);button(12,380,220,55,"ZERAR VIAGEM",0);}
 else if(tab==2){const char *n[]={"ECO","NORMAL","ESPORTE"};for(int i=0;i<3;i++){button(12,132+i*89,776,78,n[i],i==profile);text(245,151+i*89,i==0?"ECONOMIA VIRTUAL":i==1?"EQUILIBRIO":"RESPOSTA VIRTUAL",1,0xc8d6df);}text(15,410,"Nao altera motor ou cambio.",1,0x8faabf);}
 else {box(12,132,776,210,0x15222f);text(25,152,"JETTA | 187C | 5532",1,0xf1f6fa);text(25,208,"FONTE: LABORATORIO LOCAL",1,0x77bee3);text(25,264,"SEM DADOS REAIS DO VEICULO",1,0xe1edf4);text(15,392,"ARM / LINUX / QEMU",1,0x8faabf);}
}
#endif
#ifndef JETTA_STANDALONE
static void badge(void){
#ifdef VST_PRO_VEHICLE
#ifdef VST_B8
 vbut(447,415,146,51,"MENU",1);
#else
 vbut(447,415,146,51,"Veículo",1);
#endif
#else
 button(447,415,146,51,"VEICULO",1);
#endif
}
static int detect(void){
#ifdef VST_PRO_VEHICLE
 if(sig(radio_invariant,1)>=30)return 1;
#endif
 int n=0;for(unsigned i=0;i<sizeof(pts)/sizeof(pts[0]);i++){uint32_t c=get(pts[i][0],pts[i][1]);if(((c>>16)&255)>210&&((c>>8)&255)>210&&(c&255)>210)n++;}return n>=14;}
static void pressed(int x,int y){
#ifdef VST_B8
 bTouch(x,y);return;
#endif
 fprintf(stderr,"VST-GUEST: touch %d,%d tab=%d\n",x,y,tab);
 if(!active){memcpy(saved,fb,fsize);active=1;radio=0;last=0;draw();fprintf(stderr,"VST-GUEST: native menu OPEN\n");return;}
 tick();
 if(x>=692&&y<60){active=0;memcpy(fb,saved,fsize);fprintf(stderr,"VST-GUEST: native menu CLOSE\n");return;}
 if(y>=68&&y<118&&x>=12&&x<796&&(x-12)%196<187){tab=(x-12)/196;}
 else if(tab==0){if(y>345&&y<389){if(x>=310&&x<390)speed-=10;if(x>=400&&x<480)speed+=10;}if(y>=405&&y<450){if(x>=310&&x<390)load-=10;if(x>=400&&x<480)load+=10;if(x>610)paused=!paused;}if(speed<0)speed=0;if(speed>160)speed=160;if(load<0)load=0;if(load>100)load=100;}
 else if(tab==1&&y>=380&&y<435&&x>=12&&x<232){dist=0;fuel=0;fprintf(stderr,"VST-GUEST: trip reset\n");}
 else if(tab==2&&x>=12&&x<788&&y>=132&&y<399&&(y-132)%89<78){int i=(y-132)/89;if(i>=0&&i<=2)profile=i;}
 fprintf(stderr,"VST-GUEST: state tab=%d profile=%d speed=%d load=%d paused=%d\n",tab,profile,speed,load,paused);
 draw();
}
int eglSwapBuffers(void*d,void*s){static int(*real)(void*,void*);if(!real)real=dlsym(RTLD_NEXT,"eglSwapBuffers");int ret=real?real(d,s):1;if(!enabled()||!initfb())return ret;

#ifdef VST_B8
 if(!bindAssets())return ret;
#endif
 if(active)draw();else{radio=detect();if(radio)badge();
#if defined(VST_B8) && defined(VST_PQ_DIALS)
 // Open once on the first recognised radio frame, never over system prompts.
 if(radio&&firstLaunch){bTouch(512,443);return ret;}
#endif
#ifdef VST_NATIVE_STYLE
#ifndef VST_PQ_DIALS
 native_style();
#endif
#ifdef VST_B8
 bNative();
#endif
#endif
 }return ret;}
int ts_read(void*dev,TS*sample,int count){static int(*real)(void*,TS*,int);if(!real)real=dlsym(RTLD_NEXT,"ts_read");if(!real)return -1;int n=real(dev,sample,count);if(!enabled()||!fb||n<=0)return n;int out=0;for(int i=0;i<n;i++){TS t=sample[i];if(t.pressure&&!held){held=1;consume=active||(radio&&t.x>=447&&t.x<593&&t.y>=415&&t.y<466);if(consume)pressed(t.x,t.y);}
 if(!consume)sample[out++]=t;
 if(!t.pressure){held=0;consume=0;}
 }return out;}

#endif // !JETTA_STANDALONE
