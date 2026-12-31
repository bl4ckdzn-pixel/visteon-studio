#ifndef JETTA_HOST23_H
#define JETTA_HOST23_H
#ifdef VST_IN_PROCESS23
#include "command23.h"

// Renderer side of command23.h. A page shows only what the host reported.
// A tap queues one order and the page changes when the new value comes back.
enum { ORDERS23=16, ORDER_MS23=1500, STATE_MS23=3000, NOTICE_MS23=2200 };
static struct ui23_state car23;
static int car_known23;
static struct { struct ui23_order order; uint64_t at; } orders23[ORDERS23];
static unsigned order_first23,order_count23;
static int store_pending23;
static const char *notice23;
static uint64_t notice_until23;

static struct ui23_state blank_state23(void) {
    struct ui23_state s;
    memset(&s,0xff,sizeof s);               // -1 = not reported
    s.sampled_ms=0;
    s.devices=0;s.profiles=0;
    memset(s.presets,0,sizeof s.presets);
    memset(s.stations,0,sizeof s.stations);
    memset(s.title,0,sizeof s.title);
    memset(s.artist,0,sizeof s.artist);
    memset(s.album,0,sizeof s.album);
    memset(s.phone,0,sizeof s.phone);
    memset(s.bt_name,0,sizeof s.bt_name);
    memset(s.caller,0,sizeof s.caller);
    memset(s.paired,0,sizeof s.paired);
    memset(s.found,0,sizeof s.found);
    s.presets_known=0;s.station_count=-1;
    s.paired_count=s.found_count=0;
    s.time_editable=s.date_editable=0;
    s.profile_ready=s.climate_ready=0;
    s.carplay=UI23_CP_NONE;
    memset(s.trip_ready,0,sizeof s.trip_ready);
    s.usb_apps=0;memset(s.usb_name,0,sizeof s.usb_name);
    memset(s.seat_ready,0,sizeof s.seat_ready);
    return s;
}
static int car_live23(void) {
    return car_known23 && frame_now23>=car23.sampled_ms &&
           frame_now23-car23.sampled_ms<STATE_MS23;
}
static const struct ui23_state *state23(void) {
    static struct ui23_state blank;
    static int ready;
    if(car_live23())return &car23;
    if(!ready){blank=blank_state23();ready=1;}
    return &blank;
}
static void notify23(const char *text) {
    notice23=text;
    notice_until23=frame_now23+NOTICE_MS23;
}
static int order23(enum ui23_command command,int a,int b,const char *text) {
    if(!car_live23()){notify23("Sem resposta da central");return 0;}
    if(order_count23==ORDERS23){notify23("Aguarde a central");return 0;}
    unsigned i=(order_first23+order_count23++)%ORDERS23;
    orders23[i].order=(struct ui23_order){.command=command,.a=a,.b=b};
    if(text)snprintf(orders23[i].order.text,sizeof orders23[i].order.text,"%s",text);
    orders23[i].at=frame_now23;
    return 1;
}
static int ask23(enum ui23_command command,int a,int b) {return order23(command,a,b,NULL);}
// Use when the page depends on a value or feature the host did not offer.
static int ask_if23(int offered,enum ui23_command command,int a,int b) {
    if(car_live23() && !offered){notify23("Indisponível nesta central");return 0;}
    return ask23(command,a,b);
}
static void drop_orders23(void) {order_first23=order_count23=0;}
static int audio_value23(int selector) {
    return state23()->audio[selector];
}
static void set_audio23(int selector,int value,int low,int high) {
    if(value<low)value=low;
    if(value>high)value=high;
    ask_if23(audio_value23(selector)>=0,UI23_DO_AUDIO,selector,value);
}
static void save_choices23(void) {store_pending23=1;}
#endif
#endif
