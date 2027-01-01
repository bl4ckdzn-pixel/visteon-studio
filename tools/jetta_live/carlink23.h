#ifndef JETTA_CARLINK23_H
#define JETTA_CARLINK23_H
// Readings of the bridge. Boost is measured: manifold minus atmosphere.
// On the powertrain CAN the engine control unit reports its own torque, and
// power is that torque times speed. Through the OBD socket this engine reports
// neither: both are estimated from the air load and carry "est." on screen.
#include "../jetta_bridge/main/car_packet.h"
enum { LINK_ENGINE_MS=1500, LINK_CLIMATE_MS=2000, LINK_MODULE_MS=30000 };
static struct {
    uint64_t engine_at,module_at[CAR_MODULES];
    uint64_t climate_at;
    struct car_climate climate;
    int stage;                    // blower, 0..7 bars
    uint64_t bridge_at;           // last packet of the USB bridge
    struct car_engine engine;
    struct car_module module[CAR_MODULES];
} link23;

// SAE J1979: 100 % load = 1.184 g/l of air in the whole displacement. 1984 cm3,
// air/fuel 14.7, 43 MJ/kg, 33 % efficiency, one cycle = 4 pi radians.
static double link_torque23(const struct car_engine *e) {
    return e->load10/1000.*1.184*1.984/14.7*43000.*.33/(4*3.14159265358979);
}
static int link_engine23(uint64_t now) {
    return link23.engine_at && now>=link23.engine_at && now-link23.engine_at<LINK_ENGINE_MS;
}
static const struct car_module *link_module23(int which,uint64_t now) {
    uint64_t at=link23.module_at[which];
    return at && now>=at && now-at<LINK_MODULE_MS?&link23.module[which]:NULL;
}
// Nothing known: has is 0.
static struct car_climate link_climate23(uint64_t now) {
    static const struct car_climate none;
    return link23.climate_at && now>=link23.climate_at && now-link23.climate_at<LINK_CLIMATE_MS?link23.climate:none;
}
// The load is a percentage, the page has seven bars. It must leave its bar
// clearly before the next one lights, or the automatic mode would flicker.
static int link_stage23(int percent,int kept) {
    if(!percent)return 0;
    const int seven=percent*7;                       // 100 = one bar
    if(kept>0 && seven>kept*100-85 && seven<kept*100+65)return kept;
    return seven<100?1:(seven+50)/100;
}
static void link_dials23(uint64_t now) {
    const struct car_engine *e=&link23.engine;
    dpEstimated=0;
    if(!link_engine23(now))return;
    if(e->has&CAR_HAS_MAP){car_frame.dial[CAR_BOOST]=(e->map_kpa-e->baro_kpa)/100.;car_sampled=1;}
    if(e->has&CAR_HAS_COOLANT){car_frame.dial[CAR_COOLANT]=e->coolant;car_sampled=1;}
    if((e->has&CAR_HAS_TORQUE) && e->rpm>=400){
        double nm=e->torque>0?e->torque:0;   // the dials have no overrun
        car_frame.dial[CAR_TORQUE]=nm;
        car_frame.dial[CAR_POWER]=nm*e->rpm/9549.;
        car_sampled=1;
    }else if((e->has&CAR_HAS_LOAD) && e->rpm>=400){
        double nm=link_torque23(e);
        car_frame.dial[CAR_TORQUE]=nm;
        car_frame.dial[CAR_POWER]=nm*e->rpm/9549.;
        car_frame.dial[CAR_LOAD]=e->load10/10.>100?100:e->load10/10.;
        dpEstimated=1;car_sampled=1;
    }
}
// "Sem falhas" only after the module itself listed its memory.
static int link_faults23(int which,uint64_t now,char *text,size_t size) {
    const struct car_module *m=link_module23(which,now);
    if(m && m->result==CAR_LAMPS){
        snprintf(text,size,!m->faults?"Sem aviso":which==CAR_GEARBOX?"Falha registrada":
                 m->faults&1?"Luz do ABS acesa":"Luz do freio acesa");
        return m->faults;
    }
    if(!m || m->result!=CAR_ANSWERED)return -1;
    if(!m->faults)snprintf(text,size,"Sem falhas");
    else snprintf(text,size,m->faults==1?"%d falha: %05u":"%d falhas: %05u",m->faults,m->code[0]);
    return m->faults;
}
static void link_store_climate23(const struct car_climate *c,uint64_t now) {
    const int kept=link_climate23(now).has&CAR_AIR_FAN?link23.stage:0;
    link23.climate=*c;link23.climate_at=now;
    link23.stage=c->has&CAR_AIR_FAN?link_stage23(c->fan,kept):0;
}
// The same fields read by the radio itself. A connected bridge goes first.
// Filled by vip_state23. Temperatures are bus codes, -1 unknown.
static int vip_cabin23,vip_seats23,vip_temp23[2]={-1,-1};
static int air_value23(const struct live *s,int id,uint64_t now) {
    return available(s,id,now)?s->field[id].value:-1;
}
static void link_bit23(struct car_climate *c,int bit,int value) {
    if(value<0)return;
    c->has|=bit;if(value)c->on|=bit;
}
static void link_vip23(const struct live *s,uint64_t now) {
    struct car_climate c={0};
    if(link23.bridge_at && now-link23.bridge_at<LINK_CLIMATE_MS)return;
    const int keys=air_value23(s,AIR_KEYS23,now),flaps=air_value23(s,AIR_FLAPS23,now);
    int load=air_value23(s,AIR_LOAD23,now);
    const int stage=air_value23(s,BAIR_FAN23,now);
    if(stage>=0)load=stage*100/7;                    // the exact step, seven in all
    link_bit23(&c,CAR_AIR_AC,keys>=0?keys&AIR_KEY_AC:air_value23(s,BAIR_AC23,now));
    link_bit23(&c,CAR_AIR_REAR,keys>=0?keys&AIR_KEY_REAR:air_value23(s,BAIR_REAR23,now));
    link_bit23(&c,CAR_AIR_RECIRC,flaps>=0?flaps&AIR_FLAP_RECIRC:air_value23(s,BAIR_RECIRC23,now));
    link_bit23(&c,CAR_AIR_DEFROST,flaps>=0?flaps&AIR_FLAP_DEFROST:air_value23(s,BAIR_DEFROST23,now));
    link_bit23(&c,CAR_AIR_FAN,load);
    c.fan=(uint8_t)(load>0?load:0);
    if(c.has)link_store_climate23(&c,now);
}
int ui23_car_link(const uint8_t packet[32],uint64_t received_ms) {
    struct car_engine e;
    struct car_module m;
    if(!packet || !received_ms)return 0;
    struct car_climate c;
    if(car_unpack_climate(packet,&c)) {
        link_store_climate23(&c,received_ms);link23.bridge_at=received_ms;
        return 1;
    }
    if(car_unpack_engine(packet,&e)){link23.engine=e;link23.engine_at=received_ms;return 1;}
    if(car_unpack_module(packet,&m)){link23.module[m.module]=m;link23.module_at[m.module]=received_ms;return 1;}
    return 0;
}
#endif
