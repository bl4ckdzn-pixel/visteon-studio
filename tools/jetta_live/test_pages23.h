// Included by test_surface23.c. All events and permissions are test inputs.
#include "command23.h"
static unsigned requested;
static void request(void *ctx,enum ui23_destination destination) {
    assert(ctx==&f && f.authorized==0);
    requested|=1u<<destination;
}
static void yield_tap(int x,int y,enum ui23_destination destination) {
    requested=0;
    ui23_touch(f.serial,UI23_DOWN,x,y);
    ui23_touch(f.serial,UI23_UP,x,y);
    assert(requested==(1u<<destination) && !f.authorized);
    blocked();
    acquire();
}

// Lets a short notice expire and returns the page below it.
static uint64_t quiet23(void) {
    for(int i=0;i<23;i++){f.now+=100;readings();assert(ui23_draw());}
    return f.checksum;
}
static int take23(enum ui23_command command,int a,int b) {
    struct ui23_order o={0};
    return ui23_take_order(&o) && o.command==command && o.a==a && o.b==b;
}

// A state in which every service answers. Synthetic, for this test only.
static struct ui23_state answers23(void) {
    struct ui23_state s;
    memset(&s,0,sizeof s);
    s.sampled_ms=f.now;
    for(int i=0;i<UI23_AUDIO_VALUES;i++)s.audio[i]=9;
    s.source=UI23_SRC_FM;s.devices=0x1fe;s.seek_mode=1;s.presets_known=1;
    for(int i=0;i<UI23_PRESETS;i++)s.presets[i]=88100+200*i;
    s.station_count=-1;s.backlight=2;s.language=0;s.bt_power=1;s.clock12=0;
    s.hour=10;s.minute=8;s.day=31;s.month=12;s.year=2026;
    s.profile_ready=1;s.profile=UI23_NORMAL;s.profiles=31;
    s.range_km=s.service_days=s.service_km=s.oil_days=s.oil_km=-1;
    s.temp10[0]=s.temp10[1]=-1;
    return s;
}
static void verify_commands(void) {
    // The page is Balance and the reports of group 63 are already in place.
    struct ui23_order o;
    struct ui23_state s=answers23();
    assert(!ui23_update_state(NULL) && !ui23_take_order(NULL));
    s.sampled_ms=f.now+1;assert(!ui23_update_state(&s));      // from the future
    s.sampled_ms=f.now;assert(ui23_update_state(&s));
    s.sampled_ms=f.now-1;assert(!ui23_update_state(&s));      // out of order
    uint64_t before=f.checksum;
    assert(ui23_draw() && f.checksum!=before);                // the host's balance: centre
    tap(752,270);                                             // > : one step right
    assert(ui23_take_order(&o) && o.command==UI23_DO_AUDIO && o.a==0x0b && !ui23_take_order(&o));
    tap(752,270);                                             // too old: dropped, not late
    for(int i=0;i<16;i++){f.now+=100;readings();assert(ui23_draw());}
    assert(!ui23_take_order(&o));
    for(int i=0;i<20;i++){f.now+=100;readings();assert(ui23_draw());} // state older than 3 s
    tap(752,270);assert(!ui23_take_order(&o));                // back to "no answer"
    assert(quiet23()==before);                                // group 63 again
    // Preferences: complete, checksummed, and refused as a whole when damaged.
    uint8_t saved[UI23_PREFERENCES],bad[UI23_PREFERENCES],again[UI23_PREFERENCES];
    unsigned size=ui23_preferences(saved);
    assert(size && size<=UI23_PREFERENCES && ui23_restore_preferences(saved,size));
    assert(ui23_preferences(again)==size && !memcmp(saved,again,size));
    for(unsigned i=0;i<size;i++){
        memcpy(bad,saved,size);bad[i]^=0x20;
        assert(!ui23_restore_preferences(bad,size));
    }
    assert(!ui23_restore_preferences(saved,size-1) && !ui23_restore_preferences(NULL,size));
    assert(ui23_preferences(again)==size && !memcmp(saved,again,size));
    puts("Orders: fresh state only, one tap one order, expiry, and preferences round trip OK");
}

// This program repaints a few times per second, not once per bus report.
static int paint23(void) {
    f.now+=100;
    readings();
    return ui23_draw();
}
static void verify_primary_menu(const struct ui23_host *host,const char *font,const char *atlas) {
    ui23_use_primary_menu();
    longest=5000;
    assert(ui23_start(host,font,atlas));
    // The factory page manager owns the display here. Missing gear or parking
    // reports are not a reason to leave the page.
    assert(ui23_vehicle_status()==UI23_CLEAR);
    readings();
    assert(!ui23_draw_granted()); // A menu preference never grants input or video.
    acquire();
    requested=0;
    ui23_set_request_handler(request);
    const uint64_t menu=f.checksum,grant=f.serial;
    uint64_t views[13];
    assert(tap(748,24)==menu);
    for(int i=0;i<13;i++) {
        if(i==8)assert(tap(430,442)!=menu);
        uint64_t parent=f.checksum;
        views[i]=tap(130+180*(i%4),125+194*((i/4)%2));
        assert(views[i]!=parent && views[i]!=menu);
        for(int j=0;j<i;j++)assert(views[i]!=views[j]);
        assert(tap(748,24)==parent && !requested && f.authorized==grant);
    }
    assert(tap(748,24)==menu);
    assert(tap(130,125)==views[0] && tap(615,440)==views[1]);
    // Som (views[12]) abre Configurações de som; a Mídia não tem atalho para ela.
    assert(tap(748,24)==views[0] && tap(748,24)==menu && !requested);
    assert(tap(310,319)==views[5]);
    tap(125,440);tap(747,73);tap(747,73);
    assert(tap(748,24)==views[5] && tap(748,24)==menu);
    assert(tap(310,125)==views[1]);
    // The factory ParkPilot page lies above. This page waits below it, keeps its
    // place and returns when the host grants it again.
    FEED(112,1,1,255,24,255,255);
    assert(paint23() && f.checksum==views[1] && ui23_vehicle_status()==UI23_CLEAR);
    f.authorized=0;
    assert(!ui23_draw_granted());
    acquire();
    assert(f.checksum==views[1] && tap(748,24)==menu && !requested);
    // Telefone (04-telefone/01-buscar): sem binding verificado, sinal e bateria
    // reportados não podem sugerir um telefone conectado. A tela não muda.
    assert(tap(130,319)==views[4]);
    FEED(31,0x25,5);
    FEED(32,0x27,4);
    assert(paint23() && f.checksum==views[4]);
    FEED(31,8,0);
    assert(paint23() && f.checksum==views[4] && tap(748,24)==menu);
    // Barra superior: BT só com o perfil de viva-voz, bateria só com BT, e o
    // mudo fica até a central informar o contrário (não expira com a leitura).
    uint8_t link[26+0x8c]={2,[20]=31,[21]=7,[24]=0x8c,[32]=8,[34]=3};
    ui23_receive(link,sizeof link);
    assert(paint23() && f.checksum==menu);              // só áudio
    link[32]=2;ui23_receive(link,sizeof link);
    assert(paint23() && f.checksum!=menu);
    uint64_t charged=f.checksum;                          // nível 4 já reportado
    FEED(31,0x27,0);
    assert(paint23() && f.checksum!=charged && f.checksum!=menu);
    FEED(31,0x27,4);
    assert(paint23() && f.checksum==charged);
    FEED(63,0,4,1,0,0,0);
    for(int i=0;i<200;i++){assert(paint23());}
    assert(f.checksum!=charged);
    FEED(63,0,4,0,0,0,0);
    assert(paint23());
    for(int i=0;i<30;i++){assert(paint23());}
    assert(f.checksum==charged);
    link[21]=8;link[32]=0;link[34]=0;link[36]=3;ui23_receive(link,sizeof link);
    assert(paint23() && f.checksum==menu);
    // A página Climatização segue animada depois do aviso de 4 s, e um evento
    // de banco não troca as temperaturas lidas por zero.
    tap(430,442);
    uint64_t cabin=tap(310,319);
    struct ui23_climate air={.sampled_ms=f.now,.temp2={42,48},.fan=4,.flow=1,.ac=1,.event=UI23_FAN};
    assert(ui23_indicate(f.serial,&air) && paint23());
    for(int round=0;round<2;round++) {
        for(int i=0;i<45;i++){assert(paint23());}
        uint64_t still=f.checksum;
        assert(still!=cabin);
        assert(paint23() && f.checksum!=still);
        struct ui23_climate seat={.sampled_ms=f.now,.heat={2,0},.event=UI23_SEAT_L};
        if(!round)assert(ui23_indicate(f.serial,&seat));
    }
    acquire();tap(100,20);
    assert(f.checksum==menu);
    // Select the two live sources for the side cards. A tap opens the
    // matching UI23 view, without an OEM tuning or playback request.
    tap(430,442);tap(490,125);        // pág. 2 -> Ajustes
    tap(590,100);                     // Personalizar HOME (17-personalizar/01)
    tap(200,167);tap(200,316);        // Painel superior = Rádio
    tap(200,235);tap(600,316);        // Painel inferior = Mídia
    uint64_t empty=tap(200,303);      // Visualizar HOME
    FEED(111,0,0x3d,0x6c,0x25,'T','E','S','T',' ',' ',' ',' ',0,255,1,0);
    assert(paint23() && f.checksum!=empty);
    uint64_t station=f.checksum;
    FEED(42,2,0x0b,0,1,28,0,3,17,1,1,0xff);
    assert(paint23() && f.checksum!=station);
    uint64_t both=f.checksum;
    assert(tap(680,117)!=views[0] && tap(748,24)==both);
    assert(tap(680,340)!=views[1] && tap(748,24)==both);
    FEED(42,2,0x17,1);
    assert(paint23() && f.checksum==station);
    FEED(111,0,0x3e,1);
    assert(paint23() && f.checksum==empty && !requested);
    puts("PASS UI23: BT indicators, local HOME radio and media cards, invalidation and Back");
    ui23_stop();
    puts("PASS UI23 primary: 13 tiles, local back, lost grant and ParkPilot above the page");
}
// "Seleção" opens a list: Sport, Offroad, Dados de condução, Think Blue, Estado do veículo.
static uint64_t pick_vehicle(int row) {
    uint64_t closed=f.checksum;
    assert(tap(60,441)!=closed);
    return tap(170,80+row*70);
}
static void verify_private_pages(uint64_t menu) {
    assert(tap(100,20)==menu);
    uint64_t car=tap(310,300);
    uint64_t trip[3]={pick_vehicle(2)};
    trip[1]=tap(752,69);
    trip[2]=tap(752,69);
    assert(trip[0]!=trip[1] && trip[1]!=trip[2] && trip[2]!=trip[0]);
    assert(tap(48,70)==trip[1]);
    // A shared range must not fill in distance, duration or consumption.
    uint8_t mfa1[]={0xff,0x1f,0xfb,0x41,0x20,0x10,0x40,0x42};
    assert(!ui23_pq_mfa1_rx(f.serial-1,f.now,0x629,mfa1,8));
    assert(!ui23_pq_mfa1_rx(f.serial,f.now+1,0x629,mfa1,8));
    assert(!ui23_pq_mfa1_rx(f.serial,f.now,0x62b,mfa1,8));
    assert(!ui23_pq_mfa1_rx(f.serial,f.now,0x629,NULL,7));
    assert(!ui23_pq_mfa1_rx(f.serial,f.now,0x629,mfa1,6));
    assert(!ui23_pq_mfa1_rx(f.serial,f.now,0x629,mfa1,9));
    assert(ui23_draw() && f.checksum==trip[1]);
    assert(ui23_pq_mfa1_rx(f.serial,f.now,0x629,mfa1,7));
    assert(ui23_draw() && f.checksum!=trip[1]);
    uint64_t ranged=f.checksum;
    assert(tap(48,70)!=trip[0] && tap(48,70)!=trip[2] && tap(48,70)==ranged);
    assert(ui23_pq_mfa1_rx(f.serial,++f.now,0x629,mfa1,8));
    assert(ui23_draw() && f.checksum==ranged);
    mfa1[2]=0;
    mfa1[3]=0x40;
    assert(!ui23_pq_mfa1_rx(f.serial,f.now-1,0x629,mfa1,8));
    assert(ui23_pq_mfa1_rx(f.serial,++f.now,0x629,mfa1,8));
    assert(ui23_draw() && f.checksum!=ranged && f.checksum!=trip[1]);
    const unsigned bad[]={0x0001,0x8001,0xc001,0x7ffe,0x7fff};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){
        mfa1[2]=bad[i]&255;mfa1[3]=bad[i]>>8;
        assert(ui23_pq_mfa1_rx(f.serial,++f.now,0x629,mfa1,8));
        assert(ui23_draw() && f.checksum==trip[1]);
    }
    mfa1[2]=0xfb;mfa1[3]=0x41;
    assert(ui23_pq_mfa1_rx(f.serial,++f.now,0x629,mfa1,7));
    for(int second=1;second<=10;second++){
        f.now+=1000;
        readings();
        // Toque em área morta: mantém o rodapé b8 (auto-ocultar em 5 s) visível.
        assert(tap(400,300)==(second==10?trip[1]:ranged));
    }
    assert(!ui23_pq_mfa1_rx(f.serial,f.now-501,0x629,mfa1,8));
    puts("PQ range: shared, zero, flags, stale samples, expiry and reserved codes OK");
    mfa1[0]=8;
    uint64_t rates[3];
    const uint8_t units[]={0x10,0x20,0x80};
    for(int i=0;i<3;i++){
        mfa1[1]=units[i];
        assert(ui23_pq_mfa1_rx(f.serial,++f.now,0x629,mfa1,8));
        assert(ui23_draw() && f.checksum!=ranged);
        rates[i]=f.checksum;
        for(int j=0;j<i;j++)assert(rates[i]!=rates[j]);
    }
    for(int i=1;i<=3;i++){
        f.now+=1000;
        readings();
        assert(ui23_draw() && f.checksum==(i<3?rates[2]:ranged));
    }
    FEED(198,0,1,2,0xca,0,0,0,8,0,0,0,0);
    assert(ui23_draw() && f.checksum==ranged);
    for(int i=0;i<3;i++){
        FEED(198,0,1,2,0xcc,0,0,0,units[i]>>4,0,0,0,0);
        assert(ui23_draw() && f.checksum==rates[i]);
    }
    FEED(198,0,1,2,0xcc,0,0,0,3,0,0,0,0);
    assert(ui23_draw() && f.checksum==ranged);
    mfa1[1]=0x30;
    assert(ui23_pq_mfa1_rx(f.serial,++f.now,0x629,mfa1,7));
    assert(ui23_draw() && f.checksum==ranged);
    mfa1[1]=0x80;mfa1[3]=0x80;
    assert(ui23_pq_mfa1_rx(f.serial,++f.now,0x629,mfa1,8));
    assert(ui23_draw() && f.checksum!=rates[2] && f.checksum!=trip[1]);
    mfa1[0]=0xfe;mfa1[1]=0x2f;
    assert(ui23_pq_mfa1_rx(f.serial,++f.now,0x629,mfa1,8));
    assert(ui23_draw() && f.checksum==trip[1]);
    ++f.now;
    puts("PQ current consumption: independent range, l/h, km/l, l/100 km, expiry and overflow OK");
    for(unsigned i=0;i<3;i++){
        struct ui23_trip t={f.now,i,105+i,12+i,50,92,350};
        assert(!ui23_journey_report(f.serial-1,&t));
        assert(ui23_journey_report(f.serial,&t));
        assert(!ui23_journey_report(f.serial,&t));
    }
    assert(tap(48,70)!=trip[0]);
    assert(tap(752,70)!=trip[1]);
    assert(tap(752,70)!=trip[2]);
    assert(pick_vehicle(4)==car);
    assert(tap(100,20)==menu);
    uint64_t more=tap(431,440);
    uint64_t photos[4]={tap(310,100)};
    for(int i=1;i<4;i++){
        photos[i]=tap(750,72);
        for(int j=0;j<i;j++)assert(photos[i]!=photos[j]);
    }
    assert(tap(750,72)==photos[0]);
    tap(100,20);tap(431,440);
    uint64_t settings=tap(490,122);
    uint64_t colors=tap(120,100);     // linha Tela (y 69–128) -> Brilho e cores
    assert(colors!=settings);
    assert(tap(750,30)==settings);    // ↩ de Cores volta aos Ajustes
    assert(tap(120,430)!=settings);   // sem serviço de dados móveis: só o aviso
    assert(quiet23()==settings);      // que some sem mudar a caixa
    tap(100,20);tap(431,440);
    assert(tap(490,122)==settings); // no stale picker
    tap(100,20);assert(tap(431,440)==more);
    uint64_t mode=tap(665,103);
    assert(!ui23_mode_report(f.serial,f.now,99));
    assert(ui23_mode_report(f.serial,f.now,UI23_SPORT));
    assert(ui23_draw() && f.checksum!=mode);
    tap(745,30);                      // X do Perfil de condução -> grade (pág. 2)
    uint64_t soundcfg=tap(130,300);   // tile Som -> Configurações de som (15-som/01)
    uint64_t balance=tap(200,235);    // linha Balanço - Fader
    FEED(63,0,11,15);
    FEED(63,0,12,255);
    assert(ui23_draw() && f.checksum==balance);
    FEED(63,0,12,5);
    assert(ui23_draw() && f.checksum!=balance);
    uint64_t reported=f.checksum;
    struct ui23_order order;
    assert(tap(420,230)!=reported && !ui23_take_order(&order)); // sem central: aviso, nenhuma ordem
    assert(quiet23()==reported);
    verify_commands();
    assert(tap(745,30)==soundcfg);    // ↩ do Balanço
    uint64_t volumes=tap(200,100);    // Volume -> Configurações de volume (15-som/02)
    assert(volumes!=soundcfg && tap(770,400)!=volumes);  // trilho rola a lista
    assert(tap(770,100)==volumes);
    assert(tap(200,100)!=volumes && tap(745,30)==volumes); // nível sem leitura e ↩
    assert(tap(745,30)==soundcfg);
    tap(100,20);tap(400,20);tap(670,400); // HOME, painel Áudio -> Volume
    ui23_set_request_handler(request);
    yield_tap(620,430,UI23_SOUND);
    assert(tap(100,20)==menu);
    FEED(111,0,0x3d,0x6c,0x25,'T','E','S','T',' ',' ',' ',' ',0,255,1,0);
    uint64_t radio=tap(125,130);
    FEED(111,0,0x3e,1);
    assert(ui23_draw() && radio!=f.checksum);
    yield_tap(580,430,UI23_RADIO);
    tap(100,20);
    FEED(42,2,0x0b,0,1,28,0,3,17,1,1,0xff);
    uint64_t media=tap(310,121);
    FEED(42,2,0x0b,0,1,29,0,3,17,1,1,0xff);
    assert(ui23_draw() && f.checksum!=media);
    FEED(42,2,0x17,1);
    assert(ui23_draw() && f.checksum!=media);
    uint64_t idle=f.checksum;                                 // UI23 commands the player itself
    assert(tap(548,440)!=idle && !ui23_take_order(&order) && quiet23()==idle);
    tap(100,20);
    yield_tap(125,130,UI23_RADIO);
    yield_tap(310,121,UI23_MEDIA);
    yield_tap(495,121,UI23_ONLINE);
    yield_tap(670,121,UI23_CONNECT);
    yield_tap(130,300,UI23_PHONE);
    yield_tap(490,300,UI23_NAV);
    yield_tap(670,300,UI23_TRAFFIC);
    tap(431,440);yield_tap(130,111,UI23_TV);
    ui23_set_request_handler(NULL);
    assert(tap(100,20)==menu);
    puts("Private pages: HOME settings, photos, 3 trips, mode, balance, tuner, media and OEM requests OK");
}
static void klima33_indications(uint64_t menu) {
    // Initialization of the public B7 trace. See fixtures/LICENSE.txt.
    static const uint8_t status[][8]={
        {0x80,0x39,0x40,0x41,0x03,0x00,0x01,0x00},
        {0xC0,0x03,0x03,0x08,0x00,0x38,0x07,0x43},
        {0xC1,0xBF,0x7D,0x03,0x44,0x00,0x0A,0x10},
        {0xC2,0x03,0x00,0x00,0x00,0x00,0x00,0x00},
        {0xC3,0x00,0x22,0x00,0x00,0x25,0x0F,0x00},
        {0xC4,0x00,0x05,0x5F,0x00,0x00,0x00,0x00},
        {0xC5,0x00,0x00,0x03,0x00,0x5F,0x00,0x00},
        {0xC6,0x00,0x00,0x00,0x00,0x03,0x00,0x01},
        {0xC7,0x00,0x00,0x00,0x00},
    };
    readings();
    for(unsigned i=0;i<9;i++){
        f.now+=50;
        assert(!ui23_klima33_rx(f.serial,f.now,0x6db,status[i],i==8?5:8,NULL));
    }
    assert(ui23_draw() && f.checksum==menu);
    const uint8_t ac[]={0x40,0x71,1},fan1[]={0x40,0x5c,1},fan2[]={0x40,0x62,1};
    assert(!ui23_klima33_rx(f.serial-1,f.now,0x6db,ac,3,NULL));
    assert(!ui23_klima33_rx(f.serial,f.now+1,0x6db,ac,3,NULL));
    assert(!ui23_klima33_rx(f.serial,f.now,0x6da,ac,3,NULL));
    assert(ui23_klima33_rx(f.serial,++f.now,0x6db,ac,3,NULL));
    assert(ui23_draw() && f.checksum!=menu);
    uint64_t air=f.checksum;
    assert(!ui23_klima33_rx(f.serial,++f.now,0x6db,ac,3,NULL));
    assert(!ui23_klima33_rx(f.serial,++f.now,0x6db,fan1,3,NULL));
    assert(ui23_klima33_rx(f.serial,++f.now,0x6db,fan2,3,NULL));
    assert(ui23_draw() && f.checksum!=air && f.checksum!=menu);
    uint64_t fan=f.checksum;
    f.now+=125;assert(ui23_draw() && f.checksum!=fan);
    // Synthetic levels and independent seat codes only in the test host.
    const struct ui23_heat_codes heat={1,{{0,2,4,6},{0,1,3,5}}};
    const uint8_t driver[]={0x40,0x5f,6},passenger[]={0x40,0x65,1};
    assert(ui23_klima33_rx(f.serial,++f.now,0x6db,driver,3,&heat));
    assert(ui23_draw() && f.checksum!=fan && f.checksum!=menu);
    uint64_t seat=f.checksum;
    assert(ui23_klima33_rx(f.serial,++f.now,0x6db,passenger,3,&heat));
    assert(ui23_draw() && f.checksum!=seat && f.checksum!=menu);
    FEED(112,1,1,255,20,255,255);
    blocked();
    assert(!ui23_klima33_rx(f.serial,f.now,0x6db,driver,3,&heat));
    FEED(112,1,1,255,255,255,255);
    readings();acquire();assert(f.checksum==menu);
    assert(!ui23_klima33_rx(f.serial,++f.now,0x6db,ac,3,NULL));
    puts("PQ Klima1: status baseline, air, fan animation, synthetic seats, OPS priority and reset OK");
}

static void indications23(uint64_t menu) {
    struct ui23_climate air={.event=UI23_AC,.temp2={42,48},.fan=4,.flow=1,.ac=1};
    air.sampled_ms=f.now;
    assert(!ui23_indicate(f.serial-1,&air));
    ui23_touch(f.serial,UI23_DOWN,310,300);
    assert(ui23_indicate(f.serial,&air) && !ui23_indicate(f.serial,&air));
    ui23_touch(f.serial,UI23_UP,310,300);
    assert(ui23_draw() && menu!=f.checksum);
    for(int i=1;i<=7;i++){
        air.sampled_ms=++f.now;air.flow=i;air.event=UI23_FAN;
        assert(ui23_indicate(f.serial,&air) && ui23_draw());
        uint64_t first=f.checksum;
        f.now+=115;
        assert(ui23_draw() && first!=f.checksum);
    }
    readings();
    air.sampled_ms=++f.now;air.event=UI23_SEAT_L;air.heat[0]=3;
    assert(ui23_indicate(f.serial,&air) && ui23_draw());
    uint64_t driver=f.checksum;
    assert(tap(310,300)==driver);
    air.sampled_ms=++f.now;air.event=UI23_SEAT_R;air.heat[1]=1;
    assert(ui23_indicate(f.serial,&air) && ui23_draw() && f.checksum!=driver);
    for(int i=0;i<4;i++){
        f.now+=i?1000:200;
        readings();assert(ui23_draw() && f.checksum!=menu);
    }
    f.now+=800;assert(ui23_draw() && f.checksum==menu);
    readings();
    air.sampled_ms=++f.now;air.event=UI23_REAR;air.fan=0;air.rear=1;
    assert(ui23_indicate(f.serial,&air) && ui23_draw() && f.checksum!=menu);
    FEED(112,1,0x4b,2,1,0);
    blocked();
    assert(!ui23_indicate(f.serial,&air));
    FEED(12,1,2);
    FEED(112,1,3,255,21,255,255);
    readings();
    FEED(112,1,1,255,255,255,255);
    assert(!offer());
    FEED(112,1,0x4b,2,0,0);
    assert(ui23_vehicle_status()==UI23_PARKING && !offer());
    FEED(112,1,3,255,255,255,255);
    acquire();assert(f.checksum==menu);
    puts("Read-only climate, seven outlet masks, both seats, timeout and parking through standby OK");
}
// A negative axis means that the protocol A driver omitted an unchanged value.
static void mt_tap23(int raw_x,int raw_y) {
    if(raw_x>=0)ui23_input(f.serial,3,53,raw_x);
    if(raw_y>=0)ui23_input(f.serial,3,54,raw_y);
    for(int i=0;i<2;i++){
        ui23_input(f.serial,0,2,0);
        ui23_input(f.serial,0,0,0);
    }
}
static void adapter23(uint64_t menu) {
    // Values from the local PQ LS reference, not a measurement on the car.
    int a[]={775,-66330,53052216,-67001,-250,31844040,65536,800,480};
    uint64_t vehicle=tap(310,300);
    uint64_t start=pick_vehicle(2),fuel=tap(754,72),longterm=tap(754,72);
    assert(start!=fuel && fuel!=longterm && longterm!=start);
    assert(tap(100,20)==menu);
    ui23_touch(f.serial,UI23_DOWN,310,300);
    f.now+=750;readings();assert(ui23_draw());
    f.now+=750;readings();
    ui23_touch(f.serial,UI23_UP,310,300);
    assert(ui23_draw() && f.checksum==menu);
    assert(ui23_calibrate(f.serial,a));
    assert(tap(310,300)==menu); // do not accept both streams
    ui23_input(f.serial,3,53,186);
    ui23_input(f.serial,3,54,496);
    ui23_input(f.serial,0,2,0);
    ui23_input(f.serial,0,0,0);
    f.now+=750;readings();assert(ui23_draw());
    f.now+=750;readings();
    ui23_input(f.serial,0,2,0);
    ui23_input(f.serial,0,0,0);
    assert(ui23_draw() && f.checksum==menu);
    ui23_input(f.serial,1,330,1);
    ui23_input(f.serial,3,0,186);
    ui23_input(f.serial,3,1,496);
    ui23_input(f.serial,0,0,0);
    ui23_input(f.serial,1,330,0);
    ui23_input(f.serial,0,0,0);
    assert(ui23_draw() && f.checksum==vehicle);
    assert(ui23_calibrate(f.serial,a)); // switch from BTN_TOUCH to protocol A
    mt_tap23(42,741);assert(ui23_draw());mt_tap23(258,635);   // calibrated: (60,440) Seleção, (170,220) Dados de condução
    assert(ui23_draw() && f.checksum==start);
    mt_tap23(405,60); // right arrow
    assert(ui23_draw() && f.checksum==fuel);
    mt_tap23(-1,-1); // same arrow, both axes omitted
    assert(ui23_draw() && f.checksum==longterm);
    mt_tap23(-1,758); // left arrow, one axis omitted
    assert(ui23_draw() && f.checksum==fuel);
    mt_tap23(-1,-1);
    mt_tap23(405,60); // ignored during the page transition
    assert(ui23_draw() && f.checksum==start);
    mt_tap23(-1,-1);
    assert(ui23_draw() && f.checksum==start); // do not guess the omitted axes
    mt_tap23(405,60);
    assert(ui23_draw() && f.checksum==fuel);
    ui23_input(f.serial,0,3,0);
    blocked();
    acquire();
    assert(ui23_calibrate(f.serial,a));
    mt_tap23(-1,-1);
    assert(ui23_draw() && f.checksum==fuel); // no last position after stream loss
    const struct ui23_event down[]={{3,53,405},{3,54,60},{0,2,0},{0,0,0}};
    const struct ui23_event lift[]={{0,2,0},{0,0,0},{0,3,0}};
    struct ui23_touch_report press={f.serial,++f.now,down,4};
    struct ui23_touch_report release={f.serial,f.now,lift,2};
    ui23_input_report(&press);
    ui23_input_report(&release);
    assert(ui23_draw_granted() && f.checksum==longterm);
    ui23_input_report(&press);
    release.count=3; // a bad suffix must not dispatch even a complete lift
    ui23_input_report(&release);
    blocked();
    f.authorized=++f.serial;
    assert(ui23_draw_granted() && f.checksum==longterm);
    assert(ui23_calibrate(f.serial,a));
    ui23_input_report(&release); // stale grant cannot retire the new one
    assert(ui23_draw_granted() && f.checksum==longterm);
    press.serial=f.serial;
    f.now+=501;
    ui23_input_report(&press);
    blocked();
    acquire();
    a[7]=1280;
    assert(!ui23_calibrate(f.serial,a));
    blocked();
    acquire();
    assert(tap(100,20)==menu);
    static uint8_t source[800*480*3],dest[3204*480];
    source[0]=27;source[1]=12;source[2]=88;source[sizeof source-1]=211;
    assert(!ui23_copy_bgrx(source,dest,sizeof dest,3199));
    assert(!ui23_copy_bgrx(source,dest,sizeof dest-1,3204));
    assert(!ui23_copy_bgrx(source,dest,sizeof dest,SIZE_MAX));
    assert(ui23_copy_bgrx(source,dest,sizeof dest,3204));
    assert(dest[0]==88 && dest[1]==12 && dest[2]==27 && dest[3]==255);
    assert(dest[3200]==0 && dest[sizeof dest-8]==211 && dest[sizeof dest-1]==0);
    puts("Calibrated touch, dropped stream, viewport bounds and padded BGRX copy OK");
}

static void pq_screens23(void) {
    ui23_disconnect();clear_session();acquire();
    tap(310,300);
    uint64_t start=pick_vehicle(2),fuel=tap(754,72),longterm=tap(754,72);
    FEED(198,0,1,2,0xcd,0,0,0,32,0,0,0,0);
    FEED(198,0,1,2,0xce,0,0,0,80,0,0,0,0);
    FEED(198,0,1,2,0xcf,0,0,0,1,0,0,0,0);
    FEED(198,0,1,2,0xd0,0,0,0,72,0,0,0,0);
    FEED(198,0,1,2,0xd1,0,0,0,0,0,0,0,0);
    FEED(198,0,1,2,0xd2,0,0,0,0,0,0,0,0);
    FEED(198,0,1,2,0xd3,0,0,0,43,0,0,0,0);
    assert(ui23_draw() && f.checksum==longterm);
    FEED(198,0,1,2,0xd4,0,0,0,86,0,0,0,0);
    FEED(198,0,1,2,0xd5,0,0,0,2,0,0,0,0);
    FEED(198,0,1,2,0xd6,0,0,0,115,0,0,0,0);
    FEED(198,0,1,2,0xd7,0,0,0,86,0,0,0,0);
    FEED(198,0,1,2,0xd8,0,0,0,0,0,0,0,0);
    FEED(198,0,1,2,0xd9,0,0,0,40,0,0,0,0);
    FEED(198,0,1,2,0xda,0,0,0,0,0,0,0,0);
    assert(ui23_draw() && f.checksum!=longterm);
    assert(tap(47,72)==fuel);
    assert(tap(47,72)!=start);
    tap(400,20);                      // HOME (o rodapé da viagem não leva ao Sport)
    uint64_t volts=tap(300,200);      // Sport b8 (13-desempenho/01-sport)
    uint64_t face=tap(155,224);       // corpo do mostrador: estilo (3 faces PQ)
    assert(face!=volts);
    FEED(198,0,1,2,0xdb,0,0,0,141,0,0,0,0); // tensão: sem mostrador no Sport b8
    assert(ui23_draw() && f.checksum==face);
    tap(155,224);tap(155,224);        // ciclo de 3 faces (a face inicial 3 da ref não volta)
    assert(tap(155,224)==face);
    puts("Separate PQ memories, no refuel substitution, oil, fault and voltage toggle OK");
}

static void exlap_screens23(void) {
    ui23_disconnect();clear_session();acquire();
    tap(310,300);
    uint64_t start=pick_vehicle(2),fuel=tap(754,72),longterm=tap(754,72);
    const char consumption[]="<Dat url='cycleConsumptionPrimary'><Abs name='value' val='7.9'/>"
        "<Enm name='state' val='valid'/><Enm name='unit' val='l/100km'/></Dat>";
    const char power[]="<Dat url='currentOutputPower'><Abs name='currentOutputPower' val='100'/></Dat>";
    const char error[]="<Dat url='currentOutputPower'><Abs name='currentOutputPower' state='error'/></Dat>";
    const char bar[]="<Dat url='absChargingAirPressure'><Abs name='absChargingAirPressure' val='1.4'/></Dat>";
    const char percent[]="<Dat url='relChargingAirPressure'><Rel name='relChargingAirPressure' val='0'/></Dat>";
#define SAMPLE23(xml,map) ui23_exlap_rx(f.serial,++f.now,xml,sizeof(xml)-1,map)
    assert(SAMPLE23(consumption,NULL));
    assert(tap(47,72)==fuel);
    assert(tap(754,72)==longterm);
    const struct ui23_exlap_profile cycle={.cycle_since_refuel=1};
    assert(SAMPLE23(consumption,&cycle));
    assert(ui23_draw() && f.checksum==longterm);
    assert(tap(47,72)!=fuel);
    assert(tap(47,72)==start);
    tap(400,20);
    uint64_t volts=tap(300,200);      // Sport b8: quadro-base
    for(int i=0;i<3;i++)tap(645,80);  // ▲ x3: Força G -> Potência
    uint64_t oil=f.checksum;          // Potência sem amostra: "--"
    assert(oil!=volts);
    assert(SAMPLE23(power,NULL));
    assert(!ui23_exlap_rx(f.serial,f.now,error,sizeof error-1,NULL));
    assert(ui23_draw());
    uint64_t kw=f.checksum;
    assert(kw!=oil && kw!=volts);
    assert(SAMPLE23(error,NULL));
    assert(ui23_draw() && f.checksum!=kw);
    uint64_t missing=f.checksum;
    assert(SAMPLE23(power,NULL));
    assert(ui23_draw() && f.checksum==kw);
    f.now+=1000;
    assert(ui23_draw() && f.checksum==missing);
    assert(SAMPLE23(bar,NULL) && SAMPLE23(percent,NULL));
    for(int i=0;i<2;i++)tap(645,80);  // ▲ x2: Potência -> Pressão do turbo
    assert(f.checksum!=missing && f.checksum!=volts);
    for(int i=0;i<5;i++)tap(645,80);  // ▲ x5: volta à Força G
    assert(f.checksum==volts);
    // Synthetic calibration, never installed by default.
    const struct ui23_heat_codes codes={.driver_zone=1,.code={{0,10,20,30},{0,11,21,31}}};
    const struct ui23_exlap_profile map={.heat=&codes};
#define SEAT23(zone,raw,status) "<Dat url='seatHeater_zone" zone "'><Abs name='level' val='" raw "'/>" \
    "<Enm name='state' val='" status "'/></Dat>"
    const char left[]=SEAT23("1","0","off"),right[]=SEAT23("2","0","off");
    const char active[]=SEAT23("1","30","manual"),other[]=SEAT23("2","21","manual");
    assert(SAMPLE23(active,NULL) && ui23_draw() && f.checksum==volts);
    assert(SAMPLE23(left,&map) && SAMPLE23(right,&map));
    assert(ui23_draw() && f.checksum==volts);
    assert(SAMPLE23(active,&map) && ui23_draw() && f.checksum!=volts);
    uint64_t driver=f.checksum;
    assert(SAMPLE23(other,&map) && ui23_draw() && f.checksum!=driver && f.checksum!=volts);
    FEED(112,1,1,255,255,30,255);
    assert(!f.authorized && ui23_vehicle_status()==UI23_PARKING);
    blocked();
    assert(!SAMPLE23(active,&map));
    FEED(112,1,1,255,255,255,255);
    FEED(112,1,3,255,255,255,255);
    assert(!ui23_draw_granted());
    acquire();
    assert(f.checksum==volts);
    for(int i=0;i<3;i++)tap(645,80);  // ▲ x3: Potência de novo após a interrupção
    assert(f.checksum==oil);          // amostra antiga expirou: "--"
    for(int i=0;i<7;i++)tap(645,80);  // ▲ x7: volta à Força G
    assert(f.checksum==volts);
#undef SEAT23
#undef SAMPLE23
    puts("EXLAP fuel, pressure types, power faults, seat calibration and OPS interruption OK");
}
