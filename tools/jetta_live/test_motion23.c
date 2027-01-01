// Page transitions, finger drags, list scrolling, side panels, the folding
// footer and the dashboard keys. All data here is synthetic.
// Usage: test_motion23 font.raw discover.raw [directory for PPM images]
#define VST_PAGES23_TEST
#include "surface23.c"
#include <assert.h>

static struct { uint64_t now,grant; unsigned shown; } f={1000,0,0};
static uint8_t picture[480][800][3],before[480][800][3];
static struct ui23_state st;
static const char *dir;
static uint64_t ms(void *p){(void)p;return f.now;}
static uint64_t granted(void *p){(void)p;return f.grant;}
static int show(void *p,uint64_t s,const uint8_t *rgb,uint64_t u){(void)p;(void)s;(void)u;memcpy(picture,rgb,sizeof picture);f.shown++;return 1;}
static void release(void *p,uint64_t s){(void)p;(void)s;}
static void draw(void){st.sampled_ms=f.now;ui23_update_state(&st);assert(ui23_draw());}
static void step23(int n){while(n-->0){f.now+=16;draw();}}
static void rest(void){int n=0;do step23(1);while(ui23_animating() && ++n<200);assert(n<200);f.now+=200;draw();}
static void keep(void){memcpy(before,picture,sizeof before);}
static int rows(int a,int b){return memcmp(before[a],picture[a],(b-a)*2400)!=0;}
static void open23(int p){motion_stop23();vehicle_menu23=0;ui23_test_page(p);last_touch23=f.now;rest();}
static void save(const char *name){
    char path[600];
    if(!dir)return;
    snprintf(path,sizeof path,"%s/%s.ppm",dir,name);
    FILE *o=fopen(path,"wb");assert(o);
    fprintf(o,"P6\n800 480\n255\n");fwrite(picture,1,sizeof picture,o);fclose(o);
}
static void press(int x,int y){f.now+=16;draw();ui23_touch(1,UI23_DOWN,x,y);}
static void to(int x0,int y0,int x,int y,int steps){
    for(int i=1;i<=steps;i++){ui23_touch(1,UI23_MOVE,x0+(x-x0)*i/steps,y0+(y-y0)*i/steps);step23(1);}
}
static void lift(int x,int y){ui23_touch(1,UI23_UP,x,y);step23(1);}
static void tap(int x,int y){press(x,y);f.now+=60;lift(x,y);}

static void transitions(void) {
    open23(MENU23);keep();
    unsigned frames=f.shown;
    tap(130,125);                                    // Rádio: enters from the right
    assert(page==TUNER23 && ui23_animating());
    step23(3);save("entrando");
    assert(rows(42,440));                            // the first steps already move
    uint64_t begin=f.now;
    while(ui23_animating())step23(1);
    assert(f.now-begin<=SLIDE_MS23 && f.shown-frames>=13);
    rest();keep();
    // The radio lands exactly where a direct opening draws it.
    open23(TUNER23);assert(!rows(0,480));
    tap(590,125);rest();                             // no function there: nothing moves
    open23(MENU23);
    tap(130,319);rest();assert(page==PHONE23);
    keep();tap(748,24);assert(page==MENU23 && slide23.side==-1);rest();
    // A touch in the middle of a transition acts on the page being opened.
    tap(430,442);step23(3);assert(page==MORE23 && ui23_animating());
    tap(490,125);assert(page==SETTINGS23);rest();
    puts("PASS transitions: every tick moves, ends on the resting page, back reverses");
}
static void drags(void) {
    open23(MENU23);keep();
    press(600,200);to(600,200,500,205,6);save("menu-arrastando");
    assert(page==MENU23 && rows(42,440));            // follows the finger, chooses nothing
    assert(!memcmp(picture[120][300],before[120][382],900));
    to(500,205,600,205,6);lift(600,205);rest();
    assert(page==MENU23 && !rows(42,480));           // taken back
    press(600,200);to(600,200,300,205,8);lift(300,205);rest();assert(page==MORE23);
    press(300,200);to(300,200,600,205,8);lift(600,205);rest();assert(page==MENU23 && !rows(42,480));
    press(300,200);to(300,200,600,205,8);assert(page==MENU23);lift(600,205);rest();
    assert(page==MENU23);                            // nothing on the left of the first page
    press(600,200);to(600,200,520,202,2);lift(520,202);rest();assert(page==MORE23);  // a flick
    // A shaking finger is still a tap, on a page that can also be dragged.
    open23(MENU23);press(130,125);to(130,125,155,128,3);lift(155,128);assert(page==TUNER23);rest();
    // The presets change bank below the finger. The frequency stays.
    bank23=0;open23(TUNER23);keep();
    press(600,240);to(600,240,300,240,8);assert(rows(150,335) && !rows(42,148));lift(300,240);rest();
    assert(page==TUNER23 && bank23==1);
    open23(TRIP_START23);press(300,200);to(300,200,600,200,8);lift(600,200);rest();assert(page==TRIP_LONG23);
    // Photos follow the finger too. On the cover, a flick asks for a track.
    open23(PHOTOS23);int shot=dpImage;keep();press(600,200);to(600,200,300,200,8);save("imagens-arrastando");
    assert(dpImage==shot && !rows(393,480) && rows(0,40));lift(300,200);rest();assert(dpImage==(shot+1)%DP_SHOTS);
    struct ui23_order o;while(ui23_take_order(&o));
    open23(PLAYBACK23);press(600,200);to(600,200,400,200,6);lift(400,200);
    assert(!ui23_take_order(&o) && page==PLAYBACK23);       // nothing is playing
    // Off the glass, the drag ends there.
    open23(MENU23);press(400,200);to(400,200,20,200,8);ui23_touch(1,UI23_CANCEL,0,0);rest();assert(page==MORE23);
    puts("PASS drags: menu, radio memories and trips follow the finger and settle");
}
static void lists(void) {
    open23(SETTINGS23);list_first23=0;rest();keep();
    press(300,400);to(300,400,300,345,6);save("lista-rolando");
    assert(list_first23==0 && list_shift23>0 && !rows(0,62) && rows(69,480));
    to(300,345,300,400,6);lift(300,400);rest();
    assert(!list_first23 && !list_shift23 && !rows(0,480) && page==SETTINGS23);
    press(300,400);to(300,400,300,150,5);lift(300,150);rest();
    int first=list_first23;
    assert(first>=3 && !list_shift23 && page==SETTINGS23);
    for(int i=0;i<6;i++){press(300,400);to(300,400,300,100,4);lift(300,100);rest();}
    assert(list_first23==SYSTEM_ROWS23-6);
    press(767,100);lift(767,100);rest();assert(list_first23==SYSTEM_ROWS23-12); // the rail still pages
    press(300,400);to(300,400,300,150,4);lift(300,150);
    assert(ui23_animating());tap(300,200);rest();
    assert(page==SETTINGS23 && !list_shift23);       // a touch only stops a moving list
    open23(BTSET23);press(300,400);to(300,400,300,200,5);lift(300,200);rest();assert(page==BTSET23);
    puts("PASS lists: pixel scrolling, inertia, whole rows at rest");
}
static void footers(void) {
    static const int pages23[]={SPORT23,TUNER23,PLAYBACK23,VEHICLE23,PHONE23,APPCONN23,NAV23,TV23,PHOTOS23,ECO23,OFFROAD23,TRIP_START23};
    static const char *const names[]={"desempenho","radio","midia","veiculo","telefone","app-connect","navegacao","tv","imagens","think-blue","offroad","viagem"};
    for(unsigned i=0;i<sizeof pages23/sizeof *pages23;i++){
        char name[60];
        open23(pages23[i]);keep();assert(!fold23);
        save(names[i]);
#ifdef VST_SLOW_GUEST                // the emulated ARM draws few frames per second
        last_touch23=f.now-FOOTER_IDLE_MS+48;puts(names[i]);fflush(stdout);
#endif
        while(f.now-last_touch23<FOOTER_IDLE_MS)step23(1);
        int steps=0,last=fold23;
        while(fold23<256){step23(1);assert(fold23>=last);last=fold23;if(++steps==8){snprintf(name,sizeof name,"%s-meio",names[i]);save(name);}}
        assert(steps>=12 && steps<=17);
        rest();assert(rows(393,480));
        snprintf(name,sizeof name,"%s-baixa",names[i]);save(name);
        press(400,300);step23(20);assert(!fold23);ui23_touch(1,UI23_CANCEL,0,0);rest();
    }
    // Performance: the arrows are gone with the bar. The first touch there only
    // brings them back, the second one changes the instrument.
    open23(SPORT23);int dial=dialset[0];
    last_touch23=f.now-FOOTER_IDLE_MS;rest();assert(fold23==256);
    tap(171,370);assert(dialset[0]==dial);rest();
    tap(171,370);assert(dialset[0]==(dial+1)%10);
    tap(752,72);assert(page==LAPTIMER23 && slide23.side==1);rest();
    tap(48,72);assert(page==SPORT23 && slide23.side==-1 && dialset[0]==(dial+1)%10);rest();
    puts("PASS footer: animated both ways, dials grow, arrows come back first");
}
static void panels(void) {
    open23(PLAYBACK23);keep();
    tap(65,441);assert(page==PLAYBACK23 && vehicle_menu23==SOURCE_PANEL23);
    step23(3);save("fontes-subindo");assert(!rows(393,480));
    rest();save("fontes");
    assert(before[200][700][0]>=picture[200][700][0] && !rows(405,480));
    tap(600,200);rest();assert(page==PLAYBACK23 && !vehicle_menu23 && !rows(0,480));
    struct ui23_order o;while(ui23_take_order(&o));
    tap(65,441);rest();int top=PANEL_END23-panel_height23();
    tap(170,top+70+30);                              // USB, present
    assert(ui23_take_order(&o) && o.command==UI23_DO_SOURCE && o.a==UI23_SRC_USB && !vehicle_menu23);rest();
    tap(65,441);rest();tap(170,top+30);              // SD, absent
    assert(!ui23_take_order(&o) && page==PLAYBACK23);rest();
    tap(190,441);assert(page==SOURCES23);rest();     // Seleção keeps its own page
    // Held memory: stores the station. A short tap there recalls it.
    open23(TUNER23);bank23=0;st.presets_known=1;st.presets[1]=101100;f.now+=1100;draw();save("memorias");
    while(ui23_take_order(&o));
    press(200,240);f.now+=1600;draw();ui23_touch(1,UI23_UP,200,240);step23(1);
    assert(ui23_take_order(&o) && o.command==UI23_DO_PRESET_SAVE && o.a==1 && !ui23_take_order(&o));
    f.now+=2500;draw();tap(200,240);assert(ui23_take_order(&o) && o.command==UI23_DO_PRESET && o.a==1);
    open23(TUNER23);tap(65,441);rest();save("faixa");
    tap(170,360);assert(ui23_take_order(&o) && o.a==UI23_SRC_AM && page==TUNER23);
    open23(VEHICLE23);tap(68,441);rest();save("selecao");tap(170,80);assert(page==SPORT23);rest();
    puts("PASS side panels: sources, bands and vehicle views");
}
static void keys(void) {
    open23(MENU23);
    assert(ui23_prepare_source(UI23_RADIO) && page==TUNER23);
    f.now+=16;draw();keep();rest();assert(!rows(42,390));   // never the old page
    // Without a grant (a call, a page change) the choice waits for the frame.
    f.grant=0;assert(!ui23_draw());
    assert(ui23_prepare_source(UI23_MEDIA) && page==PLAYBACK23 && !visible);
    f.grant=2;assert(ui23_foreground(2) && ui23_draw() && page==PLAYBACK23);
    // Neither a repaired link nor a new subscription goes back to the menu.
    ui23_disconnect();assert(page==PLAYBACK23);
    assert(!ui23_prepare_source(UI23_RETURN));
    puts("PASS keys: the requested page is the next frame, also after a dropped link");
}
int main(int c,char **v) {
    struct ui23_host h={.milliseconds=ms,.authorized=granted,.present=show,.release=release};
    assert(c>=3);
    dir=c>3?v[3]:NULL;
    ui23_use_primary_menu();
    assert(ui23_start(&h,v[1],v[2]));
    f.grant=1;assert(ui23_foreground(1));
    st.source=UI23_SRC_USB;st.devices=1u<<UI23_SRC_USB|1u<<UI23_SRC_BT|1u<<UI23_SRC_FM;
    show_start23=0;start_until23=0;
    draw();
    transitions();drags();lists();footers();panels();keys();
    return 0;
}
