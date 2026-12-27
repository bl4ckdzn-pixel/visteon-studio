#include "style_data.h"
static int sig(const struct vpoint *p,int bright) {
 int n=0; for(int i=0;i<32;i++){uint32_t c=get(p[i].x,p[i].y);int r=c>>16,g=(c>>8)&255,b=c&255;
  if(bright?(r>195&&g>195&&b>195):(r<110&&g<110&&b<110))n++;
 }return n;
}
static void alpha_px(int x,int y,uint32_t fg,unsigned a){
 if(!a)return;uint32_t bg=get(x,y);unsigned r=((fg>>16)*a+(bg>>16)*(255-a))/255,g=(((fg>>8)&255)*a+((bg>>8)&255)*(255-a))/255,b=((fg&255)*a+(bg&255)*(255-a))/255;px(x,y,r<<16|g<<8|b);
}
static void icon32(const unsigned char *ico,int x,int y,uint32_t c){for(int j=0;j<32;j++)for(int i=0;i<32;i++)alpha_px(x+i,y+j,c,ico[j*32+i]);}
static void native_style(void) {
 static int last=-2;int selected=-1,score=0,runner=0;
 for(int i=0;i<(int)(sizeof(styles)/sizeof(styles[0]));i++){int s=sig(styles[i].head,1);if(s>score){runner=score;score=s;selected=i;}else if(s>runner)runner=s;}
 if(score>=30&&score-runner>=4){
  const struct vst_page *p=&styles[selected];
  // New semantic badge in otherwise empty native header; leave back button intact.
  if(selected!=15){box(639,9,47,42,0x243846);box(639,9,2,42,0x6c9aad);icon32(p->ico,646,14,0xcbdce6);}
  for(int i=0;i<3;i++){
   const struct vst_row *r=&p->rows[i];if(!r->sig||sig(r->sig,0)<29)continue;
   // Only add on verified light blank surface, no input interception.
   uint32_t bg=get(659,r->y);
   if((bg>>16)>135&&((bg>>8)&255)>135&&(bg&255)>135){icon32(r->ico,643,r->y-16,0x405968);}
  }
  if(last!=selected)fprintf(stderr,"VST-STYLE: native settings page %d matched %d/32\n",selected,score);
  last=selected;return;
 }
 if(sig(app_head,1)>=30){
  // Inactive App-Connect platforms: add custom thin card borders around their
  // genuine grey logos, without changing branding or conveying connected state.
  for(int i=0;i<3;i++){int x=61+i*226,y=297,w=220,h=66;
   box(x,y,w,1,0x435461);box(x,y+h,w,1,0x435461);box(x,y,1,h,0x435461);box(x+w-1,y,1,h,0x435461);}
  if(last!=7)fprintf(stderr,"VST-STYLE: native App-Connect cards\n");last=7;return;
 }
 last=-1;
}
