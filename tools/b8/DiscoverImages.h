// Discover Pro MY18 pp. 167–169. The local album is made of Jetta views.
// The album and the drive selector use separate artwork.
enum { DP_PHOTO_LIST, DP_PHOTO_SOURCE, DP_PHOTO_OPTIONS, DP_NAV_OPTIONS, DP_TV_OPTIONS, DP_PHOTO_TIME, DP_ROUTE_OPTIONS };
static int dpSub, dpRotation, dpShrink, dpLoop=1, dpSeconds=5;
static double dpPhotoTime;
static const char *dpShots[]={"Jetta TSI","Jetta TSI · Perfil","Jetta TSI · Traseira","Jetta TSI · Interior"};
enum { DP_SHOTS=sizeof(dpShots)/sizeof(*dpShots) };
static void dpOpen(int id){dpSub=id;bShow(DP_SURFACE);}
static void dpChangeImage(int n){
 dpImage=(n+DP_SHOTS)%DP_SHOTS;
 dpRotation=dpShrink=0;dpPhotoTime=last;
}
static void dpBackdrop(int cx,int horizon,int bottom,int tint){
 // Soft backlight behind the car, with a shallow reflection on the floor.
 grad(0,0,800,horizon,0x020304,0x23272b);
 grad(0,horizon,800,bottom-horizon,0x101114,0);
 for(int y=0;y<bottom;y++){
  int dy=(horizon-y)*(y<horizon?1:3);
  for(int x=0;x<800;x++){
   int dx=x-cx,d=dx*dx+dy*dy*3;
   if(d<180000){
    int fall=(180000-d)/750;
    alpha_px(x,y,tint,fall*fall/(y<horizon?650:1250));
   }
  }
 }
}
static void dpPhoto(void){
 if(dpPlay&&last-dpPhotoTime>=dpSeconds){
  if(!dpLoop&&dpImage==DP_SHOTS-1)dpPlay=0;
  else dpChangeImage(dpImage+1);
 }
 // Always the same picture, and a division for every pixel.
 static uint8_t backdrop[393][800][3];
 static int painted;
 if(painted)memcpy(pixels[0],backdrop,sizeof backdrop);
 else{dpBackdrop(381,280,393,0xb0bbc9);memcpy(backdrop,pixels[0],sizeof backdrop);painted=1;}
 const B8Sprite photo[DP_SHOTS]={dpFront,dpProfile,dpRear,dpCabinFront};
 B8Sprite a=photo[dpImage];
 int w=dpRotation%2?356:dpImage==1?646:580;
 if(dpShrink)w=w*3/4;
 if(!dpRotation&&dpImage<DP_SHOTS-1){
  int base=172+dpCarHeight(a,w)/2;
  dpCar(a,380,base,w);
  dpReflection(380-w/2,380+w/2,base,393-base);
 }else{
  int h=dpCarHeight(a,w);
  dpSpriteAt(a,380-w/2,183-h/2,w,h,dpRotation);
 }
 for(int i=0;i<3;i++){
  int y=17+59*i;
  box(706,y,76,53,0x070809);bBorder(706,y,76,53,0x666769);
  sprite(i==0?dpArtLeftSpin:i==1?dpArtRightSpin:dpArtFit,708,y,0xffffff);
 }
 char count[24];snprintf(count,sizeof count,"%d / %d",dpImage+1,DP_SHOTS);
 dpRight(777,352,count,0,0xd1d1d3);
 box(0,393,800,87,0);box(0,393,800,1,mediaColor());
 const char *names[]={"Fonte","Seleção","Anterior",dpPlay?"Pausar":"Reproduzir","Próxima"};
 for(int i=0;i<5;i++){
  int x=64+i*120;
  vc(x,402,names[i],0,0xffffff);
  if(i==0)dpPhotoIcon(x,452);
  else if(i==1)smallIcon(ui_list,x,453,33,0,0xffffff);
  else if(i==3)mediaIcon(mediaArt+dpPlay*M22_BUTTON,x-29,433,58,39,-1);
  else bArrow(x,452,i==2?-1:1);
  box(x+60,404,1,65,0x505050);
 }
 setupIcon22();
}
static void dpPhotoTap(int x,int y){
 if(y>=393){
  int i=x/120;
  if(i<2){dpPlay=0;dpOpen(i?DP_PHOTO_LIST:DP_PHOTO_SOURCE);return;}
  if(i==2||i==4)dpChangeImage(dpImage+i-3);
  if(i==3){dpPlay=!dpPlay;dpPhotoTime=last;}
  if(x>=665){dpPlay=0;dpOpen(DP_PHOTO_OPTIONS);return;}
 }else if(x>=695&&y<198){
  if(y<135)dpRotation=(dpRotation+(y<74?3:1))%4;
  else dpShrink=!dpShrink;
  dpPlay=0;
 }else dpChangeImage(dpImage+(x<400?-1:1));
 bShow(DP_IMAGES);
}
// Passat MY18. Place the 780 x 342 artwork at 1:1 in the 800 x 480 display.
// Keep the profile tiles and their hit areas in the same coordinate system.
enum { DP_MODE_X=86,DP_MODE_Y=255,DP_MODE_STEP=135,DP_MODE_W=114,DP_MODE_H=126 };
static void dpDriving(void){
 static const B8Sprite scenes[]={dpScene0,dpScene1,dpScene2,dpScene3,dpScene4};
 static const B8Sprite icons[]={dpMode0,dpMode1,dpMode2,dpMode3,dpMode4};
 box(0,0,800,480,0);
 sprite(scenes[profile],10,62,-1);
 vt(26,13,"Perfil de condução",1,0xffffff);
 bBorder(437,6,52,49,0x777777);vc(463,12,"i",1,0xffffff);
 bBorder(504,6,194,49,0x777777);vc(601,16,"Ajustar Individual",0,0xffffff);
 bBorder(713,6,64,49,0x777777);mediaIcon(OEM_CLOSE,726,11,39,39,-1);
 box(10,61,780,1,dpAccent());
 box(10,404,780,1,dpAccent());
 mediaIcon(OEM_GEARS,725,423,58,39,-1);
 if(modeInfo){
  const char *msg[]={"Prioriza a economia de combustível.","Suaviza a resposta do motor.","Equilibra conforto e resposta.","Agiliza a resposta do acelerador.","Permite ajustar cada sistema."};
  for(int y=104;y<211;y++)for(int x=81;x<749;x++)alpha_px(x,y,0,211);
  vc(415,113,modes[profile],1,0xffffff);
  vc(415,161,msg[profile],0,0xffffff);
 }
 for(int i=0;i<5;i++){
  int x=DP_MODE_X+i*DP_MODE_STEP,y=DP_MODE_Y,cx=x+DP_MODE_W/2;
  for(int r=9;r>=1;r--)for(int d=0;d<DP_MODE_W+2*r;d++){
   alpha_px(x-r+d,y-r,0,(10-r)*7);
   alpha_px(x-r+d,y+DP_MODE_H-1+r,0,(10-r)*8);
  }
  for(int r=1;r<=9;r++)for(int d=1-r;d<DP_MODE_H+r-1;d++){
   alpha_px(x-r,y+d,0,(10-r)*8);
   alpha_px(x+DP_MODE_W-1+r,y+d,0,(10-r)*8);
  }
  grad(x,y,DP_MODE_W,DP_MODE_H,0x302e30,0x070709);
  bBorder(x,y,DP_MODE_W,DP_MODE_H,0x5b5959);
  sprite(icons[i],cx-47,y+13,0xffffff);
  vc(cx,y+84,modes[i],0,0xffffff);
  if(i==profile){
   int edge=y+DP_MODE_H-1;
   for(int d=-56;d<=56;d++)for(int j=-9;j<=18;j++)
    alpha_px(cx+d,edge+j,0xffb310,(57-abs(d))*(19-abs(j))*(19-abs(j))/125);
   box(x+1,edge-1,DP_MODE_W-2,2,0xffca32);
  }
 }
}
static void dpDrivingTap(int x,int y){
 if(y<63&&x>=702){bShow(dpStack[4]);return;}
 if(y<63&&x>=498&&x<702){profile=4;bShow(5);return;}
 if(y>=405&&x>=695){bShow(6);return;}
 if(y<63&&x>=425&&x<498)modeInfo=!modeInfo;
 else if(y>=DP_MODE_Y&&y<DP_MODE_Y+DP_MODE_H&&x>=DP_MODE_X){
  int i=(x-DP_MODE_X)/DP_MODE_STEP;
  if(i<5&&(x-DP_MODE_X)%DP_MODE_STEP<DP_MODE_W){profile=i;modeInfo=0;}
 }else if(modeInfo)modeInfo=0;
 bShow(4);
}
