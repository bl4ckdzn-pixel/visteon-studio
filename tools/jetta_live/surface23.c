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
#include "panel.h"
#include "touch23.h"
#include "climate23.h"
#include "klima33.h"
#ifdef VST_EMBEDDED23
#include "embedded23.h"
#endif

static struct ui23_host host;
static struct live reports;
static struct klima33 klima_rx;
#ifdef VST_VMF23_TEST
// Inspect the renderer's own decoded fields on the same event loop. Never
// expose this test hook in a normal build or grant video/input through it.
const struct live *ui23_test_reports(void) { return &reports; }
#endif
static uint64_t active_grant, last_offer, deadline, last_ms;
static int page, visible, pressed, start_x, start_y;
static int calibration23[7], indicator_shown;
static struct Touch23 input23;
static uint64_t grant_begin;
static uint64_t input_visible_ms;
static uint64_t target_generation;
static uint64_t last_input_ms;
static uint64_t contact_ms;
enum { TAP_TIMEOUT_MS=1500 };
#include "pages23.h"

// Only the 42 px status strip of the private menu is dynamic. Keep the
// static tiles in the existing RGB buffer. Every swap still needs a new
// ownership check and the status strip is always repainted from live data.
static int menu_tiles=-1;
static unsigned menu_accent;
static void prepare_menu_tiles(int selected) {
    if(menu_tiles==selected && menu_accent==dpAccent())return;
    bpage=selected==MORE23?9:0;
    profile=2; // fixed artwork, not a reported drive mode
    dpMenu();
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
    active_grant=deadline=0;
    visible=indicator_shown=0;
    cancel_contact23();
    calibration23[6]=0;
    observed=(struct observations23){0};
    ex23=(struct ex_data23){0};
    if(aux23>=AUX_FIRST)aux23=AUX_VOLTS;
    panel_climate23=(struct climate23){0};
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

void ui23_disconnect(void) {
    interrupt23();
    // A disconnected listener did not observe an end to parking. Hold
    // each bank and the popup separately until its own explicit clear.
    invalidate_readings23(&reports);
    page=MENU23;
    car_clear();
}

void ui23_stop(void) {
    ui23_disconnect();
    menu_tiles=-1;
    if(art)munmap(art,B8_BYTES);
    art=NULL;
    host=(struct ui23_host){0};
    request23=NULL;
    aux23=AUX_VOLTS;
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
#endif
    host=*provided;
    page=MENU23;
    prepare_menu_tiles(page);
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
    if(now>=deadline || !lifetime23(&reports,1,now) ||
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
        ui23_disconnect();
        return;
    }
    // A truncated report could itself be a parking or power transition.
    if(!packet || length<26 || length>4096 || packet[0]!=2) {
        ui23_disconnect();
        return;
    }
    unsigned n=packet[24]+256u*packet[25];
    if(n>length-26 || incomplete_priority23(packet[20],packet[21],packet+26,n)) {
        ui23_disconnect();
        return;
    }
    // PwrSetDesiredWakeState for the HMI only. An observed request
    // invalidates the previous session. RUNNING does not grant focus.
    if(packet[20]==VMF23_HMI_POWER && packet[21]==VMF23_WAKE) {
        consume_vmf(&reports,packet,length,received_ms);
        ui23_disconnect();
        return;
    }
    // Do not let a fresh report silently revive an expired interval.
    if(!lifetime23(&reports,1,now))interrupt23();
    else allowed23(now);
    if(consume_vmf(&reports,packet,length,received_ms) && !lifetime23(&reports,1,now))
        interrupt23();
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

enum ui23_vehicle_state ui23_vehicle_status(void) {
    uint64_t now;
    if(!read_clock23(&now))return UI23_WAITING;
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
    unsigned ms=lifetime23(&reports,1,now);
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

int ui23_draw(void) {
    uint64_t now;
    if(!read_clock23(&now) || !allowed23(now))return 0;
    update_audio23(&panel_audio23,&reports,1,now);
    int indicator=climate_visible23(&panel_climate23,now);
    if(indicator || (page!=MENU23 && page!=MORE23))menu_tiles=-1;
    if(indicator) {
        render_climate23(&panel_climate23,now);
    } else if(page==MENU23 || page==MORE23) {
        car_use_vmf(&reports,1,now);
        prepare_menu_tiles(page);
        dpStatusLine();
        save_surface();
    } else if(!draw_page23(now)) {
        ui23_background();
        return 0;
    }
    // Foreground can disappear while drawing. Never submit that frame.
    if(!read_clock23(&now) || !allowed23(now))return 0;
    if(indicator && !climate_visible23(&panel_climate23,now)) {
        visible=0;
        return 0;
    }
    uint64_t until=now+lifetime23(&reports,1,now);
    if(!host.present(host.ctx,active_grant,&pixels[0][0][0],until)) {
        ui23_background();
        return 0;
    }
    if(!read_clock23(&now) || !allowed23(now))return 0;
    deadline=until;
    // A host can queue touches during rendering or presentation. The new
    // target becomes interactive only after presentation has completed.
    // Repainting the same page must not invalidate a gesture already in flight.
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

static void complete_tap23(int x,int y,uint64_t now) {
    int target=route_private23(x,y,now);
    if(target==RETURN_OEM23)handoff23(UI23_RETURN);
    else if(target>=0) {
        if(target!=SETTINGS23)editing_home23=-1;
        // Both input paths have already released the contact. Keep the
        // calibrated stream's last axes while the same grant is active:
        // the Atmel driver omits unchanged coordinates on the next tap.
        contact_ms=0;
        page=target;
        visible=0; // Ignore further input until this page has been presented.
    }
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
    if((unsigned)x>=800 || (unsigned)y>=480 || phase==UI23_CANCEL) {
        pressed=0;
        return;
    }
    if(phase==UI23_DOWN && !pressed) {
        pressed=1;
        contact_ms=now;
        start_x=x;
        start_y=y;
        return;
    }
    if(!pressed)return;
    if(now-contact_ms>=TAP_TIMEOUT_MS || abs(x-start_x)>12 || abs(y-start_y)>12 ||
       (phase!=UI23_UP && phase!=UI23_MOVE)) {
        pressed=0;
        return;
    }
    if(phase==UI23_MOVE)return;
    pressed=0;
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
    if(!visible || indicator_shown) {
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
