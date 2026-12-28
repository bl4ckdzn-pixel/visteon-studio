#define LAYOUT(name) do { for(unsigned partIndex=0;partIndex<sizeof(html_##name)/sizeof(HTMLPart);partIndex++)drawPart(html_##name[partIndex]); } while(0)
static int audioLevel=65,playMode;
#ifdef VST_UI22
#include "Media22.h"
#include "Settings22.h"
#endif
static int htmlPage(void){
#ifdef VST_UI22
 if(page22())return 1;
#endif
 switch(bpage){
  case 22:case 24:case U_MEDIA:case U_PHONE:case U_BT:case U_APP:case U_AUDIO:case U_INFO:
  case U_HELP:case U_ABOUT:case U_EXTRA:case U_PREFS:case U_QUEUE:case U_LANG:
  case U_BALANCE:case U_VOLUME:break;
  default:return 0;
 }
 bBase();
 switch(bpage){
  case 22:{
   bBorder(15,50,60,46,0x54555a);bArrow(45,73,-1);
   vc(400,53,"Ajustes do sistema",2,0xffffff);box(0,103,800,1,0x4c4c50);
   settingsClip=1;
   for(int i=0;i<13;i++){
     HTMLPart row=i<5?html_setup[i+1]:i<10?html_setup1[i-4]:html_setup2[i-7];
     row.y=104+(i*289+2)/5-settingsOffset;
     if(row.y+row.h>104&&row.y<393)drawPart(row);
   }
   settingsClip=0;
   drawPart(html_setup[6]);
   box(793,104,7,289,0x141518);
   box(794,104+178*settingsOffset/462,5,111,accents[bstyle]);
   break;
  }
  case 24:LAYOUT(units34);for(int i=0;i<3;i++)if(unitMask&(1<<i))drawPart(html_units[i]);break;
  case U_MEDIA:LAYOUT(media);if(playMode)drawPart(html_mode[playMode-1]);break;
  case U_QUEUE:LAYOUT(queue);break;
  case U_AUDIO:
   LAYOUT(sound);
   for(int i=0;i<3;i++)if(bands[i])drawPart(html_soundValues[3*(bands[i]+10)+i]);
   break;
  case U_BALANCE:
   LAYOUT(balance);
   if(bands[3])drawPart(html_balanceValues[(bands[3]+10)*2]);
   if(bands[4])drawPart(html_balanceValues[(bands[4]+10)*2+1]);
   if(bands[3]||bands[4]){
    drawPart(html_pad[0]);
    sprite(ui_cursor,190+(int)round(bands[3]*10.824),206+(int)round(bands[4]*11.396),-1);
   }
   break;
  case U_VOLUME:LAYOUT(volume);if(audioLevel!=65)drawPart(html_volumeValues[audioLevel]);break;
  case U_PHONE:case U_BT:
   uiTitle(bpage==U_PHONE?"Telefone":"Bluetooth",0);
   if(bpage==U_PHONE){
    vc(400,132,"Nenhum telefone conectado",1,0xffffff);
    bButton(165,198,470,63,"Buscar aparelhos",0);
    bButton(165,278,470,63,"App-Connect",0);
   }else{
    uiList(0,"Buscar aparelhos","",ui_phone);
    uiList(1,"Aparelhos pareados","",ui_list);
    uiList(2,"Histórico de conexões","",ui_timer);
    vc(400,324,"Bluetooth do Mac",0,0xbabec6);
   }
   item(0,3,"Menu",b8_mini_pick,0);item(1,3,"Mídia",ui_note,0);
   item(2,3,bpage==U_PHONE?"Bluetooth":"Ajustes",ui_gear,bpage==U_BT);
   break;
  case U_APP:LAYOUT(app);break;
  case U_INFO:LAYOUT(appSet);break;
  case U_HELP:LAYOUT(guide);drawPart(html_help[guide]);break;
  case U_ABOUT:LAYOUT(about);break;
  case U_EXTRA:LAYOUT(extra);break;
  case U_PREFS:LAYOUT(prefs);break;
  case U_LANG:{
   const char *names[]={"Português (Brasil)","English","Español"};
   uiTitle("Idioma",0);
   for(int i=0;i<3;i++){
     int y=112+i*55;
     grad(0,y,800,55,i==jLang?fade(0x16171b,accents[bstyle],24):0x131418,0x08090b);
#ifdef CLIMATE19
     sprite(ui_flag19[i],24,y+10,-1);
#endif
     vt(92,y+10,names[i],1,0xffffff);
     if(i==jLang)sprite(ui_check,742,y+10,0xffffff);
     box(0,y+53,800,i==jLang?2:1,i==jLang?accents[bstyle]:0x45464a);
   }
   drawPart(html_lang[2]);break;
  }
 }
 return 1;
}
static int bound16(int v){return v<-10?-10:v>10?10:v;}
static void sendMix(void){
 fprintf(stderr,"VST-B8: MIX %d %d %d %d %d %d\n",audioLevel,bands[0],bands[1],bands[2],bands[3],bands[4]);
}
static void audioChange(void){
 sendMix();
 bShow(bpage);
}
static void page16(int target){
 if(target==21||(target==20&&!nPages))newPage(1);
 else if(target==U_SLEEP)sleep16();
 else{if(target==22)settingsOffset=0;bShow(target);}
}
static void music16(const char *action,int value){
 fprintf(stderr,"VST-B8: AUDIO %s %d\n",action,value);
}
static int htmlTouch(int x,int y){
#ifdef VST_UI22
 if(touch22(x,y))return 1;
#endif
 int dock=y>=393,top=y<104;
 int grid=x>=19&&x<781&&y>=111&&y<389?(y-111)/94*3+(x-19)/258:-1;
 if(grid>8)grid=-1;
 if(y<41&&x<200&&bpage!=0&&bpage!=9&&bpage!=17&&bpage!=34){bShow(0);return 1;}
 switch(bpage){
 case 22:{
   const int ids[]={13,24,U_AUDIO,U_BT,U_LANG,14,6,18,U_PREFS,20,21,U_SLEEP,U_ABOUT};
   if(dock)page16(x<267?0:x<534?U_EXTRA:U_ABOUT);
   else if(top){if(x<100)bShow(0);}
   else{
    int k=((settingsOffset+y-104)*5+2)/289;
    if(k>=0&&k<13)page16(ids[k]);
   }
   break;
 }
 case 24:
  if(top||dock){page16(top&&x>=700?0:22);break;}
  if(x>=410&&x<778){
   int i=(y-104)*3/289;
   unitMask=(unitMask&~(1u<<i))|((unsigned)(x>=598)<<i);
   fprintf(stderr,"VST-B8: UNITS %u\n",unitMask);bShow(24);
  }break;
 case U_MEDIA:
  if(dock){
    switch(x*7/800){
     case 0:bShow(0);break;
     case 1:music16("open",0);break;
     case 2:bShow(U_QUEUE);break;
     case 3:music16("previous",0);break;
     case 4:music16("play",0);break;
     case 5:music16("next",0);break;
     case 6:bShow(U_AUDIO);break;
    }
  }else if(y>=320&&x<150){int mode=x<85?1:2;playMode=playMode==mode?0:mode;music16("mode",playMode);bShow(U_MEDIA);}
  else if(y>=320&&x>=227&&x<=707)music16("seek",(x-227)*1000/480);
  else if(x>530&&y<285)music16("play",0);
  else if(y>=190&&y<=260)music16("open",0);
  break;
 case U_QUEUE:
  if(dock)bShow(x<267?0:x<534?U_MEDIA:U_AUDIO);
  else if(top&&x<100)bShow(U_MEDIA);
  else if(y<180)music16("open",0);
  break;
 case U_AUDIO:case U_VOLUME:case U_BALANCE:
  if(dock){bShow(x<200?0:x<400?U_AUDIO:x<600?U_BALANCE:U_VOLUME);break;}
  if(top){
   if(x<100)page16(bpage==U_AUDIO?22:U_AUDIO);
   else if(x>=665){
     if(bpage==U_BALANCE)bands[3]=bands[4]=0;
     else{memset(bands,0,sizeof bands);audioLevel=65;}
     audioChange();
   }
   break;
  }
  if(bpage==U_AUDIO&&x>=12&&x<798){
   int i=(x-12)/262,u=(x-12)%262;
   if(u<148)bands[i]=bound16((int)round((248.5-y)/11.0));
   else if(y<192||y>305)bands[i]=bound16(bands[i]+(y<192?1:-1));
  }else if(bpage==U_VOLUME&&y>=276){audioLevel=fmin(100,fmax(0,round((x-123)/5.54)));}
  else if(bpage==U_BALANCE){
   if(x>=104&&x<=352){
    bands[3]=bound16((int)round((x-228)/10.824));bands[4]=bound16((int)round((y-244)/11.396));
   }else if(x>389)bands[y<250?3:4]=bound16((int)round((x-556)/13.45));
  }
  audioChange();break;
 case U_PHONE:
  if(top&&x<95)bShow(0);
  else if(dock)page16(x<267?0:x<534?U_MEDIA:U_BT);
  else if(x>=165&&x<635){
   if(y>=198&&y<261){bShow(U_BT);fprintf(stderr,"VST-B8: DEVICES 0\n");}
   else if(y>=278&&y<341)bShow(U_APP);
  }
  break;
 case U_BT:
  if(dock)page16(x<267?0:x<534?U_MEDIA:22);
  else if(y>=104&&y<278)fprintf(stderr,"VST-B8: DEVICES %d\n",(y-104)/58);
  break;
 case U_APP:
  if(dock&&x<155)bShow(U_INFO);
  else if(y>=265&&!dock){guide=x<284?0:x<511?1:2;bShow(U_HELP);}
  break;
 case U_INFO:case U_HELP:
  if(top)bShow(x<400?U_APP:0);
  else if(dock)page16(x<267?0:x<534?U_APP:bpage==U_INFO?22:U_INFO);
  else if(bpage==U_INFO&&y>=112&&y<332){guide=(y-112)/55;bShow(U_HELP);}
  break;
 case U_EXTRA:case U_PREFS:{
  const int extra[]={U_ECO,U_COMFORT,15,16,2,3,18,20,22};
  const int prefs[]={20,21,13,14,U_EXTRA,19,18,U_AUDIO,U_HOME_EDIT};
  if(top)bShow(0);
  else if(dock)page16(bpage==U_EXTRA?(x<267?0:x<534?22:U_ABOUT):(x<200?0:x<400?1:x<600?3:4));
  else if(grid>=0)page16(bpage==U_EXTRA?extra[grid]:prefs[grid]);
  break;
 }
 case U_LANG:
  if(top||dock)page16(top?(x<400?22:0):(x<400?0:U_PREFS));
  else if(y>=112&&y<277){jLang=(y-112)/55;fprintf(stderr,"VST-B8: LANG %d\n",jLang);page16(22);}
  break;
 case U_ABOUT:
  if(top||dock)page16(top?(x<400?22:0):(x<400?0:22));
  else if(y>=263&&y<=310)bShow(U_LANG);
  else if(y>=204&&y<=260&&++developerTaps>=7){developerTaps=0;developer16=1;bShow(8);}
  break;
 default:return 0;
 }
 return 1;
}
