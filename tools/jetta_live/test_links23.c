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
