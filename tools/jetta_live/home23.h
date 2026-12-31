#ifndef JETTA_HOME23_H
#define JETTA_HOME23_H
#ifdef VST_IN_PROCESS23
#include "routes23.h"

// Session-local layout. The preview's settings store and its demonstration
// readings are deliberately outside the embedded renderer.
enum home_content23 { H_RPM23, H_SPEED23, H_AUDIO23, H_CAR23, H_VOLTS23, H_TEMP23,
                      H_RADIO23, H_MEDIA23, H_COUNT23 };
static const struct { const char *title; int target; } home_choices23[H_COUNT23]={
    {"Sport",SPORT23}, {"Velocidade",SPORT23}, {"Áudio",AUDIO23},
    {"Veículo",VEHICLE23}, {"Tensão",SPORT23}, {"Temperatura externa",VEHICLE23},
    {"Rádio",TUNER23}, {"Mídia",PLAYBACK23}
};
static const char *const media_sources23[]={"CD","USB","Cartão SD","iPod"};
static void tuning_text23(char *text,size_t size,const struct radio23 *r) {
    if(!r->fm)snprintf(text,size,"%u kHz",r->khz);
    else if(r->khz%100)snprintf(text,size,"%u,%02u MHz",r->khz/1000,r->khz%1000/10);
    else snprintf(text,size,"%u,%u MHz",r->khz/1000,r->khz%1000/100);
}
static const char *const home_slots23[]={"Painel principal","Painel superior","Painel inferior"};
static int home_layout23[3]={H_RPM23,H_SPEED23,H_AUDIO23};
static int editing_home23=-1;

static void reset_home23(void) {
    home_layout23[0]=H_RPM23;
    home_layout23[1]=H_SPEED23;
    home_layout23[2]=H_AUDIO23;
    editing_home23=-1;
}

// Personalizar HOME (ref p7/p8): slots + editor de widgets. Movido da antiga
// aba Ajustes; a volta retorna a Configurações do sistema.
static void render_personalize_home23(void) {
    // Layout de 17-personalizar/01-home-editar (dpHomeEditor): três linhas com
    // lista suspensa + Visualizar/Restaurar; a grade de escolha usa as células b8.
    dpBase();
    if(editing_home23<0){
        dpTitle("Personalizar HOME");
        for(int i=0;i<3;i++)row22(i,home_slots23[i],DROP22,home_choices23[home_layout23[i]].title,0,1);
        plain22(3,"Visualizar HOME"); plain22(4,"Restaurar painéis");
        return;
    }
    dpTitle(home_slots23[editing_home23]);
    for(int i=0;i<H_COUNT23;i++){
        int x=24+(i%2)*377,y=73+i/2*71;
        dpGray(x,y,370); text22(x+19,y,290,home_choices23[i].title,0x171717);
        if(i==home_layout23[editing_home23])mediaIcon(OEM_TICK,x+313,y+11,39,39,0x151515);
    }
}

static int personalize_home_tap23(int x,int y) {
    if(header_back_tap23(x,y))return editing_home23<0?SETTINGS23:(editing_home23=-1,PERSONALIZE_HOME23); // ↩
    if(editing_home23<0){
        int r=slot22(y);
        if(r<0 || x<26 || x>=776)return -1;
        if(r<3){ if(x>=745){isNew=1;nEditing=0;return PAGESEDIT23;} // borda direita -> editor de páginas
                 editing_home23=r; }
        else if(r==3)return HOME23;                                   // Visualizar HOME
        else if(r==4){reset_home23();save_choices23();}                                  // Restaurar painéis
        return PERSONALIZE_HOME23;
    }
    if(y<73 || (y-73)%71>=60 || x<24 || x>=771 || (x>=394 && x<401))return -1;
    int choice=(y-73)/71*2+(x>=401);
    if(choice>=H_COUNT23)return -1;
    // Swapping a duplicate keeps all three panels distinct.
    for(int i=0;i<3;i++)if(home_layout23[i]==choice)
        home_layout23[i]=home_layout23[editing_home23];
    home_layout23[editing_home23]=choice;
    editing_home23=-1;
    save_choices23();
    return PERSONALIZE_HOME23;
}

static int home_tap23(int x,int y) {
    if((unsigned)x>=800 || y<42 || y>=480)return -1;
    int slot=x<544?0:y<261?1:2;
    return home_choices23[home_layout23[slot]].target;
}

static void render_home23(const struct live *s,int connected,uint64_t now) {
    int online=connected && s && !in_standby(s,now);
    dpBase();
    for(int slot=0;slot<3;slot++){
        int k=home_layout23[slot],wide=!slot;
        int x=wide?0:544,y=slot==2?261:42,w=wide?543:256,h=wide?438:219,cx=x+w/2;
        grad(x,y,w,40,0x212123,0x060606);
        box(x,y+40,w,1,0x39393c);
        vc(cx,y+7,home_choices23[k].title,0,0xffffff);
        int rise=wide?131:82;
        grad(x,y+41,w,rise,0x09090a,0x1c1c21);
        grad(x,y+41+rise,w,h-41-rise,0x1c1c21,0x030304);
        if(wide && (k==H_RPM23 || k==H_SPEED23)){
            int kind=k==H_RPM23?CAR_RPM:CAR_SPEED;
            dpPlate(cx,244,0,127);
            dpSportReading(cx,244,127,0,kind,126.,0.);
            vc(cx,390,read16[kind],1,0xffffff);
        }else if(k==H_CAR23){
            int floor_y=y+(wide?282:162),width=wide?436:224;
            dpCar(dpFront,cx,floor_y,width);
            dpReflection(cx-width/2,cx+width/2,floor_y,wide?79:42);
        }else{
            char value[32]="--";
            const char *detail;
            if(k==H_AUDIO23){
                if(online && available(s,VOLUME_RAW,now))
                    snprintf(value,sizeof value,"Volume %d",s->field[VOLUME_RAW].value);
                else strcpy(value,"Volume --");
                detail=online && available(s,MUTE,now)?
                    (s->field[MUTE].value?"Mudo ligado":"Mudo desligado"):"Mudo --";
            }else if(k==H_RADIO23){
                detail="Sintonia";
                if(online && now<s->radio_until){
                    tuning_text23(value,sizeof value,&s->radio);
                    detail=*s->radio.station?s->radio.station:(s->radio.fm?"FM":"AM");
                }
            }else if(k==H_MEDIA23){
                detail="Sem dados";
                if(online && now<s->media_until && s->media.device<4){
                    const struct media23 *m=&s->media;
                    snprintf(value,sizeof value,"%s  %u:%02u",media_sources23[m->device],
                             m->elapsed/60,m->elapsed%60);
                    detail=m->playing?"Reproduzindo":"Em pausa";
                }
            }else if(k==H_VOLTS23 || k==H_TEMP23){
                int id=k==H_VOLTS23?VOLTS100:TEMP10;
                detail=k==H_VOLTS23?"V":"°C";
                int n;
                if(online && reading23(s,id,now,&n)){
                    if(k==H_VOLTS23)n=(n+5)/10;
                    snprintf(value,sizeof value,"%s%d,%d",n<0?"-":"",abs(n)/10,abs(n)%10);
                }
            }else{
                double n;
                detail=k==H_RPM23?"rpm":"km/h";
                if(car_read_dial(k==H_RPM23?CAR_RPM:CAR_SPEED,&n))
                    snprintf(value,sizeof value,"%.0f",n);
            }
            int font=(wide?3:2)-(k==H_AUDIO23 || k==H_RADIO23 || k==H_MEDIA23);
            while(font>0 && measure(value,font)>w-16)--font;
            vc(cx,y+(wide?168:87),value,font,0xffffff);
            vc(cx,y+(wide?255:145),detail,wide?1:0,0xc2c6c8);
        }
    }
    box(543,42,1,438,0x5a5a5c);
}
#else
// Reuse the UI23 HOME sport card. The two side cards are read-only OEM
// feedback. Never display the demonstration's station, profile or trip.
static void render_home23(const struct live *s,int connected,uint64_t now) {
    int enabled=connected&&s&&!in_standby(s,now);
    dpBase();
    dpMainPanel=1;
    dialset[1]=CAR_RPM;
    dpHomeMain();
    box(543,42,1,438,0x5a5a5c);
    for(int i=0;i<2;i++){
        int y=42+i*219;
        grad(544,y,256,40,0x212123,0x060606);
        box(544,y+40,256,1,0x39393c);
        vc(672,y+7,i?"Áudio":"Velocidade",0,0xffffff);
        grad(544,y+41,256,82,0x09090a,0x1c1c21);
        grad(544,y+123,256,96,0x1c1c21,0x030304);
    }
    char label[32]="--";
    double speed_value;
    if (car_read_dial(CAR_SPEED,&speed_value))
        snprintf(label,sizeof label,"%.0f",speed_value);
    vc(672,134,label,2,0xffffff);
    vc(672,194,"km/h",0,0xc2c6c8);
    if(enabled&&available(s,VOLUME_RAW,now))
        snprintf(label,sizeof label,"Volume %d",s->field[VOLUME_RAW].value);
    else strcpy(label,"Volume --");
    vc(672,344,label,1,0xffffff);
    const char *mute="Mudo --";
    if(enabled&&available(s,MUTE,now))mute=s->field[MUTE].value?"Mudo ligado":"Mudo desligado";
    vc(672,402,mute,0,0xd3d7da);
}
#endif
#endif
