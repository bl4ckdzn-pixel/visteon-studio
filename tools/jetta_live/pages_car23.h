#ifndef JETTA_PAGES_CAR23_H
#define JETTA_PAGES_CAR23_H
// Vehicle and system pages fed by the host state (command23.h).
#define START_PENDING23 UINT64_MAX
static int show_start23,start_view23;
static uint64_t start_until23;

// ---- viagem ----
static int trip_armed23=-1;
static void trip_numbers23(struct trip_text23 *t,double km,int decimals,int minutes,int kmh,int km_l10) {
    int miles=!!(unitMask&4);
    char number[24];
    if(km>=0){
        snprintf(number,sizeof number,"%.*f",miles?1:decimals,displayDistance(km));
        for(char *p=number;*p;p++)if(*p=='.')*p=',';
        snprintf(t->distance,sizeof t->distance,"%s %s",number,distanceUnit());
    }
    if(minutes>=0)snprintf(t->duration,sizeof t->duration,"%d:%02d h",minutes/60,minutes%60);
    if(kmh>=0)snprintf(t->mean,sizeof t->mean,"%.0f %s",displayDistance(kmh),speedUnit());
    if(km_l10>=0){
        int rate=(int)lround(displayDistance(km_l10));
        snprintf(t->rate,sizeof t->rate,"%d,%d %s",rate/10,rate%10,miles?"mi/l":"km/l");
    }
}
static struct trip_text23 trip_text_now23(int n,uint64_t now) {
    struct trip_text23 text=trip_from_vmf23(&reports,n,now);
    const struct ui23_trip *t=&observed.trip[n];
    const struct ui23_state *s=state23();
    int ok=(observed.trips&(1u<<n)) && recent23(now,t->sampled_ms);
    if(unitMask&4){
        snprintf(text.distance,sizeof text.distance,"-- mi");
        snprintf(text.mean,sizeof text.mean,"-- mph");
        snprintf(text.rate,sizeof text.rate,"-- mi/l");
        snprintf(text.range,sizeof text.range,"-- mi");
        if(n!=UI23_FUEL && !reports.hmi_suspended && !in_standby(&reports,now)){
            struct pq_trip23 pq=pq_trip23(&reports,n==UI23_LONG,now);
            trip_numbers23(&text,pq.km,0,pq.minutes,pq.kmh,pq.km_l10);
        }
    }
    if(s->trip_ready[n]>0)
        trip_numbers23(&text,s->trip[n].km10<0?-1:s->trip[n].km10/10.,1,s->trip[n].minutes,s->trip[n].kmh,s->trip[n].km_l10);
    if(ok)trip_numbers23(&text,t->km10/10.,1,(int)t->minutes,(int)t->average_kmh,(int)t->km_per_l10);
    const struct ex_sample23 *cycle=&ex23.field[EX_REFUEL];
    if(n==UI23_FUEL && ex_fresh23(cycle,EX_REFUEL,now) && (!ok || cycle->time>t->sampled_ms))
        trip_numbers23(&text,-1,0,-1,-1,(int)(cycle->value*10+.5));
    int range=observed.range_seen && recent23(now,observed.range_at)?observed.range_km:s->range_km;
    if(range>=0)snprintf(text.range,sizeof text.range,"%.0f %s",displayDistance(range),distanceUnit());
    // A raw report replaces the whole VMF consumption pair, never its unit alone.
    if(observed.instant_seen && now>=observed.instant_at && now-observed.instant_at<2500)
        trip_instant23(&text,observed.instant_unit,observed.instant10);
    return text;
}
static void show_trip23(int n,uint64_t now) {
    struct trip_text23 text=trip_text_now23(n,now);
    show_trip_text23(n,&text);
}
// Este carro não informa nota de condução. Só a média da viagem é lida.
static void show_eco23(uint64_t now) {
    static char mean[32];
    struct trip_text23 text=trip_text_now23(0,now);
    snprintf(mean,sizeof mean,"%s",text.rate);
    char *unit=strchr(mean,' ');
    if(unit)*unit=0;
    dpEcoMean=mean;
    refpage23(U_ECO);
    dpEcoMean=NULL;
}
// A central só zera "desde a partida" e "longo prazo", e só quando o carro aceita.
static int trip_clears23(int i) {
    const struct ui23_state *s=state23();
    return s->trip_ready[i]>0 && s->trip_reset>0 && (s->trip_reset>>i&1);
}
static void render_tripreset23(void) {
    static const char *const names[]={"Zerar desde a partida","Zerar desde o abastecimento","Zerar longo prazo"};
    struct row23 rows[4];
    for(int i=0;i<3;i++)
        rows[i]=(struct row23){trip_armed23==i?"Toque de novo para zerar":names[i],PLAIN22,NULL,0,trip_clears23(i)};
    rows[3]=(struct row23){"Unidades",PLAIN22,NULL,0,1};
    rows23("Dados de viagem",rows,4);
}
static int tripreset_tap23(int x,int y) {
    int r=header_back_tap23(x,y)?-2:row_tap23(x,y,4),armed=trip_armed23;
    trip_armed23=-1;
    if(r==-2)return RETURN_OEM23;
    if(r==3)return UNITS23;
    if(r>=0){
        if(!trip_clears23(r))ask_if23(0,UI23_DO_NONE,0,0);
        else if(armed==r)ask23(UI23_DO_TRIP_RESET,r,0);
        else trip_armed23=r;
    }
    return TRIPRESET23;
}

// ---- condução ----
static int real_profile23(uint64_t now) {
    if(observed.has_mode && recent23(now,observed.mode_at))return observed.mode;
    const struct ui23_state *s=state23();
    return s->profile_ready>0 && s->profile>=0 && s->profile<=UI23_INDIVIDUAL?s->profile:-1;
}
static void show_mode23(uint64_t now) {
    int real=real_profile23(now);
    if(real>=0)profile=real;       // o perfil lido da central tem prioridade
    dpDriving();
}
static int mode_tap23(int x,int y) {
    if(y<63 && x>=713)return MORE23;                             // X fecha (volta à grade, pág. 2)
    if(y<63 && x>=504 && x<702)return INDIVIDUAL23;              // Ajustar Individual
    if(y<63 && x>=437 && x<489){modeInfo=!modeInfo;return MODE23;}
    if(y>=405 && x>=695)return SETTINGS23;                       // engrenagens
    if(y>=DP_MODE_Y && y<DP_MODE_Y+DP_MODE_H && x>=DP_MODE_X){
        int i=(x-DP_MODE_X)/DP_MODE_STEP;
        if(i<5 && (x-DP_MODE_X)%DP_MODE_STEP<DP_MODE_W){
            const struct ui23_state *s=state23();
            if(s->profile_ready>0)ask_if23((s->profiles>>i)&1,UI23_DO_PROFILE,i,0);
            else if(real_profile23(frame_now23)<0){
                // Sem seletor no carro a escolha vale só para as cores e a cena.
                profile=i;
                notify23("Só na interface: o carro não informou perfis");
            }
            modeInfo=0;
        }
        return MODE23;
    }
    modeInfo=0;
    return MODE23;
}
static int individual_tap23(int x,int y) {
    if(header_back_tap23(x,y))return MODE23;
    int r=slot22(y);
    // Motor, direção e clima: a central não tem leitura nem ordem para eles.
    if(r>=0 && r<3){notify23("A central não envia estes ajustes ao carro.");return INDIVIDUAL23;}
    if(r==3){
        individual[0]=individual[1]=individual[2]=2;
        if(state23()->profile_ready>0)ask23(UI23_DO_PROFILE_RESET,0,0);
    }else return INDIVIDUAL23;
    save_choices23();
    return INDIVIDUAL23;
}

// ---- manutenção ----
static int diag_sel23;
static void render_vehdiag23(uint64_t now) {
    // Cinza "Sem dados" sem leitura; branco quando há só o valor lido; amarelo
    // no aviso real. Nenhuma peça recebe "OK" sem um diagnóstico que o confirme.
    const struct ui23_state *s=state23();
    static char text[40];
    int volts,km=diag_sel23==5?s->oil_km:s->service_km,days=diag_sel23==5?s->oil_days:s->service_days;
    unsigned known=0,due=0;
    if(s->service_km>=0 || s->service_days>=0)known|=1;
    if(s->oil_km>=0 || s->oil_days>=0)known|=1u<<5;
    if(s->service_km==0 || s->service_days==0)due|=1;
    if(s->oil_km==0 || s->oil_days==0)due|=1u<<5;
    int battery=reading23(&reports,VOLTS100,now,&volts);
    if(battery)known|=1u<<4;
    text[0]=0;
    // Gearbox and brakes: fault memory of the module itself, through the
    // bridge. Green only when the module answered that it has none. A dark
    // warning lamp proves less, so it stays white.
    static const struct { int row,module; } modules[]={{1,CAR_GEARBOX},{3,CAR_BRAKES}};
    unsigned approved=0;
    for(int i=0;i<2;i++){
        char list[40];
        int faults=link_faults23(modules[i].module,now,list,sizeof list);
        if(faults<0)continue;
        known|=1u<<modules[i].row;
        if(faults)due|=1u<<modules[i].row;
        else if(link_module23(modules[i].module,now)->result==CAR_ANSWERED)approved|=1u<<modules[i].row;
        if(diag_sel23==modules[i].row)snprintf(text,sizeof text,"%s",list);
    }
    // The battery has no module of its own. 00532 is "supply voltage B+".
    const struct car_module *gateway=link_module23(CAR_GATEWAY,now);
    int supply=0;
    for(int i=0;gateway && i<gateway->stored;i++)supply|=gateway->code[i]==532;
    if(supply){known|=1u<<4;due|=1u<<4;}
    if(diag_sel23==4 && (battery || supply)){
        int n=battery?snprintf(text,sizeof text,"%d,%d V",(volts+5)/100,(volts+5)/10%10):0;
        if(supply)snprintf(text+n,sizeof text-(size_t)n,"%sFalha 00532",n?"   ":"");
    }
    else if((diag_sel23==0 || diag_sel23==5) && (known>>diag_sel23&1)){
        const char *what=diag_sel23?"Troca":"Revisão";
        if(due>>diag_sel23&1)snprintf(text,sizeof text,"%s vencida",what);
        else if(km>=0)snprintf(text,sizeof text,"%s em %.0f %s",what,displayDistance(km),distanceUnit());
        else snprintf(text,sizeof text,"%s em %d dias",what,days);
    }
    inspection=diag_sel23;
    inspectKnown=(int)known;inspectRead=(int)(known&~approved);
    inspectText=text[0]?text:NULL;
    alerts12=due;
    refpage23(23);
    alerts12=0;inspectKnown=63;inspectRead=0;inspectText=NULL;
}

// ---- climatização ----
// Tela cheia de 14-clima/01. A fonte é a cabine informada pelo serviço de
// clima da central ou o último quadro completo recebido. Sem leitura: "--".
static int half_degrees23(int temp10) {
    if(temp10==-1000)return 33;
    if(temp10==1000)return 53;
    if(temp10<160 || temp10>300)return -1;
    int half=(temp10+2)/5;
    return half<34?34:half>52?52:half;
}
// What the car reports when the CAN processor of the radio passes the frames
// on, but the original service stays silent. The setpoints are not in them,
// so both temperatures stay unknown and the page shows dashes.
static void vip_state23(struct ui23_state *s,const struct live *r,uint64_t now) {
    link_vip23(r,now);
    vip_cabin23=vip_seats23=0;vip_temp23[0]=vip_temp23[1]=-1;
    const int flaps=air_value23(r,AIR_FLAPS23,now),outlet=air_value23(r,BAIR_OUTLET23,now);
    const struct car_climate air=link_climate23(now);
    if(s->climate_ready<=0 && (flaps>=0 || outlet>=0) && air.has&CAR_AIR_FAN) {
        vip_cabin23=1;
        s->climate_ready=1;s->climate_power=air.fan>0;
        s->climate_sync=air_value23(r,BAIR_SYNC23,now);
        s->temp10[0]=s->temp10[1]=-1;
        for(int i=0;i<2;i++)vip_temp23[i]=air_value23(r,BAIR_TEMP_L23+i,now);
        s->automatic=flaps>=0?!!(flaps&AIR_FLAP_AUTO):outlet>>3;
        s->flow=flaps>=0?flaps/AIR_FLAP_OUTLET:outlet&7;
    }
    if(s->seat_ready[0]<=0 && s->seat_ready[1]<=0) {
        const int pair=air_value23(r,AIR_SEATS23,now);
        int seat[2];
        for(int i=0;i<2;i++)seat[i]=pair>=0?pair>>2*i&3:air_value23(r,BAIR_SEAT_L23+i,now);
        if(seat[0]>=0 && seat[1]>=0) {
            vip_seats23=1;
            for(int i=0;i<2;i++){s->seat_ready[i]=1;s->seat[i]=seat[i];}
        }
    }
}
// Setpoints in half degrees, 0 while only the frames above are known.
static int cabin_known23(const struct ui23_state *s,int temp[2]) {
    for(int i=0;i<2;i++)temp[i]=vip_cabin23?0:half_degrees23(s->temp10[i]);
    return s->climate_ready>0 && (vip_cabin23 || (temp[0]>0 && temp[1]>0));
}
static void render_climate_page23(uint64_t now) {
    static double air_at,air_phase;
    const struct ui23_climate *c=&cabin23;
    const struct ui23_state *s=state23();
    int temp[2];
    const int service=cabin_known23(s,temp),left=temp[0],right=temp[1];
    double kept=clock_push23(now);        // os jatos seguem em movimento
    for(int i=0;i<2;i++)
        dpHeat[i]=s->seat_ready[i]>0 && s->seat[i]>=0?s->seat[i]:cabin_heat23[i];
    dpNoticeKey=0;                        // a confirmação pertence só ao aviso de 4 s
    dpFanUnknown=0;
    if(service || c->sampled_ms){
        if(service){
            int on=s->climate_power!=0;
            dpOldTemp[0]=jTemp[0]=left;dpOldTemp[1]=jTemp[1]=right;
            struct ui23_climate air={0};
            dpFanUnknown=bridge_air23(&air,on,now);   // sem a ponte, o estágio do ventilador não é conhecido
            dpOldFan=jFan=air.fan;
            dpOldAC=jAC=air.ac;
            dpOldSync=jSync=s->climate_sync==1;
            jAuto=s->automatic==1;
            dpFlow=on && s->flow>0?s->flow:0;
            dpRecirc=air.recirc;dpRearUntil=air.rear?last+1.:0.;
        }else{
            for(int i=0;i<2;i++){dpOldTemp[i]=c->temp2[i];jTemp[i]=c->temp2[i];}
            dpOldFan=jFan=c->fan;dpOldAC=jAC=c->ac;dpOldSync=jSync=c->sync;jAuto=c->automatic;
            dpFlow=c->flow;dpRecirc=c->recirc;
            dpRearUntil=c->rear?last+1.:0.;
        }
        dpChangeAt=0;dpAirAt=air_at;dpAirPhase=air_phase;
        dpClimateBack=1;
        dpClimate();                      // título, cabine, jatos e barra inferior
        dpClimateBack=0;
        air_phase=dpAirPhase;air_at=dpAirAt;
    }else{
        box(0,0,800,480,0);
        vc(400,7,"Climatização",1,0xffffff);
        dpClimateCabin();
        struct ui23_climate flags=klima33_active(&klima_rx,now);
        pq_air_status23(&flags);
        for(int i=0;i<2;i++)if(dpHeat[i]){
            dpIndicator(i?dpArtClimateHeatRight:dpArtClimateHeatLeft,i?772:28,457,i?36:35,23,0xffc342);
            dpHeatScale(i,i?729:71,457,10);
        }
        vc(79,7,"-- °C",1,0xabaeb5);vc(651,7,"-- °C",1,0xabaeb5);
    }
    bBorder(742,3,52,41,0xc2c3c5);mediaIcon(OEM_BACK,749,4,39,39,-1);
    dpFanUnknown=0;
    last=kept;
}
static int climate_tap23(int x,int y) {
    if(y<61)return MENU23;                       // título (sem ↩ na ref)
    if(y>=425 && (x<125 || x>=675)){             // bancos: desligado, 3, 2, 1
        int side=x>=400;
        const struct ui23_state *s=state23();
        ask_if23(s->seat_ready[side]>0 && !vip_seats23,UI23_DO_SEAT,side,s->seat[side]>0?s->seat[side]-1:3);
    }
    return CLIMATE23;
}

// ---- cronômetro ----
static int laptimer_tap23(int x,int y,uint64_t now) {
    if(y>=42 && y<105 && x<96)return SPORT23;
    if(y>=42 && y<105 && x>=704)return SPORT23;
    if(x>=385 && x<733 && y>=128 && y<245){
        double kept=clock_push23(now);
        if(y<186){ if(x<501)lapTap(400,129); }               // iniciar | pausar
        else if(x<617)lapTap(x<501?400:540,200);             // zerar | nova volta
        last=kept;
        if(y>=186 && x>=617)return SPORT23;                  // bandeira
    }
    return LAPTIMER23;
}

// ---- imagens ----
static int photos_tap23(int x,int y,uint64_t now) {
    int next=PHOTOS23;
    double kept=clock_push23(now);
    if(y>=393){
        if(x<124){dpPlay=0;next=PHOTOSRC23;}
        else if(x<244){dpPlay=0;next=PHOTOLIST23;}
        else if(x<364)dpChangeImage(dpImage-1);
        else if(x<484){dpPlay=!dpPlay;dpPhotoTime=last;}
        else if(x<604)dpChangeImage(dpImage+1);
        else if(x>=665){dpPlay=0;next=PHOTOSET23;}
    }else if(x>=695 && y<198){
        if(y<135)dpRotation=(dpRotation+(y<74?3:1))%4;
        else dpShrink=!dpShrink;
        dpPlay=0;
    }else dpChangeImage(dpImage+(x<400?-1:1));
    last=kept;
    return next;
}
static void render_photolist23(void) {
    dpBase();dpTitle("Seleção");
    for(int i=0;i<DP_SHOTS;i++)check22(i,dpShots[i],i==dpImage);
}
static int photolist_tap23(int x,int y,uint64_t now) {
    if(header_back_tap23(x,y))return PHOTOS23;
    int r=row_tap23(x,y,DP_SHOTS);
    if(r<0)return PHOTOLIST23;
    double kept=clock_push23(now);
    dpChangeImage(r);
    last=kept;
    return PHOTOS23;
}
static void render_photosrc23(void) {
    static const struct row23 rows[]={{"Imagens do Jetta",PLAIN22,NULL,0,1},{"CD",PLAIN22,NULL,0,0},
        {"Cartão SD",PLAIN22,NULL,0,0},{"USB",PLAIN22,NULL,0,0}};
    rows23("Fonte",rows,4);
}
static int photosrc_tap23(int x,int y) {
    int r=header_back_tap23(x,y)?0:row_tap23(x,y,4);
    if(r>0)unavailable23();
    return r?PHOTOSRC23:PHOTOS23;
}
static void render_photoset23(void) {
    char time[16];
    snprintf(time,sizeof time,"%d s",dpSeconds);
    const struct row23 rows[]={{"Tempo de exibição",DROP22,time,0,1},{"Repetir apresentação de slides",CHECK22,NULL,dpLoop,1}};
    rows23("Configurações de imagens",rows,2);
}
static int photoset_tap23(int x,int y) {
    if(header_back_tap23(x,y))return PHOTOS23;
    int r=row_tap23(x,y,2);
    if(r==0)dpSeconds=dpSeconds==3?5:dpSeconds==5?10:3;
    if(r==1)dpLoop=!dpLoop;
    if(r>=0)save_choices23();
    return PHOTOSET23;
}

// ---- minhas páginas ----
// Mesmo desenho do visualizador b8 (jPages), só com valores lidos.
static void widget_text23(int k,uint64_t now,char *out,size_t size) {
    static const struct { int dial,decimals; const char *unit; } dials[12]={
        [4]={CAR_BOOST,2,"bar"},[5]={CAR_OIL,0,"°C"},[6]={CAR_POWER,0,NULL},
        [7]={CAR_RPM,0,"rpm"},[8]={CAR_SPEED,0,NULL},[10]={CAR_COOLANT,0,"°C"}};
    const struct ui23_state *s=state23();
    double value;
    snprintf(out,size,"--");
    if(k==0)snprintf(out,size,"Jetta TSI");
    else if(k==1)live_radio23(now,out,size,NULL);
    else if(k==2){
        int half=s->climate_ready>0?half_degrees23(s->temp10[0]):cabin23.sampled_ms?cabin23.temp2[0]:-1;
        if(half==33 || half==53)snprintf(out,size,half==33?"LOW":"HIGH");
        else if(half>0)snprintf(out,size,"%d,%d °C",half/2,half%2*5);
    }else if(k==3){
        int real=real_profile23(now);
        if(real>=0)snprintf(out,size,"%s",modes[real]);
    }else if(k==9){
        int rate=s->trip_ready[0]>0?s->trip[0].km_l10:pq_trip23(&reports,0,now).km_l10;
        if(rate>=0){
            rate=(int)lround(displayDistance(rate));
            snprintf(out,size,"%d,%d %s",rate/10,rate%10,unitMask&4?"mi/l":"km/l");
        }
    }else if(k!=11 && car_read_dial(dials[k].dial,&value) && isfinite(value)){
        if(k==6)value=displayPower(value);
        if(k==8)value=displayDistance(value);
        snprintf(out,size,"%.*f %s%s",dials[k].decimals,value,k==6?powerUnit():k==8?speedUnit():dials[k].unit,k==6 && dpEstimated?" est.":"");
        for(char *p=out;*p && *p!=' ';p++)if(*p=='.')*p=',';
    }
}
static void render_mypage23(uint64_t now) {
    char text[48];
    dpBase();
    snprintf(text,sizeof text,"%s   %d / %d",jText("Minha página"),nPages?current+1:0,nPages);
    vc(400,51,text,2,0xffffff);
    bArrow(52,75,-1);bArrow(748,75,1);
    if(!nPages){vc(400,170,"Nenhuma página criada",1,0xffffff);bButton(270,236,260,62,"Criar página",0);box(270,297,260,2,dpAccent());}
    int n=nPages?counts[current]:0;
    for(int i=0;i<n;i++){
        int w=n==1?770:380,h=n<=2?274:134,x=15+i%2*390,y=110+i/2*140,k=pages[current][i];
        if(n==3 && !i)h=274;
        if(n==3 && i==2)x=405;
        grad(x,y,w,h,0x26282e,0x040509);bBorder(x,y,w,h,0x5a5e64);shine(x,y+h-1,w,120);
        vt(x+14,y+5,widgets[k],0,0xe1e2e5);
        if(!k && h>200)sprite(b8_panelCar,x+w/2-121,y+69,-1);
        else{
            widget_text23(k,now,text,sizeof text);
            vc(x+w/2,y+h/2-8,text,2,0xffffff);
        }
    }
    box(0,393,800,87,0);box(0,393,800,2,dpAccent());
    dpBarItem(0,4,"Menu",6);dpBarItem(1,4,"Editar",2);dpBarItem(2,4,"Adicionar página",1);dpBarItem(3,4,"Ajustes",-1);
    dpLight();
}
static int edit_page23(int add) {
    if(add && nPages==30){notify23("Limite de 30 páginas");return MYPAGE23;}
    if(!nPages)add=1;
    nEditing=add?0:counts[current];
    isNew=add;
    for(int i=0;i<nEditing;i++)editing[i]=pages[current][i];
    return PAGESEDIT23;
}
static int mypage_tap23(int x,int y) {
    static const int target[]={VEHICLE23,TUNER23,CLIMATE23,MODE23,SPORT23,SPORT23,SPORT23,SPORT23,SPORT23,TRIP_START23,SPORT23,SPORT23};
    if(y>=393)return x<200?MENU23:x<400?edit_page23(0):x<600?edit_page23(1):SETTINGS23;
    if(!nPages)return x>=270 && x<530 && y>=236 && y<298?edit_page23(1):MYPAGE23;
    if(y<105){
        if(x<96 || x>=704)current=(current+(x<96?nPages-1:1))%nPages;
        return MYPAGE23;
    }
    int n=counts[current],right=x>=400,low=y>=247;
    int i=n==1?0:n==2?right:n==3?(right?1+low:0):right+2*low;
    return target[pages[current][i]];
}
static int pagesedit_tap23(int x,int y) {
    if(y>=393){
        if(x<267)return nPages?MYPAGE23:PERSONALIZE_HOME23;   // Cancelar
        if(x<534){nEditing=0;return PAGESEDIT23;}             // Limpar
        if(!nEditing){
            if(isNew){notify23("Escolha pelo menos um item");return PAGESEDIT23;}
            for(int i=current;i+1<nPages;i++){                // página esvaziada: remove
                counts[i]=counts[i+1];
                memcpy(pages[i],pages[i+1],sizeof pages[i]);
            }
            nPages--;
            if(current>=nPages)current=nPages?nPages-1:0;
        }else{
            if(isNew){ if(nPages>=30)return PAGESEDIT23; current=nPages++; }
            counts[current]=nEditing;
            for(int i=0;i<nEditing;i++)pages[current][i]=editing[i];
        }
        save_choices23();
        return MYPAGE23;
    }
    if(y>=112 && y<382 && x>=14 && x<794){                    // alterna widget (máx 4)
        int id=(y-112)/90*4+(x-14)/195,at=0;
        while(at<nEditing && editing[at]!=id)at++;
        if(at<nEditing){ for(int j=at+1;j<nEditing;j++)editing[j-1]=editing[j]; nEditing--; }
        else if(nEditing<4)editing[nEditing++]=id;
        else notify23("Máximo de 4 itens por página");
    }
    return PAGESEDIT23;
}

// ---- tela de inicialização ----
static int start_tap23(int x,int y) {
    if(start_view23){start_view23=0;return START23;}
    if(header_back_tap23(x,y))return SETTINGS23;
    if(y>=188 && y<=252 && (x<=536?x>=462:x>=691)){
        splash=(splash+(x<=536?6:1))%7;
        show_start23=1;
        save_choices23();
    }else if(x>=463 && x<762 && y>=324 && y<384){strcpy(draft22,dpDriver);return NAME23;}
    else if((x>=22 && x<432 && y>=121 && y<367) || (x>=463 && x<762 && y>=257 && y<315))start_view23=1;
    return START23;
}
static void render_start23(void) {
    if(start_view23)startArt(0);
    else refpage23(14);
}
static void render_name23(void) {
    refpage23(U_NAME);
    if(!dpEditingGreeting){dpEditingGreeting=1;refpage23(U_NAME);}
}
static int name_tap23(int x,int y) {
    size_t n=strlen(draft22);
    if(header_back_tap23(x,y))return START23;
    if(y>=130 && y<390){
        const char *keys=dpKeyRow((y-130)/65);
        int offset=x-dpKeyLeft((y-130)/65);
        if(n<16 && offset>=0 && offset/74<(int)strlen(keys)){draft22[n]=keys[offset/74];draft22[n+1]=0;}
    }else if(y>=398 && y<463 && x>=dpKeyBar[0] && x<dpKeyBar[3]){
        if(x<dpKeyBar[1]){ if(n)draft22[n-1]=0; }
        else if(x<dpKeyBar[2]){ if(n && n<16){draft22[n]=' ';draft22[n+1]=0;} }
        else{
            while(n && draft22[n-1]==' ')draft22[--n]=0;
            strcpy(dpDriver,draft22);
            show_start23=1;
            save_choices23();
            return START23;
        }
    }
    return NAME23;
}

// ---- sistema ----
static int clock_field23=1,date_field23;    // 0 hora, 1 minuto | 0 dia, 1 mês, 2 ano
static void render_datetime23(void) {
    const struct ui23_state *s=state23();
    int sec;
    char time[48]="-       --:--       +",date[48]="--/--/----";
    dpBase();
    dpTitle("Data e hora");
    int hour=s->hour,minute=s->minute;
    if((hour<0 || minute<0) && car_clock(&sec) && sec>=0 && sec<86400){hour=sec/3600;minute=sec/60%60;}
    if(hour>=0 && minute>=0)
        snprintf(time,sizeof time,"-       %02d:%02d       +",s->clock12==1?(hour+11)%12+1:hour,minute);
    if(s->day>0)snprintf(date,sizeof date,"-   %02d/%02d/%04d   +",s->day,s->month,s->year);
    row22(0,"Hora",VALUE22,time,0,1);
    check22(1,"Relógio de 12 horas",s->clock12==1);
    row22(2,"Data",VALUE22,s->day>0?date:"",0,s->date_editable>0);
}
static int datetime_tap23(int x,int y) {
    const struct ui23_state *s=state23();
    if(header_back_tap23(x,y))return SETTINGS23;
    int r=row_tap23(x,y,3);
    int left=x>=388 && x<455,right=x>=560 && x<745;
    if(r==0){
        if(left || right)ask_if23(s->time_editable>0,UI23_DO_TIME,clock_field23,left?-1:1);
        else if(x>=455){
            clock_field23=x>=508;
            notify23(clock_field23?"Ajustar minutos":"Ajustar horas");
        }
    }else if(r==1)ask_if23(s->clock12>=0,UI23_DO_CLOCK12,s->clock12!=1,0);
    else if(r==2){
        if(left || x>=590)ask_if23(s->date_editable>0,UI23_DO_DATE,date_field23,left?-1:1);
        else if(x>=455 && s->date_editable>0){
            date_field23=x<490?0:x<525?1:2;
            notify23(!date_field23?"Ajustar dia":date_field23==1?"Ajustar mês":"Ajustar ano");
        }
    }
    return DATETIME23;
}
static void render_language23(void) {
    dpBase();
    dpTitle("Idioma");
    for(int i=0;i<3;i++){
        row22(i,languages22[i],FLAG22,NULL,i,1);
        if(jLang==i)mediaIcon(OEM_TICK,700,rowY22(i)+10,39,39,0x151515);
    }
}
static int language_tap23(int x,int y) {
    if(header_back_tap23(x,y))return SETTINGS23;
    int r=row_tap23(x,y,3);
    if(r>=0){
        jLang=r;
        menu_tiles=-1;
        save_choices23();
        if(state23()->language>=0)ask23(UI23_DO_LANGUAGE,r,0);
    }
    return LANGUAGE23;
}
static int keyboard_on23(int i) {return state23()->keyboard[i]>=0?state23()->keyboard[i]:sys_kb23[i];}
static void render_kblang23(void) {
    dpBase();
    dpTitle("Idiomas adicionais do teclado");
    for(int i=0;i<3;i++){
        row22(i,languages22[i],FLAG22,NULL,i,1);
        if(keyboard_on23(i))mediaIcon(OEM_TICK,700,rowY22(i)+10,39,39,0x151515);
    }
}
static int kblang_tap23(int x,int y) {
    if(header_back_tap23(x,y))return SETTINGS23;
    int r=row_tap23(x,y,3);
    if(r<0)return KBLANG23;
    if(state23()->keyboard[r]==2)notify23("Teclado sempre ativo");
    else if(state23()->keyboard[r]>=0)ask23(UI23_DO_KEYBOARD,r,!state23()->keyboard[r]);
    else sys_kb23[r]=!sys_kb23[r];
    save_choices23();
    return KBLANG23;
}
static void render_units23(void) {
    dpBase();
    dpTitle("Unidades");
    drop22(0,"Distância",distanceUnit());
    drop22(1,"Potência",powerUnit());
    drop22(2,"Torque",torqueUnit());
}
static int units_tap23(int x,int y) {
    static const unsigned bits[]={4,1,2};
    if(header_back_tap23(x,y))return RETURN_OEM23;
    int r=row_tap23(x,y,3);
    if(r<0)return UNITS23;
    if(!r && state23()->units[0]>=0){          // a central guarda; a tela segue a resposta
        int code=!(unitMask&4);
        ask23(UI23_DO_UNIT,0,code);
        if(state23()->units[1]>=0)ask23(UI23_DO_UNIT,1,code);
    }else unitMask^=bits[r];
    save_choices23();
    return UNITS23;
}
static void render_reset23(void) {
    static const struct row23 rows[]={{"Cancelar",PLAIN22,NULL,0,1},{"Restaurar a interface UI23",PLAIN22,NULL,0,1}};
    rows23("Configurações de fábrica",rows,2);
}
// The colors of the unit as delivered, with no hidden choice left behind.
static void original_colors23(void){menuTone=-1;manualHue=0;automatic=0;}
static int reset_tap23(int x,int y) {
    if(header_back_tap23(x,y))return SETTINGS23;
    int r=row_tap23(x,y,2);
    if(r==1){                                  // só escolhas da interface, nada da central
        dpInit();
        reset_home23();
        original_colors23();brightness=8;jLang=0;unitMask=0;splash=0;
        memset(sys_kb23,0,sizeof sys_kb23);
        dpDriver[0]=0;nPages=current=0;show_start23=0;dpLoop=1;dpSeconds=5;
        individual[0]=individual[1]=individual[2]=2;
        updateHue();
        menu_tiles=-1;
        save_choices23();
        notify23("Interface restaurada");
    }
    return r<0?RESET23:SETTINGS23;
}
static void render_moreopt23(void) {
    static const struct row23 rows[]={{"Cronômetro",PLAIN22,NULL,0,1},{"Modo de condução",PLAIN22,NULL,0,1},
        {"Dados de viagem",PLAIN22,NULL,0,1},{"Minhas páginas",PLAIN22,NULL,0,1},
        {"Climatização",PLAIN22,NULL,0,1},{"Diagnóstico do veículo",PLAIN22,NULL,0,1}};
    rows23("Mais opções",rows,6);
}
static int moreopt_tap23(int x,int y) {
    static const int target[]={LAPTIMER23,MODE23,TRIPRESET23,MYPAGE23,CLIMATE23,STATUS23};
    if(header_back_tap23(x,y))return RETURN_OEM23;
    int r=row_tap23(x,y,6);
    return r<0?MOREOPT23:target[r];
}
// Lista completa de 18-sistema: a grade da primeira tela e as linhas seguintes.
static const struct { const char *title; int target; } system_rows23[]={
    {NULL,0},{NULL,0},{"Idioma",LANGUAGE23},{"Idiomas adicionais do teclado",KBLANG23},{"Unidades",UNITS23},
    {"Transferência de dados de dispositivos móveis",-1},{"Comando de voz",-1},{"Remover com segurança",MEDIASET23},
    {"Configurações de fábrica",RESET23},{"Bluetooth",BTSET23},{"WLAN",-1},{"Car-Net",ONLINE23},
    {"Informações do sistema",SYSINFO23},{"Direitos autorais",CREDITS23},{"Assistente de configuração",-1},
    {"Mais opções",MOREOPT23}};
enum { SYSTEM_ROWS23=sizeof system_rows23/sizeof *system_rows23 };
static void render_settings23(void) {
    static const char *const cells[4]={"Tela","Personalizar HOME","Data e hora","Tela de inicialização"};
    dpBase();
    header23("Configurações do sistema");
    for(int i=0,rows=list_open23(SYSTEM_ROWS23,6);i<rows;i++){
        int n=i+list_first23;
        if(n<2)for(int side=0;side<2;side++){
            int x=26+side*363;
            dpGray(x,rowY22(i),356);
            text22(x+20,rowY22(i),324,cells[2*n+side],0x191919);
        }
        else if(n==2)row22(i,"Idioma",FLAG22,NULL,jLang,1);
        else if(n==5)row22(i,system_rows23[n].title,CHECK22,NULL,0,0);
        else row22(i,system_rows23[n].title,PLAIN22,NULL,0,system_rows23[n].target>=0);
    }
    list_close23();
    rail23(SYSTEM_ROWS23);
}
static int settings_from23=MORE23;    // where the gears were touched
static int settings_tap23(int x,int y) {
    if(header_back_tap23(x,y))return settings_from23;
    int r=row_tap23(x,y,SYSTEM_ROWS23);
    if(r<0)return SETTINGS23;
    if(r==0)return x<404?COLORS23:PERSONALIZE_HOME23;
    if(r==1)return x<404?DATETIME23:START23;
    if(system_rows23[r].target<0){unavailable23();return SETTINGS23;}
    return system_rows23[r].target;
}

// Everything the renderer keeps for itself out of a new host state.
static void accept_state23(uint64_t now) {
    if(!in_standby(&reports,now)) {
        // The same readings the bus sends only on change or once a minute.
        if(car23.audio[0]>=0 && car23.audio[0]<=30){reports.level_known=1;reports.level=car23.audio[0];}
        if(car23.audio[4]==0 || car23.audio[4]==1){reports.mute_known=1;reports.mute_on=car23.audio[4];}
        struct sample *clock=&reports.field[CLOCK_SECONDS];
        if(car23.hour>=0 && car23.hour<24 && car23.minute>=0 && car23.minute<60 && clock->expires<=now+STATE_MS23)
            *clock=(struct sample){car23.hour*3600+car23.minute*60,now+STATE_MS23};
    }
    if(car23.units[0]==0 || car23.units[0]==1)unitMask=(unitMask&~4u)|(car23.units[0]?4u:0u);
    if(car23.clock12>=0)dpClock12=car23.clock12==1;
    btEnabled=car23.bt_power!=0;
}
#endif
