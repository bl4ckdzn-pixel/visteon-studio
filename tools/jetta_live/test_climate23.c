/* Exercise normalized events without any hardware, rendering or atlas. */
#include <assert.h>
#include <stddef.h>
#include "climate23.h"

int main(void) {
    struct climate23 *c=&panel_climate23;
    struct ui23_climate pq={.ac=1,.fan=2,.rear=1,.flow=4};
    const uint8_t events[]={UI23_AC,UI23_FAN,UI23_REAR,UI23_GLASS};
    uint8_t *state[]={&pq.ac,&pq.fan,&pq.rear,&pq.flow};
    for(unsigned i=0;i<4;i++){
        pq.event=events[i];
        assert(pq_change_on23(&pq));
        uint8_t before=*state[i];
        *state[i]=0;
        assert(!pq_change_on23(&pq)); // Other active indicators cannot force an ON message.
        *state[i]=before;
    }
    struct ui23_climate air={.sampled_ms=100,.event=UI23_AIR,.temp2={42,48},
                             .fan=3,.flow=1,.ac=1,.automatic=1};
    assert(!climate_visible23(c,0));
    assert(!update_climate23(c,NULL,100));
    assert(!update_climate23(c,&air,99));
    assert(!update_climate23(c,&air,601));
    assert(update_climate23(c,&air,600));
    assert(c->previous.fan==air.fan && c->previous.temp2[1]==48);
    assert(!update_climate23(c,&air,600)); // duplicate cannot extend the display
    assert(!climate_visible23(c,99));
    assert(climate_visible23(c,4099) && !climate_visible23(c,4100));

    air.sampled_ms=501;
    air.event=UI23_FAN;
    air.fan=7;
    assert(update_climate23(c,&air,600) && c->previous.fan==3);
    for(unsigned mask=1;mask<=7;mask++) {
        air.sampled_ms=600+mask;
        air.flow=mask;
        assert(update_climate23(c,&air,air.sampled_ms) && c->current.flow==mask);
    }
    air.sampled_ms=900;
    air.fan=0;air.rear=1;air.event=UI23_REAR;
    assert(update_climate23(c,&air,900) && c->current.rear && !c->current.fan);

    air.sampled_ms=901;
#define INVALID(member,value) do { \
        struct ui23_climate bad=air;bad.member=value; \
        assert(!update_climate23(c,&bad,901) && c->current.sampled_ms==900); \
    } while(0)
    INVALID(event,0);INVALID(event,UI23_SEAT_R+1);
    INVALID(temp2[0],32);INVALID(temp2[1],54);
    INVALID(fan,8);INVALID(flow,8);INVALID(heat[0],4);INVALID(heat[1],4);
    INVALID(sync,2);INVALID(recirc,2);INVALID(automatic,2);INVALID(rear,2);INVALID(ac,2);
#undef INVALID
    struct ui23_climate seat={.sampled_ms=1000,.event=UI23_SEAT_R,.heat={0,3}};
    assert(update_climate23(c,&seat,1000) && c->current.heat[1]==3);
    assert(!update_climate23(c,&air,1000));
    seat.event=UI23_SEAT_L;seat.sampled_ms++;seat.heat[0]=4;
    assert(!update_climate23(c,&seat,1001));
    air.sampled_ms=1002;air.fan=2;air.temp2[0]=33;air.temp2[1]=53;
    assert(update_climate23(c,&air,1002));
    assert(c->previous.fan==air.fan && c->previous.temp2[0]==33);
    air.sampled_ms=UINT64_MAX-1;
    assert(update_climate23(c,&air,UINT64_MAX) && climate_visible23(c,UINT64_MAX));
    return 0;
}
