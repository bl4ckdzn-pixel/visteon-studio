#ifndef JETTA_PAGES23_H
#define JETTA_PAGES23_H
// Private ARM views. No preview click handlers, trip counters, radio presets,
// fabricated drive profiles or writes to any OEM service.
struct observations23 {
    struct ui23_trip trip[3];
    uint64_t range_at;
    int range_seen,range_km;
    uint64_t instant_at;
    unsigned instant_seen,instant_unit,instant10;
    uint64_t mode_at;
    unsigned trips, has_mode;
    int mode;
};
static struct observations23 observed;
static int photo23;
static ui23_request request23;
static int recent23(uint64_t now,uint64_t t) {return now>=t && now-t<10000;}

// The remaining range is common to the car, not stored per trip memory.
static void update_range23(uint64_t time,int km) {
    if(observed.range_seen && time<=observed.range_at)return;
    observed.range_seen=1;
    observed.range_at=time;
    observed.range_km=km;
}

static void draw_instant23(uint64_t now) {
    // Never pair raw CAN values with units from a different source.
    unsigned code,rate;
    if(observed.instant_seen && now>=observed.instant_at && now-observed.instant_at<2500){
        code=observed.instant_unit;
        rate=observed.instant10;
    }else if(available(&reports,MFA1_RATE,now) && available(&reports,MFA1_UNIT,now)){
        code=reports.field[MFA1_UNIT].value;
        rate=reports.field[MFA1_RATE].value;
    }else return;
    const char *unit;
    switch(code){
        case 1:unit="l/100 km";break;
        case 2:unit="km/l";break;
        case 8:unit="l/h";break;
        default:return;
    }
    char text[48];
    snprintf(text,sizeof text,"Atual  %u,%u %s",rate/10,rate%10,unit);
    vt(456,220,text,1,0xffffff);
}

static void paging_title23(const char *title) {
    vc(400,53,title,1,0xffffff);
    for(int i=0;i<2;i++){
        int cx=i?752:48;
        bBorder(cx-26,48,52,49,0xc1c1c1);
        smallIcon(dpArtArrowUp,cx,72,27,i?1:3,0xffffff);
    }
}

static void footer23(const char *l,const char *r) {
    box(0,398,800,82,0);
    box(0,398,800,2,dpAccent());
    if(l)vc(200,425,l,0,0xffffff);
    if(r)vc(600,425,r,0,0xffffff);
    if(l && r)box(399,410,1,57,0x48484a);
}

static void show_trip23(int n,uint64_t now) {
    dpBase();
    paging_title23(dpJourneys[n]);
    const struct ui23_trip *t=&observed.trip[n];
    int ok=(observed.trips&(1u<<n)) && recent23(now,t->sampled_ms);
    char distance[32]="-- km",time[32]="--:-- h",mean[32]="-- km/h",rate[32]="-- km/l",range[32]="-- km";
    if(ok){
        snprintf(distance,sizeof distance,"%u,%u km",t->km10/10,t->km10%10);
        snprintf(time,sizeof time,"%u:%02u h",t->minutes/60,t->minutes%60);
        snprintf(mean,sizeof mean,"%u km/h",t->average_kmh);
        snprintf(rate,sizeof rate,"%u,%u km/l",t->km_per_l10/10,t->km_per_l10%10);
    } else if(n==UI23_START || n==UI23_LONG) {
        struct pq_trip23 pq=pq_trip23(&reports,n==UI23_LONG,now);
        if(pq.km>=0)snprintf(distance,sizeof distance,"%d km",pq.km);
        if(pq.minutes>=0)snprintf(time,sizeof time,"%d:%02d h",pq.minutes/60,pq.minutes%60);
        if(pq.kmh>=0)snprintf(mean,sizeof mean,"%d km/h",pq.kmh);
        if(pq.km_l10>=0)snprintf(rate,sizeof rate,"%d,%d km/l",pq.km_l10/10,pq.km_l10%10);
    }
    const struct ex_sample23 *cycle=&ex23.field[EX_REFUEL];
    if(n==UI23_FUEL && ex_fresh23(cycle,EX_REFUEL,now) && (!ok || cycle->time>t->sampled_ms)){
        unsigned tenths=(unsigned)(cycle->value*10+.5);
        snprintf(rate,sizeof rate,"%u,%u km/l",tenths/10,tenths%10);
    }
    if(observed.range_seen && observed.range_km>=0 && recent23(now,observed.range_at))
        snprintf(range,sizeof range,"%d km",observed.range_km);
    dpRight(310,128,distance,1,0xffffff);
    dpRight(310,174,time,1,0xffffff);
    for(int i=0;i<2;i++) {
        vt(456,128+46*i,"Média",1,0xffffff);
        vt(456+measure("Média",1)+11,128+46*i,i?rate:mean,1,0xffffff);
    }
    draw_instant23(now);
    sprite(dpArtRoad,0,294,-1);
    dpCar(dpProfile,267,340,DP_TRIP_WIDTH);
    dpRight(707,295,range,1,0xffffff);
    sprite(dpArtFuel,716,287,0xffffff);
    footer23("Estado do veículo","Sport");
}

static void show_profile23(uint64_t now) {
    static const B8Sprite scenes[]={dpScene0,dpScene1,dpScene2,dpScene3,dpScene4};
    dpBase();
    vc(400,54,"Modo de condução",1,0xffffff);
    if(observed.has_mode && recent23(now,observed.mode_at)){
        sprite(scenes[observed.mode],10,96,-1);
        vc(400,440,modes[observed.mode],0,0xffffff);
    }else{
        dpCar(dpFront,400,335,508);
        dpReflection(146,654,335,68);
        vc(400,427,"Perfil de condução indisponível",0,0xb4b6bd);
    }
}
static void show_balance23(uint64_t now) {
    // The page uses the cabin artwork of the UI23 editor. The cursor only
    // indicates a reported position. The OEM audio page owns adjustments.
    dpBase();
    grad(0,42,800,228,0x050507,0x212224);
    grad(0,270,800,210,0x212224,0x050507);
    dpBalanceCabin();
    for(int j=-10;j<=10;j+=2) {
        for(int y=92;y<=460;y++)alpha_px(DP_BAL_X+j*DP_BAL_DX,y,0xffffff,j?23:72);
        for(int x=100;x<=700;x++)alpha_px(x,DP_BAL_Y+j*DP_BAL_DY,0xffffff,j?23:72);
    }
    int known=available(&reports,BAL_RIGHT,now) && available(&reports,BAL_REAR,now);
    if(known){
        int x=DP_BAL_X+reports.field[BAL_RIGHT].value*10*DP_BAL_DX/9;
        int y=DP_BAL_Y+reports.field[BAL_REAR].value*10*DP_BAL_DY/9;
        box(x-1,85,2,395,0x489bff);box(83,y-1,634,2,0x489bff);
        dpDot(x,y,16,0xffffff);dpDot(x,y,13,0x489bff);
    }
    box(0,42,800,37,0x050507);
    vc(400,48,known?"Balanço - Fader":"Balanço - Fader · sem dados",0,0xffffff);
    smallIcon(dpArtArrowUp,46,62,27,3,0xffffff);
}
static void show_photo23(void) {
    const B8Sprite photos[]={dpFront,dpProfile,dpRear,dpCabinFront};
    dpBase();
    paging_title23(dpShots[photo23]);
    grad(0,100,800,150,0x030304,0x23272b);
    grad(0,250,800,230,0x23272b,0);
    B8Sprite img=photos[photo23];
    if(photo23==3)dpVehicleSprite(img,48,109,704,352);
    else{
        int width=photo23==1?646:568;
        dpCar(img,400,386,width);
        dpReflection(400-width/2,400+width/2,386,59);
    }
    for(int i=0;i<4;i++)dpDot(370+20*i,468,4,i==photo23?0xffffff:0x575757);
}
static void show_radio23(uint64_t now) {
    dpBase();
    vc(400,53,"Rádio",1,0xffffff);
    grad(0,100,800,145,0x030304,0x202024);
    grad(0,245,800,150,0x202024,0x030304);
    sprite(dpArtRadio,90,175,-1);
    const struct radio23 *r=&reports.radio;
    char tuning[32]="--";
    int known=now<reports.radio_until;
    if(known){
        if(!r->fm)snprintf(tuning,sizeof tuning,"%u kHz",r->khz);
        else if(r->khz%100)snprintf(tuning,sizeof tuning,"%u,%02u MHz",r->khz/1000,r->khz%1000/10);
        else snprintf(tuning,sizeof tuning,"%u,%u MHz",r->khz/1000,r->khz%1000/100);
    }
    vc(510,145,known?(r->fm?"FM":"AM"):"Sintonia",0,0xdedede);
    vc(510,190,tuning,2,0xffffff);
    if(known && *r->station)vc(510,267,r->station,1,0xffffff);
    footer23("Som","Rádio original");
}
static void show_playback23(uint64_t now) {
    static const char *const sources[]={"CD","USB","Cartão SD","iPod"};
    dpBase();
    vc(400,53,"Mídia",1,0xffffff);
    grad(0,100,800,145,0x030304,0x202024);
    grad(0,245,800,150,0x202024,0x030304);
    sprite(dpArtMedia,75,166,-1);
    const struct media23 *m=&reports.media;
    if(now<reports.media_until && m->device<4){
        vc(500,139,sources[m->device],1,0xffffff);
        vc(500,200,m->playing?"Reproduzindo":"Em pausa",1,0xffffff);
        box(276,282,450,5,0x606068);
        char text[32];
        snprintf(text,sizeof text,"%u:%02u",m->elapsed/60,m->elapsed%60);
        vt(276,299,text,0,0xffffff);
        if(m->total) {
            box(276,282,(int)(450u*m->elapsed/m->total),5,dpAccent());
            snprintf(text,sizeof text,"%u:%02u",m->total/60,m->total%60);
            dpRight(726,299,text,0,0xffffff);
        }
    }else vc(500,205,"Sem dados de reprodução",0,0xb4b6bd);
    footer23("Som","Mídia original");
}
static int draw_page23(uint64_t now) {
    car_use_vmf(&reports,1,now);
    switch(page){
    case SETTINGS23:render_settings23();break;
    case PHOTOS23:show_photo23();break;
    case TUNER23:show_radio23(now);break;
    case PLAYBACK23:show_playback23(now);break;
    case MODE23:show_profile23(now);break;
    case BALANCE23:show_balance23(now);break;
    case TRIP_START23:case TRIP_FUEL23:case TRIP_LONG23:show_trip23(page-TRIP_START23,now);break;
    default:
        if(!render(&reports,1,now,page))return 0;
        if(page==AUDIO23)footer23("Balanço - Fader","Som original");
        if(page==VEHICLE23)footer23("Dados de condução","Sport");
        return 1;
    }
    return save_surface();
}

static int handoff23(enum ui23_destination destination) {
    uint64_t id=active_grant;
    ui23_background();
    // An intent is not an input event. Never proxy a tap from our menu to
    // the original program. Only the host decides whether to open a feature.
    if(id && request23)request23(host.ctx,destination);
    return -1;
}
static int route_private23(int x,int y,uint64_t now) {
    if(y<42)return panel_tap23(page,x,y);
    if(page==HOME23)return home_tap23(x,y);
    if(page==SETTINGS23)return settings_tap23(x,y);
    if(page==AUDIO23 && y>=400)return x<400?BALANCE23:handoff23(UI23_SOUND);
    if(page==BALANCE23 && x<100 && y<100)return AUDIO23;
    if(page==TUNER23 && y>=400)return x<400?AUDIO23:handoff23(UI23_RADIO);
    if(page==PLAYBACK23 && y>=400)return x<400?AUDIO23:handoff23(UI23_MEDIA);
    if(page==VEHICLE23 && y>=400)return x<400?TRIP_START23:SPORT23;
    if(page==SPORT23 && x>=545 && x<745 && y>=120 && y<390) {
        next_aux23(now);
        return SPORT23;
    }
    int trip=page>=TRIP_START23 && page<=TRIP_LONG23;
    if(trip && y>=400)return x<400?VEHICLE23:SPORT23;
    if((trip || page==PHOTOS23) && y<105 && (x<96 || x>=704)){
        int step=x<96?-1:1;
        if(trip)return TRIP_START23+(page-TRIP_START23+step+3)%3;
        photo23=(photo23+step+4)%4;
        return PHOTOS23;
    }
    if((page==MENU23 || page==MORE23) && x>=55 && x<745 && (x-55)%180<150 &&
        y>=51 && y<395 && (y-51)%194<150) {
        int tile=(page==MORE23?8:0)+(y-51)/194*4+(x-55)/180;
        switch(tile) {
        case 0:return now<reports.radio_until?TUNER23:handoff23(UI23_RADIO);
        case 1:return now<reports.media_until?PLAYBACK23:handoff23(UI23_MEDIA);
        case 2:return handoff23(UI23_ONLINE);
        case 3:return handoff23(UI23_CONNECT);
        case 4:return handoff23(UI23_PHONE);
        case 5:return VEHICLE23;
        case 6:return handoff23(UI23_NAV);
        case 7:return handoff23(UI23_TRAFFIC);
        case 8:return handoff23(UI23_TV);
        case 9:photo23=0;return PHOTOS23;
        case 10:return SETTINGS23;
        case 11:return MODE23;
        case 12:return AUDIO23;
        }
    }
    return panel_tap23(page,x,y);
}
#endif
