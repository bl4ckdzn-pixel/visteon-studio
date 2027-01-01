// Listens to the powertrain CAN of the Jetta (PQ35, 500 kbit/s). It never
// transmits: this file has no send function and the controller runs in
// listen-only mode. Signals follow the public vw_pq.dbc of opendbc, and the
// infotainment ones pq_ican_signals.tsv of dmaniaa/rcd330-fw. None of
// them has been confirmed on this car yet.
#ifndef JETTA_CAR_LISTEN_H
#define JETTA_CAR_LISTEN_H
#include "car_packet.h"
enum { JL_AIR=2000, JL_FRESH=500, JL_MAX_FRESH=5000, JL_REST=5000, JL_LAMP=5000 };
struct jl_listener {
    uint32_t engine_at,max_at,boost_at,gear_at,brake_at,rest_since,lamp_since,air_at,flap_at;
    uint8_t seen,inner,loss,vague,boost,baro,gear,lamps,air,fan,flap;
    uint8_t flap_seen;
    unsigned rpm,max_nm;
};
enum { JL_ENGINE=1, JL_MAX=2, JL_BOOST=4, JL_GEAR=8, JL_BRAKE=16, JL_RESTING=32, JL_LAMP_ON=64, JL_KLIMA=128 };

static int jl_fresh(const struct jl_listener *l,int what,uint32_t at,uint32_t now,uint32_t limit) {
    return (l->seen&what) && now-at<limit;
}
// Returns 1 when a new atmospheric pressure was learnt.
static int jl_frame(struct jl_listener *l,uint32_t now,unsigned id,const uint8_t *d,unsigned n) {
    if(id==0x5E1 && n>=7) {                          // mClima_3, infotainment CAN only
        l->flap=(uint8_t)((d[0]&1?CAR_AIR_RECIRC:0)|(d[0]>>4&1?CAR_AIR_DEFROST:0));
        l->flap_at=now;l->flap_seen=1;
        return 0;
    }
    if(n!=8)return 0;
    if(id==0x5E0 || id==0x3E1) {                     // Klima_1 and its copy for the radio, mClima_1
        l->air=(uint8_t)((d[6]>>1&1?CAR_AIR_AC:0)|(d[0]>>2&1?CAR_AIR_REAR:0));
        l->fan=d[4];l->air_at=now;l->seen|=JL_KLIMA;
        return 0;
    }
    if(id==0x280) {                                  // Motor_1
        l->vague=d[0]>>7;l->inner=d[1];l->rpm=(d[2]+256u*d[3])/4;l->loss=d[6];
        l->engine_at=now;l->seen|=JL_ENGINE;
        if(l->rpm)l->seen&=(uint8_t)~JL_RESTING;
        else if(!(l->seen&JL_RESTING)){l->rest_since=now;l->seen|=JL_RESTING;}
    }else if(id==0x480 && !(d[0]>>6)) {              // Motor_5, first of four pages
        l->max_nm=(d[0]&63u)*10;l->max_at=now;l->seen|=JL_MAX;
    }else if(id==0x588) {                            // Motor_7, absolute, 0.01 bar
        l->boost=d[4];l->boost_at=now;l->seen|=JL_BOOST;
        // With the engine at rest the manifold holds the outside air.
        if((l->seen&JL_RESTING) && jl_fresh(l,JL_ENGINE,l->engine_at,now,JL_FRESH) &&
           now-l->rest_since>=JL_REST && d[4]>=60 && d[4]<=110 && d[4]!=l->baro){l->baro=d[4];return 1;}
    }else if(id==0x440) {                            // Getriebe_1, stored fault
        l->gear=d[6]>>7;l->gear_at=now;l->seen|=JL_GEAR;
    }else if(id==0x1A0) {                            // Bremse_1, ABS and brake lamps
        l->lamps=(d[1]&1)|(d[1]>>1&2);l->brake_at=now;l->seen|=JL_BRAKE;
        if(!l->lamps)l->seen&=(uint8_t)~JL_LAMP_ON;
        else if(!(l->seen&JL_LAMP_ON)){l->lamp_since=now;l->seen|=JL_LAMP_ON;}
    }
    return 0;
}
static int jl_engine(const struct jl_listener *l,uint32_t now,struct car_engine *e) {
    memset(e,0,sizeof *e);
    if(!jl_fresh(l,JL_ENGINE,l->engine_at,now,JL_FRESH))return 0;
    e->rpm=l->rpm;
    if(jl_fresh(l,JL_BOOST,l->boost_at,now,JL_FRESH) && l->boost && l->boost<255 && l->baro){
        e->map_kpa=l->boost;e->baro_kpa=l->baro;e->has|=CAR_HAS_MAP;
    }
    // Indicated torque less mechanical loss, both in 0.39 % of the maximum.
    if(!l->vague && l->inner<255 && l->loss<255 && l->max_nm>=100 && l->max_nm<630 &&
       jl_fresh(l,JL_MAX,l->max_at,now,JL_MAX_FRESH)){
        e->torque=((int)l->inner-(int)l->loss)*39*(int)l->max_nm/10000;
        e->has|=CAR_HAS_TORQUE;
    }
    return 1;
}
// The A/C button, the rear window heater and the blower load. Recirculation and
// defrost exist only on the infotainment CAN (JB_RADIO build).
static int jl_climate(const struct jl_listener *l,uint32_t now,struct car_climate *c) {
    memset(c,0,sizeof *c);
    if(jl_fresh(l,JL_KLIMA,l->air_at,now,JL_AIR)){
        c->has=CAR_AIR_AC|CAR_AIR_REAR;c->on=l->air;
        if(l->fan<=250){                             // 0.4 % each, above is not a value
            c->has|=CAR_AIR_FAN;c->fan=(uint8_t)(l->fan*2/5);
            if(c->fan)c->on|=CAR_AIR_FAN;
        }
    }
    if(l->flap_seen && now-l->flap_at<JL_AIR){c->has|=CAR_AIR_RECIRC|CAR_AIR_DEFROST;c->on|=l->flap;}
    return c->has!=0;
}
// Warnings only: no lamp is not a proof of a healthy module.
static int jl_module(const struct jl_listener *l,uint32_t now,int which,struct car_module *m) {
    memset(m,0,sizeof *m);
    m->module=(uint8_t)which;m->result=CAR_LAMPS;
    if(which==CAR_GEARBOX){m->faults=l->gear;return jl_fresh(l,JL_GEAR,l->gear_at,now,JL_FRESH);}
    if(which!=CAR_BRAKES || !jl_fresh(l,JL_BRAKE,l->brake_at,now,JL_FRESH))return 0;
    // The lamps also light for a few seconds when the ignition comes on.
    if((l->seen&JL_LAMP_ON) && now-l->lamp_since<JL_LAMP)return 0;
    m->faults=l->lamps;
    return 1;
}
#endif
