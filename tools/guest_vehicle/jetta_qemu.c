// UI21 standalone QEMU display. No dependency on the radio process.
#define JETTA_STANDALONE
#include "vehicle.c"
#include <poll.h>
#include "jetta_touch.h"

#ifdef VST_UI22
#include <termios.h>
#ifdef VST_UI23
#define DISPLAY_NAME "JETTA23"
#else
#define DISPLAY_NAME "JETTA22"
#endif
#elif defined(VST_UI21)
#define DISPLAY_NAME "JETTA21"
#else
#define DISPLAY_NAME "JETTA20"
#endif
static int calibration[7];
static int touchEvent(struct sample32 e){
 static struct JettaTouch touch;
 if(!jettaPress(&touch,e))return 0;
 int mx=touch.x,my=touch.y;
 int *a=calibration;
 int x=(mx*a[0]+my*a[1]+a[2])/a[6],y=(mx*a[3]+my*a[4]+a[5])/a[6];
 bTouch(x,y);
 return 1;
}
int main(void){
 setbuf(stderr,NULL);
 fprintf(stderr,DISPLAY_NAME ": starting display\n");
 for(int i=0;i<80&&!initfb();i++)usleep(100000);
 if(!fb||!glyphs||!saved){fprintf(stderr,DISPLAY_NAME ": no framebuffer %ux%u %ubpp offset=%d/%d\n",v.xres,v.yres,v.bits_per_pixel,v.xoffset,v.yoffset);return 1;}
 if(!bindAssets()){fprintf(stderr,DISPLAY_NAME ": atlas missing\n");return 1;}
#ifdef VST_UI21
 FILE *art5532=fopen("/opt/vstudio/volume5532.raw","rb");
 if(!art5532||fread(volumeArt,1,V21_BYTES,art5532)!=V21_BYTES||fgetc(art5532)!=EOF){
   fprintf(stderr,DISPLAY_NAME ": volume assets missing or incorrect size\n");return 1;
 }
 fclose(art5532);
#endif
#ifdef VST_UI22
 FILE *skin=fopen("/opt/vstudio/media5532.raw","rb");
 if(!skin||fread(mediaArt,1,sizeof mediaArt,skin)!=sizeof mediaArt||fgetc(skin)!=EOF){
   fprintf(stderr,DISPLAY_NAME ": media assets missing or incorrect size\n");return 1;
 }
 fclose(skin);
 // Read numeric playback feedback exclusively in the standalone display.
 int feedback=open("/dev/console",O_RDONLY|O_NONBLOCK|O_NOCTTY);
 struct termios attr;
 if(feedback>=0&&tcgetattr(feedback,&attr)==0){
   attr.c_lflag&=~(ECHO|ECHONL);attr.c_lflag|=ICANON;
   tcsetattr(feedback,TCSANOW,&attr);
 }
#endif
 uint8_t *display=fb;
 fb=calloc(1,fsize);
 if(!fb){fprintf(stderr,DISPLAY_NAME ": no drawing buffer\n");return 1;}
 bTouch(0,0);
 ioctl(fd,FBIOBLANK,FB_BLANK_UNBLANK);
 memcpy(display,fb,fsize);
 fprintf(stderr,DISPLAY_NAME ": first frame\n");
 FILE *cal=fopen("/etc/pointercal","r");
 for(int i=0;i<7;i++)if(!cal||fscanf(cal,"%d",&calibration[i])!=1)return 1;
 fclose(cal);
 if(!calibration[6])return 1;
 struct pollfd input={-1,POLLIN,0};
 int attempts=0;
 for(;;){
   if(input.fd<0){
     input.fd=open("/dev/event1",O_RDONLY|O_NONBLOCK);
     if(input.fd>=0)fprintf(stderr,DISPLAY_NAME ": touch ready\n");
     else if(++attempts==12)fprintf(stderr,DISPLAY_NAME ": waiting for touchscreen\n");
   }
   int dirty=0;
   int wait=450;
#ifdef VST_UI21
   double now=trip_now();
   if(bpage==3&&!paused)wait=(int)fmax(1.,40.-(now-sportSampleAt)*1000.);
#ifdef VST_UI23
   if(dpClimateTimeout(now)){memcpy(display,fb,fsize);continue;}
   if(bpage==DP_SEATS)wait=100;
   if(dpIsClimate()&&(jFan||dpAirMoving(now)))wait=64;
#endif
   if(volumeUntil>0){
     wait=(int)fmin(wait,now<volumeAt+volumeMove?20:fmax(1.,1000.*(volumeUntil-now)));
   }
#endif
#ifdef VST_UI22
   if(bpage==U_SCAN&&deviceMode==0&&!deviceResults22)wait=105;
   if(bpage==U_MEDIA){
     if(mediaPicker && last-pickerStart<pickerMove)wait=22;
     else if(transport.playing)wait=100;
   }
   struct pollfd watch[]={input,{feedback,POLLIN,0}};
   int events=poll(watch,2,wait);
   if(events>0 && watch[1].revents){
     // Coalesce queued UART samples. Only paint the latest complete record.
     for(int i=0;i<32;i++){
       char line[64];int n=read(feedback,line,sizeof line);
       if(n<0)break;
       if(!n){close(feedback);feedback=-1;break;}
       if(line[n-1]=='\n' && mediaRecord(line,n-1))dirty=1;
     }
     if(dirty&&(bpage==U_MEDIA||bpage==16))bDraw();
   }
   input.revents=watch[0].revents;
   if(events>0&&!input.revents){
     if(dirty)memcpy(display,fb,fsize);
     continue;
   }
   if(events>0){
#else
   if(poll(&input,1,wait)>0){
#endif
     if(input.revents&(POLLHUP|POLLERR|POLLNVAL)){close(input.fd);input.fd=-1;continue;}
     struct sample32 t;
     while(read(input.fd,&t,sizeof t)==sizeof t)dirty|=touchEvent(t);
#ifdef VST_UI21
#ifdef VST_UI23
   }else if(dpIsClimate()){
     double stamp=trip_now();
     if(stamp>=volumeUntil)volumeUntil=0;
     if((int)stamp/60!=(int)last/60)bDraw();
     else{
       tick();dpAirFrame(stamp,0);
       if(volumeUntil>0)drawVolume21(stamp);
     }
     memcpy(display,fb,fsize);
     continue;
#endif
   }else if(bpage==3&&!paused&&(!volumeUntil||trip_now()<volumeUntil)){
     double sample=trip_now();
     if((int)sample/60!=(int)last/60)bDraw();
     else{
       sportFrame(sample,0);
       if(volumeUntil>0)drawVolume21(sample);
     }
     memcpy(display,fb,393*fix.line_length);
     continue;
#ifdef VST_UI22
   }else if(bpage==U_MEDIA&&mediaPicker&&last-pickerStart<pickerMove){
     bDraw();dirty=1;
#endif
   }else if(volumeUntil>0&&trip_now()<volumeUntil){
     // Redraw just the pop-up while moving. Never block touch on animation.
     drawVolume21(trip_now());
     memcpy(display,fb,volumeHeight()*fix.line_length);
     continue;
#endif
   }else{
#ifdef VST_UI21
     volumeUntil=0;
#endif
     bDraw();dirty=1;
   }
   if(dirty)memcpy(display,fb,fsize);
 }
}
