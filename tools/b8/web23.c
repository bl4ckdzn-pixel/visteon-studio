// Standalone interactive bench. Only the artwork and the display code are
// shared with QEMU. There is no guest filesystem, radio or Bluetooth bridge.
#define VST_WEB23
#include "preview23.c"

#define EXPORT(name) __attribute__((export_name(name)))
EXPORT("buffer") uint8_t *buffer(int which){
 if(!art)art=malloc(B8_BYTES);
 if(which==4)return volumeArt;
 return which==0?art:which==1?font:which==2?mediaArt:fb;
}
EXPORT("bytes") unsigned bytes(int which){
 if(which==4)return sizeof volumeArt;
 return which==0?B8_BYTES:which==1?sizeof font:which==2?sizeof mediaArt:sizeof pixels;
}
static char personal[21];
EXPORT("preferences") char *preferences(void){return personal;}
EXPORT("start") void start(int clock){
 profile=2;unitMask=1;firstLaunch=0;uiTime=clock;driveSeconds=1296;
 dpInit();
 personal[sizeof personal-1]=0;
 if(*personal)dpPersonalRead(personal);
 bShow(0);
}
EXPORT("welcome") void welcome(void){
 firstUntil=last+2.8;bDraw();
}
EXPORT("state") int displayState(int key){
 switch(key){
 case 1:return mediaPicker;
 case 2:return dpCount(bpage);
 case 3:return dpOpts[4];
 case 4:return dpOpts[1];
 case 5:return dpScroll[bpage];
 case 6:return dpTyres;
 case 7:return band;
 case 8:return journey;
 case 9:case 10:return dpHeat[key-9];
 case 11:return jFan?dpFlow:0;
 case 12:return jFan;
 case 13:return jFan&&jAuto;
 case 14:return jFan&&jAC;
 case 15:return jFan&&dpRecirc;
 case 16:return dpRearUntil>last;
 case 17:return jSync;
 case 18:case 19:return jTemp[key-18];
 case 20:return audioLevel;
 case 21:return volumeUntil>last;
 case 22:return firstUntil>last;
 case 23:case 24:return bands[key-20];
 default:return bpage;
 }
}
EXPORT("press") void press(int x,int y){
 if(firstUntil>last){
  firstUntil=0;bDraw();
  if(y>=5)return;
 }
 if(x>=0&&x<800&&y>=0&&y<480)bTouch(x,y);
}
static int stepPage(double now){
 static double drawn;
 double dt=now-last;last=now;
 if(!paused&&dt>0&&dt<=1){driveSeconds+=dt;fuel+=fuel_rate()*dt/3600;dist+=speed*dt/3600;}
 if(firstUntil>0){
  if(now<firstUntil)return 0;
  bDraw();return 1;
 }
 if(dpClimateTimeout(now))return 1;
 if(bpage==DP_SEATS)return 0;
 if(bpage==3){sportFrame(last,0);return 1;}
 if(dpIsClimate()){
  if((int)(uiTime+last-dt)/60!=(int)(uiTime+last)/60)bDraw();
  else if(jFan||dpAirMoving(last))dpAirFrame(last,0);
  else return 0;
  return 1;
 }
 if(mediaPicker&&last-pickerStart<.35){bDraw();return 1;}
 if(last-drawn<(bpage==U_SCAN||bpage==15?.12:1.0))return 0;
 drawn=last;
 if(bpage==16||bpage==1||bpage==2||bpage==11||bpage==12||bpage==15||bpage==19||
    bpage==U_SLEEP||bpage==U_SCAN||bpage==U_ECO||bpage==DP_IMAGES||bpage==DP_CLOCK){
  bDraw();return 1;
 }
 return 0;
}
EXPORT("step") int step(double now){
 int dirty=stepPage(now);
 if(volumeUntil>0){
  if(now>=volumeUntil){volumeUntil=0;bDraw();}
  else drawVolume21(now);
  return 1;
 }
 return dirty;
}
EXPORT("audio") void progress(int playing,int position,int duration,int number){
 if(duration<0||position<0||position>duration||number<0)return;
 transport=(struct transport22){playing,position,duration,number};
 if(bpage==U_MEDIA||bpage==16||bpage==U_QUEUE)bDraw();
}
