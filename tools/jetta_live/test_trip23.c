// Decoding and guest navigation only. No display, files or vehicle access.
#define VST_ARM23_DISPLAY
#include "routes23.h"
#include "trip23.h"
#include "signals23.h"
#include <assert.h>

static void report(struct live *s,unsigned selector,unsigned raw) {
    uint8_t msg[37]={2,[20]=198,[24]=11,[26]=1,2,selector,0,0,raw>>8,raw};
    assert(consume_vmf(s,msg,sizeof msg,100));
}

static void missing(struct trip_text23 text) {
    assert(!strcmp(text.distance,"-- km") && !strcmp(text.duration,"--:-- h"));
    assert(!strcmp(text.mean,"-- km/h") && !strcmp(text.rate,"-- km/l"));
    assert(!strcmp(text.range,"-- km") && !*text.instant);
}

int main(void) {
    struct live s={0};
    // Vehicle status reads the 24-bit, big-endian total directly in km.
    // It must never fill the trip memories, including the refuel page.
    uint8_t odo[30]={2,[20]=162,[21]=9,[24]=4,[26]=3,1,2,3};
    int km;
    assert(consume_vmf(&s,odo,sizeof odo,100));
    assert(reading23(&s,ODOMETER_KM,100,&km) && km==66051);
    for(int i=0;i<3;i++)missing(trip_from_vmf23(&s,i,100));
    s.hmi_suspended=1;
    assert(!reading23(&s,ODOMETER_KM,100,&km));
    s.hmi_suspended=0;
    assert(!reading23(&s,ODOMETER_KM,60100,&km));
    memset(odo+27,0,3);
    assert(consume_vmf(&s,odo,sizeof odo,101) && reading23(&s,ODOMETER_KM,101,&km) && km==0);
    memset(odo+27,255,3);
    assert(consume_vmf(&s,odo,sizeof odo,102) && !reading23(&s,ODOMETER_KM,102,&km));
    s=(struct live){0};
    // Independent VMF 198/0 memories, with deliberately different units.
    static const unsigned samples[]={32,80,1,72,0,0,43,86,2,115,86,0,40,0};
    for(unsigned i=0;i<sizeof samples/sizeof samples[0];i++)report(&s,0xcd+i,samples[i]);
    assert(!signal_bits23(&s,100)); // no power report yet
    s.field[POWER_MODE]=(struct sample){3,UINT64_MAX};
    assert(signal_bits23(&s,100)==(255u<<6));
    report(&s,0xdb,140);
    assert(!valid_oil23(&s,100));
    report(&s,0xdd,0);
    assert(valid_oil23(&s,100) && signal_bits23(&s,100)==((255u<<6)|16u));
    report(&s,0xdd,1);
    assert(!valid_oil23(&s,100));
    struct trip_text23 start=trip_from_vmf23(&s,0,100),total=trip_from_vmf23(&s,2,100);
    assert(!strcmp(start.distance,"32 km") && !strcmp(start.duration,"1:12 h"));
    assert(!strcmp(start.mean,"43 km/h") && !strcmp(start.rate,"12,5 km/l"));
    assert(!strcmp(total.distance,"86 km") && !strcmp(total.duration,"1:55 h"));
    assert(!strcmp(total.mean,"40 km/h") && !strcmp(total.rate,"8,6 km/l"));
    missing(trip_from_vmf23(&s,1,100)); // never fill "since refuel" from MFA2/3
    report(&s,0xca,0);
    assert(!*trip_from_vmf23(&s,0,100).instant);
    report(&s,0xcc,8);
    assert(signal_bits23(&s,100)==((255u<<6)|32u));
    assert(!strcmp(trip_from_vmf23(&s,0,100).instant,"Atual  0,0 l/h"));
    report(&s,0xcc,1);
    report(&s,0xca,83);
    assert(!strcmp(trip_from_vmf23(&s,2,100).instant,"Atual  8,3 l/100 km"));
    assert(!*trip_from_vmf23(&s,0,2600).instant);
    assert(!strcmp(trip_from_vmf23(&s,0,2600).rate,"12,5 km/l"));
    missing(trip_from_vmf23(&s,0,10100));
    assert(!signal_bits23(&s,10100));
    missing(trip_from_vmf23(NULL,2,100));
    s.hmi_suspended=1;
    missing(trip_from_vmf23(&s,2,100));
    s.hmi_suspended=0;
    report(&s,0xd1,1);
    report(&s,0xcc,3);
    start=trip_from_vmf23(&s,0,100);
    assert(!strcmp(start.distance,"-- km") && !*start.instant && !strcmp(start.mean,"43 km/h"));
    assert(!strcmp(trip_from_vmf23(&s,2,100).distance,"86 km"));
    assert(AUDIO23==6 && !strcmp(panel_pages[7],"tripStart") && !strcmp(panel_pages[8],"tripLong"));
    assert(panel_tap23(VEHICLE23,150,441)==TRIP_START23);
    assert(panel_tap23(TRIP_START23,752,72)==TRIP_LONG23);
    assert(panel_tap23(TRIP_LONG23,48,72)==TRIP_START23);
    assert(panel_tap23(TRIP_LONG23,150,441)==VEHICLE23);
    assert(panel_tap23(TRIP_START23,600,441)==SPORT23);
    assert(panel_tap23(SPORT23,645,224)==SPORT_OIL23);
    assert(panel_tap23(SPORT_OIL23,645,224)==SPORT23);
    assert(panel_tap23(TRIP_START23,752,20)==RETURN_OEM23);
    assert(panel_tap23(TRIP_LONG23,250,250)==-1);
    puts("PASS 198/0 trip pages, units, invalidation, expiry and touch navigation");
}
