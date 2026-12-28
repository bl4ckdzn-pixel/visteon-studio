// UI20 standalone QEMU display. No dependency on the radio process.
#define JETTA_STANDALONE
#include "vehicle.c"
#include <poll.h>
#include "jetta_touch.h"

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
 fprintf(stderr,"JETTA20: starting display\n");
 for(int i=0;i<80&&!initfb();i++)usleep(100000);
 if(!fb||!glyphs||!saved){fprintf(stderr,"JETTA20: no framebuffer %ux%u %ubpp offset=%d/%d\n",v.xres,v.yres,v.bits_per_pixel,v.xoffset,v.yoffset);return 1;}
 if(!bindAssets()){fprintf(stderr,"JETTA20: atlas missing\n");return 1;}
 uint8_t *display=fb;
 fb=calloc(1,fsize);
 if(!fb){fprintf(stderr,"JETTA20: no drawing buffer\n");return 1;}
 bTouch(0,0);
 ioctl(fd,FBIOBLANK,FB_BLANK_UNBLANK);
 memcpy(display,fb,fsize);
 fprintf(stderr,"JETTA20: first frame\n");
 FILE *cal=fopen("/etc/pointercal","r");
 for(int i=0;i<7;i++)if(!cal||fscanf(cal,"%d",&calibration[i])!=1)return 1;
 fclose(cal);
 if(!calibration[6])return 1;
 struct pollfd input={-1,POLLIN,0};
 int attempts=0;
 for(;;){
   if(input.fd<0){
     input.fd=open("/dev/event1",O_RDONLY|O_NONBLOCK);
     if(input.fd>=0)fprintf(stderr,"JETTA20: touch ready\n");
     else if(++attempts==12)fprintf(stderr,"JETTA20: waiting for touchscreen\n");
   }
   int dirty=0;
   if(poll(&input,1,450)>0){
     if(input.revents&(POLLHUP|POLLERR|POLLNVAL)){close(input.fd);input.fd=-1;continue;}
     struct sample32 t;
     while(read(input.fd,&t,sizeof t)==sizeof t)dirty|=touchEvent(t);
   }else{bDraw();dirty=1;}
   if(dirty)memcpy(display,fb,fsize);
 }
}
