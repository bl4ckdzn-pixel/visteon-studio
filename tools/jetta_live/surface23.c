/* In-process renderer for a cooperating display host. No screen capture,
 * raw input, test transport, framebuffer, vehicle commands or file outputs. */
#define _GNU_SOURCE
#define VST_IN_PROCESS23
#include "surface23.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include <unistd.h>
#include <sys/stat.h>
#include "priority23.h"
#include "signals23.h"
#include "panel.h"
#include "parking23.h"
#include <stdatomic.h>
#include "touch23.h"
#include "climate23.h"
#include "klima33.h"
#ifdef VST_EMBEDDED23
#include "embedded23.h"
#endif

static struct ui23_host host;
static struct live reports;
static struct klima33 klima_rx;
static void bap_popup23(uint64_t serial,uint64_t now);
#ifdef VST_VMF23_TEST
// Inspect the renderer's own decoded fields on the same event loop. Never
// expose this test hook in a normal build or grant video/input through it.
const struct live *ui23_test_reports(void) { return &reports; }
#endif
static uint64_t active_grant, last_offer, deadline, last_ms;
static int page, visible, pressed, start_x, start_y;
static int primary_menu;
static int history[PRIVATE_END23],depth;
void ui23_use_primary_menu(void) {
    if(!host.present)primary_menu=1;
}
// The built-in program owns the display through the factory page manager:
// ParkPilot, calls and the security code are layers above this page. A late
// or missing gear report is not a reason to drop to the old interface.
enum { SESSION23_MS=5000 };
static unsigned session23(uint64_t now) {
    if(!primary_menu)return lifetime23(&reports,1,now);
    return in_standby(&reports,now)?0:SESSION23_MS;
}
static int started23;        // the main menu already ran in this process
static uint64_t painted23;   // last frame handed to the host
static int calibration23[7], indicator_shown;
static struct Touch23 input23;
static uint64_t grant_begin;
static uint64_t input_visible_ms;
static uint64_t target_generation;
static uint64_t last_input_ms;
static uint64_t contact_ms;
enum { TAP_TIMEOUT_MS=1500, TAP_SLOP=30 };   // dedo treme com o carro andando
#include "pages23.h"
static int slide_side23;             // sentido do arraste que troca a página, 0 sem movimento
static int footer_page_now23(void) { return footer_page23(page); }
static int fold_eased23(void) { return primary_menu; }
#include "motion23.h"
static void list_page23(int first) {
    if(primary_menu)list_glide23(first*68,frame_now23);
    else list_first23=first;
}

// Only the 42 px status strip of the private menu is dynamic. Keep the
// static tiles in the existing RGB buffer. Every swap still needs a new
// ownership check and the status strip is always repainted from live data.
static int menu_tiles=-1;
static unsigned menu_accent;
#ifdef VST_PAGES23_TEST
// Só para o comparador de telas (render_ref23.c): abre uma página direto.
void ui23_test_page(int p) { page=p; menu_tiles=-1; }
#endif
static void prepare_menu_tiles(int selected) {
    if(menu_tiles==selected && menu_accent==dpAccent())return;
    bpage=selected==MORE23?9:0;
    int chosen=profile;
    profile=2; // fixed artwork, not a reported drive mode
    dpMenu();
    profile=chosen;
    menu_tiles=selected;
    menu_accent=dpAccent();
}

static void cancel_contact23(void) {
    pressed=0;
    contact_ms=0;
    input23=(struct Touch23){0};
}

void ui23_background(void) {
    uint64_t old=active_grant;
    projecting23=0;
    stop_contact23();
    active_grant=deadline=0;
    visible=indicator_shown=0;
    cancel_contact23();
    calibration23[6]=0;
    motion_stop23();
    shown23=NULL;
    observed=(struct observations23){0};
    ex23=(struct ex_data23){0};
    if(aux23>=AUX_FIRST)aux23=AUX_VOLTS;
    panel_climate23=(struct climate23){0};
    cabin23=(struct ui23_climate){0};
    memset(cabin_heat23,0,sizeof cabin_heat23);
    klima_rx=(struct klima33){0};
    panel_audio23=(struct audio23){0};
    if(old)host.release(host.ctx,old);
}

// An OEM interruption can begin and end before the next render tick.
// Retire a grant already offered to the host even if we never drew it.
static void interrupt23(void) {
    ui23_background();
    if(!host.present)return;
    uint64_t pending=host.authorized(host.ctx);
    if(pending>last_offer) {
        last_offer=pending;
        host.release(host.ctx,pending);
    }
}

static void home_page23(void) {
    page=MENU23;
    vehicle_menu23=0;
    depth=0;
}

void ui23_disconnect(void) {
    interrupt23();
    // A disconnected listener did not observe an end to parking. Hold
    // each bank and the popup separately until its own explicit clear.
    invalidate_readings23(&reports);
    drop_orders23();
    // As the main menu, a dropped link is repaired in the background. Going
    // back to the tiles in the middle of a drive would look like a crash.
    if(!primary_menu)home_page23();
    car_clear();
}

void ui23_stop(void) {
    ui23_disconnect();
    menu_tiles=-1;
#ifdef VST_EMBEDDED23
    // Unpacking the artwork again takes long enough to be seen.
    if(!primary_menu)
#endif
    {
        if(art)munmap(art,B8_BYTES);
        art=NULL;
    }
    host=(struct ui23_host){0};
    request23=NULL;
    aux23=AUX_VOLTS;
    car_known23=store_pending23=0;
    notice23=NULL;
    saving23=start_view23=0;
    start_until23=0;
    reset_home23();
    // A restart in the same process must not replay the last permission.
    last_ms=0;
}

int ui23_preload(void) {
#ifdef VST_EMBEDDED23
    return !host.present && (art || load_embedded23());
#else
    return 0;
#endif
}

int ui23_start(const struct ui23_host *provided,const char *font_path,const char *atlas_path) {
    if(host.present || !provided || !provided->milliseconds || !provided->authorized ||
       !provided->present || !provided->release)return 0;
#ifdef VST_EMBEDDED23
    if(font_path || atlas_path || !ui23_preload())return 0;
#else
    if(!font_path || !atlas_path || !load_font_file23(font_path) ||
       !load_discover_file23(atlas_path,0))return 0;
    load_side_file23(atlas_path,"volume5532.raw",volumeArt,sizeof volumeArt);
    load_side_file23(atlas_path,"park5532.raw",parkArt,sizeof parkArt);
    load_media_file23(atlas_path);   // ícones OEM (opcional; vazio sem o arquivo)
#ifdef VST_IN_PROCESS23
    load_diag_file23(atlas_path);    // raio-x do Diagnóstico (opcional; diag.raw)
#endif
#endif
    dpInit();   // estado inicial b8 igual ao da referência (mostradores, listas, opções)
    host=*provided;
    if(!primary_menu || !started23)home_page23();
    started23=1;
    if(page==MENU23 || page==MORE23)prepare_menu_tiles(page);
    return 1;
}

static int read_clock23(uint64_t *now) {
    if(!host.present)return 0;
    *now=host.milliseconds(host.ctx);
    if(*now<last_ms || *now>UINT64_MAX-65000) {
        ui23_disconnect();
        return 0;
    }
    last_ms=*now;
    return 1;
}

static int allowed23(uint64_t now) {
    if(!active_grant)return 0;
    if(now>=deadline || !session23(now) ||
       host.authorized(host.ctx)!=active_grant) {
        ui23_background();
        return 0;
    }
    return 1;
}

// A valid VMF envelope does not guarantee a complete power or OPS report.
// Ignore other selectors, including the other group-198 measurements.
static int incomplete_priority23(unsigned group,unsigned event,const uint8_t *d,unsigned n) {
    if(group==12 && event==1)return !n;
    if(group==162 && event==6)return n<7;
    if(group==198 && event==0)
        return !n || (d[0]==1 && (n<3 || (d[2]==0xae && n<7)));
    if(group!=112 || event!=1)return 0;
    if(!n)return 1;
    if(d[0]==1 || d[0]==3)return n<5;
    if(d[0]==5 || d[0]==7)return n!=5;
    return ops_selector23(d[0]) && (n<3 || d[1]>2 || d[2]>5 || (d[1]==2 && n<4));
}

void ui23_receive(const uint8_t *packet,size_t length) {
    uint64_t now;
    if(!read_clock23(&now))return;
    ui23_receive_at(packet,length,now);
}

void ui23_receive_at(const uint8_t *packet,size_t length,uint64_t received_ms) {
    uint64_t now;
    if(!read_clock23(&now))return;
    if(received_ms>now || now-received_ms>=2500) {
        if(primary_menu)return;
        ui23_disconnect();
        return;
    }
    // A truncated report could itself be a parking or power transition.
    if(!packet || length<26 || length>4096 || packet[0]!=2) {
        if(primary_menu)return;
        ui23_disconnect();
        return;
    }
    unsigned n=packet[24]+256u*packet[25];
    if(n>length-26 || incomplete_priority23(packet[20],packet[21],packet+26,n)) {
        if(primary_menu)return;
        ui23_disconnect();
        return;
    }
    // PwrSetDesiredWakeState for the HMI only. An observed request
    // invalidates the previous session. RUNNING does not grant focus.
    if(packet[20]==VMF23_HMI_POWER && packet[21]==VMF23_WAKE) {
        consume_vmf(&reports,packet,length,received_ms);
        ui23_disconnect();
        home_page23();
        return;
    }
    // Do not let a fresh report silently revive an expired interval.
    if(!session23(now))interrupt23();
    else allowed23(now);
    if(consume_vmf(&reports,packet,length,received_ms) && !session23(now))
        interrupt23();
    // Surface a live Climatronic popup from the decoded BAP temperatures.
    if(active_grant)bap_popup23(active_grant,now);
}

unsigned ui23_vehicle_gaps(void) {
    uint64_t now;
    if(!read_clock23(&now))return UI23_NO_CLOCK;
    unsigned gaps=reports.hmi_suspended ? UI23_SUSPENDED : 0;
    if(!available(&reports,POWER_MODE,now))gaps|=UI23_NO_POWER;
    else if(in_standby(&reports,now))gaps|=UI23_STANDBY;
    if(!(reports.parking_seen&OPS_FRONT23))gaps|=UI23_NO_FRONT;
    if(!(reports.parking_seen&OPS_REAR23))gaps|=UI23_NO_REAR;
    if(!available(&reports,REVERSE,now))gaps|=UI23_NO_REVERSE;
    if(!available(&reports,EX_REVERSE,now))gaps|=UI23_NO_EX_REVERSE;
    return gaps;
}

uint32_t ui23_signal_mask(void) {
    uint64_t now;
    return read_clock23(&now) ? signal_bits23(&reports,now) : 0;
}

uint32_t ui23_service_mask(void) {
    uint64_t now;
    if(!read_clock23(&now) || reports.hmi_suspended || in_standby(&reports,now))return 0;
    const int fields[]={VOLUME_RAW,MUTE,BAL_RIGHT,BAL_REAR,BT_SIGNAL23,BT_BATTERY23,ODOMETER_KM};
    uint32_t bits=0;
    for(unsigned i=0;i<sizeof fields/sizeof fields[0];++i)
        if(available(&reports,fields[i],now))bits|=1u<<i;
    if(reports.radio_until>now)bits|=1u<<7;
    if(reports.media_until>now)bits|=1u<<8;
    if(reports.parking_banks&OPS_FRONT23)bits|=1u<<9;
    if(reports.parking_banks&OPS_REAR23)bits|=1u<<10;
    if(reports.parking_popup || reports.parking_popup_alt)bits|=1u<<11;
    if(available(&reports,REVERSE,now) && reports.field[REVERSE].value)bits|=1u<<12;
    if(available(&reports,EX_REVERSE,now) && reports.field[EX_REVERSE].value)bits|=1u<<13;
    return bits;
}

enum ui23_vehicle_state ui23_vehicle_status(void) {
    uint64_t now;
    if(!read_clock23(&now))return UI23_WAITING;
    if(primary_menu)return session23(now)?UI23_CLEAR:UI23_WAITING;
    switch(owner23(&reports,1,now)) {
    case OEM23:return UI23_PARKING;
    case PANEL23:return UI23_CLEAR;
    default:return UI23_WAITING;
    }
}

int ui23_foreground(uint64_t serial) {
    uint64_t now;
    if(!serial || !host.present || serial<=last_offer)return 0;
    ui23_background();
    last_offer=serial;
    if(!read_clock23(&now)) {
        host.release(host.ctx,serial);
        return 0;
    }
    unsigned ms=session23(now);
    if(!ms || host.authorized(host.ctx)!=serial) {
        host.release(host.ctx,serial);
        return 0;
    }
    active_grant=serial;
    grant_begin=now;
    last_input_ms=now;
    deadline=now+ms;
    return 1;
}

// Repaint at once after a touch or page change and on every tick while
// something moves. Otherwise a few times per second is enough for the clock,
// the needles and the volume popup, and leaves the processor to the car.
static unsigned interval23(uint64_t now) {
    if(slide23.on && slide23.finger && slide23.ready && slide23.dx==slide23.drawn)return 100;
    if(scroll23.on && scroll23.finger && list_px23()==scroll23.drawn)return 100;
    if(motion_on23())return 0;
    if(fold_to23!=(footer_page23(page) && !footer_visible23(now)?256:0))return 0;
    if(dpHandsMoving)return 0;
    if(climate_visible23(&panel_climate23,now))return 30;       // air jets and seat heat move
    if(page==MIRROR23 || now-last_touch23<1500)return 30;
    switch(page){
    case SPORT23:case LAPTIMER23:case OFFROAD23:case CLIMATE23:case MODE23:return 30;
    case PHOTOS23:return 60;
    }
    return 100;
}

// The current page, complete, into pixels.
static int paint_page23(uint64_t now) {
    list_count23=0;
    footer_ready23=0;
    if(page==MENU23 || page==MORE23) {
        car_use_vmf(&reports,1,now);
        link_dials23(now);
        prepare_menu_tiles(page);
        dpStatusLine();
        save_surface();
        if(notice23 && now<notice_until23)menu_tiles=-1; // the notice covered some tiles
    }else {
        menu_tiles=-1;
        if(!draw_page23(now))return 0;
    }
    return 1;
}

// The page uncovered by the finger, painted once. The routes, the history
// and the touch target stay on the page the driver is still holding.
static int uncover_page23(uint64_t now) {
    struct neighbor23 n;
    int kept=page,slot=slot_now23();
    if(!clean23 && !paint_page23(now))return 0;
    memcpy(from23,pixels,sizeof from23);
    if(!neighbor23(slide23.side,&n))return 0;
    page=n.page;
    take_slot23(n.slot);
    int ok=paint_page23(now);
    page=kept;
    take_slot23(slot);
    clean23=0;
    slide23.ready=1;
    return ok;
}

// Side panel: the dimmed page stays still and only the panel rises.
static const uint8_t *raise_panel23(uint64_t now) {
    int h=panel_height23(),top=PANEL_END23-h;
    int p=progress23(now,panel_move23.begin,PANEL_MS23),off=h-h*ease23(p)/1024;
    if(p==1024){panel_move23.on=0;return &pixels[0][0][0];}
    memcpy(out23,from23,sizeof out23);
    for(int y=top+off;y<FOOTER_TOP23;y++)
        memcpy(out23[y][PANEL_X23],pixels[y-off][PANEL_X23],PANEL_W23*3);
    return &out23[0][0][0];
}

// The dials grow with the folding bar. Painting them at every size does not fit
// in a 60 Hz frame, so both ends are painted once and mixed.
static const uint8_t *grow_dials23(uint64_t now) {
    fold_step23(now);
    if(!fold_moving23()){grow_on23=0;return NULL;}
    if(!grow_on23 || grow_to23!=fold_to23) {
        int kept=fold23;
        if(shown23!=&from23[0][0][0])memcpy(from23,shown23,sizeof from23);
        grow_from23=kept;
        fold23=grow_to23=fold_to23;
        int ok=paint_page23(now);
        fold23=kept;
        if(!ok || !read_clock23(&now))return NULL;
        fold_at23=now>16?now-16:now;
        fold_step23(now);
        grow_on23=1;
    }
    footer_compose23();
    int a=(fold23-grow_from23)*256/(grow_to23-grow_from23);
    memcpy(out23,pixels,42*2400);
    const uint8_t *s=from23[42][0],*e=pixels[42][0];
    uint8_t *o=out23[42][0];
    for(int i=0;i<(FOOTER_TOP23-42)*2400;i++)o[i]=(s[i]*(256-a)+e[i]*a)>>8;
    memcpy(out23[FOOTER_TOP23],pixels[FOOTER_TOP23],(480-FOOTER_TOP23)*2400);
    return &out23[0][0][0];
}

// A step made only of rows that are already painted, or NULL.
static const uint8_t *move_frame23(uint64_t now) {
    if(slide23.on) {
        if(slide23.finger){
            if(!slide23.ready && !uncover_page23(now)){motion_stop23();return NULL;}
            return compose_slide23(now);
        }
        if(!slide23.begin)return NULL;       // the new page is still to be painted
        int p=progress23(now,slide23.begin,slide23.ms);
        if(p==1024){
            int back=!slide23.commit;
            slide23.on=0;
            if(back)clean23=0;
            return NULL;
        }
        slide23.dx=slide23.start+(slide23.target-slide23.start)*ease23(p)/1024;
        return compose_slide23(now);
    }
    if(panel_move23.on && panel_move23.ready)return raise_panel23(now);
    if(page==COLORS23 && scroll23.on && clean23 && painted23 && now-full_at23<100) {
        scroll_step23(now);                  // only the strip moves
        draw_colors23();
        scroll23.drawn=list_px23();
        return &pixels[0][0][0];
    }
    int grows=page==SPORT23 || page==OFFROAD23;
    if(grows && clean23 && shown23 && painted23 && footer_ready23 && !scroll23.on && !vehicle_menu23 &&
       (grow_on23 || fold_to23!=(footer_visible23(now)?0:256)))return grow_dials23(now);
    grow_on23=0;
    if(clean23 && painted23 && footer_ready23 && !grows && !scroll23.on && !vehicle_menu23 &&
       now-full_at23<100) {
        fold_step23(now);
        footer_compose23();
        return &pixels[0][0][0];
    }
    return NULL;
}

static int hands_page23;             // página cujos ponteiros já estão na tela
int ui23_animating(void) {
    return primary_menu && visible && (pressed || dpHandsMoving || motion_on23());
}

// The factory strip also appears when the level cannot change, at either end.
static atomic_uint volume_keys23;
static unsigned volume_seen23;
static uint64_t volume_key_at23;
static int strip_rows23;
void ui23_volume_key(void) { atomic_fetch_add_explicit(&volume_keys23,1,memory_order_relaxed); }
int ui23_projection_strip(void) { return projecting23?strip_rows23:0; }

static void volume_notice23(uint64_t now) {
    if(volume_key_at23 && now-volume_key_at23>=AUDIO23_HOLD_MS)volume_key_at23=0;
    if(!volume_key_at23 || !reports.level_known)return;
    if(!panel_audio23.visible)panel_audio23.from=audio_level23(&panel_audio23);
    panel_audio23.visible|=AUDIO23_VOLUME;
}

unsigned ui23_volume_state(void) {
    if(!art || !reports.level_known)return 0;
    return 1u<<31|dpAccent()<<7|(reports.mute_known && reports.mute_on)<<6|(unsigned)(reports.level&63);
}
// The page is not on screen here. Its next frame has to start from nothing.
static void borrow_pixels23(void) {
    visible=0;
    painted23=0;
    clean23=0;
    shown23=NULL;
    menu_tiles=-1;
    motion_stop23();
}
const uint8_t *ui23_volume_strip(int *rows) {
    if(!ui23_volume_state())return NULL;
    struct audio23 a={.visible=AUDIO23_VOLUME,.level=reports.level,
                      .muted=reports.mute_known?reports.mute_on:-1};
    borrow_pixels23();
    draw_audio_notice23(&a,62,AUDIO23_MOVE_MS);
    *rows=62;
    return &pixels[0][0][0];
}
const uint8_t *ui23_parking_frame(const struct ui23_parking *p) {
    if(!art || !p || !parkArt[(PARK_CAR_W*(PARK_CAR_H/2)+PARK_CAR_W/2)*4+3])return NULL;
    borrow_pixels23();
    draw_parking23(p);
    return &pixels[0][0][0];
}

int ui23_draw(void) {
    uint64_t now;
    if(!read_clock23(&now) || !allowed23(now))return 0;
    unsigned keys=atomic_load_explicit(&volume_keys23,memory_order_relaxed);
    int knob=keys!=volume_seen23;
    if(knob)volume_key_at23=now;
    volume_seen23=keys;
    if(!knob && primary_menu && visible && painted23 && now>=painted23 && now-painted23<interval23(now)) {
        deadline=now+session23(now);
        return 1;
    }
    update_audio23(&panel_audio23,&reports,1,now);
    volume_notice23(now);
    frame_now23=now;
    status_live23=&reports;
    int indicator=climate_visible23(&panel_climate23,now);
    if(start_until23==START_PENDING23)start_until23=now+2500;
    if(now>=start_until23)start_until23=0;
    if(indicator || start_until23 || !primary_menu)motion_stop23();
    const uint8_t *frame=primary_menu && !indicator && !start_until23?move_frame23(now):NULL;
    if(!frame) {
        projecting23=0;
        clean23=0;
        full_at23=now;
        fold_step23(now);
        scroll_step23(now);
        dpHandStep=painted23 && hands_page23==page && now-painted23<300?1-exp(-(double)(now-painted23)/80):1;
        dpHandsMoving=0;
        hands_page23=page;
        frame=&pixels[0][0][0];
        if(indicator) {
            menu_tiles=-1;
            render_climate23(&panel_climate23,now,&klima_rx);
        } else if(start_until23) {
            startArt(0);
            menu_tiles=-1;
            save_surface();
        } else if(!paint_page23(now)) {
            ui23_background();
            return 0;
        } else {
            scroll23.drawn=list_px23();
            clean23=!vehicle_menu23;
        }
        if(vehicle_menu23 && !indicator && !start_until23) {
            menu_tiles=-1;
            dim_page23();
            if(panel_move23.on)memcpy(from23,pixels,sizeof from23);
            draw_panel23();
            if(panel_move23.on && read_clock23(&now)) {
                panel_move23.ready=1;
                panel_move23.begin=now>16?now-16:now;
                frame=raise_panel23(now);
            }else draw_panel_tip23();
            save_surface();
        }
        if(projecting23) {
            // No footer over the phone. The volume strip is the only exception.
            memset(pixels,0,sizeof pixels);
            strip_rows23=panel_audio23.visible?62:0;
            draw_audio_notice23(&panel_audio23,62,now);
        }
        else stop_contact23();
        if(slide23.on && slide23.commit && !slide23.begin && read_clock23(&now)) {
            // Count from here: painting a rich page must not eat the movement.
            slide23.begin=now>16?now-16:now;
            slide23.dx=slide23.start+(slide23.target-slide23.start)*ease23(progress23(now,slide23.begin,slide23.ms))/1024;
            frame=compose_slide23(now);
        }
    }
    // Foreground can disappear while drawing. Never submit that frame.
    if(!read_clock23(&now) || !allowed23(now))return 0;
    if(indicator && !climate_visible23(&panel_climate23,now)) {
        visible=0;
        return 0;
    }
    uint64_t until=now+session23(now);
    if(!host.present(host.ctx,active_grant,frame,until)) {
        ui23_background();
        return 0;
    }
    if(!read_clock23(&now) || !allowed23(now))return 0;
    shown23=frame;
    deadline=until;
    // A host can queue touches during rendering or presentation. The new
    // target becomes interactive only after presentation has completed.
    // Repainting the same page must not invalidate a gesture already in flight.
    painted23=now;
    if(!visible || indicator!=indicator_shown) {
        input_visible_ms=now;
        ++target_generation;
    }
    if(indicator!=indicator_shown)cancel_contact23();
    indicator_shown=indicator;
    visible=1;
    return 1;
}

int ui23_draw_granted(void) {
    if(!host.present)return 0;
    uint64_t serial=host.authorized(host.ctx);
    if(!serial) {
        ui23_background();
        return 0;
    }
    if(serial!=active_grant) {
        ui23_background();
        if(serial<=last_offer) {
            host.release(host.ctx,serial);
            return 0;
        }
        if(!ui23_foreground(serial))return 0;
    }
    return ui23_draw();
}

static void select_page23(int target) {
    int from=page,side=slide_side23;
    slide_side23=0;
    if(primary_menu) {
        if(target==RETURN_OEM23) {
            if(page==PERSONALIZE_HOME23 && editing_home23>=0) {   // grade -> visão geral
                editing_home23=-1;
                target=PERSONALIZE_HOME23;
            } else target=depth?history[--depth]:MENU23;
        } else if(target==MENU23)depth=0;
        else if(target>=0 && target!=page) {
            // A trip carousel is one navigation step. Revisiting a parent
            // pops the path instead of building a loop through the tabs.
            int trip=page>=TRIP_START23 && page<=TRIP_LONG23;
            if(!(trip && target>=TRIP_START23 && target<=TRIP_LONG23)) {
                int i=0;
                while(i<depth && history[i]!=target)i++;
                if(i<depth)depth=i;
                else if(depth<PRIVATE_END23)history[depth++]=page;
            }
        }
    } else if(target==RETURN_OEM23)handoff23(UI23_RETURN);
    if(target>=0) {
        if(target!=page){
            vehicle_menu23=0;
            list_first23=target==COLORS23?first_color23():0;
            list_shift23=0;
            saving23=0;
            trip_armed23=-1;
            if(page==PHOTOS23)dpPlay=0;
        }
        if(target!=PERSONALIZE_HOME23)editing_home23=-1;   // edição vive na Personalizar HOME
        // Both input paths have already released the contact. Keep the
        // calibrated stream's last axes while the same grant is active:
        // the Atmel driver omits unchanged coordinates on the next tap.
        contact_ms=0;
        if(primary_menu && target!=from) {
            // Opening, closing and the arrows cut straight to the page. Only
            // a page already following the finger finishes its movement.
            if(side)slide_page23(from,target,side);
            else motion_stop23();
        }
        page=target;
        visible=0; // Ignore further input until this page has been presented.
    }
}

static void complete_tap23(int x,int y,uint64_t now) {
    int from=page,target=route_private23(x,y,now);
    if(target==SETTINGS23 && from!=SETTINGS23 && (status_bar_page23(from) || from==MODE23))settings_from23=from;
    // With a compatible iPhone the App-Connect tile goes straight to CarPlay.
    if(target==APPCONN23 && (from==MENU23 || from==MORE23) && carplay_offered23())
        target=open_carplay23(from);
    if(vehicle_menu23 && primary_menu && !panel_move23.on) {
        memset(&panel_move23,0,sizeof panel_move23);
        panel_move23.on=1;
        fold23=fold_to23=0;          // the panel rises from the full bar
    }
    select_page23(target);
}

static int source_page23(enum ui23_destination source) {
    int dest;
    switch(source) {
    case UI23_RADIO:dest=TUNER23;break;
    case UI23_MEDIA:dest=PLAYBACK23;break;
    case UI23_SYSTEM:dest=SETTINGS23;break;
    case UI23_SOUND:dest=AUDIO23;break;
    case UI23_BALANCE:dest=BALANCE23;break;
    case UI23_PHONE:dest=PHONE23;break;
    case UI23_CONNECT:dest=CONNECT23;break;
    case UI23_CAR:dest=VEHICLE23;break;
    case UI23_CABIN:dest=CLIMATE23;break;
    default:return -1;
    }
    return dest;
}
// A key on the dashboard opens its page at once, without the passage of the
// page before it. The bar comes back so that the new page shows its functions.
static void open_source23(int dest) {
    if(page!=dest) {
        select_page23(dest);
        motion_stop23();
    }
    vehicle_menu23=NO_PANEL23;
    last_touch23=last_ms;
    painted23=0;
}

int ui23_select_source(uint64_t serial,uint64_t target,enum ui23_destination source) {
    int dest=source_page23(source);
    if(dest<0 || !primary_menu || !target || pressed || ui23_touch_generation(serial)!=target)return 0;
    open_source23(dest);
    return 1;
}

int ui23_prepare_source(enum ui23_destination source) {
    int dest=source_page23(source);
    if(dest<0 || !primary_menu || !host.present)return 0;
    stop_contact23();
    cancel_contact23();
    start_until23=0;
    open_source23(dest);
    return 1;
}

uint64_t ui23_touch_generation(uint64_t serial) {
    uint64_t now;
    if(!serial || serial!=active_grant || !read_clock23(&now) || !allowed23(now) ||
       !visible || indicator_shown || calibration23[6])return 0;
    return target_generation;
}

void ui23_touch(uint64_t serial,enum ui23_contact phase,int x,int y) {
    uint64_t now;
    if(!serial || serial!=active_grant || !read_clock23(&now) || !allowed23(now) ||
       !visible || indicator_shown || calibration23[6])return;
    // Between two frames the host state can be newer than the last frame. The
    // orders of this touch must not take it for a sample from the future.
    frame_now23=now;
    if(projecting23 && page!=MIRROR23) {
        pressed=0;
        project_contact23(phase,x,y);
        return;
    }
    if((unsigned)x>=800 || (unsigned)y>=480 || phase==UI23_CANCEL) {
        pressed=0;
        drag_settle23(now,0);        // a finger that leaves the glass lets go of the page
        return;
    }
    if(phase!=UI23_MOVE)painted23=0;
    if(phase==UI23_DOWN && !pressed) {
        pressed=1;
        contact_ms=now;
        start_x=x;
        start_y=y;
        if(primary_menu)gesture_begin23(x,y,now);
        // Barra diminuída: os ícones continuam valendo no primeiro toque. Só a
        // faixa dos rótulos e as setas dos mostradores, que não estão à vista,
        // apenas reabrem a barra.
        int hidden=(y>=FOOTER_TOP23 && y<FOOTER_FOLD23) || (y>=350 && y<FOOTER_TOP23 && (page==SPORT23 || page==OFFROAD23)) ||
                   (y>=61 && y<106 && x>=96 && x<704 && (page==SPORT23 || page==OFFROAD23));
        footer_reveal23=hidden && footer_page23(page) && !footer_visible23(now);
        last_touch23=now;                       // reexibe a barra
        return;
    }
    if(!pressed)return;
    if(primary_menu && phase!=UI23_DOWN) {
        // The lift repeats the last position. A drag that never left the
        // tolerance of a tap, on a shaking road, is still that tap.
        int dragging=gesture_move23(x,y,now);
        if(dragging && phase==UI23_MOVE)return;
        if(dragging || (phase==UI23_UP && gesture23.far>=1000)) {
            int tap=dragging && gesture23.far<=TAP_SLOP && now-contact_ms<TAP_TIMEOUT_MS;
            pressed=0;
            drag_settle23(now,tap);
            if(tap && !footer_reveal23)complete_tap23(start_x,start_y,now);
            footer_reveal23=0;
            return;
        }
    }
    if(now-contact_ms>=TAP_TIMEOUT_MS || abs(x-start_x)>TAP_SLOP || abs(y-start_y)>TAP_SLOP ||
       (phase!=UI23_UP && phase!=UI23_MOVE)) {
        if(primary_menu && page==TUNER23 && !vehicle_menu23 && !footer_reveal23 && now-contact_ms>=TAP_TIMEOUT_MS &&
           abs(x-start_x)<=TAP_SLOP && abs(y-start_y)<=TAP_SLOP)radio_hold23(start_x,start_y);
        pressed=0;
        return;
    }
    if(phase==UI23_MOVE)return;
    pressed=0;
    if(footer_reveal23){ footer_reveal23=0; return; } // só reexibiu a barra, não roteia
    complete_tap23(start_x,start_y,now);
}

void ui23_set_request_handler(ui23_request request) {
    if(host.present)request23=request;
}
static int valid_input23(uint64_t serial,uint64_t *now) {
    return serial && serial==active_grant && read_clock23(now) && allowed23(*now);
}

int ui23_calibrate(uint64_t serial,const int a[9]) {
    uint64_t now;
    if(!valid_input23(serial,&now))return 0;
    cancel_contact23();
    if(!a || !a[6] || a[7]!=800 || a[8]!=480 ||
       (int64_t)a[0]*a[4]==(int64_t)a[1]*a[3]) {
        ui23_background();
        return 0;
    }
    memcpy(calibration23,a,sizeof calibration23);
    return 1;
}

void ui23_input(uint64_t serial,uint16_t type,uint16_t code,int32_t value) {
    uint64_t now;
    if(!valid_input23(serial,&now) || !calibration23[6])return;
    if(type==EV_SYN && code==SYN_DROPPED) {
        ui23_background();
        return;
    }
    if(!visible || indicator_shown || projecting23) {
        // Skipping even one event makes cached axes unreliable.
        cancel_contact23();
        return;
    }
    int x,y;
    // An empty protocol A packet after a discarded press can only be a
    // stray lift if there is no known position. Do not start a phantom tap
    // that would also swallow the first real press on the newly visible page.
    if(type==EV_SYN && code==SYN_REPORT && input23.packets==1 &&
       !input23.known && !input23.moved && !input23.held &&
       !input23.button && !input23.tracked) {
        cancel_contact23();
        return;
    }
    // A delayed lift is not a tap. Preserve the contact until release
    // so the empty protocol A end packet cannot become a new press.
    int was_held=input23.held;
    if(was_held && now-contact_ms>=TAP_TIMEOUT_MS)input23.cancelled=1;
    struct sample32 event={.type=type,.code=code,.value=value};
    int tapped=tap23(&input23,event,calibration23,&x,&y);
    if(!was_held && input23.held)contact_ms=now;
    if(tapped)complete_tap23(x,y,now);
}

int ui23_copy_bgrx(const uint8_t *rgb,uint8_t *out,size_t capacity,size_t stride) {
    if(!rgb || !out || stride<3200 || capacity/stride<480)return 0;
    for(int y=0;y<480;y++){
        uint8_t *row=out+y*stride;
        for(int x=0;x<800;x++,rgb+=3,row+=4){
            row[0]=rgb[2];row[1]=rgb[1];row[2]=rgb[0];row[3]=255;
        }
    }
    return 1;
}

int ui23_indicate(uint64_t serial,const struct ui23_climate *s) {
    uint64_t now;
    if(!s || !valid_input23(serial,&now) || s->sampled_ms<grant_begin ||
       !update_climate23(&panel_climate23,s,now))return 0;
    remember_cabin23(s);
    cancel_contact23();
    visible=0;
    return 1;
}

static int current_sample23(uint64_t serial,uint64_t time) {
    uint64_t now;
    return valid_input23(serial,&now) && time>=grant_begin && time<=now && now-time<=500;
}

void ui23_input_report(const struct ui23_touch_report *r) {
    if(!r || !active_grant || r->serial!=active_grant)return;
    if(!current_sample23(r->serial,r->sampled_ms) ||
       !r->events || !r->count || r->count>64) {
        ui23_background();
        return;
    }
    // Validate the whole report before dispatching even a lift. Otherwise
    // an invalid suffix could still trigger navigation or an OEM request.
    for(size_t i=0;i<r->count;i++){
        const struct ui23_event *e=&r->events[i];
        int end=e->type==EV_SYN && e->code==SYN_REPORT;
        if(end!=(i+1==r->count) || (e->type==EV_SYN && e->code==SYN_DROPPED)){
            ui23_background();
            return;
        }
    }
    if(r->sampled_ms<input_visible_ms) {
        cancel_contact23();
        return;
    }
    if(r->sampled_ms<last_input_ms) {
        ui23_background();
        return;
    }
    last_input_ms=r->sampled_ms;
    for(size_t i=0;i<r->count && active_grant==r->serial;i++){
        const struct ui23_event *e=&r->events[i];
        ui23_input(r->serial,e->type,e->code,e->value);
    }
}

int ui23_exlap_rx(uint64_t serial,uint64_t time,const char *xml,size_t size,
                  const struct ui23_exlap_profile *profile) {
    struct ex_parse23 p;
    if(!current_sample23(serial,time) || !ex_read23(&p,xml,size))return 0;
    struct ex_sample23 *s=&ex23.field[p.id], prev=*s;
    if(prev.seen && time<=prev.time)return 0;
    double value=0;
    int valid=ex_value23(&p,&value);
    if(p.id==EX_REFUEL && (!profile || profile->cycle_since_refuel!=1))valid=0;
    int seat=p.id==EX_LEFT || p.id==EX_RIGHT;
    if(seat){
        const struct ui23_heat_codes *heat=profile?profile->heat:NULL;
        int level=valid && heat && heat->driver_zone==1 ?
            klima33_level(heat->code[p.id-EX_LEFT],(uint8_t)value):-1;
        valid=level>=0 && ((level==0)==(!strcmp(p.state,"off")));
        value=level;
    }
    *s=(struct ex_sample23){.time=time,.seen=1,.valid=valid,.value=valid?value:0};
    if(!seat)return 1;
    if(!valid){
        if(panel_climate23.from_exlap)panel_climate23=(struct climate23){0};
        return 1;
    }
    // Require a baseline and a fresh value for each side, including OFF.
    if(!ex_fresh23(&prev,p.id,time) || prev.value==value ||
       !ex_fresh23(&ex23.field[EX_LEFT],EX_LEFT,time) ||
       !ex_fresh23(&ex23.field[EX_RIGHT],EX_RIGHT,time))return 1;
    struct ui23_climate event={.sampled_ms=time,
        .heat={(uint8_t)ex23.field[EX_LEFT].value,(uint8_t)ex23.field[EX_RIGHT].value},
        .event=p.id==EX_LEFT?UI23_SEAT_L:UI23_SEAT_R};
    if(ui23_indicate(serial,&event))panel_climate23.from_exlap=1;
    return 1;
}

int ui23_klima33_rx(uint64_t serial,uint64_t time,unsigned can_id,
                    const uint8_t *data,size_t size,const struct ui23_heat_codes *heat) {
    struct ui23_climate event;
    if(!current_sample23(serial,time) || can_id!=0x6db)return 0;
    int changed=klima33_rx(&klima_rx,time,can_id,data,size,heat,&event);
    if(!klima_rx.ready || klima_rx.status[K33_SUPPRESS]) {
        if(panel_climate23.from_pq)panel_climate23=(struct climate23){0};
        return 0;
    }
    if(!changed)return 0;
    if(seat_event23(event.event)) {
        if(!ui23_indicate(serial,&event))return 0;
    } else {
        // A single property isn't a complete cabin observation. Never feed
        // unknown temperatures or outlet states to the full renderer.
        if(panel_climate23.current.event && time<=panel_climate23.current.sampled_ms)return 0;
        panel_climate23=(struct climate23){.current=event};
        cancel_contact23();
        visible=0;
    }
    panel_climate23.from_pq=1;
    return 1;
}
// Live Climatronic popup from the VMF 112/1 BAP temperatures (selectors 0x3b
// and 0x3c). Read-only. The absolute temperature scale and the seat/A-C/fan
// selectors are NOT calibrated for this car (see live.h "No default vehicle
// mapping"): only the two setpoints are mapped, and only inside the validated
// window, so an unconfirmed car can never produce a wrong popup -- out of range
// it simply shows nothing. Confirm the scale with tools/jetta_live/klima_probe23
// before mapping fan, A/C or seats here.
static void bap_popup23(uint64_t serial,uint64_t now) {
    int rl=bap_climate23(&reports,0x3b,now);   // BAP_TEMP_L100, 1000..3550 (cC)
    int rr=bap_climate23(&reports,0x3c,now);
    if(rl<0 || rr<0)return;                     // need both sides
    int tl=rl/50, tr=rr/50;                     // PROVISIONAL half-degC; confirm on car
    if(tl<34 || tl>52 || tr<34 || tr>52)return; // outside setpoint window -> no popup
    static int seen, pl, pr;
    if(car_known23 && now-car23.sampled_ms<STATE_MS23 && car23.climate_ready>0)return; // state_popup23 knows more
    int ev=0;
    if(seen && tl!=pl)ev=UI23_TEMP_L;
    else if(seen && tr!=pr)ev=UI23_TEMP_R;
    seen=1; pl=tl; pr=tr;
    if(!ev)return;                              // first sample or no change
    struct ui23_climate c={.sampled_ms=now,.temp2={(uint8_t)tl,(uint8_t)tr},
                           .event=(uint8_t)ev};
    ui23_indicate(serial,&c);
}
// The unit's own climate and seat heater readings, as sent by the car. One
// popup per change. The first reading is only a baseline, a page that already
// shows the climate needs none, and nothing unknown is ever filled in.
static struct { int seats,air,vip,code[2],seat[2],temp[2],power,sync,automatic,flow,bridge,on,stage; } seen_state23;
int ui23_seats_known(void) {
    uint64_t now;
    return read_clock23(&now) && car_known23 && now>=car23.sampled_ms &&
           now-car23.sampled_ms<STATE_MS23 && car23.seat_ready[0]>0 && car23.seat_ready[1]>0;
}
static int code_moved23(int side) {
    return vip_temp23[side]>=0 && seen_state23.code[side]>=0 && vip_temp23[side]!=seen_state23.code[side];
}
static void state_popup23(uint64_t now) {
    const struct ui23_state *s=&car23;
    int temp[2];
    const int air=cabin_known23(s,temp),left=temp[0],right=temp[1];
    const int seats=s->seat_ready[0]>0 && s->seat_ready[1]>0 && s->seat[0]>=0 && s->seat[0]<=3 &&
                    s->seat[1]>=0 && s->seat[1]<=3;
    const struct car_climate link=link_climate23(now);
    int event=0;
    if(seats && seen_state23.seats) {
        if(s->seat[0]!=seen_state23.seat[0])event=UI23_SEAT_L;
        else if(s->seat[1]!=seen_state23.seat[1])event=UI23_SEAT_R;
    }
    const int flow=s->flow>0?s->flow&7:0;
    if(!event && air && seen_state23.air && seen_state23.vip==vip_cabin23) {
        const int moved=flow^seen_state23.flow;
        if((s->climate_power!=0)!=seen_state23.power)event=UI23_POWER;
        else if(left!=seen_state23.temp[0] || code_moved23(0))event=UI23_TEMP_L;
        else if(right!=seen_state23.temp[1] || code_moved23(1))event=UI23_TEMP_R;
        else if((s->climate_sync==1)!=seen_state23.sync)event=UI23_SYNC;
        else if((s->automatic==1)!=seen_state23.automatic)event=UI23_AUTO;
        else if(moved)event=moved&DP_GLASS?UI23_GLASS:moved&DP_FACE?UI23_FACE:UI23_FEET;
        else {
            const int known=link.has&seen_state23.bridge,changed=(link.on^seen_state23.on)&known;
            if(changed&CAR_AIR_AC)event=UI23_AC;
            else if(changed&CAR_AIR_RECIRC)event=UI23_RECIRC;
            else if(changed&CAR_AIR_REAR)event=UI23_REAR;
            // The automatic mode moves the blower all the time. Nobody asked for that.
            else if(known&CAR_AIR_FAN && link23.stage!=seen_state23.stage && s->climate_power && s->automatic!=1)
                event=UI23_FAN;
        }
    }
    seen_state23.bridge=link.has;seen_state23.on=link.on;seen_state23.stage=link23.stage;
    const int side=event==UI23_TEMP_R,rise=vip_temp23[side]>seen_state23.code[side];
    for(int i=0;i<2;i++)seen_state23.code[i]=vip_temp23[i];
    seen_state23.seats=seats;seen_state23.air=air;seen_state23.vip=vip_cabin23;
    if(seats)for(int i=0;i<2;i++)seen_state23.seat[i]=s->seat[i];
    if(air) {
        seen_state23.temp[0]=left;seen_state23.temp[1]=right;
        seen_state23.power=s->climate_power!=0;seen_state23.sync=s->climate_sync==1;
        seen_state23.automatic=s->automatic==1;seen_state23.flow=flow;
    }
    if(!event || !active_grant || page==CLIMATE23 || ui23_projecting())return;
    struct ui23_climate c={.sampled_ms=now,.event=(uint8_t)event};
    int unknown=1;
    if(seats)for(int i=0;i<2;i++)c.heat[i]=(uint8_t)s->seat[i];
    if(!seat_event23(event)) {
        const int on=s->climate_power!=0;
        c.temp2[0]=(uint8_t)(vip_cabin23?1:left);c.temp2[1]=(uint8_t)(vip_cabin23?1:right);
        if(vip_cabin23 && event==(side?UI23_TEMP_R:UI23_TEMP_L))c.temp2[side]=rise?2:1;
        unknown=bridge_air23(&c,on,now);
        c.flow=on?(uint8_t)flow:0;
        c.sync=s->climate_sync==1;c.automatic=s->automatic==1;
    }
    // The climate page reads the service itself. Keep the stand-in stage out of it.
    const struct ui23_climate cabin=cabin23;
    if(ui23_indicate(active_grant,&c)) {
        panel_climate23.from_state=unknown;
        // Only the direction of the change is known, not the two values.
        if(vip_cabin23 && event==(side?UI23_TEMP_R:UI23_TEMP_L))panel_climate23.previous.temp2[side]=rise?1:2;
    }
    cabin23=cabin;
}
int ui23_journey_report(uint64_t serial,const struct ui23_trip *t) {
    if(!t || !current_sample23(serial,t->sampled_ms) || t->period>UI23_LONG ||
       t->km10>9999999 || t->minutes>599999 || t->average_kmh>400 ||
       t->km_per_l10>9999 || t->range_km>9999)return 0;
    unsigned bit=1u<<t->period;
    if((observed.trips&bit) && observed.trip[t->period].sampled_ms>=t->sampled_ms)return 0;
    observed.trip[t->period]=*t;
    observed.trips|=bit;
    update_range23(t->sampled_ms,(int)t->range_km);
    return 1;
}
int ui23_pq_mfa1_rx(uint64_t serial,uint64_t time,unsigned can_id,
                     const uint8_t *data,size_t size) {
    if(can_id!=0x629 || !data || (size!=7 && size!=8) ||
       !current_sample23(serial,time) ||
       (observed.instant_seen && time<=observed.instant_at))return 0;
    // Keep the original consumption unit. In particular, litres per hour
    // at idle cannot be converted to km/l using the trip's average speed.
    unsigned rate=data[0] | ((data[1]&15u)<<8);
    observed.instant_seen=1;
    observed.instant_at=time;
    observed.instant10=rate;
    observed.instant_unit=rate<0xffe ? data[1]>>4 : 0;
    // MA1_Reichweite, LE bits 16..29. Only the unambiguous km flag
    // is supported. Byte 7 can refer to another fuel, not this range.
    unsigned word=data[2] | ((unsigned)data[3]<<8);
    int km=word&0x3fff;
    if((word>>14)!=1 || km>=0x3ffe)km=-1;
    update_range23(time,km);
    return 1;
}
int ui23_mode_report(uint64_t serial,uint64_t time,enum ui23_mode mode) {
    if(!current_sample23(serial,time) || (unsigned)mode>UI23_INDIVIDUAL ||
       (observed.has_mode && time<=observed.mode_at))return 0;
    observed.has_mode=1;observed.mode_at=time;observed.mode=mode;
    return 1;
}
#include "prefs23.h"
