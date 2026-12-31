#ifndef JETTA_SIGNALS23_H
#define JETTA_SIGNALS23_H
#include "live.h"

// Presence only, never an authorization or a command. One shared bitmap for
// the embedded page and the optional QEMU observer. No trip values in logs.
static inline unsigned trip_bits23(struct pq_trip23 v) {
    return (v.km>=0) | ((v.minutes>=0)<<1) | ((v.kmh>=0)<<2) | ((v.km_l10>=0)<<3);
}
static inline int valid_oil23(const struct live *s,uint64_t now) {
    return available(s,OIL_RAW,now) && available(s,OIL_ERROR,now) && !s->field[OIL_ERROR].value;
}
static inline uint32_t signal_bits23(const struct live *s,uint64_t now) {
    if(!s || s->hmi_suspended || in_standby(s,now) || !available(s,POWER_MODE,now))return 0;
    uint32_t bits=0;
    const int ids[]={KMH100,RPM4,TEMP10,VOLTS100};
    for(unsigned i=0;i<4;i++)if(reading23(s,ids[i],now,NULL))bits|=1u<<i;
    if(valid_oil23(s,now))bits|=1u<<4;
    if(available(s,MFA1_RATE,now) && available(s,MFA1_UNIT,now))bits|=1u<<5;
    bits|=trip_bits23(pq_trip23(s,0,now))<<6;
    bits|=trip_bits23(pq_trip23(s,1,now))<<10;
    bits|=climate_candidates23(s,now)<<14;
    // Session evidence of both OPS groups includes explicit "no obstacle".
    bits|=(s->parking_seen&OPS_8K23)<<25;
    const int additional[]={ACCESSORY,IGNITION,PQ_DIM23,CLOCK_SECONDS};
    for(unsigned i=0;i<4;i++)if(reading23(s,additional[i],now,NULL))bits|=1u<<(27+i);
    if(s->parking_layout==OPS_LAYOUT_8K23)bits|=UINT32_C(1)<<31;
    return bits;
}
#endif
