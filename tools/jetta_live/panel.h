/* An ARM-owned RGB surface. Only the OEM program owns the real display. */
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

static int load_font(void) {
    FILE *f=fopen("/opt/vstudio/font.raw","rb");
    if(!f) return 0;
    int ok=fread(font,1,sizeof font,f)==sizeof font && fgetc(f)==EOF;
    fclose(f);
    return ok;
}

static void format_number(char *buf,int n,int digits) {
    if(!digits) snprintf(buf,32,"%d",n);
    else snprintf(buf,32,"%s%d,%d",n<0?"-":"",abs(n)/10,abs(n)%10);
}

static int render(const struct live *s,int connected,uint64_t now) {
    memset(pixels,0,sizeof pixels);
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
    const char *const status[]={"Ignição","Luzes","Marcha à ré","Freio de mão"};
    const int keys[]={IGNITION,LIGHTS,REVERSE,HANDBRAKE};
    const char *const positive[]={"Ligada","Acesas","Engatada","Acionado"};
    const char *const negative[]={"Desligada","Apagadas","Desengatada","Solto"};
    for(int i=0;i<4;i++) {
        int id=keys[i],x=100+200*i;
        if(i)for(int y=413;y<467;y++)px(x-100,y,0x53555a);
        vc(x,409,status[i],0,0xb4b6bd);
        const char *label=!available(s,id,now)?"--":s->field[id].value?positive[i]:negative[i];
        vc(x,441,label,0,0xffffff);
    }
    FILE *f=fopen("panel.new","wb");
    if(!f) return 0;
    int ok=fwrite(pixels,1,sizeof pixels,f)==sizeof pixels;
    return fclose(f)==0 && ok && rename("panel.new","panel.rgb")==0;
}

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
