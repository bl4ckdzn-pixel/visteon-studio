/* Reuse native callbacks, labels, active states and scroll areas. */
#include "b8frames.h"
static int bCheck(const struct vpoint *p){
 int hits=0;
 for(int i=0;i<32;i++){
  unsigned c=get(p[i].x,p[i].y);
  if((c>>16)>169&&((c>>8)&255)>169&&(c&255)>169)hits++;
 }
 return hits>=30;
}
static int bLight(int x,int y){
 unsigned c=get(x,y);int r=c>>16,g=(c>>8)&255,b=c&255;
 return r>=112 && r<225 && abs(r-g)<=8 && abs(g-b)<=8;
}
// Transform only identified neutral list surfaces. Native icons, flags and toggles stay live.
static int bList(void){
 int n=0;
 for(int y=69;y<=409;y+=68){
  // A continuous panel (e.g. the equalizer) also has bright corners.
  // Require two actual horizontal gaps around each individual list strip.
  if(bLight(32,y-3)||bLight(32,y+63)||bLight(695,y-3)||bLight(695,y+63))continue;
  if(!(bLight(32,y+7)&&bLight(32,y+51)&&bLight(695,y+6)&&bLight(695,y+53)))continue;
  int edge=bLight(768,y+6)&&bLight(768,y+53)?774:703;
  for(int j=0;j<60;j++){
    unsigned shade=fade(0x37393f,0x0a0b0f,j*255/59);
    for(int i=27;i<edge-1;i++){
      unsigned old=get(i,y+j);int r=old>>16,g=(old>>8)&255,b=old&255;
      if(abs(r-b)>45||abs(g-b)>40)continue;
      int amount=140+j*39/59-g;
      px(i,y+j,amount<=3?shade:fade(shade,0xf4f5f6,amount*255/(110+j*39/59)));
    }
  }
  bBorder(26,y,edge-26,60,0x595b62);n++;
 }
 if(n){box(0,62,800,2,0x383b41);shine(120,62,560,180);}
 return n;
}
static void bNative(void){
 static int lastKind=-1;
 int kind=0;
 if(radio){
  kind=1;
  for(int i=0;i<5;i++){
   int x=33+i*150;
   bBorder(x,195,141,168,0x525862);
   shine(x+2,363,137,105);
  }
  shine(0,396,798,165);
 }else if(bCheck(b8_phone_pt)||bCheck(b8_media_pt)){
  int phone=bCheck(b8_phone_pt);
  kind=phone?2:3;
  int x=phone?535:504,y=phone?132:75,w=phone?226:242,h=phone?241:267;
  grad(x,y,w,h,0x24252b,0x07070b);
  bBorder(x,y,w,h,0x4c4d51);
  sprite(b8_tile,x+w/2-94,y+h/2-81,-1);
  sprite(phone?b8_phone:b8_media,x+w/2-39,y+h/2-36,0xf8f8fb);
  shine(x+5,y+h-2,w-10,220);
  if(phone)bBorder(27,312,429,44,fade(0x424449,accents[bstyle],155));
  shine(0,396,798,165);
 }else if(bCheck(b8_app_pt)||bCheck(b8_app_en)){
  kind=4;
  // Keep live 5532 controls, branding and connected-state transitions intact.
  // Replace only the idle screen's original flat background.
  for(int y=41;y<480;y++)for(int x=0;x<800;x++)
    if(get(x,y)==0x0a1018)px(x,y,0x030407);
 }else if(bList())kind=5;
 if(kind&&lastKind!=kind)fprintf(stderr,"VST-B8: NATIVE %d\n",kind);
 lastKind=kind;
}

