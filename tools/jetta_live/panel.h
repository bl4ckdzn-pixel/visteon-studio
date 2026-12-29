/* An ARM-owned RGB surface. Only the OEM program owns the real display. */
#ifdef VST_TELEMETRY
// Reuse the UI23 renderer. No UI event loop, input or main display.
#define VST_PANEL23
#include <fcntl.h>
#include "../b8/preview23.c"
#include "status23.h"
#include "home23.h"
#include "views23.h"
#include "audio23.h"
static struct audio23 panel_audio23;
static int aux23;
#ifdef VST_IN_PROCESS23
#include "exlap23.h"
static struct ex_data23 ex23;
enum { AUX_VOLTS=0, AUX_OIL=1, AUX_FIRST=2, AUX_END=AUX_FIRST+EX_REFUEL };

static void next_aux23(uint64_t now){
    do {
        aux23=(aux23+1)%AUX_END;
    } while(aux23>=AUX_FIRST && !ex_fresh23(&ex23.field[aux23-AUX_FIRST],aux23-AUX_FIRST,now));
}

static void draw_engine23(int id,uint64_t now) {
    static const char *const labels[EX_REFUEL]={"Potência","Torque","Pressão abs.","Turbo rel.","Líquido de arref."};
    const struct ex_sample23 *s=&ex23.field[id];
    int fresh=ex_fresh23(s,id,now);
    if(id==EX_BAR || id==EX_PERCENT){
        // The two reported quantities are absolute bar and relative %.
        // Neither is boost in gauge bar. Do not assume sea-level pressure.
        char text[20]="--";
        if(fresh){
            dpFormatReading(text,id==EX_BAR?0:8,s->value);
            double fraction=s->value/(id==EX_BAR?5.1:100.);
            dpNeedle(645,224,126.*(2.*fraction-1.)*.01745329252,0,98);
        }
        dpDigits(645,205,text,1);
        vc(645,237,id==EX_BAR?"bar":"%",0,0xf7f7f7);
    }else{
        int kind=id==EX_KW?CAR_POWER:id==EX_NM?CAR_TORQUE:CAR_COOLANT;
        if(fresh){car_frame.dial[kind]=s->value;car_sampled=1;}
        dpSportReading(645,224,98,1,kind,126.,0.);
    }
    vc(645,359,labels[id],0,0xdddddd);
}
#endif
#else
#define VST_VMF_ONLY
#include "pq_dials.h"
static uint8_t font[3670912], pixels[480][800][3];
static uint32_t get(int x,int y) {
    const uint8_t *p=pixels[y][x];return p[0]<<16|p[1]<<8|p[2];
}
static void px(int x,int y,uint32_t rgb) {
    if ((unsigned)x>=800 || (unsigned)y>=480) return;
    uint8_t *p=pixels[y][x]; p[0]=rgb>>16;p[1]=rgb>>8;p[2]=rgb;
}
static void alpha_px(int x,int y,uint32_t fg,unsigned a) {
    if ((unsigned)x>=800 || (unsigned)y>=480 || !a) return;
    uint32_t bg=get(x,y);
    unsigned r=((fg>>16)*a+(bg>>16)*(255-a))/255;
    unsigned g=(((fg>>8)&255)*a+((bg>>8)&255)*(255-a))/255;
    unsigned b=((fg&255)*a+(bg&255)*(255-a))/255;
    px(x,y,(r<<16)|(g<<8)|b);
}
#include "../guest_vehicle/vehicle_pro.h"
#include "../b8/Sport21.h"
#endif

static int load_font_file23(const char *path) {
    FILE *f=fopen(path,"rb");
    if(!f) return 0;
    int ok=fread(font,1,sizeof font,f)==sizeof font && fgetc(f)==EOF;
    fclose(f);
    return ok;
}
#ifndef VST_IN_PROCESS23
static int load_font(void) { return load_font_file23("/opt/vstudio/font.raw"); }
#endif

static void format_number(char *buf,int n,int digits) {
    if(!digits) snprintf(buf,32,"%d",n);
    else snprintf(buf,32,"%s%d,%d",n<0?"-":"",abs(n)/10,abs(n)%10);
}

static int save_surface(void) {
#ifdef VST_TELEMETRY
    draw_audio_notice23(&panel_audio23);
#endif
#ifdef VST_IN_PROCESS23
    return 1; // The host submits the private RGB buffer after rechecking focus.
#else
    FILE *f=fopen("panel.new","wb");
    if(!f) return 0;
    int ok=fwrite(pixels,1,sizeof pixels,f)==sizeof pixels;
    return fclose(f)==0 && ok && rename("panel.new","panel.rgb")==0;
#endif
}

static void render_footer(const struct live *s,int connected,uint64_t now) {
    const char *const status[]={"Ignição","Luzes","Marcha à ré","Modo noturno"};
    const int keys[]={IGNITION,LIGHTS,REVERSE,NIGHT};
    const char *const positive[]={"Ligada","Acesas","Engatada","Ligado"};
    const char *const negative[]={"Desligada","Apagadas","Desengatada","Desligado"};
    for(int i=0;i<4;i++) {
        int id=keys[i],x=100+200*i;
        if(i)for(int y=413;y<467;y++)px(x-100,y,0x53555a);
        vc(x,409,status[i],0,0xb4b6bd);
        const char *label=!connected||!available(s,id,now)?"--":s->field[id].value?positive[i]:negative[i];
        vc(x,441,label,0,0xffffff);
    }
}

static int render(const struct live *s,int connected,uint64_t now,int selected) {
    (void)selected;
    memset(pixels,0,sizeof pixels);
#ifdef VST_TELEMETRY
    car_use_vmf(s,connected,now);
    if (selected==MENU23 || selected==MORE23) {
        if(!art)return 0;
        bpage=selected==MORE23?9:0;
        profile=2; // Tile illustration only.
        dpMenu();
        dpStatusLine();
        return save_surface();
    }
    if (selected==AUDIO23) {
        render_audio23(s,connected,now);
        return save_surface();
    }
    if (selected==VEHICLE23) {
        render_vehicle23(s,connected,now);
        render_footer(s,connected,now);
        return save_surface();
    }
    if (selected==STATUS23) {
        render_status23(s,connected,now);
        return save_surface();
    }
    if (selected==HOME23) {
        render_home23(s,connected,now);
        return save_surface();
    }
    const char *title=!connected?"Sem comunicação":car_sampled?"Monitor de desempenho":"Aguardando dados";
    connected=car_sampled;
    dpSportCompact=1;
    dpStatusLine();
    vc(400,53,title,1,0xffffff);
    grad(0,100,800,161,0x030305,0x151516);
    grad(0,261,800,132,0x1a1b1c,0x030304);
    for (int i=0;i<2;i++) {
        int cx=i?400:155,radius=i?125:98;
        dpPlate(cx,224,0,radius);
        dpSportReading(cx,224,radius,!i,i?CAR_RPM:CAR_SPEED,126.,0.);
        vc(cx,359,i?"Rotação":"Velocidade",0,0xdddddd);
    }
    dpPlate(645,224,0,98);
#ifdef VST_IN_PROCESS23
    if(aux23>=AUX_FIRST)draw_engine23(aux23-AUX_FIRST,now);
    else
#endif
    if(aux23==1) {
        dpSportReading(645,224,98,1,CAR_OIL,126.,0.);
        vc(645,359,"Óleo",0,0xdddddd);
    } else {
        char volts[32]="--";
        if(car_sampled && available(s,VOLTS100,now)){
            int n=s->field[VOLTS100].value;
            format_number(volts,(n+5)/10,1);
            char *comma=strchr(volts,',');
            if(comma) *comma='.';
            dpNeedle(645,224,126.*(2.*fmax(0.,fmin(1.,(n-800)/800.))-1.)*.01745329252,0,98);
        }
        dpDigits(645,205,volts,1);
        vc(645,237,"V",0,0xf7f7f7);
        vc(645,359,"Tensão",0,0xdddddd);
    }
    box(0,398,800,1,0xd71926);
#else
    const int ids[]={KMH100,RPM4,VOLTS100};
    const char *const labels[]={"Velocidade","Rotação","Bateria"};
    const char *const units[]={"km/h","rpm","V"};
    const int min[]={0,0,800}, max[]={28000,32000,1600};
    char value[32]="--";
    for(int y=0;y<42;y++) {
        unsigned c=21-y*16/42;
        for(int x=0;x<800;x++) px(x,y,0x010101*c+0x000003);
    }
    vt(18,9,connected?"Veículo":"Sem comunicação",0,0xffffff);
    if(available(s,CLOCK_SECONDS,now)) {
        int t=s->field[CLOCK_SECONDS].value;
        snprintf(value,sizeof value,"%02d:%02d",t/3600,t/60%60);
    } else strcpy(value,"--:--");
    vc(400,9,value,0,0xffffff);
    char ambient[42];
    if(available(s,TEMP10,now)) format_number(value,s->field[TEMP10].value,1);
    else strcpy(value,"--");
    snprintf(ambient,sizeof ambient,"%s °C",value);
    vt(780-measure(ambient,0),9,ambient,0,0xffffff);
    for(int x=0;x<800;x++){px(x,41,0x424247);px(x,398,0xd71926);}
    vc(400,53,"Monitor de desempenho",1,0xffffff);
    for(int i=0;i<3;i++) {
        int cx=138+262*i,cy=222,id=ids[i];
        pqImage21(pqBlack,254,cx,cy);
        int valid=available(s,id,now);
        if(valid){
            int n=s->field[id].value;
            double t=fmax(0.,fmin(1.,(double)(n-min[i])/(max[i]-min[i])));
            pqHand21(cx,cy,(-135.+270.*t)*3.141592653589793/180.);
            if(i==0) format_number(value,(n+50)/100,0);
            if(i==1) format_number(value,(n+2)/4,0);
            if(i==2) format_number(value,(n+5)/10,1);
        } else strcpy(value,"--");
        int z=measure(value,2)<=103?2:1;
        vc(cx,cy-(z==2?37:31),value,z,valid?0xffffff:0xa9acb2);
        vc(cx,cy+7,units[i],0,0xdddddf);
        vc(cx,357,labels[i],0,0xffffff);
    }
#endif
    render_footer(s,connected,now);
    return save_surface();
}

#if !defined(VST_ARM23_DISPLAY) && !defined(VST_IN_PROCESS23)
// The emulator's test channel only transports ASCII. No live frame is sent
// unless the test explicitly requests one, and the OEM surface is never read.
extern int compress2(unsigned char *,unsigned long *,const unsigned char *,unsigned long,int);
static int encode_frame(void) {
    FILE *f=fopen("panel.rgb","rb");
    if(!f) return 1;
    int ok=fread(pixels,1,sizeof pixels,f)==sizeof pixels;
    fclose(f);
    unsigned long count=sizeof pixels+4096;
    unsigned char *out=malloc(count);
    if(!ok||!out||compress2(out,&count,&pixels[0][0][0],sizeof pixels,3)!=0) return 2;
    puts("J22_RGB_START");
    for(unsigned long i=0;i<count;i++) {
        printf("%02x",out[i]);
        if(i%96==95)putchar('\n');
    }
    puts("\nJ22_RGB_END");
    free(out);
    return 0;
}
#endif
