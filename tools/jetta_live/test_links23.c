// Orders that need a second tap (clear a trip, restore the sound) and the
// phone reported on the USB port. All data here is synthetic.
// Usage: test_links23 font.raw discover.raw [directory for PPM images]
#define VST_PAGES23_TEST
#include "surface23.c"
#include <assert.h>

static struct { uint64_t now,grant; } f={100,0};
static uint8_t picture[800*480*3];
static struct ui23_state st;
static uint64_t ms(void *p){(void)p;return f.now;}
static uint64_t granted(void *p){(void)p;return f.grant;}
static int show(void *p,uint64_t s,const uint8_t *rgb,uint64_t u){(void)p;(void)s;(void)u;memcpy(picture,rgb,sizeof picture);return 1;}
static void release(void *p,uint64_t s){(void)p;(void)s;}
static void report(uint8_t group,uint8_t event,const uint8_t *data,size_t n){
    uint8_t b[64]={2};
    b[20]=group;b[21]=event;b[24]=(uint8_t)n;memcpy(b+26,data,n);
    ui23_receive(b,26+n);
}
#define REPORT(g,e,...) do{const uint8_t d[]={__VA_ARGS__};report(g,e,d,sizeof d);}while(0)
static int driving=-1;                                  // km/h x100, -1 = not reported
static void readings(void){
    if(driving>=0)REPORT(16,3,6,(uint8_t)(driving>>8),(uint8_t)driving,0);
    REPORT(112,1,1,255,255,255,255);REPORT(112,1,3,255,255,255,255);
    REPORT(198,0,1,0,0xae,0,0,0,0);REPORT(162,6,0,0,0,0,0,0,0);
}
static void draw(int offered){
    readings();
    st.sampled_ms=f.now;
    if(offered)assert(ui23_update_state(&st));
    assert(ui23_draw());
}
static uint64_t sum(void){uint64_t h=1469598103934665603u;for(size_t i=0;i<sizeof picture;i++)h=(h^picture[i])*1099511628211u;return h;}
static int blank(void){for(size_t i=0;i<sizeof picture;i++)if(picture[i])return 0;return 1;}
static void tap(int x,int y){
    f.now+=100;draw(1);
    ui23_touch(1,UI23_DOWN,x,y);f.now+=60;ui23_touch(1,UI23_UP,x,y);
    f.now+=40;draw(1);
    while(ui23_animating()){f.now+=60;draw(1);}
}
static uint64_t open23(int p){
    ui23_test_page(p);notice_until23=0;last_touch23=f.now;
    do{f.now+=100;draw(1);}while(ui23_animating());          // footer up, nothing moving
    return sum();
}
static void pass(int ms23){for(;ms23>0;ms23-=100){f.now+=100;draw(1);}}
static void awake(void){last_touch23=f.now;draw(1);}   // footer already in view
static int none(void){struct ui23_order o;return !ui23_take_order(&o);}
static int took(enum ui23_command c,int a){struct ui23_order o;return ui23_take_order(&o) && o.command==c && o.a==a && none();}
static void save(const char *dir,const char *name){
    char path[600];
    if(!dir)return;
    snprintf(path,sizeof path,"%s/%s.ppm",dir,name);
    FILE *o=fopen(path,"wb");assert(o);
    fputs("P6\n800 480\n255\n",o);fwrite(picture,1,sizeof picture,o);fclose(o);
}

// The mark of the color page always names the color of the whole interface.
static int marked23(int i){
    int x=26+68*i-list_px23();
    if(x<0 || x+COLOR_W23>800)return 0;
    const uint8_t *p=picture+(COLOR_TOP23*800+x)*3,*q=p+(3*800+3)*3;
    return !memcmp(p+6,"\xff\xff\xff",3) && !memcmp(q+9,"\0\0\0",3);
}
static void swipe(int from,int to,int y,int ms23){
    f.now+=300;draw(1);
    ui23_touch(1,UI23_DOWN,from,y);
    for(int i=1;i<=8;i++){f.now+=ms23/8;ui23_touch(1,UI23_MOVE,from+(to-from)*i/8,y);draw(1);}
    ui23_touch(1,UI23_UP,to,y);
}
static void still(void){do{f.now+=16;draw(1);}while(ui23_animating());}
static void check_colors(const char *dir){
    original_colors23();updateHue();
    ui23_test_page(SETTINGS23);awake();
    tap(120,100);assert(page==COLORS23);save(dir,"cores-azul");
    assert(dpAccent()==0x489bff && accents[bstyle]==0x489bff && marked23(ORIGINAL_COLOR23));
    // To the start: the strip follows the finger, stops on a whole color, picks nothing.
    for(int i=0;i<4;i++){swipe(100,700,105,160);still();assert(list_px23()%68==0);}
    assert(list_px23()==0 && page==COLORS23 && menuTone==-1);save(dir,"cores-inicio");
    swipe(600,300,105,800);int px=list_px23();assert(px>200 && px<=300);save(dir,"cores-arrastando");
    still();assert(list_px23()%68==0 && menuTone==-1);
    // While it moves only the strip is painted: same picture as a whole page.
    ui23_touch(1,UI23_DOWN,600,105);
    for(int i=1;i<=5;i++){f.now+=16;ui23_touch(1,UI23_MOVE,600-30*i,105);draw(1);}
    assert(scroll23.on && clean23);
    static uint8_t moving[sizeof picture];memcpy(moving,picture,sizeof moving);
    px=list_px23();full_at23=0;f.now+=101;draw(1);
    assert(full_at23==f.now && list_px23()==px && !memcmp(moving,picture,sizeof moving));
    ui23_touch(1,UI23_UP,450,105);still();
    // Up and down, or below the strip, nothing slides.
    px=list_px23();swipe(600,300,300,160);still();assert(list_px23()==px && menuTone==-1);
    for(int i=0;i<4;i++){swipe(700,100,105,160);still();}
    assert(list_px23()==68*(COLORS_TOTAL23-COLORS_SHOWN23));save(dir,"cores-fim");
    for(int i=0;i<COLORS_TOTAL23;i++){
        list_first23=i<COLORS_SHOWN23?0:COLORS_TOTAL23-COLORS_SHOWN23;
        if(i>=COLORS_SHOWN23 && i<COLORS_TOTAL23-COLORS_SHOWN23)list_first23=i-5;
        unsigned want=i==ORIGINAL_COLOR23?0x489bff:fade(0,tones[FIRST_TONE23+i],102+brightness*17);
        for(int x=0;x<COLOR_W23;x+=12)for(int y=0;y<COLOR_H23;y+=17){
            tap(26+68*i-list_px23()+x,COLOR_TOP23+y);
            assert(page==COLORS23 && color_now23()==i && dpAccent()==want && accents[bstyle]==want);
        }
        for(int k=0;k<COLORS_TOTAL23;k++)assert(marked23(k)==(k==i));
        for(int k=0;k<i;k++)assert(tones[FIRST_TONE23+k]!=tones[FIRST_TONE23+i]);
        if(i==13)save(dir,"cores-verde");
        if(i==29)save(dir,"cores-pink");
    }
    const int level=brightness,tone=menuTone;
    for(int i=0;i<5;i++){tap(160+122*i,LIGHT_TOP23+29);assert(brightness==2*i+1 && brightness/2==i && menuTone==tone);}
    tap(160+122*(level/2),LIGHT_TOP23+29);assert(brightness/2==level/2);
    tap(130,300);tap(400,450);assert(page==COLORS23 && menuTone==tone);      // the preview is not a button
    for(jLang=1;jLang<3;jLang++){f.now+=200;draw(1);save(dir,jLang==1?"cores-en":"cores-es");}
    jLang=0;
    uint8_t saved[UI23_PREFERENCES];
    for(int i=-1;i<FIRST_TONE23+COLORS_TOTAL23;i++){
        menuTone=i;unsigned size=ui23_preferences(saved);menuTone=30;
        assert(ui23_restore_preferences(saved,size) && color_now23()>=0);
        if(i<0 || i>=FIRST_TONE23)assert(menuTone==i);
    }
    // The ten of the older versions: blue, red, green, orange, white, turquoise, purple, pink, yellow, cyan.
    uint8_t seen[10];
    static const uint8_t near[10]={20,0,13,4,30,16,25,29,8,18};
    for(int h=0;h<10;h++){
        menuTone=-2;manualHue=h;unsigned size=ui23_preferences(saved);
        assert(ui23_restore_preferences(saved,size) && !manualHue);
        printf("%s%s",color_names23[color_now23()],h<9?", ":"\n");
        seen[h]=color_now23();
    }
    assert(!memcmp(seen,near,sizeof near));
    original_colors23();updateHue();
    tap(745,30);assert(page==SETTINGS23 && list_px23()==0);
    struct ui23_order o;while(ui23_take_order(&o))assert(o.command==UI23_DO_BACKLIGHT || o.command==UI23_DO_STORE);
}

static int popup(void){return climate_visible23(&panel_climate23,f.now);}
static int moving(void){                  // distinct pictures in one second
    int n=0;uint64_t last=0;
    for(int i=0;i<30;i++){f.now+=33;draw(1);uint64_t h=sum();n+=h!=last;last=h;}
    return n;
}
// Seat heater and climate, from the unit's own readings of the car.
static void check_climate(const char *dir){
    const struct ui23_state before=st;
    open23(MENU23);
    for(int i=0;i<50;i++){f.now+=100;draw(1);}
    const uint64_t menu=sum();
    st.seat_ready[0]=st.seat_ready[1]=1;st.seat[0]=st.seat[1]=0;
    f.now+=100;draw(1);assert(!popup() && ui23_seats_known());            // baseline only
    for(int side=0;side<2;side++)for(int level=3;level>=0;level--){
        st.seat[side]=level;f.now+=100;draw(1);
        assert(popup() && panel_climate23.current.event==(side?UI23_SEAT_R:UI23_SEAT_L));
        assert(panel_climate23.current.heat[side]==level);
        int n=moving();assert(level || st.seat[!side]?n>15:n<4);
        if(level==3)save(dir,side?"aviso-banco-direito":"aviso-banco-esquerdo");
        if(!level)save(dir,"aviso-banco-desligado");
    }
    for(int i=0;i<45;i++){f.now+=100;draw(1);}
    assert(!popup() && page==MENU23 && sum()==menu);                      // gone after four seconds
    st.seat_ready[1]=0;st.seat[0]=2;f.now+=100;draw(1);assert(!popup() && !ui23_seats_known());

    st=before;
    st.climate_ready=st.climate_power=1;st.climate_sync=0;st.automatic=0;st.flow=1;
    st.temp10[0]=st.temp10[1]=210;
    f.now+=100;draw(1);assert(!popup());
    static const struct {int event;const char *name;} steps[]={{UI23_TEMP_L,"aviso-temperatura"},{UI23_TEMP_R,"aviso-temperatura-d"},
        {UI23_AUTO,"aviso-auto"},{UI23_GLASS,"aviso-vidro"},{UI23_FEET,"aviso-pes"},{UI23_SYNC,"aviso-sync"},{UI23_POWER,"aviso-desligado"}};
    for(int i=0;i<7;i++){
        switch(i){
        case 0:st.temp10[0]=225;break;
        case 1:st.temp10[1]=190;break;
        case 2:st.automatic=1;break;
        case 3:st.flow=5;break;
        case 4:st.flow=7;break;
        case 5:st.climate_sync=1;break;
        case 6:st.climate_power=0;break;
        }
        f.now+=100;draw(1);
        assert(popup() && panel_climate23.current.event==steps[i].event);
        int n=moving();assert(i<6?n>15:1);
        save(dir,steps[i].name);
    }
    assert(!cabin23.sampled_ms);                                          // no invented blower stage
    for(int i=0;i<45;i++){f.now+=100;draw(1);}
    assert(!popup());
    open23(CLIMATE23);st.temp10[0]=200;f.now+=100;draw(1);assert(!popup()); // the page shows it itself
    st.temp10[0]=-1;st.climate_ready=0;f.now+=100;draw(1);assert(!popup());
    open23(MENU23);st=before;f.now+=100;draw(1);assert(!popup());
}
// A/C, blower, recirculation and rear window, as the bridge hears them.
static void air_packet(int has,int on,int fan){
    struct car_climate c={(uint8_t)has,(uint8_t)on,(uint8_t)fan};uint8_t p[CAR_PACKET];
    static uint16_t n;car_pack_climate(p,&c,n++);assert(ui23_car_link(p,f.now));
}
static void check_bridge_air(const char *dir){
    const struct ui23_state before=st;
    const int all=31,fan=CAR_AIR_FAN;
    assert(!link_stage23(0,3) && link_stage23(1,0)==1 && link_stage23(100,0)==7 && link_stage23(43,0)==3);
    assert(link_stage23(50,3)==3 && link_stage23(50,4)==4 && link_stage23(60,3)==4);   // no flicker between bars
    open23(MENU23);for(int i=0;i<50;i++){f.now+=100;draw(1);}
    st.climate_ready=st.climate_power=1;st.climate_sync=0;st.automatic=0;st.flow=1;st.temp10[0]=st.temp10[1]=210;
    f.now+=100;air_packet(all,fan,43);draw(1);assert(!popup());                        // baseline only
    f.now+=100;draw(1);assert(!popup());
    static const struct {int on,fan,event;const char *name;} steps[]={
        {16|1,43,UI23_AC,"aviso-ac"},{16|1|4,43,UI23_RECIRC,"aviso-recirculacao"},
        {16|1|4|2,43,UI23_REAR,"aviso-vidro-traseiro"},{16|1|4|2,86,UI23_FAN,"aviso-ventilador"},{16|4|2,86,UI23_AC,"aviso-ac-desligado"}};
    for(int i=0;i<5;i++){
        f.now+=100;air_packet(all,steps[i].on,steps[i].fan);draw(1);
        const struct ui23_climate *c=&panel_climate23.current;
        assert(popup() && c->event==steps[i].event && !panel_climate23.from_state);
        assert(c->ac==(steps[i].on&1) && c->recirc==!!(steps[i].on&4) && c->rear==!!(steps[i].on&2) && c->fan==(i<3?3:6));
        moving();save(dir,steps[i].name);
    }
    assert(!cabin23.sampled_ms);
    for(int i=0;i<45;i++){f.now+=100;air_packet(all,16|4|2,86);draw(1);}
    assert(!popup());
    st.automatic=1;f.now+=100;draw(1);assert(popup());
    for(int i=0;i<45;i++){f.now+=100;air_packet(all,16|4|2,86);draw(1);}
    f.now+=100;air_packet(all,16|4|2,30);draw(1);assert(!popup());                     // automatic blower stays quiet
    st.automatic=0;
    // The unit asks for its climate page, here the one of UI23.
    assert(ui23_select_source(f.grant,ui23_touch_generation(f.grant),UI23_CABIN));
    f.now+=100;air_packet(all,31&~8,57);draw(1);
    assert(page==CLIMATE23 && jAC && jFan==4 && dpRecirc && !dpFanUnknown && !popup());
    save(dir,"clima-ponte");
    f.now+=LINK_CLIMATE_MS;draw(1);assert(!jAC && !dpRecirc && !dpRearUntil);          // silence is not a reading
    save(dir,"clima-sem-ponte");
    open23(MENU23);st=before;f.now+=100;draw(1);
}
// The frames of the climate unit, as the adapted CAN processor delivers them.
static void air_bus(int number,int size,const uint8_t *b){
    uint8_t d[11]={0x43,(uint8_t)number,(uint8_t)size};memcpy(d+3,b,8);report(198,0,d,sizeof d);
}
static void check_vip_air(const char *dir){
    const struct ui23_state before=st;
    open23(MENU23);
    st.climate_ready=0;st.temp10[0]=st.temp10[1]=-1;st.seat_ready[0]=st.seat_ready[1]=0;
    for(int i=0;i<50;i++){f.now+=100;draw(1);}
    uint8_t keys[8]={0x10,0x90,0,0,0x6b},seats[8]={0},flaps[8]={0x80,0,0,0x02,0,0,0,0xee};
#define BUS() do{air_bus(0,8,keys);air_bus(1,8,seats);air_bus(2,7,flaps);}while(0)
#define STEP() do{f.now+=100;BUS();draw(1);}while(0)
#define QUIET() do{for(int i=0;i<45;i++)STEP();assert(!popup());}while(0)
    STEP();assert(!popup());STEP();assert(!popup());                // baseline
    assert(vip_cabin23 && vip_seats23 && link23.stage==3);
    keys[6]=2;STEP();assert(popup() && panel_climate23.current.event==UI23_AC && panel_climate23.current.ac);
    moving();save(dir,"vip-ac");
    flaps[0]|=1;STEP();assert(panel_climate23.current.event==UI23_RECIRC && panel_climate23.current.recirc);save(dir,"vip-recirculacao");
    keys[4]=0xd7;STEP();assert(panel_climate23.current.event==UI23_FAN && panel_climate23.current.fan==6);moving();save(dir,"vip-ventilador");
    flaps[3]=6;STEP();assert(panel_climate23.current.event==UI23_FEET && panel_climate23.current.flow==3);
    keys[0]|=4;STEP();assert(panel_climate23.current.event==UI23_REAR);
    flaps[3]|=8;STEP();assert(panel_climate23.current.event==UI23_AUTO);
    keys[4]=0x30;STEP();assert(panel_climate23.current.event==UI23_AUTO);   // automatic blower stays quiet
    seats[3]=2;STEP();assert(panel_climate23.current.event==UI23_SEAT_L && dpHeat[0]==2);save(dir,"vip-banco");
    QUIET();
    // A level outside the scale, and a wrong length, are not readings.
    seats[3]=7;for(int i=0;i<3;i++)STEP();assert(!popup() && !vip_seats23);
    seats[3]=2;for(int i=0;i<2;i++)STEP();assert(!popup() && vip_seats23);
    { uint8_t bad[8]={0};air_bus(0,7,bad);air_bus(9,8,bad);f.now+=10;draw(1);assert(link23.climate.on&CAR_AIR_AC); }
    // The unit has no way to command the heater, so nothing may be sent.
    open23(CLIMATE23);STEP();assert(jAC && dpRecirc && !dpFanUnknown && dpHeat[0]==2);save(dir,"vip-pagina");
    { struct ui23_order order;while(ui23_take_order(&order)){}
      tap(60,457);assert(!ui23_take_order(&order)); }
    open23(MENU23);QUIET();
    // Silence on the bus ends every reading.
    for(int i=0;i<60;i++){f.now+=100;draw(1);}
    assert(!vip_cabin23 && !vip_seats23 && !popup() && !link_climate23(f.now).has);
    // The BAP channel alone, with the values of the Passat recording.
#define BAP(...) do{const uint8_t v[]={__VA_ARGS__};uint8_t b[8]={0};memcpy(b,v,sizeof v);air_bus(4,sizeof v,b);}while(0)
    BAP(0x30,0x5b,0x5f,0);BAP(0x30,0x61,0x5f,0);BAP(0x30,0x5c,2);BAP(0x30,0x5e,0,1,0,0);
    BAP(0x30,0x71,0);BAP(0x30,0x58,0);BAP(0x30,0x5f,0);BAP(0x30,0x65,0);
    for(int i=0;i<5;i++){f.now+=100;draw(1);}assert(!popup() && vip_cabin23 && link23.stage==2);
    BAP(0x40,0x71,1);f.now+=100;draw(1);assert(popup() && panel_climate23.current.event==UI23_AC);
    BAP(0x40,0x5c,3);f.now+=100;draw(1);assert(panel_climate23.current.event==UI23_FAN && panel_climate23.current.fan==3);
    BAP(0x40,0x5b,0x64,0);f.now+=100;draw(1);
    assert(panel_climate23.current.event==UI23_TEMP_L && climate_label23(&panel_climate23.current,&panel_climate23.previous)==465);
    save(dir,"vip-temperatura");
    BAP(0x40,0x5b,0x5f,0);f.now+=100;draw(1);
    assert(climate_label23(&panel_climate23.current,&panel_climate23.previous)==405);
    BAP(0x40,0x5e,0,0,0,3);f.now+=100;draw(1);assert(panel_climate23.current.event==UI23_AUTO);
#undef BAP
#undef QUIET
#undef STEP
#undef BUS
    for(int i=0;i<720;i++){f.now+=100;draw(1);}assert(!vip_cabin23 && !popup());
    st=before;f.now+=100;draw(1);
}
// Ways in and out added by the review, and nothing sent that the unit cannot do.
static void check_ways(void){
    open23(VEHICLE23);tap(752,71);assert(page==TIREPRESS23);
    tap(750,430);assert(page==SETTINGS23);tap(745,30);assert(page==TIREPRESS23);
    open23(MORE23);tap(470,100);assert(page==SETTINGS23);tap(745,30);assert(page==MORE23);
    open23(CLIMATE23);tap(768,24);assert(page==MENU23);
    for(int p=NAV23;p<=TRAFFIC23;p++){
        open23(p);tap(60,430);assert(page==PLAYBACK23);
        open23(p);tap(750,430);assert(page==SETTINGS23);tap(745,30);assert(page==p);
        tap(400,120);assert(page==p);tap(400,338);assert(page==APPCONN23);
    }
    open23(MYPAGE23);if(!nPages){tap(400,266);assert(page==PAGESEDIT23);}
    int kept[3];memcpy(kept,individual,sizeof kept);
    open23(INDIVIDUAL23);for(int i=0;i<3;i++)tap(300,95+69*i);
    assert(none() && !memcmp(kept,individual,sizeof kept));
    // The seat buttons and the brightness reach the unit, each once.
    const struct ui23_state before=st;
    open23(CLIMATE23);tap(70,450);assert(none());                        // heater not reported: nothing is sent
    st.seat_ready[0]=st.seat_ready[1]=1;st.seat[0]=0;st.seat[1]=2;
    open23(CLIMATE23);struct ui23_order o;
    tap(70,450);assert(ui23_take_order(&o) && o.command==UI23_DO_SEAT && o.a==0 && o.b==3 && none());
    tap(740,450);assert(ui23_take_order(&o) && o.command==UI23_DO_SEAT && o.a==1 && o.b==1 && none());
    st.backlight=2;
    open23(COLORS23);while(ui23_take_order(&o)){}
    tap(160+122*4,LIGHT_TOP23+29);
    int sent=0;while(ui23_take_order(&o))if(o.command==UI23_DO_BACKLIGHT){assert(o.a==4);sent++;}
    assert(sent==1);
    st=before;f.now+=100;draw(1);
    open23(ONLINE23);tap(300,164);assert(page==ONLINE23 && none());
}
int main(int argc,char **argv){
    assert(argc>=3);
    const char *dir=argc>3?argv[3]:NULL;
    const struct ui23_host host={.milliseconds=ms,.authorized=granted,.present=show,.release=release};
    ui23_use_primary_menu();
    assert(ui23_start(&host,argv[1],argv[2]));
    REPORT(12,1,3);
    st=blank_state23();
    readings();ui23_draw();
    f.grant=1;assert(ui23_foreground(1));
    f.now+=100;draw(1);

    check_colors(dir);
    check_climate(dir);
    check_bridge_air(dir); check_vip_air(dir);
    check_ways();

    // Rows 0 and 2 clear, row 1 (since refuelling) never does.
    for(int i=0;i<3;i++){st.trip_ready[i]=1;st.trip[i].km10=1234;st.trip[i].minutes=95;st.trip[i].kmh=48;st.trip[i].km_l10=112;}
    const int row[3]={95,164,233};
    open23(TRIPRESET23);
    for(int i=0;i<3;i++){tap(300,row[i]);tap(300,row[i]);assert(none());}   // not offered
    st.trip_reset=5;
    open23(TRIPRESET23);
    tap(300,row[0]);assert(none());save(dir,"zerar-viagem");
    tap(300,row[0]);assert(took(UI23_DO_TRIP_RESET,0));
    tap(300,row[2]);assert(none());tap(300,row[2]);assert(took(UI23_DO_TRIP_RESET,2));
    tap(300,row[0]);tap(300,row[2]);assert(none());                         // another row disarms
    open23(TRIPRESET23);
    tap(300,row[1]);tap(300,row[1]);assert(none());

    // The factory reset of the sound: second tap within five seconds.
    open23(AUDIO23);
    tap(400,430);assert(none());save(dir,"restaurar-som");
    tap(400,430);assert(took(UI23_DO_SOUND_RESET,0));
    tap(400,430);for(int i=0;i<60;i++){f.now+=100;draw(1);}
    tap(400,430);assert(none());
    tap(400,265);{struct ui23_order o;assert(!ui23_take_order(&o) || o.command==UI23_DO_AUDIO);}
    tap(400,430);assert(none());                                            // the slider disarmed it

    // Nothing is drawn as connected until connect_mgr reports a phone.
    const int apps[4]={APPCONN23,ANDROIDAUTO23,CARPLAY23,MIRRORLINK23};
    uint64_t empty[4],iphone[4],android[4];
    for(int i=0;i<4;i++)empty[i]=open23(apps[i]);
    st.usb_phone=0;for(int i=0;i<4;i++)assert(open23(apps[i])==empty[i]);
    st.usb_phone=9;for(int i=0;i<4;i++)assert(open23(apps[i])==empty[i]);
    st.usb_phone=2;st.usb_apps=2;snprintf(st.usb_name,sizeof st.usb_name,"iPhone de teste");
    for(int i=0;i<4;i++){iphone[i]=open23(apps[i]);assert(iphone[i]!=empty[i]);save(dir,i==0?"app-connect-iphone":i==2?"carplay-iphone":i==1?"androidauto-iphone":"mirrorlink-iphone");}
    st.usb_phone=3;st.usb_apps=5;st.usb_name[0]=0;
    for(int i=0;i<4;i++){android[i]=open23(apps[i]);assert(android[i]!=empty[i] && android[i]!=iphone[i]);}
    st.usb_phone=0;st.usb_apps=0;
    for(int i=0;i<4;i++)assert(open23(apps[i])==empty[i]);
    // A stale state takes the phone off the page.
    open23(APPCONN23);
    for(int i=0;i<40;i++){f.now+=100;draw(0);}
    const uint64_t alone=sum();
    st.usb_phone=2;assert(open23(APPCONN23)!=alone);
    for(int i=0;i<40;i++){f.now+=100;draw(0);}
    assert(sum()==alone);

    // CarPlay from App-Connect: explain first when Bluetooth is in use.
    int kind,x,y;
    st.usb_phone=2;st.usb_apps=2;st.carplay=UI23_CP_READY;
    st.paired_count=1;st.paired[0].connected=1;
    open23(APPCONN23);awake();
    tap(400,300);assert(none() && page==APPCONN23);save(dir,"carplay-aviso-bt");
    tap(400,300);assert(took(UI23_DO_CARPLAY,1) && page==PROJECTION23 && !ui23_projecting());
    st.carplay=UI23_CP_OPENING;f.now+=100;draw(1);assert(page==PROJECTION23);save(dir,"carplay-abrindo");
    st.carplay=UI23_CP_SHOWN;f.now+=100;draw(1);assert(ui23_projecting());
    for(size_t i=0;i<sizeof picture;i++)assert(!picture[i]);
    // The knob shows the strip over the phone, also at the end of the scale.
    st.audio[0]=30;f.now+=100;draw(1);pass(3000);assert(blank() && !ui23_projection_strip());
    ui23_volume_key();f.now+=100;draw(1);
    assert(ui23_projecting() && ui23_projection_strip()==62);
    {size_t lit=0;for(size_t i=0;i<62*2400;i++)lit+=picture[i]!=0;assert(lit);}
    for(size_t i=62*2400;i<sizeof picture;i++)assert(!picture[i]);
    pass(3000);assert(blank() && !ui23_projection_strip());
    // Every contact belongs to the phone, including the corner of our own back key.
    ui23_touch(1,UI23_DOWN,780,20);ui23_touch(1,UI23_MOVE,700,30);ui23_touch(1,UI23_MOVE,600,40);ui23_touch(1,UI23_UP,600,40);
    assert(ui23_take_contact(&kind,&x,&y) && kind==1 && x==780 && y==20);
    assert(ui23_take_contact(&kind,&x,&y) && kind==2 && x==600 && y==40);
    assert(ui23_take_contact(&kind,&x,&y) && kind==3 && !ui23_take_contact(&kind,&x,&y) && page==PROJECTION23);
    // Another page covers it, lifts the finger and tells the host once a second.
    ui23_touch(1,UI23_DOWN,300,300);assert(ui23_take_contact(&kind,&x,&y) && kind==1);
    open23(HOME23);assert(!ui23_projecting());
    assert(ui23_take_contact(&kind,&x,&y) && kind==3 && x==300 && took(UI23_DO_CARPLAY,0));
    st.carplay=UI23_CP_HIDDEN;pass(1200);assert(none());
    open23(APPCONN23);awake();tap(400,300);assert(took(UI23_DO_CARPLAY,1) && page==PROJECTION23);   // no question: it already runs
    st.carplay=UI23_CP_SHOWN;f.now+=100;draw(1);assert(ui23_projecting());
    st.carplay=UI23_CP_READY;f.now+=100;draw(1);assert(page==APPCONN23 && !ui23_projecting());  // left by its car icon
    st.carplay=UI23_CP_SHOWN;f.now+=100;draw(1);assert(page==PROJECTION23);                  // opened by the phone
    st.carplay=UI23_CP_FAILED;f.now+=100;draw(1);assert(page==PROJECTION23 && !ui23_projecting());save(dir,"carplay-falhou");
    st.paired_count=0;tap(400,200);assert(took(UI23_DO_CARPLAY,1));
    // Waze never asks for CarPlay, even with the cable ready.
    st.carplay=UI23_CP_READY;pass(4000);
    open23(TV23);awake();tap(400,200);assert(none() && page==MIRROR23);
    st.usb_phone=0;st.usb_apps=0;st.carplay=UI23_CP_NONE;pass(4000);

    // Apps without a phone and without the receiver: the pages explain.
    const uint64_t still=open23(TV23);save(dir,"apps-vazio");awake();
    tap(650,200);assert(none() && page==MIRROR23 && !ui23_projecting());f.now+=100;draw(1);save(dir,"espelhar-sem-receptor");
    tap(760,30);assert(page==TV23);
    tap(400,200);assert(none() && page==MIRROR23);f.now+=100;draw(1);save(dir,"waze-sem-receptor");
    // Mirroring receiver, synthetic states. The page never claims a picture that is not there.
    st.mirror=UI23_MR_WAITING;open23(TV23);save(dir,"apps-espelho");open23(MIRROR23);save(dir,"waze-esperando");
    assert(!ui23_projecting() && none());
    st.mirror=UI23_MR_SHOWING;f.now+=100;draw(1);f.now+=100;draw(1);
    assert(ui23_projecting() && blank() && took(UI23_DO_MIRROR,1));
    f.now+=500;draw(1);assert(none());f.now+=600;draw(1);assert(took(UI23_DO_MIRROR,1));   // repeated
    tap(400,240);f.now+=100;draw(1);assert(page==TV23 && !ui23_projecting() && took(UI23_DO_MIRROR,0));
    {int k,x,y;assert(!ui23_take_contact(&k,&x,&y));}       // nothing is sent to CarPlay
    pass(2000);assert(none());
    open23(MIRROR23);assert(took(UI23_DO_MIRROR,1));st.mirror=UI23_MR_LINKED;f.now+=100;draw(1);f.now+=100;draw(1);
    assert(page==MIRROR23 && !ui23_projecting() && !blank() && took(UI23_DO_MIRROR,0));
    st.mirror=UI23_MR_OFF;
    open23(TV23);awake();tap(140,200);assert(none() && page==SPOTIFY23);
    open23(SPOTIFY23);save(dir,"spotify-sem-telefone");tap(400,350);assert(none() && page==CONNECT23);
    // Phone on Bluetooth.
    st.paired_count=1;st.paired[0].connected=1;snprintf(st.paired[0].text,sizeof st.paired[0].text,"iPhone (teste)");
    assert(open23(TV23)!=still);save(dir,"apps-bt");awake();
    open23(SPOTIFY23);save(dir,"spotify-bt-pronto");tap(400,350);assert(took(UI23_DO_SOURCE,UI23_SRC_BT));
    st.source=UI23_SRC_BT;st.playing=1;st.shuffle=1;st.repeat=0;st.elapsed=75;st.total=210;
    snprintf(st.title,sizeof st.title,"Faixa de teste");snprintf(st.artist,sizeof st.artist,"Artista de teste");
    snprintf(st.album,sizeof st.album,"Álbum de teste");
    open23(TV23);awake();tap(400,200);assert(none() && page==MIRROR23);
    open23(SPOTIFY23);save(dir,"spotify-tocando");
    tap(280,344);assert(took(UI23_DO_PREVIOUS,0));tap(400,344);assert(took(UI23_DO_PAUSE,0));tap(520,344);assert(took(UI23_DO_NEXT,0));
    tap(110,340);assert(took(UI23_DO_SHUFFLE,0));tap(690,340);assert(took(UI23_DO_REPEAT,0));
    st.elapsed=900;open23(SPOTIFY23);st.total=0;open23(SPOTIFY23);
    // The lists: opened on the tab, closed when it goes away.
    tap(400,440);assert(sp_tab23==SP_LIBRARY23);f.now+=100;draw(1);assert(took(UI23_DO_LIBRARY,UI23_LIB_OPEN));
    pass(500);assert(none());save(dir,"spotify-lendo");
    st.library=UI23_LIB_NONE;f.now+=100;draw(1);save(dir,"spotify-sem-listas");tap(300,120);assert(none());
    st.library=UI23_LIB_READY;f.now+=100;draw(1);tap(300,120);assert(none());   // empty folder
    st.library_total=9;st.library_first=4;st.library_depth=1;
    for(int i=0;i<UI23_LIBRARY_ROWS;i++){st.library_rows[i].kind=i?UI23_ROW_TRACK:UI23_ROW_FOLDER;
        snprintf(st.library_rows[i].text,sizeof st.library_rows[i].text,i?"Música de teste %d":"Pasta de teste",i);}
    st.library_rows[2].kind=UI23_ROW_PLAYING;
    f.now+=100;draw(1);save(dir,"spotify-biblioteca");
    struct ui23_order o;
    tap(300,150);assert(ui23_take_order(&o) && o.command==UI23_DO_LIBRARY && o.a==UI23_LIB_CHOOSE && o.b==5);
    tap(620,368);assert(ui23_take_order(&o) && o.a==UI23_LIB_ROWS && o.b==0);
    tap(730,368);assert(ui23_take_order(&o) && o.a==UI23_LIB_ROWS && o.b==8);
    tap(80,368);assert(took(UI23_DO_LIBRARY,UI23_LIB_UP));
    st.library_first=8;st.library_rows[1].kind=0;f.now+=100;draw(1);tap(730,368);assert(none());tap(300,150);assert(none());
    tap(700,440);f.now+=100;draw(1);assert(sp_tab23==SP_ACCOUNT23 && took(UI23_DO_LIBRARY,UI23_LIB_CLOSE));save(dir,"spotify-conta");
    tap(400,90);assert(none() && page==CONNECT23);
    open23(SPOTIFY23);tap(400,440);f.now+=100;draw(1);assert(took(UI23_DO_LIBRARY,UI23_LIB_OPEN));
    open23(HOME23);assert(took(UI23_DO_LIBRARY,UI23_LIB_CLOSE));
    st.library=UI23_LIB_CLOSED;st.library_total=0;sp_tab23=SP_PLAYING23;

    // Spotify on the radio itself, as the host reports it.
    st.source=UI23_SRC_FM;st.playing=-1;
    st.spotify=UI23_SP_WAITING;open23(SPOTIFY23);save(dir,"spotify-esperando");
    st.spotify=UI23_SP_NO_NETWORK;open23(TV23);assert(!spotify_here23());
    snprintf(st.spotify_title,sizeof st.spotify_title,"Can\xc3\xa7\xc3\xa3o de teste");snprintf(st.spotify_artist,sizeof st.spotify_artist,"Artista de teste");
    st.spotify=UI23_SP_PLAYING;open23(SPOTIFY23);save(dir,"spotify-nativo");
    tap(280,344);assert(took(UI23_DO_SPOTIFY,-1));tap(400,344);assert(took(UI23_DO_SPOTIFY,0));tap(520,344);assert(took(UI23_DO_SPOTIFY,1));
    tap(400,390);assert(none() && page==SOURCES23);          // the tuner is on: choose a media source
    st.source=UI23_SRC_USB;open23(SPOTIFY23);tap(400,390);assert(none() && page==SPOTIFY23);
    st.spotify=UI23_SP_OFF;st.source=UI23_SRC_FM;st.paired_count=0;open23(TV23);assert(!spotify_note23());

    // OBD bridge, synthetic packets.
    uint8_t p[CAR_PACKET];double v;
    struct car_engine e={.has=7,.map_kpa=180,.baro_kpa=93,.coolant=90,.load10=1000,.rpm=3000};
    last_touch23=f.now;open23(VEHDIAG23);const uint64_t unread=sum();
    car_pack_engine(p,&e,1);p[7]^=1;assert(!ui23_car_link(p,f.now));p[7]^=1;
    assert(!car_read_dial(CAR_BOOST,&v) && !car_read_dial(CAR_TORQUE,&v));
    assert(ui23_car_link(p,f.now));open23(SPORT23);save(dir,"sport-ponte");
    assert(car_read_dial(CAR_BOOST,&v) && fabs(v-.87)<1e-9 && dpEstimated);
    assert(car_read_dial(CAR_TORQUE,&v) && v>175 && v<190);
    e.load10=0;e.has=CAR_HAS_MAP;car_pack_engine(p,&e,2);assert(ui23_car_link(p,f.now));open23(SPORT23);
    assert(car_read_dial(CAR_BOOST,&v) && !car_read_dial(CAR_TORQUE,&v) && !dpEstimated);
    pass(1600);assert(!car_read_dial(CAR_BOOST,&v));                                // stale
    struct car_module m={.module=CAR_BRAKES,.result=CAR_SILENT};
    diag_sel23=3;car_pack_module(p,&m,3);assert(ui23_car_link(p,f.now));open23(VEHDIAG23);
    assert(!(inspectRead&8));const uint64_t silent=sum();
    m.result=CAR_ANSWERED;car_pack_module(p,&m,4);assert(ui23_car_link(p,f.now));
    assert(open23(VEHDIAG23)!=silent);save(dir,"manutencao-freios-ok");
    m=(struct car_module){.module=CAR_GEARBOX,.result=CAR_ANSWERED,.faults=2,.stored=2,.code={1031,532},.status={0x63,0x63}};
    diag_sel23=1;car_pack_module(p,&m,5);assert(ui23_car_link(p,f.now));open23(VEHDIAG23);save(dir,"manutencao-cambio-falha");
    e=(struct car_engine){.has=CAR_HAS_MAP|CAR_HAS_TORQUE,.map_kpa=180,.baro_kpa=93,.rpm=3000,.torque=280};
    car_pack_engine(p,&e,6);assert(ui23_car_link(p,f.now));open23(SPORT23);save(dir,"sport-escuta");
    assert(car_read_dial(CAR_TORQUE,&v) && v==280 && !dpEstimated && car_read_dial(CAR_POWER,&v) && fabs(v-87.97)<.01);
    e.torque=-31;car_pack_engine(p,&e,7);assert(ui23_car_link(p,f.now));open23(SPORT23);
    assert(car_read_dial(CAR_TORQUE,&v) && v==0);
    m=(struct car_module){.module=CAR_BRAKES,.result=CAR_LAMPS};last_touch23=f.now;
    diag_sel23=3;car_pack_module(p,&m,8);assert(ui23_car_link(p,f.now));open23(VEHDIAG23);save(dir,"manutencao-freios-sem-aviso");
    m.faults=1;car_pack_module(p,&m,9);assert(ui23_car_link(p,f.now));open23(VEHDIAG23);save(dir,"manutencao-abs");
    pass(31000);diag_sel23=0;last_touch23=f.now;assert(open23(VEHDIAG23)==unread);
    puts("CarPlay page, contacts, streaming and OBD bridge readings OK (synthetic)");
    puts("Trip and sound resets need two taps, USB phone shown only while reported OK");
    return 0;
}
