/* UI23 instrument input. The renderer owns a copy for one pass. The VMF
 * receiver updates a separate struct live under its mutex. No CAN output. */
#ifndef JETTA_TELEMETRY_H
#define JETTA_TELEMETRY_H
#include "live.h"
#include <math.h>

enum car_dial { CAR_BOOST=0, CAR_OIL=1, CAR_POWER=2, CAR_RPM=3, CAR_COOLANT=4,
                CAR_TORQUE=6, CAR_SPEED=7, CAR_LOAD=8 };
struct car_readings {
    double dial[10];
    double outside;
    int clock;
};
static struct car_readings car_frame;
static int car_sampled;

static void car_clear(void) {
    for (int i=0;i<10;i++) car_frame.dial[i]=NAN;
    car_frame.outside=NAN;
    car_frame.clock=-1;
    car_sampled=0;
}

static void car_use_vmf(const struct live *sample, int connected, uint64_t now) {
    car_clear();
    if (!connected || !sample) return;
    if (in_standby(sample,now) || sample->hmi_suspended) return;
    if (available(sample,OIL_RAW,now) && available(sample,OIL_ERROR,now) &&
        !sample->field[OIL_ERROR].value) {
        car_frame.dial[CAR_OIL]=sample->field[OIL_RAW].value-60;
        car_sampled=1;
    }
    if (available(sample,KMH100,now)) car_frame.dial[CAR_SPEED]=sample->field[KMH100].value/100.;
    if (available(sample,RPM4,now)) car_frame.dial[CAR_RPM]=sample->field[RPM4].value/4.;
    if (available(sample,TEMP10,now)) car_frame.outside=sample->field[TEMP10].value/10.;
    if (available(sample,CLOCK_SECONDS,now)) car_frame.clock=sample->field[CLOCK_SECONDS].value;
    const int fields[]={KMH100,RPM4,TEMP10,CLOCK_SECONDS,VOLTS100,IGNITION,LIGHTS,REVERSE,NIGHT};
    for (size_t i=0;i<sizeof fields/sizeof *fields;i++) {
        if (available(sample,fields[i],now)) {car_sampled=1;break;}
    }
}

#ifdef JETTA_OBD_REPLAY
/* Test-only snapshot. All inputs share the same timestamp in Jetta Painel.
 * A missing field is NAN and never inherits the value from another row. */
static int car_in_range(double n, double lo, double hi) {
    return isfinite(n) && n>=lo && n<=hi;
}
static void car_use_obd(double kmh, double rpm, double outside, double coolant,
                        double load_pct, double map_kpa, double baro_kpa) {
    car_clear();
    if(car_in_range(kmh,0,255)) car_frame.dial[CAR_SPEED]=kmh;
    if(car_in_range(rpm,0,10000)) car_frame.dial[CAR_RPM]=rpm;
    if(car_in_range(outside,-40,85)) car_frame.outside=outside;
    if(car_in_range(coolant,-40,160)) car_frame.dial[CAR_COOLANT]=coolant;
    if(car_in_range(load_pct,0,100)) car_frame.dial[CAR_LOAD]=load_pct;
    if(car_in_range(map_kpa,1,255) && car_in_range(baro_kpa,60,110))
        car_frame.dial[CAR_BOOST]=(map_kpa-baro_kpa)/100.;
    car_sampled=1;
}
#endif

static int car_read_dial(int kind, double *v) {
    if (!v || !car_sampled || (unsigned)kind>=10 || !isfinite(car_frame.dial[kind])) return 0;
    *v=car_frame.dial[kind];
    return 1;
}
static int car_outside(double *v) {
    if (!v || !car_sampled || !isfinite(car_frame.outside)) return 0;
    *v=car_frame.outside;
    return 1;
}
static int car_clock(int *seconds) {
    if (!seconds || !car_sampled || car_frame.clock<0 || car_frame.clock>=86400) return 0;
    *seconds=car_frame.clock;
    return 1;
}
#endif
