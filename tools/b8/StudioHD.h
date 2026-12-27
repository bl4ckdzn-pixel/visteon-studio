// Preview only. Positions and text still come from the actual 800 x 480 renderer.
// A single display list is consumed in WebKit at Retina density.
typedef struct { int kind,x,y,w,h,color; char text[160]; } Ink;
static Ink ink[160];
static int inkCount;
__attribute__((export_name("ink"))) Ink *inkPtr(void){return ink;}
__attribute__((export_name("inkLength"))) int inkLength(void){return inkCount;}
__attribute__((export_name("inkStride"))) int inkStride(void){return sizeof(Ink);}
static int inkText(int x,int y,const char*s,int z,uint32_t c){
 if(inkCount>=160||strlen(s)>=160)return 0;
 Ink *a=&ink[inkCount++];
 a->kind=-1;a->x=x;a->y=y;a->w=measure(s,z);a->h=z;a->color=c;
 strcpy(a->text,s);return 1;
}
static int inkSprite(B8Sprite s,int x,int y,int color){
 if(!s.w||inkCount>=160)return 0;
 // Index in Art11/glyphs.json. The car has a separate transparent WebP.
 const B8Sprite r[]={b8_radio,b8_media,b8_net,b8_connect,b8_phone,b8_auto,b8_navigation,b8_traffic,
 b8_sound,b8_journey,b8_performance,b8_sport,b8_lighting,b8_welcome,b8_instruments,b8_setup,
 b8_eco,b8_comfort,b8_normal,b8_individual,b8_sedan,b8_panelCar,b8_mini_car,b8_mini_gear,b8_mini_pick,
 b8_mini_speaker,b8_mini_handset,b8_mini_play,b8_mini_wifi,b8_mini_flag,b8_mini_gas,b8_sun};
 const int idx[]={0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,20,5,15,14,8,4,1,2,11,9,12};
 for(unsigned i=0;i<sizeof(r)/sizeof(r[0]);i++)if(s.offset==r[i].offset){
    ink[inkCount++]=(Ink){idx[i],x,y,s.w,s.h,color,{0}};
    return 1;
 }
 return 0;
}
