/* Host preview and bounds checks for the exact guest renderer. No VM or device access. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <assert.h>
static int glyphs=1, tab=0, profile=1, speed=65, load=35, paused=0;
static double fuel=1.78,dist=23.4;
static uint8_t font[4*224+4*224*64*64], pixels[480][800][3];
static uint8_t *fb=&pixels[0][0][0];
#ifdef VST_B8_PREVIEW
static double response_factor(void);
#else
static double response_factor(void){return profile==2?1.27:profile==0?.72:1;}
#endif
static double fuel_rate(void){return .8+speed*(.045+load*.0008*response_factor());}
static void tick(void){}
#ifdef VST_IN_PROCESS23
// Inside the radio's own program a stray pixel is clipped. A failed assertion
// there would restart the whole unit. Rows are filled once and then copied.
static inline void px(int x,int y,uint32_t v) {
 if((unsigned)x>=800||(unsigned)y>=480)return;
 uint8_t *p=pixels[y][x]; p[0]=v>>16;p[1]=v>>8;p[2]=v;
}
static inline uint32_t get(int x,int y) {
 if((unsigned)x>=800||(unsigned)y>=480)return 0;
 uint8_t *p=pixels[y][x]; return p[0]<<16|p[1]<<8|p[2];
}
static void box(int x,int y,int w,int h,uint32_t c) {
 if(x<0){w+=x;x=0;} if(y<0){h+=y;y=0;}
 if(w>800-x)w=800-x; if(h>480-y)h=480-y;
 if(w<=0||h<=0)return;
 uint8_t *row=pixels[y][x];
 for(int i=0;i<3*w;i+=3){row[i]=c>>16;row[i+1]=c>>8;row[i+2]=c;}
 for(int i=1;i<h;i++)__builtin_memcpy(row+i*2400,row,3*w);
}
#else
static void px(int x,int y,uint32_t v) {
 assert(x>=0&&x<800&&y>=0&&y<480);
 uint8_t *p=pixels[y][x]; p[0]=v>>16;p[1]=v>>8;p[2]=v;
}
static uint32_t get(int x,int y) {
 assert(x>=0&&x<800&&y>=0&&y<480);
 uint8_t *p=pixels[y][x]; return p[0]<<16|p[1]<<8|p[2];
}
static void box(int x,int y,int w,int h,uint32_t c){for(int i=y;i<y+h;i++)for(int j=x;j<x+w;j++)px(j,i,c);}
#endif
#include "style_render.h"
#include "vehicle_pro.h"
#ifndef VST_IN_PROCESS23
int main(int argc,char **argv) {
 assert(argc==3);
 FILE *f=fopen(argv[1],"rb"); assert(f&&fread(font,1,sizeof(font),f)==sizeof(font)); fclose(f);
 for(int t=0;t<4;t++){
  tab=t;draw_pro();char name[1024];snprintf(name,sizeof(name),"%s/preview-%d.ppm",argv[2],t);
  f=fopen(name,"wb");assert(f);fprintf(f,"P6\n800 480\n255\n");fwrite(fb,1,sizeof(pixels),f);fclose(f);
 }
 for(int t=0;t<4;t++)for(int p=0;p<3;p++)for(int n=0;n<=1;n++){profile=p;tab=t;load=n*100;speed=n*160;draw_pro();}
 return 0;
}
#endif
