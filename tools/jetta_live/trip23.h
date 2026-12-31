#ifndef JETTA_TRIP23_H
#define JETTA_TRIP23_H
#include "live.h"
#include <stdio.h>

// The two VMF trip memories use UI23 slots 0 and 2. Slot 1 (since refuel)
// has no matching memory in 198/0. Instant consumption is independent.
struct trip_text23 {
    char distance[32],duration[32],mean[32],rate[32],range[32],instant[48];
};

static void trip_instant23(struct trip_text23 *out,unsigned code,unsigned rate) {
    // A newer report with an unknown unit also supersedes the older source.
    out->instant[0]=0;
    const char *unit;
    switch(code){
        case 1:unit="l/100 km";break;
        case 2:unit="km/l";break;
        case 8:unit="l/h";break;
        default:return;
    }
    snprintf(out->instant,sizeof out->instant,"Atual  %u,%u %s",rate/10,rate%10,unit);
}

static struct trip_text23 trip_from_vmf23(const struct live *s,int period,uint64_t now) {
    struct trip_text23 text={"-- km","--:-- h","-- km/h","-- km/l","-- km",""};
    if(!s || s->hmi_suspended || in_standby(s,now))return text;
    if(period==0 || period==2){
        struct pq_trip23 pq=pq_trip23(s,period==2,now);
        if(pq.km>=0)snprintf(text.distance,sizeof text.distance,"%d km",pq.km);
        if(pq.minutes>=0)snprintf(text.duration,sizeof text.duration,"%d:%02d h",pq.minutes/60,pq.minutes%60);
        if(pq.kmh>=0)snprintf(text.mean,sizeof text.mean,"%d km/h",pq.kmh);
        if(pq.km_l10>=0)snprintf(text.rate,sizeof text.rate,"%d,%d km/l",pq.km_l10/10,pq.km_l10%10);
    }
    if(available(s,MFA1_RATE,now) && available(s,MFA1_UNIT,now))
        trip_instant23(&text,s->field[MFA1_UNIT].value,s->field[MFA1_RATE].value);
    return text;
}
#endif
