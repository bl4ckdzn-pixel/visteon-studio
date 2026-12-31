// Offline VMF reports only. No driver, display grant or CAN frames.
#include <assert.h>
#include <stdio.h>
#include "telemetry.h"
#include "signals23.h"
#include "priority23.h"

static struct live s;
static uint64_t now=100;

#define FEED(g,e,...) do { \
    const uint8_t d[]={__VA_ARGS__}; \
    uint8_t bytes[26+sizeof d]={2,[20]=g,[21]=e,[24]=sizeof d}; \
    memcpy(bytes+26,d,sizeof d); \
    assert(consume_vmf(&s,bytes,sizeof bytes,now)); \
}while(0)
#define VALUE(id,raw) FEED(198,0,1,2,id,0,0,(raw)>>8,(raw)&255,0,0,0,0)

static void check(int id,int expected) {
    int value;
    assert(reading23(&s,id,now,&value) && value==expected);
}

int main(void) {
    double v;
    int seconds;
    FEED(12,4,0x05,0,0,0);
    check(ACCESSORY,1);check(IGNITION,1);
    assert(!signal_bits23(&s,now) && !lifetime23(&s,1,now));
    FEED(12,1,3);
    assert(signal_bits23(&s,now)==(3u<<27));
    FEED(12,4,0xfc,0,0,0);
    check(ACCESSORY,0);assert(!reading23(&s,IGNITION,now,NULL));
    FEED(12,4,1);
    assert(!signal_bits23(&s,now));
    FEED(12,4,5,0,0,0);
    FEED(162,3,0,0,1);
    check(ACCESSORY,0);check(IGNITION,0);check(LIGHTS,1);
    FEED(162,3,255,2,0);
    assert(!signal_bits23(&s,now));
    FEED(16,3,6,0x1a,0x90,0);
    FEED(198,0,1,0,0xc0,0,0,0x25,8);
    assert(!reading23(&s,RPM4,now,NULL));
    VALUE(0xc0,9480);VALUE(0xbd,125);VALUE(0xe4,45);
    FEED(16,6,26,12,1,13,1,2,0);
    assert(signal_bits23(&s,now)==((3u<<29)|7u));
    check(PQ_DIM23,45);assert(!available(&s,NIGHT,now));
    car_use_vmf(&s,1,now);
    assert(car_read_dial(CAR_SPEED,&v) && v==68);
    assert(car_read_dial(CAR_RPM,&v) && v==2370);
    assert(car_outside(&v) && v==12.5);
    assert(car_clock(&seconds) && seconds==46862);
    assert(!lifetime23(&s,1,now)); // no proof of cleared parking
    car_use_vmf(&s,0,now);
    assert(!car_read_dial(CAR_SPEED,&v) && !car_outside(&v));
    FEED(162,0,0,0,0,0);
    FEED(162,5,255,100,0,0,0,0);
    now=2000;
    FEED(16,3,6,0,100,0);
    VALUE(0xc0,4000);VALUE(0xbd,126);
    check(KMH100,0);check(RPM4,0);check(TEMP10,0);
    now=2600;
    check(KMH100,100);check(RPM4,4000);check(TEMP10,0);
    FEED(162,0,255,255,255,255);
    FEED(162,5,0,100,0,1);
    assert(!(signal_bits23(&s,now)&7u) && !available(&s,NIGHT,now));
    VALUE(0xbd,78);check(TEMP10,-110);
    VALUE(0xbd,0);assert(!reading23(&s,TEMP10,now,NULL));
    VALUE(0xbd,251);assert(!reading23(&s,TEMP10,now,NULL));
    VALUE(0xbd,126);check(TEMP10,130);
    FEED(198,0,2,2,0xbd,1,0);
    assert(!reading23(&s,TEMP10,now,NULL));
    VALUE(0xc0,4000);FEED(198,0,1,2,0xc0,0,0,0,1);
    assert(!reading23(&s,RPM4,now,NULL));
    VALUE(0xe4,101);assert(!reading23(&s,PQ_DIM23,now,NULL));
    VALUE(0xe4,0);check(PQ_DIM23,0);
    FEED(16,3,6,0,0,0);check(KMH100,0);
    FEED(16,3,6,0,0);assert(!reading23(&s,KMH100,now,NULL));
    VALUE(0xbd,126);
    now+=5000;
    assert(!reading23(&s,TEMP10,now,NULL));
    FEED(12,1,2);FEED(12,1,3);
    assert(!signal_bits23(&s,now));
    FEED(112,1,0x0c,4,4,0,0);
    assert(signal_bits23(&s,now)==(1u<<31) && !lifetime23(&s,1,now));
    FEED(110,200,1);
    assert(!signal_bits23(&s,now));
    FEED(110,200,2);
    FEED(12,1,3);
    assert(!signal_bits23(&s,now));

    // Optional raw sixth bytes from MIBridge PQ logs. Compare each value
    // to an equivalent synthetic VMF report, never to a real vehicle.
    unsigned count=0,raw;
    while(scanf("%x",&raw)==1) {
        assert(raw>0 && raw<=250);
        VALUE(0xbd,raw);
        car_use_vmf(&s,1,now);
        assert(car_outside(&v) && v==(raw-100.)/2.);
        count++;
    }
    printf("PASS direct VMF: fallback, zero, invalidation, freshness, power, OPS. External 527 samples: %u\n",count);
    return 0;
}
